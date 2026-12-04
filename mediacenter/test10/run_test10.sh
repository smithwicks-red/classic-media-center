#!/bin/sh
# run_test10.sh V -- (1.0) mc_test10: x86-64 ASan+UBSan and qemu-ppc (big-endian)
cd "$(dirname "$0")"
V=${1:-0}
SRC="mc_test10.c ../mc_core.c ../mc_opts.c ../mc_depth.c ../mc_poster.c ../mc_layout.c ../mc_skin.c ../mc_demo.c"
CF="-std=c89 -pedantic -Wall -Wextra -Werror -I.. -DMC_VARIANT_G3=$V"
gcc $CF -g -fsanitize=address,undefined -fno-sanitize-recover=all -o /tmp/mc_test10 $SRC -lm || { echo "FAIL build"; exit 1; }
/tmp/mc_test10 || exit 1
if command -v powerpc-linux-gnu-gcc >/dev/null && command -v qemu-ppc >/dev/null; then
  powerpc-linux-gnu-gcc $CF -O1 -static -o /tmp/mc_test10.ppc $SRC -lm || { echo "FAIL ppc build"; exit 1; }
  qemu-ppc /tmp/mc_test10.ppc | sed 's/^mc_test10 /mc_test10 (qemu-ppc) /' | tail -1
fi
