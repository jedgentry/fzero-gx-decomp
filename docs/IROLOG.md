# MWCC IR optimizer log (`tools/capture/irolog.py`)

Shipped MWCC builds have the IR dumper compiled out. The CC0 recovered compiler source
(doldecomp/mweppc, pinned commit 919828d) keeps it behind `IRO_Log`. `irolog.py` fetches that
source into `.fzgx/mweppc`, applies two small patches (`MWCC_IROLOG=1` turns the log on,
`MWCC_IROGRAPH=1` dumps the flowgraph after every phase), builds the native Linux compiler and
compiles a unit with its exact `build.ninja` flags:

    uv run python tools/capture/irolog.py src/rel/main_rel/motasglist_b.c fn_1_4247C --body VARIANT.c
    uv run python tools/capture/irolog.py src/rel/main_rel/sel_static_disp.c fn_1_13EA9C --version GC_2_5

Output goes to `.fzgx/irolog/FUNC/`: `FUNC.events` (the decisions: `Found expression propagation at
U from D`, `Removing dead assignment`, `Splitting range for variable`, loops, CSE), `FUNC.phases` (only the
phase dumps that changed the IR) and the whole log.

mweppc models GC 2.0 to 2.7. The tool checks the native build against the shipped compiler of that
version, and FUNC's bytes against the unit's own compiler. A log is evidence only when both checks
hold; the tool warns and exits 1 otherwise. GC 2.6 gave GC/1.3.2's bytes for fn_1_4247C, and GC 2.5
gave the shipped 2.5 bytes for fn_1_13EA9C.

Needs clang, ld.lld, uv and ninja (Linux x86-64). The first run takes a few minutes, later runs
seconds.

## Rules read from the source and confirmed in logs (2026-12-16)

- `IRO_CopyAndConstantPropagation` treats only integer, float and vector literals as constants
  (`IRO_IsConstant`). An address such as `p = local_array` is forwarded by `IRO_ExpressionPropagation`.
  That pass works inside one basic block. There it forwards a plain operand whatever the use count,
  and any expression with one use when the variable is used in no other block. It skips a definition whose value is used (`IROLF_Reffed`) and a variable that is not a register
  candidate.
- The code generator's `combine` (Operands.c) keeps `x + c` as register plus offset, so
  `p += (a + 1)` is emitted as `add; addi` whatever the source grouping. `addi; add` needs `a + 1`
  in a variable that was not forwarded.
- `IRO_ExpressionPropagation` considers only plain assignments `x = e` (`IsPropagatableExpr` tests `EASS`). A
  compound `x += e` with a non-constant `e` is never forwarded; a constant `x += c` is an increment, which
  `PropagateIncsAndDecs` (IROUseDef.c) folds into its readers unless one of them is not a plain read or another
  constant increment, or the increment's value is used (`q = p += 4`). So `n = 1; n += len; p += n;` keeps `len + 1`
  in a variable of its own (`addi n,len,1; add p,p,n`) with propagation on, where `n = len + 1` and `n += 1` are
  folded into `p` (motasglist_b.c fn_1_4247C, 2026-12-19).
- `IRO_SplitLifetimes` (IROUseDef.c) never splits a variable that is volatile, not a register
  candidate, a bit-field replacement, defined or used by asm, or (C++ only) used at a call with
  exception actions. A compound assignment ties a definition to the previous value and keeps one range.
- `-inline always` (undocumented driver option) sets the same flag as `#pragma always_inline on`.
- Conversion stack slots (`maketemporary`, CodeGen.c) are released only by `free_temporaries`, which runs at a label,
  a goto, a conditional branch and a return statement. Every int-to-float conversion inside one statement takes a new
  slot; an inlined function's return is a goto, so a conversion after an inline expansion reuses the slot
  (interview.c fn_17_802C at PAL).
- Copy/constant propagation also forwards a literal stored to a global into a later plain read of it (memcard.c
  fn_1_B4AC0: `g = 0;` then `__rlwimi(g, ...)` gets the literal). A bit-field store's container is not an IR read, so
  there the backend's value numbering forwards the stored register instead. Constant folding leaves `x | 0` as `ori`.

## Back-end log (`tools/capture/belog.py`, 2026-12-19)

irolog stops at the IR. Register colouring, coalescing, spills, the instruction scheduler and the peephole passes run
later, in `src/compiler/backend`. `belog.py` patches the same mweppc tree with small hooks that do nothing unless
`MWCC_BELOG=PATH` is set (`MWCC_BELOG_FUNC=NAME` keeps one function), builds it, and compiles a unit with its
`build.ninja` flags. It runs the same two checks as irolog (native build with the log on equals the shipped compiler of
that version; FUNC's bytes equal the unit's own compiler) and exits 1 when either fails.

    uv run python tools/capture/belog.py src/rel/main_rel/spline.c fn_1_F5458 [--body VARIANT.c] [--version GC_2_6]
    cd ~/other-worktree && uv run python /path/to/belog.py SRC FUNC --mweppc /path/to/built/.fzgx/mweppc

`--root` defaults to the current directory when it is a worktree, so the script can be run from another worktree; the
mweppc tree is rebuilt only when a patched source is newer than its compiler, so several worktrees can share one built
tree. Originals are kept beside the patched files as `*.belog-orig`. Output in `.fzgx/belog/FUNC/`:

- `FUNC.regalloc`, per register class and colouring pass: the coalescing decisions (`merged`, `kept apart: they
  interfere`, `kept apart: both virtual, not both temporaries`), the interference graph (each vreg with its variable name
  or `temp`/`@N`, initial degree, first defining instruction, neighbours), the simplify push order with the sweep in
  which each node fell below K, and every colour choice in colouring order with its reason (`lowest free volatile`,
  `lowest free callee-saved already claimed`, `claims the next callee-saved register`, `SPILLED`) and the registers
  its neighbours already hold. `vN` here is `rN`/`fN` in the listings.
- `FUNC.sched`, per scheduled block and pass (before colouring when `-schedule` runs twice, and final): the dependence
  graph (each instruction's latency, height, deadline `latest`, predecessor count and successors with the edge's
  reason: `value`, `anti`, `output` register, `memory (may alias)`, `block-ending branch`, `call / side effect`), then
  every issue slot: the chosen node and all ready nodes with height, deadline, uncover count, opcode rank, and `NO-UNIT`
  when the 750 model refuses it this cycle.
- `FUNC.listing`: the PCode after every back-end stage that ran (operands in PCode order, `@N` are IR temporaries).
- `FUNC.deletes`: every deleted instruction, labelled with the stage listing that follows it.

The scheduler's choice (`selectinstruction`, Scheduler.c): take the first ready node in block order; a later one
replaces it if it is overdue (`latest <= cycle`) while the current one is not, else if it uncovers more successors,
else if its height is greater, else (before colouring only, while `coloring` is set) if its opcode rank is lower
(`mr`/`addi` rank 0, `li` 4). After colouring the rank tie-break is off, so equal nodes keep the order the first
schedule gave them.

Validated 2026-12-19:
- motasglist_b.c fn_1_4247C (GC/1.3.2, GC_2_6 log valid): `object`, `i`, `p`, `offset` (v32, v39, v40, v41) are the four
  webs still above K=29 after the first sweep; they are pushed in the second sweep in ascending vreg order and
  coloured in reverse, so `offset` claims r31, `p` r30, `i` r29, `object` r28. `data` (v34) does not interfere with `i`
  and takes the already claimed r29.
- spline.c fn_1_F5458 (device and natural body both valid): the natural body keeps `count` in a copy (`mr r33,r4`) in
  the first schedule. Cycle 0 issues `mr r34,r5` and `mr r33,r4` (height 4), cycle 1 `mr r32,r3`, and in the second slot
  `mr r41,r34` is `NO-UNIT` (it reads the `mr` issued one cycle earlier), so `li r36,0` goes first. The f64 carrier's
  extra constant-propagation pass forwards `count`, so cycle 0 is `mr r34,r5`, `mr r32,r3`, and in cycle 1 `mr r41,r34`
  is issuable and beats `li` on rank. The final schedule keeps that order: `mr r3,r5` before `li r8,0` as in retail.
- A frame slot that the IR keeps (address-taken or punned local) loses its reload in the back end, not in the IR:
  `removecommonsubexpressions` (ValueNumbering.c `simpleload`) replaces a load that follows a store of the same object,
  offset and size with the stored register (`can_reuse_stored_value`: stw/lwz, stfs/lfs, sth/lha...). It keeps the load
  only for an access flagged `fIsVolatile` (the qualifier), a different alias (another object, offset or size, or a
  pointer-op store), a call or worst-case pointer store between them, or a block with two or more predecessors. The
  frame allocator (`compress_data_area`) gives every used local its own memory, so two objects never share a slot.
  Under GC/1.3.2-2.x, `stw rX,d(r1); lwz rX,d(r1)` with nothing between therefore needs a qualified local
  (sound.c sound_stream_fade, round 9). SMB1 (GC/1.1) has one such reload in sel_ngc_rel; its cause was not checked.
  Confirmed with belog under GC/2.5 (round 18): the address-taken form keeps `STW loc_8; LWZ loc_8` adjacent in one
  block until the first back-end value-numbering pass, which deletes the LWZ.
- Two loads with no register dependence between them are never ordered against each other by plain C (2026-12-20,
  belog under GC/2.5 on som.c fn_1_1304C and fn_1_1350C). A load whose base register another load produces is ordered
  after it through that register (`serializeregister`); otherwise Scheduler.c gives a load an edge only from a store
  that may alias it, a call or side-effect instruction (`serializeall`), or, when the load is `fIsVolatile`, every
  earlier volatile access (`volatile_refs`). So when retail keeps a plain-looking load behind a qualified one (som.c:
  the stream size behind `__OSCurrHeap`, the file offset before the size), the PCode is identical up to scheduling
  and only the qualifier on both objects gives the edge. `fIsVolatile` is set only from the object's qualifier
  (PCodeInfo.c; for a pointer-typed object, from its target's qualifier) or by inline/function-level assembly, so no
  other declaration of an integer word reproduces the order.
