#!/bin/sh
# tools/capture/capture_wsl.sh SYMBOL [OUTDIR]     (cwd = repo root; native x86 Linux/WSL with gdb+python)
# Compiles SYMBOL's generated unit (build/GFZE01/gen/**/SYMBOL.c) under gdb with the unit's own
# mw_version and cflags (read from build.ninja) and dumps the allocator state (see wsl_cap.py).
# Override the source with  CAP_SRC=file.c CAP_MW=GC/1.3.2 CAP_FLAGS="..."  (flags as in build.ninja).
# Replay the result with:  python3 tools/capture/replay_wsl.py OUTDIR
set -eu
SYM=$1; HERE=$(cd "$(dirname "$0")" && pwd); OUT=${2:-.fzgx/capture/$SYM}
mkdir -p "$OUT" /tmp/wibo; export WIBO_TMP_DIR=/tmp/wibo
if [ -z "${CAP_SRC:-}" ]; then
  CAP_SRC=$(ls build/GFZE01/gen/*/*/*/"$SYM".c build/GFZE01/gen/*/*/"$SYM".c 2>/dev/null | head -1)
  [ -n "$CAP_SRC" ] || { echo "no generated unit for $SYM (collapsed TU: set CAP_SRC=src/rel/<module>/<tu>.c)"; exit 1; }
fi
if [ -z "${CAP_MW:-}" ]; then
  L=$(python3 "$HERE/unitflags.py" "$CAP_SRC")
  CAP_MW=${L%%	*}; CAP_FLAGS=${L#*	}
fi
cat > "$OUT/run.gdb" <<G
set pagination off
set confirm off
handle SIGSEGV nostop noprint pass
handle SIGILL nostop noprint pass
source $HERE/wsl_cap.py
run
quit
G
export CAP_MW
cp "$CAP_SRC" "$OUT/$SYM.c"; printf '%s\t%s\n' "$CAP_MW" "$CAP_FLAGS" > "$OUT/flags.txt"
rm -f "$OUT"/gpr-*.json "$OUT"/fpr-*.json "$OUT"/pcode-*.json
eval set -- $CAP_FLAGS
CAP_OUT=$OUT gdb -batch -x "$OUT/run.gdb" --args build/tools/wibo build/compilers/$CAP_MW/mwcceppc.exe "$@" -c "$CAP_SRC" -o "$OUT/out.o" > "$OUT/gdb.log" 2>&1 || true
grep -E "wrote|armed|error|exited" "$OUT/gdb.log" | tail -12
