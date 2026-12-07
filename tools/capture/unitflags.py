"""unitflags.py GEN.c  -> prints "MW_VERSION<TAB>CFLAGS" of the build.ninja compile step that has GEN.c (a generated unit or a collapsed-TU source, even inside an mwcc_batch group) as input (cwd = repo root)."""
import re, sys

gen = sys.argv[1]
text = open("build.ninja").read().replace("$\n", " ")
for blk in text.split("\nbuild ")[1:]:
    head = blk.split("\n\n")[0]
    first = head.split("\n", 1)[0]
    if gen in first and " mwcc" in first:
        mw = re.search(r"mw_version = (\S+)", head).group(1)
        cf = re.search(r"cflags = (.*?)\n\s+basedir", head, re.S).group(1)
        print(mw + "\t" + re.sub(r"\s+", " ", cf).strip())
        break
else:
    sys.exit("no compile step for " + gen)
