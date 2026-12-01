#!/bin/sh
# run_test07a.sh -- (0.7a) the source-provider interface, host only.
#   sh test07a/run_test07a.sh            unit: x86-64 ASan+UBSan and qemu-ppc
#   sh test07a/run_test07a.sh CLIPDIR    + the fixture provider end to end
#                                         through mc05_host (tls18/host)
cd "$(dirname "$0")/.." || exit 1
SRC="mc_core.c mc_provider.c mc_prov_ia.c test07a/mc_prov_fixture.c test07a/mc_test07a.c"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined -I. -Itest07a $SRC -o /tmp/mc_test07a && /tmp/mc_test07a fixtures || exit 1
if command -v powerpc-linux-gnu-gcc >/dev/null; then
  powerpc-linux-gnu-gcc -std=c89 -O1 -static -I. -Itest07a $SRC -o /tmp/mc_test07a_ppc \
    && qemu-ppc /tmp/mc_test07a_ppc fixtures | sed 's/^mc_test07a:/mc_test07a (qemu-ppc):/' || exit 1
fi
[ -n "$1" ] || exit 0
python3 -I test07a/prov_e2e.py "$(cd ../tls18/host && pwd)" "$(cd "$1" && pwd)" ${BASE_PORT:-24643} ${PROXY_PORT:-24080}
