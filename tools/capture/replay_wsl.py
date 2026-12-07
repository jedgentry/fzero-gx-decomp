#!/usr/bin/env python3
"""replay_wsl.py DIR [--fn N] [--att N] [--why V[,V..]]
Replays MWCC GC/1.3.2's graph-colouring on the allocator state captured by wsl_cap.py
(gpr-FFF-AA.json / fpr-FFF-AA.json) and checks it against the compiler's own result.

Model (measured on 1.3.2, matches 1.2.5 recovery notes):
  * nodes 0..31 are the physical registers (pre-coloured, colour = number); nodes with flag 0x4
    were coalesced away and take no part.
  * simplify: repeated ascending sweeps over the virtual nodes; a node whose count of not-yet-removed
    neighbours (physical ones never leave) is below K is pushed on the stack.  K = 29 reproduces the stack
    exactly in 86 of 91 captured GPR colourings (K=30 in 84); the other 5 need a spill-candidate rule that is
    NOT modelled (every node had degree >= K at some step), so their simplify order is only partly reproduced.
  * select: pop the stack (last pushed first); colour = lowest of {free r0,r3..r12} U {already claimed
    callee-saved} that no coloured neighbour holds, else claim the next callee-saved r31, r30, ...
"""
import json, sys, glob, os, re, argparse

VOL = [0] + list(range(3, 13))


def simplify(nodes, K):
    virt = sorted(v for v, n in nodes.items() if v >= 32 and not n["flags"] & 4)
    removed, order = set(), []
    while len(order) < len(virt):
        moved = False
        for v in virt:
            if v in removed: continue
            if sum(1 for x in nodes[v]["nb"] if x not in removed) < K:
                removed.add(v); order.append(v); moved = True
        if not moved:
            return order, False
    return order, True


def select(nodes, order, why=()):
    col = {v: v for v in nodes if v < 32}
    claimed, nxt, res, notes = [], 31, {}, {}
    for v in reversed(order):
        used = {col[x] for x in nodes[v]["nb"] if x in col}
        cand = [c for c in VOL if c not in used] + sorted(c for c in claimed if c not in used)
        if cand:
            c = min(cand)
        else:
            while nxt in used: nxt -= 1
            c = nxt
        if c >= 13 and c not in claimed:
            claimed.append(c)
            if c == nxt: nxt -= 1
        col[v] = res[v] = c
        if v in why:
            notes[v] = "coloured %d-th (stack pos %d) taking r%d; neighbour colours in use: %s" % (
                len(res), order.index(v), c, ",".join("r%d" % u for u in sorted(used)))
    return res, notes


def replay(path, K=29, why=()):
    g = json.load(open(path))
    nodes = {n["vreg"]: n for n in g["nodes"] if "nb" in n}
    want_order = g["stack"][::-1]
    order, ok = simplify(nodes, K)
    res, notes = select(nodes, want_order, why)   # colours replayed from the captured stack
    res2, _ = select(nodes, order)                # colours from our own simplify order
    cap = {v: nodes[v]["color"] for v in want_order}
    return dict(simplify_ok=order == want_order, n=len(want_order),
                simplify_hit=sum(a == b for a, b in zip(order, want_order)),
                colors_hit=sum(res[v] == cap[v] for v in want_order),
                colors2_hit=sum(res2.get(v) == cap[v] for v in want_order), notes=notes)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("dir"); ap.add_argument("--why", default="")
    ap.add_argument("-K", type=int, default=29)
    a = ap.parse_args()
    why = {int(x) for x in a.why.split(",") if x}
    tot = [0, 0, 0, 0]
    for f in sorted(glob.glob(os.path.join(a.dir, "gpr-*.json"))):
        r = replay(f, a.K, why)
        print("%s: simplify %d/%d colors %d/%d (own-order colors %d/%d)" % (os.path.basename(f), r["simplify_hit"], r["n"], r["colors_hit"], r["n"], r["colors2_hit"], r["n"]))
        for v, t in r["notes"].items(): print("   v%d %s" % (v, t))
        tot[0] += r["simplify_hit"]; tot[1] += r["colors_hit"]; tot[2] += r["n"]
    print("TOTAL gpr simplify %d/%d colors %d/%d" % (tot[0], tot[2], tot[1], tot[2]))
