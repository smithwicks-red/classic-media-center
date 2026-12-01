#!/bin/sh
# run_test07c.sh -- (0.7c) the YouTube provider, host only.
#   sh test07c/run_test07c.sh            unit: x86-64 ASan+UBSan and qemu-ppc
#   sh test07c/run_test07c.sh CLIPDIR    + provider e2e through mc05_host
#                                         (local https server: www.youtube.com
#                                          POST endpoints + googlevideo)
cd "$(dirname "$0")/.." || exit 1
EXP=$(mktemp -d /tmp/mc07c_exp.XXXXXX)
python3 -I test07c/gen_expect.py test07c/fixtures "$EXP" || exit 1
SRC="mc_core.c mc_provider.c mc_prov_ia.c mc_prov_pt.c mc_prov_yt.c test07c/mc_test07c.c"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined -I. $SRC -o /tmp/mc_test07c && /tmp/mc_test07c test07c/fixtures "$EXP" | grep -v "^  " || exit 1
if command -v powerpc-linux-gnu-gcc >/dev/null; then
  powerpc-linux-gnu-gcc -std=c89 -O1 -static -I. $SRC -o /tmp/mc_test07c_ppc \
    && qemu-ppc /tmp/mc_test07c_ppc test07c/fixtures "$EXP" | grep -v "^  " | sed 's/^mc_test07c:/mc_test07c (qemu-ppc):/' || exit 1
fi
[ -n "$1" ] || exit 0
[ -x ../tls18/host/build-asan/mc05_host ] || (cd ../tls18 && CC="gcc -idirafter /tmp/hostinc" sh host/build_mc05.sh asan >/dev/null 2>&1)
python3 -I test07c/yt_e2e.py "$(cd ../tls18/host && pwd)" "$(cd "$1" && pwd)" ${BASE_PORT:-25743} ${PROXY_PORT:-25180}
