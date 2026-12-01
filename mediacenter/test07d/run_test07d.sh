#!/bin/sh
# run_test07d.sh -- (0.7d) Archive Collections + NASA providers, host only.
#   sh test07d/run_test07d.sh            unit: x86-64 ASan+UBSan and qemu-ppc
#   sh test07d/run_test07d.sh CLIPDIR    + e2e through mc05_host (local servers)
cd "$(dirname "$0")/.." || exit 1
SRC="mc_core.c mc_provider.c mc_prov_ia.c mc_prov_iac.c mc_prov_nasa.c test07d/mc_test07d.c"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined -I. $SRC -o /tmp/mc_test07d && /tmp/mc_test07d test07d/fixtures || exit 1
if command -v powerpc-linux-gnu-gcc >/dev/null; then
  powerpc-linux-gnu-gcc -std=c89 -O1 -static -I. $SRC -o /tmp/mc_test07d_ppc \
    && qemu-ppc /tmp/mc_test07d_ppc test07d/fixtures | sed 's/^mc_test07d:/mc_test07d (qemu-ppc):/' || exit 1
fi
[ -n "$1" ] || exit 0
python3 -I test07d/d_e2e.py "$(cd ../tls18/host && pwd)" "$(cd "$1" && pwd)" ${BASE_PORT:-24943} ${PROXY_PORT:-24380}
