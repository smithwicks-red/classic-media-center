#!/bin/sh
# run_test07b.sh -- (0.7b) the PeerTube provider, host only.
#   sh test07b/run_test07b.sh            unit: x86-64 ASan+UBSan and qemu-ppc
#   sh test07b/run_test07b.sh CLIPDIR    + provider e2e through mc05_host
#                                         (local https server with the fixtures)
cd "$(dirname "$0")/.." || exit 1
SRC="mc_core.c mc_provider.c mc_prov_ia.c mc_prov_pt.c test07b/mc_test07b.c"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined -I. $SRC -o /tmp/mc_test07b && /tmp/mc_test07b test07b/fixtures || exit 1
if command -v powerpc-linux-gnu-gcc >/dev/null; then
  powerpc-linux-gnu-gcc -std=c89 -O1 -static -I. $SRC -o /tmp/mc_test07b_ppc \
    && qemu-ppc /tmp/mc_test07b_ppc test07b/fixtures | sed 's/^mc_test07b:/mc_test07b (qemu-ppc):/' || exit 1
fi
[ -n "$1" ] || exit 0
python3 -I test07b/pt_e2e.py "$(cd ../tls18/host && pwd)" "$(cd "$1" && pwd)" ${BASE_PORT:-24743} ${PROXY_PORT:-24180}
