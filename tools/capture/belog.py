"""MWCC back-end decision log for one function: register colouring, coalescing, spills, scheduling, deletions.

  uv run python tools/capture/belog.py SRC FUNC [--body FILE] [--version GC_2_6] [--out DIR]
                                       [--root WORKTREE] [--mweppc DIR]

The counterpart of irolog.py for the code generator. It patches the same CC0 mweppc source
(.fzgx/mweppc, see irolog.py) with small env-gated hooks in src/compiler/backend (MWCC_BELOG=PATH
turns the log on, MWCC_BELOG_FUNC=NAME limits it to one function; without them the compiler is
unchanged) and compiles SRC with the unit's exact build.ninja flags. The irolog patches are applied
too, so one native build serves both tools.

Same validity checks as irolog: the native build (with the log on) against the shipped compiler of
the same version (whole .text), and FUNC's bytes against the unit's own compiler. A log is evidence
only when both hold; the tool exits 1 otherwise.

Output under DIR (default ROOT/.fzgx/belog/FUNC/):
  FUNC.belog    the whole log in compiler order
  FUNC.regalloc coalescing, the interference graph (vreg -> variable or temp, degree, first definition,
                neighbours), the simplify push order and every colour choice with its reason
  FUNC.sched    each scheduled block's dependence graph (edge reason) and the per-cycle choices
  FUNC.listing  the PCode after every back-end stage that ran
  FUNC.deletes  every deleted instruction, labelled with the stage that deleted it
stdout: JSON with the checks and the final register of every named variable.

--root (default: the current directory if it is a worktree, else this script's worktree) selects the
build.ninja, sources and shipped compilers. --mweppc (default ROOT/.fzgx/mweppc) selects the mweppc
tree; it is rebuilt only when a patched source is newer than its compiler, so several worktrees can
share one built tree.
"""
import argparse, io, json, os, pathlib, re, subprocess, sys, tarfile, tempfile, urllib.request

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import irolog  # noqa: E402

B = 'src/compiler/backend/'
DECL = ('#include <stdio.h>\n#include <stdlib.h>\nextern int belog_active; extern void belog(const char* fmt, ...); '
        'extern char* belog_instr(PCode* p, char* buf);\n')

LISTING = r'''#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
extern char* register_class_format[];
int belog_active;
static FILE* belog_fp;
static int belog_opened;
void belog_begin(const char* name) {
    char* only;
    if (!belog_opened) {
        char* path = getenv("MWCC_BELOG");
        belog_opened = 1;
        if (path && *path) belog_fp = fopen(path, "a");
    }
    only = getenv("MWCC_BELOG_FUNC");
    belog_active = belog_fp && name && (!only || !*only || !strcmp(only, name));
    if (belog_active) fprintf(belog_fp, "\n=== FUNCTION %s\n", name);
}
void belog_end(void) {
    if (belog_active) fflush(belog_fp);
    belog_active = 0;
}
void belog(const char* fmt, ...) {
    va_list ap;
    if (!belog_active) return;
    va_start(ap, fmt);
    vfprintf(belog_fp, fmt, ap);
    va_end(ap);
}
char* belog_instr(PCode* p, char* buf) {
    /* own formatter: mweppc's formatoperands is incomplete (fatal on some operand formats) */
    char* s = buf;
    int i, c;
    PCodeArg* a;
    s += sprintf(s, "%s%s", opcodeinfo[p->op].name, (PCODE_FLAG_SET_F(p) & fRecordBit) ? "." : "");
    for (i = 0, a = p->args; i < p->argCount && s < buf + 900; i++, a++) {
        *s++ = i ? ',' : ' ';
        switch (a->kind) {
            case PCOp_REGISTER:
            case PCOp_SYSREG:
                c = (char)a->arg;
                if (c >= 0 && c < RegClassMax) s += sprintf(s, register_class_format[c], a->data.reg.reg);
                else s += sprintf(s, "?%d", a->data.reg.reg);
                break;
            case PCOp_IMMEDIATE:
                s += sprintf(s, "%ld", (long)a->data.imm.value);
                if (a->data.imm.obj && a->data.imm.obj->name) s += sprintf(s, "{%.40s}", a->data.imm.obj->name->name);
                break;
            case PCOp_MEMORY:
                s += sprintf(s, "%.40s%+ld", (a->data.mem.obj && a->data.mem.obj->name) ? a->data.mem.obj->name->name : "",
                             (long)a->data.mem.offset);
                break;
            case PCOp_LABEL:
                s += sprintf(s, "L%d", a->data.label.label ? a->data.label.label->index : -1);
                if (a->data.label.label && a->data.label.label->block)
                    s += sprintf(s, "(B%ld)", (long)a->data.label.label->block->blockIndex);
                break;
            case PCOp_PLACEHOLDEROPERAND:
                s += sprintf(s, "_");
                break;
            default:
                s += sprintf(s, "?");
                break;
        }
    }
    *s = 0;
    return buf;
}
void belog_blocks(const char* title) {
    PCodeBlock* b;
    PCode* p;
    PCLink* l;
    char buf[1200];
    int n;
    if (!belog_active) return;
    fprintf(belog_fp, "--- listing %s\n", title);
    for (b = pcbasicblocks; b; b = b->nextBlock) {
        fprintf(belog_fp, "B%ld weight=%ld succ={", (long)b->blockIndex, (long)b->loopWeight);
        for (l = b->successors; l; l = l->nextLink)
            if (l->block) fprintf(belog_fp, " B%ld", (long)l->block->blockIndex);
        fprintf(belog_fp, " }\n");
        for (n = 0, p = b->firstPCode; p; p = p->nextPCode, n++)
            fprintf(belog_fp, "    %3d  %s\n", n, belog_instr(p, buf));
    }
}
void belog_delete(PCode* p) {
    char buf[1200];
    if (!belog_active) return;
    fprintf(belog_fp, "delete B%ld: %s\n", p->block ? (long)p->block->blockIndex : -1L, belog_instr(p, buf));
}
'''

COLORING = DECL + r'''static UInt32 belog_vol0;
static int belog_claimed;
static int belog_pass;
static int belog_sweep;
static char* belog_rn(int r, char* buf) {
    sprintf(buf, register_class_format[coloring_class], r);
    return buf;
}
const char* belog_varname(RegClass rclass, int reg) {
    ObjectList* list;
    VarInfo* vi;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        for (list = pass ? locals : arguments; list; list = list->next) {
            if (list->object->datatype != DLOCAL || !list->object->u.var.info) continue;
            vi = list->object->u.var.info;
            if ((vi->flags & VarInfoFlag_InReg) && vi->rclass == rclass &&
                (vi->reg == reg || ((vi->flags & VarInfoFlag_RegPair) && vi->regHi == reg)))
                return list->object->name ? list->object->name->name : "?";
        }
    }
    return NULL;
}
static const char* belog_nodename(IGNode* n) {
    const char* nm;
    if (n->spillTemporary && n->spillTemporary->name) return n->spillTemporary->name->name;
    nm = belog_varname(coloring_class, n->reg);
    return nm ? nm : "temp";
}
static void belog_header(void) {
    belog("--- colour %s pass %d: K=%d allocatable, real 0..%d, vregs %d..%d (args <= %d, fe temps from %d, "
          "temps to %ld)\n", register_class_name[coloring_class], ++belog_pass, available_registers(coloring_class),
          n_real_registers[coloring_class] - 1, n_real_registers[coloring_class],
          used_virtual_registers[coloring_class] - 1, last_argument_register[coloring_class],
          first_fe_temporary_register[coloring_class], (long)last_temporary_register[coloring_class]);
}
static void belog_graph(void) {
    UInt32 i, j, regs = used_virtual_registers[coloring_class];
    PCode** def;
    PCodeBlock* b;
    PCode* p;
    PCodeArg* op;
    IGNode* n;
    char buf[1200], rb[16];
    if (!belog_active) return;
    def = calloc(regs + 1, sizeof(PCode*));
    for (b = pcbasicblocks; b; b = b->nextBlock)
        for (p = b->firstPCode; p; p = p->nextPCode)
            for (op = p->args, j = p->argCount; j--; op++)
                if (PC_OP_IS_WRITE_ANY_REGISTER(op, coloring_class) && (UInt32)op->data.reg.reg < regs &&
                    !def[op->data.reg.reg])
                    def[op->data.reg.reg] = p;
    belog("interference graph (vreg name deg=initial degree, first def, neighbours):\n");
    for (i = n_real_registers[coloring_class]; i < regs; i++) {
        n = interferencegraph[i];
        if (n->flags & fCoalesced) {
            belog("  v%lu %s coalesced into v%d\n", (unsigned long)i, belog_nodename(n), n->color);
            continue;
        }
        if (!def[i] && !n->arraySize) continue;
        belog("  v%lu %s deg=%d def: %s\n      nbrs:", (unsigned long)i, belog_nodename(n), n->degree,
              def[i] ? belog_instr(def[i], buf) : "-");
        for (j = 0; j < (UInt32)n->arraySize; j++) {
            if (n->array[j] < n_real_registers[coloring_class]) belog(" %s", belog_rn(n->array[j], rb));
            else belog(" v%d", n->array[j]);
        }
        belog("\n");
    }
    free(def);
    belog_sweep = 0;
    belog("simplify (push order; colours are chosen in the reverse order; sweep = pass over the vregs in ascending order, a node is pushed in the first sweep where its remaining degree < K):\n");
}
static void belog_push(IGNode* n, int optimistic) {
    if (!belog_active || !n->arraySize) return;
    if (optimistic)
        belog("  push v%d %s deg=%d  optimistic: lowest spillCost/degree, cost=%d\n", n->reg, belog_nodename(n),
              n->degree, n->spillCost);
    else
        belog("  push v%d %s deg=%d sweep %d\n", n->reg, belog_nodename(n), n->degree, belog_sweep);
}
static void belog_color(IGNode* n) {
    int i;
    IGNode* o;
    char rb[16];
    if (!belog_active || !n->arraySize) return;
    if (n->flags & fSpilled) {
        belog("  v%d %s -> SPILLED (no free register and none left to claim)\n", n->reg, belog_nodename(n));
        return;
    }
    belog("  v%d %s -> %s: %s; taken by neighbours:", n->reg, belog_nodename(n), belog_rn(n->color, rb),
          belog_claimed ? "claims the next callee-saved register (nothing free)"
          : (belog_vol0 & (1u << n->color)) ? "lowest free volatile"
          : "lowest free callee-saved already claimed");
    for (i = 0; i < n->arraySize; i++) {
        o = interferencegraph[n->array[i]];
        if (o->color == -1 || o->color >= n_real_registers[coloring_class]) continue;
        if (n->array[i] < n_real_registers[coloring_class]) belog(" %s", belog_rn(o->color, rb));
        else belog(" %s=v%d", belog_rn(o->color, rb), n->array[i]);
    }
    belog("\n");
}
'''

IGRAPH = DECL + r'''extern const char* belog_varname(RegClass rclass, int reg);
static void belog_coal(PCode* instr, int a, int b, const char* what) {
    char buf[1200];
    const char* na;
    const char* nb;
    if (!belog_active) return;
    na = belog_varname(coloring_class, a);
    nb = belog_varname(coloring_class, b);
    belog("  coalesce v%d %s / v%d %s: %s  [%s]\n", a, na ? na : "temp", b, nb ? nb : "temp", what,
          belog_instr(instr, buf));
}
'''

SCHED = DECL + r'''static DGNode** belog_nodes;
static int belog_n;
static int belog_final;
static int belog_idx(DGNode* n) {
    int i;
    for (i = 0; i < belog_n; i++)
        if (belog_nodes[i] == n) return i;
    return -1;
}
static const char* belog_why(PCode* a, PCode* b) {
    static char why[80];
    const char* kind;
    int i, j;
    PCodeArg* x;
    PCodeArg* y;
    for (i = 0, x = a->args; i < a->argCount; i++, x++) {
        if (x->kind != PCOp_REGISTER) continue;
        for (j = 0, y = b->args; j < b->argCount; j++, y++) {
            if (y->kind != PCOp_REGISTER || (char)y->arg != (char)x->arg || y->data.reg.reg != x->data.reg.reg)
                continue;
            if ((x->data.reg.effect & EffectWrite) && (y->data.reg.effect & EffectRead)) kind = "value";
            else if ((x->data.reg.effect & EffectRead) && (y->data.reg.effect & EffectWrite))
                kind = "anti (later one overwrites)";
            else if ((x->data.reg.effect & EffectWrite) && (y->data.reg.effect & EffectWrite))
                kind = "output (both write)";
            else continue;
            sprintf(why, "%s %s%d", kind, (char)x->arg == RegClass_GPR ? "r" : (char)x->arg == RegClass_FPR ? "f"
                    : (char)x->arg == RegClass_CRFIELD ? "cr" : "spr", x->data.reg.reg);
            return why;
        }
    }
    if ((a->flags & (fIsRead | fIsWrite | fOpFromMemory | fOpToMemory)) &&
        (b->flags & (fIsRead | fIsWrite | fOpFromMemory | fOpToMemory)) &&
        ((a->flags & (fIsWrite | fOpToMemory)) || (b->flags & (fIsWrite | fOpToMemory))))
        return "memory (may alias)";
    if (b->flags & fIsBranch) return "block-ending branch";
    return "call / side effect / volatile / serialising";
}
static void belog_dg(PCodeBlock* block, DGNode* head) {
    DGNode* n;
    DGSuccessor* s;
    int i;
    char buf[1200];
    if (!belog_active) return;
    free(belog_nodes);
    belog_n = 0;
    for (n = head; n; n = n->next) belog_n++;
    belog_nodes = malloc(sizeof(DGNode*) * (belog_n + 1));
    for (i = 0, n = head; n; n = n->next) belog_nodes[i++] = n;
    belog("sched B%ld (%s), critical path %d:\n", (long)block->blockIndex,
          belog_final ? "final, after colouring" : "before colouring", criticalpath);
    for (i = 0; i < belog_n; i++) {
        n = belog_nodes[i];
        belog("  #%-3d %-44s lat=%d height=%d latest=%d preds=%d\n", i, belog_instr(n->instr, buf), n->latency,
              n->height, n->latest, n->predCount);
        for (s = n->successors; s; s = s->next)
            belog("        -> #%d +%d %s\n", belog_idx(s->node), s->latency, belog_why(n->instr, s->node->instr));
    }
}
static void belog_pick(DGNode* head, DGNode* pick, int counter) {
    DGNode* n;
    if (!belog_active) return;
    if (pick) belog("  cycle %d: issue #%d%s; ready:", counter, belog_idx(pick), coloring ? "" : " (no rank tie-break after colouring)");
    else belog("  cycle %d: no further issue; ready:", counter);
    for (n = head; n; n = n->next)
        if (n->predCount == 0 && n->earliest <= counter)
            belog(" #%d(h=%d latest=%d unc=%d rank=%d%s)", belog_idx(n), n->height, n->latest, uncovering(n),
                  opcodeinfo[n->instr->op].rank, MI->can_issue(n->instr) ? "" : " NO-UNIT");
    belog("; waiting on latency:");
    for (n = head; n; n = n->next)
        if (n->predCount == 0 && n->earliest > counter) belog(" #%d@%d", belog_idx(n), n->earliest);
    belog("\n");
}
'''

LISTING_GATE = (r'copts\.debuglisting\)(\s*\{\s*pclistblocks\([^;]*\);\s*\})',
                r'(copts.debuglisting || belog_active))\1')

# (id, file, old, new, count, regex), applied in order to the original file text.
PATCHES = [
    ('listing-helpers', B + 'PCodeListing.c', 'void pcinitlisting(void) {}', LISTING + 'void pcinitlisting(void) {}', 1, False),
    ('listing-blocks', B + 'PCodeListing.c', 'void pclistblocks(char* name1, char* name2) {}',
     'void pclistblocks(char* name1, char* name2) { belog_blocks(name2); }', 1, False),
    ('delete', B + 'PCode.c', 'void deletepcode(PCode* pcode) {\n    PCodeBlock* block;\n',
     'void deletepcode(PCode* pcode) {\n    PCodeBlock* block;\n'
     '    { extern void belog_delete(PCode*); belog_delete(pcode); }\n', 1, False),
    ('cg-begin', B + 'CodeGen.c', '    gFunction = func;\n',
     '    gFunction = func;\n    { extern char* getenv(const char*); extern void belog_begin(const char*);'
     ' if (getenv("MWCC_BELOG")) belog_begin(CMangler_GetLinkName(func)->name); }\n', 1, False),
    ('cg-end', B + 'CodeGen.c', '    size = assemblefunction(func, NULL);\n',
     '    size = assemblefunction(func, NULL);\n    { extern void belog_end(void); belog_end(); }\n', 1, False),
    ('cg-decl', B + 'CodeGen.c', '#include "compiler/CodeGen.h"\n',
     '#include "compiler/CodeGen.h"\nextern int belog_active;\n', 1, False),
    ('cg-gates', B + 'CodeGen.c', *LISTING_GATE, 9, True),
    ('go-decl', 'src/compiler/optimizer/GlobalOptimizer.c', '#include "compiler/GlobalOptimizer.h"\n',
     '#include "compiler/GlobalOptimizer.h"\nextern int belog_active;\n', 1, False),
    ('go-gates', 'src/compiler/optimizer/GlobalOptimizer.c', *LISTING_GATE, 23, True),
    ('col-helpers', B + 'Coloring.c', '#ifdef __MWERKS__\ntypedef float SpillScore;',
     COLORING + '#ifdef __MWERKS__\ntypedef float SpillScore;', 1, False),
    ('col-class', B + 'Coloring.c', '        coloring_class = rclass;\n',
     '        coloring_class = rclass;\n        belog_pass = 0;\n', 1, False),
    ('col-sweep', B + 'Coloring.c', 'changed = FALSE;', 'changed = FALSE; belog_sweep++;', 2, False),
    ('col-push', B + 'Coloring.c', 'node->flags |= fPushed;', 'node->flags |= fPushed; belog_push(node, 0);', 2, False),
    ('col-push-opt', B + 'Coloring.c', 'best->flags |= fPushed;', 'best->flags |= fPushed; belog_push(best, 1);', 1, False),
    ('col-vol', B + 'Coloring.c', '    volatileRegs = volatile_registers(coloring_class);\n',
     '    volatileRegs = volatile_registers(coloring_class);\n    belog_vol0 = volatileRegs;\n'
     '    belog("colour (reverse push order):\\n");\n', 1, False),
    ('col-loop', B + 'Coloring.c', '    while (node) {\n        workingMask = volatileRegs;\n',
     '    while (node) {\n        belog_claimed = 0;\n        workingMask = volatileRegs;\n', 1, False),
    ('col-claim', B + 'Coloring.c', '            reg = obtain_nonvolatile_register(coloring_class);\n',
     '            reg = obtain_nonvolatile_register(coloring_class);\n            belog_claimed = 1;\n', 1, False),
    ('col-color', B + 'Coloring.c', '        node = node->next;\n    }\n\n    return result;',
     '        belog_color(node);\n        node = node->next;\n    }\n\n    return result;', 1, False),
    ('col-graph', B + 'Coloring.c', '                buildinterferencegraph(proc);\n                markspecialregisters(rclass);\n',
     '                if (belog_active) belog_header();\n                buildinterferencegraph(proc);\n'
     '                markspecialregisters(rclass);\n                belog_graph();\n', 1, False),
    ('col-spill', B + 'Coloring.c', '                if (spilled) {\n                    insertspillcode();',
     '                if (spilled) {\n                    belog("spill code inserted; colouring again\\n");\n'
     '                    insertspillcode();', 1, False),
    ('ig-helpers', B + 'InterferenceGraph.c', 'static short coalesced_path(short id) {',
     IGRAPH + 'static short coalesced_path(short id) {', 1, False),
    ('ig-interfere', B + 'InterferenceGraph.c', '                    if (!interferes(path1, path2)) {\n',
     '                    if (belog_active && interferes(path1, path2))\n'
     '                        belog_coal(instr, path1, path2, "kept apart: they interfere");\n'
     '                    if (!interferes(path1, path2)) {\n', 1, False),
    ('ig-window', B + 'InterferenceGraph.c',
     '                              path2 <= last_temporary_register[coloring_class])) {\n                            continue;',
     '                              path2 <= last_temporary_register[coloring_class])) {\n'
     '                            belog_coal(instr, path1, path2, "kept apart: both virtual, not both temporaries");\n'
     '                            continue;', 1, False),
    ('ig-merge', B + 'InterferenceGraph.c', '                        coalesced[node2] = node1;\n',
     '                        belog_coal(instr, node1, node2, "merged into the lower vreg (copy deleted)");\n'
     '                        coalesced[node2] = node1;\n', 1, False),
    ('sch-helpers', B + 'Scheduler.c', 'static void scheduleblock(PCodeBlock* block) {',
     SCHED + 'static void scheduleblock(PCodeBlock* block) {', 1, False),
    ('sch-dg', B + 'Scheduler.c', '    computedeadlines(head);\n',
     '    computedeadlines(head);\n    belog_dg(block, head);\n', 1, False),
    ('sch-pick', B + 'Scheduler.c', '            node = selectinstruction(head, counter);\n',
     '            node = selectinstruction(head, counter);\n            belog_pick(head, node, counter);\n', 1, False),
    ('sch-pass', B + 'Scheduler.c', '    gather_alias_info();\n',
     '    gather_alias_info();\n    belog_final = includePrologEpilog;\n'
     '    belog("--- schedule %s\\n", includePrologEpilog ? "final (after colouring)" : "before colouring");\n',
     1, False),
]


def pristine(tree, rels):
    """{rel: original text}. Kept beside each file as REL.belog-orig, so a changed patch set re-applies cleanly."""
    out, dirty = {}, []
    for rel in rels:
        o = tree / (rel + '.belog-orig')
        if o.exists():
            out[rel] = o.read_text()
        elif 'belog:' in (tree / rel).read_text():
            dirty.append(rel)
        else:
            out[rel] = (tree / rel).read_text()
            o.write_text(out[rel])
    if dirty:  # patched before originals were kept: take them from the pinned tarball
        url = f'https://codeload.github.com/doldecomp/mweppc/tar.gz/{irolog.MWEPPC_SHA}'
        with tarfile.open(fileobj=io.BytesIO(urllib.request.urlopen(url).read())) as tf:
            for m in tf.getmembers():
                rel = str(pathlib.PurePosixPath(*pathlib.PurePosixPath(m.name).parts[1:]))
                if rel in dirty:
                    out[rel] = tf.extractfile(m).read().decode()
                    (tree / (rel + '.belog-orig')).write_text(out[rel])
    return out


def apply_patches(tree):
    """Write every patched file from its original; files whose text is unchanged keep their mtime."""
    rels = sorted({r for _, r, *_ in PATCHES})
    texts = pristine(tree, rels)
    for pid, rel, old, new, count, regex in PATCHES:
        t = texts[rel]
        if regex:
            t, n = re.subn(old, new, t)
        else:
            n = t.count(old)
            t = t.replace(old, new)
        if n != count:
            raise SystemExit(f'{rel}: patch {pid} matched {n} times, expected {count}')
        texts[rel] = t
    for rel, t in texts.items():
        t = '/* belog: MWCC_BELOG back-end log patches (tools/capture/belog.py) */\n' + t
        if (tree / rel).read_text() != t:
            (tree / rel).write_text(t)
    for rel, old, new in irolog.PATCHES:
        p = tree / rel
        t = p.read_text()
        if new not in t:
            if t.count(old) != 1:
                raise SystemExit(f'{rel}: irolog patch anchor not found once')
            p.write_text(t.replace(old, new))


def build(tree, version, force=False):
    irolog.MWEPPC_DIR = tree
    irolog.fetch_mweppc()
    apply_patches(tree)
    exe = tree / 'build' / version / 'native' / 'mwcceppc'
    srcs = [tree / r for _, r, *_ in PATCHES] + [tree / r for r, _, _ in irolog.PATCHES]
    if not force and exe.exists() and exe.stat().st_mtime > max(s.stat().st_mtime for s in srcs):
        return exe
    env = {k: v for k, v in os.environ.items() if k != 'VIRTUAL_ENV'}
    def run(cmd):
        r = subprocess.run(cmd, cwd=tree, capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit(f'{" ".join(cmd)} failed:\n{r.stdout[-3000:]}{r.stderr[-3000:]}')
    if not (tree / '.venv').exists():
        run(['uv', 'sync'])
    run(['uv', 'run', 'python', 'configure.py', '--version', version])
    run(['ninja', '-j', '2', f'build/{version}/native/mwcceppc'])
    return exe


def split(log, func):
    parts = re.split(r'(?m)^(?==== FUNCTION )', log)
    mine = next((p for p in parts if p.startswith(f'=== FUNCTION {func}\n')), None)
    if mine is None:
        raise SystemExit(f'{func} not in the back-end log')
    out = {'regalloc': [], 'sched': [], 'listing': [], 'deletes': []}
    section, pending = None, []
    for line in mine.splitlines()[1:]:
        if line.startswith('delete '):
            pending.append(line)
            continue
        if line.startswith('--- listing '):
            out['deletes'] += [f'{line[12:]}: {d}' for d in pending]
            pending, section = [], 'listing'
        elif line.startswith('--- colour '):
            section = 'regalloc'
        elif line.startswith('--- schedule '):
            section = 'sched'
        if section:
            out[section].append(line)
    out['deletes'] += [f'(after the last listing): {d}' for d in pending]
    return mine, {k: '\n'.join(v) + '\n' for k, v in out.items()}


def final_registers(regalloc):
    """{variable: register} from the last colouring pass of each class."""
    res = {}
    for m in re.finditer(r'^  v\d+ (\S+) -> (\S+?):', regalloc, re.M):
        if m.group(1) != 'temp':
            res[m.group(1)] = m.group(2)
    return res


def main(argv=None):
    ap = argparse.ArgumentParser(description=(__doc__ or '').split('\n\n')[0])
    ap.add_argument('src'); ap.add_argument('func')
    ap.add_argument('--body', help='compile this file instead of SRC (same unit flags)')
    ap.add_argument('--version', default='GC_2_6', help='mweppc version to build (GC_2_0 .. GC_2_7)')
    ap.add_argument('--out')
    ap.add_argument('--root', help='worktree with build.ninja and shipped compilers (default: cwd if it is one)')
    ap.add_argument('--mweppc', help='mweppc tree to patch/build (default ROOT/.fzgx/mweppc)')
    ap.add_argument('--rebuild', action='store_true', help='rebuild the native compiler even if it looks current')
    a = ap.parse_args(argv)
    cwd = pathlib.Path.cwd()
    root = pathlib.Path(a.root).resolve() if a.root else (
        cwd if (cwd / 'build.ninja').exists() and (cwd / 'configure.py').exists() else irolog.ROOT)
    os.chdir(root)
    irolog.ROOT = root
    import devprobe as d
    units = d.ninja_units()
    key = a.src if a.src.startswith(('src/', 'build/')) else f'src/{a.src}'
    if key not in units:
        raise SystemExit(f'{key}: no compile rule in {root}/build.ninja')
    unit_mv, cflags = units[key]
    text = (cwd / a.body if a.body and not os.path.isabs(a.body) else pathlib.Path(a.body or key)).read_text()
    exe = build(pathlib.Path(a.mweppc).resolve() if a.mweppc else root / '.fzgx' / 'mweppc', a.version, a.rebuild)
    shipped = f'GC/{a.version[3:].replace("_", ".")}'
    wibo = [str(root / 'build/tools/wibo')]
    out = pathlib.Path(a.out or root / '.fzgx' / 'belog' / a.func)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        logp = pathlib.Path(td) / 'be.log'
        env = dict(os.environ, MWCC_BELOG=str(logp), MWCC_BELOG_FUNC=a.func)
        native = irolog.compile_with([str(exe)], text, cflags, td, env)
        log = logp.read_text(errors='replace') if logp.exists() else ''
        ref = irolog.compile_with(wibo + [str(root / f'build/compilers/{shipped}/mwcceppc.exe')], text, cflags, td)
        own = irolog.compile_with(wibo + [str(root / f'build/compilers/{unit_mv}/mwcceppc.exe')], text, cflags, td)
    fn, fr, fo = irolog.functions(native), irolog.functions(ref), irolog.functions(own)
    same_build = fn == fr
    same_unit = a.func in fn and fn.get(a.func) == fo.get(a.func)
    mine, parts = split(log, a.func)
    (out / f'{a.func}.belog').write_text(mine)
    for k, v in parts.items():
        (out / f'{a.func}.{k}').write_text(v)
    print(json.dumps({'out': str(out), 'dump_compiler': f'mweppc {a.version} native',
                      'native_equals_shipped': same_build, 'unit_compiler': unit_mv,
                      'func_equals_unit_compiler': same_unit,
                      'registers': final_registers(parts['regalloc'])}, indent=1))
    if not (same_build and same_unit):
        print('WARNING: the dump compiler does not reproduce the unit for this function; the log is not evidence',
              file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
