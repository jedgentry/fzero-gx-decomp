"""GDB-side MWCC GC/1.3.2 register-allocator capture for a NATIVE x86 host (WSL/Linux) running
`build/tools/wibo mwcceppc.exe` directly under gdb. No qemu, no GDB stub, no recovery project.

Addresses are the GC/1.3.2 ones from mwcc132_snapshot.py (wibo maps the PE at its preferred base;
verified: the breakpoints below fire in WSL Ubuntu-24.04 x86_64).
Usage (see capture_wsl.sh):  CAP_OUT=dir gdb -batch -x run.gdb --args wibo mwcceppc.exe ...
where run.gdb does `source wsl_cap.py` then `run`.

Per register class (GPR=4, FPR=3), function and SelectColors attempt, writes
  {gpr|fpr}-FFF-AA.json : avail counts, vreg count, simplify stack (top first), nodes with
                          name/cost/degree/neighbours/flags and the colour (phys) after selection
  pcode-FFF-pre.json    : PCode (opcode, operand kind/class/reg/object name) at the first GPR select of function FFF
  pcode-FFF-final.json  : PCode after allocation (FINAL CODE point)
"""
import gdb, json, struct, re, os

OUT = os.environ["CAP_OUT"]
GPR, FPR = 4, 3
# per-compiler addresses; the compiler is picked from CAP_MW (the unit's mw_version)
VERSIONS = {
    # CLASS_BYTE, COUNTS, AVAIL, GRAPH, BLOCKS, OPTAB, ALLOC (coordinator), SELECT (SelectColors), FINAL (join after FINAL CODE dump)
    "GC/1.3.2": dict(CLASS_BYTE=0x5E931F, COUNTS=0x5E8A7C, AVAIL=0x5E8778, GRAPH=0x5E87D0, BLOCKS=0x5E87B0, OPTAB=0x5BEE78,
                     ALLOC=0x5077B0, SELECT=0x507A30, FINAL=0x433FC8),
    # derived 2026-12-07 from the 1.3.2 ones: same "Coloring.c" assert anchors, same call shape, same layouts
    "GC/2.5": dict(CLASS_BYTE=0x5EB2D7, COUNTS=0x5EAA34, AVAIL=0x5EA718, GRAPH=0x5EA770, BLOCKS=0x5EA750, OPTAB=0x5C0FA8,
                   ALLOC=0x5089A0, SELECT=0x508C20, FINAL=0x4340A8),
}
MW = os.environ.get("CAP_MW", "GC/1.3.2")
globals().update(VERSIONS[MW])


def rd(a, n): return bytes(gdb.selected_inferior().read_memory(a, n))
def u8(a): return rd(a, 1)[0]
def u32(a): return struct.unpack("<I", rd(a, 4))[0]


def cstr(a, n=40):
    s = b""
    while a and len(s) < n:
        c = rd(a + len(s), 1)
        if c == b"\0": break
        s += c
    return s.decode(errors="replace")


def name(obj):
    """C name of a compiler object (named local/param), '' for a temp."""
    if not obj: return ""
    try:
        d = u32(obj + 0x0A); raw = rd(d, 64) if d else b""
    except Exception: return ""
    m = re.search(rb"[ -~]{2,}", raw[10:]); return m.group(0).decode() if m else ""


def node(a):
    h = rd(a, 0x1A); cnt = struct.unpack_from("<h", h, 0x18)[0]
    nb = list(struct.unpack_from("<%dh" % cnt, rd(a + 0x1A, cnt * 2))) if cnt > 0 else []
    obj = struct.unpack_from("<I", h, 4)[0]
    return dict(next=struct.unpack_from("<I", h, 0)[0], obj=obj, name=name(obj), cost=struct.unpack_from("<i", h, 8)[0],
                vreg=struct.unpack_from("<h", h, 0x10)[0], degree=struct.unpack_from("<h", h, 0x12)[0],
                phys=struct.unpack_from("<h", h, 0x14)[0], flags=struct.unpack_from("<H", h, 0x16)[0], nb=nb)


def graph(cls):
    n = u32(COUNTS + 4 * cls); base = u32(GRAPH); res = []
    for i in range(n):
        p = u32(base + 4 * i)
        if p:
            try: res.append(node(p))
            except Exception as e: res.append(dict(vreg=i, err=str(e)))
    return n, res


def stack_order(top):
    order, seen, p = [], set(), top
    while p and p not in seen and len(order) < 20000:
        seen.add(p)
        try: nd = node(p)
        except Exception: break
        order.append(nd["vreg"]); p = nd["next"]
    return order


MN = {}
def mnem(op):
    if op not in MN:
        try:
            p = u32(OPTAB + op * 0x12); MN[op] = cstr(p) if p else "op%d" % op
        except Exception: MN[op] = "op%d" % op
    return MN[op]


def dump_pcode(path):
    out, b, nb = [], u32(BLOCKS), 0
    while b and nb < 5000:
        nb += 1
        ins, ni, blk = u32(b + 0x14), 0, []
        while ins and ni < 5000:
            ni += 1
            h = rd(ins, 0x24); op = struct.unpack_from("<h", h, 0x20)[0]; cnt = struct.unpack_from("<h", h, 0x22)[0]
            ops = []
            for i in range(max(0, min(cnt, 8))):
                r = rd(ins + 0x24 + i * 12, 12)
                obj = struct.unpack_from("<I", r, 8)[0]
                ops.append(dict(kind=r[0], cls=r[1], flags=struct.unpack_from("<H", r, 2)[0],
                                reg=struct.unpack_from("<h", r, 4)[0], val=struct.unpack_from("<i", r, 4)[0],
                                name=name(obj) if obj else ""))
            blk.append(dict(op=mnem(op), ops=ops))
            ins = struct.unpack_from("<I", h, 0)[0]
        out.append(blk); b = u32(b)
    json.dump(out, open(path, "w"))


state = dict(fn=0, att={}, cls=GPR, before=None, pre=0)


def on_alloc():
    state["fn"] += 1; state["att"] = {}; state["pre"] = 0


def on_select():
    cls = u8(CLASS_BYTE)
    if cls not in (GPR, FPR): return
    state["cls"] = cls; state["att"][cls] = state["att"].get(cls, 0) + 1
    if not state["pre"]:
        state["pre"] = 1
        dump_pcode(os.path.join(OUT, "pcode-%03d-pre.json" % state["fn"]))
    esp = int(gdb.parse_and_eval("$esp")); top = u32(esp + 4)
    n, g = graph(cls)
    state["before"] = dict(avail=[u32(AVAIL + 4 * k) for k in range(5)], count=n, stack=stack_order(top), nodes=g)
    RetBP(u32(esp))


def on_select_done():
    n, g = graph(state["cls"]); b = state["before"]
    colors = {x["vreg"]: x.get("phys") for x in g}
    for x in b["nodes"]: x["color"] = colors.get(x["vreg"])
    path = os.path.join(OUT, "%s-%03d-%02d.json" % ("gpr" if state["cls"] == GPR else "fpr", state["fn"], state["att"][state["cls"]]))
    json.dump(b, open(path, "w")); print("wrote", path, n, "vregs", len(b["stack"]), "stacked")


def on_final():
    dump_pcode(os.path.join(OUT, "pcode-%03d-final.json" % state["fn"]))


class BP(gdb.Breakpoint):
    def __init__(self, addr, fn): super().__init__("*%#x" % addr, internal=True); self.fn = fn
    def stop(self):
        try: self.fn()
        except Exception as e: print("cap error", e)
        return False


class RetBP(gdb.Breakpoint):
    def __init__(self, addr): super().__init__("*%#x" % addr, temporary=True, internal=True)
    def stop(self):
        try: on_select_done()
        except Exception as e: print("cap error", e)
        return False


armed = []
class Hook(gdb.Breakpoint):
    """Armed on kernel32 GetCommandLineA: by then wibo has mapped the PE at its preferred base."""
    def stop(self):
        if not armed:
            try:
                rd(SELECT, 4)
                BP(ALLOC, on_alloc); BP(SELECT, on_select); BP(FINAL, on_final); armed.append(1); print("pe armed")
            except Exception as e:
                print("not yet mapped:", e)
        return False


Hook("_ZN8kernel3215GetCommandLineAEv", internal=True)
print("armed")
