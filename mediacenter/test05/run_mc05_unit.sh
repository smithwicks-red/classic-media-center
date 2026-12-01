#!/bin/sh
# HOST ONLY (J5): mc_stream.c policy tests, C89 -pedantic + ASan/UBSan, then
# big-endian under qemu-ppc (if powerpc-linux-gnu-gcc is there).
# (0.7a) + mc_provider.c, mc_prov_ia.c, mc_core.c: mc_stream.c asks the
# provider registry which hosts the proxy may reach (mcp_host_allowed).
cd "$(dirname "$0")"
gcc -std=c89 -pedantic -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  -I.. -I../../proxy/src mc05_unit.c ../mc_stream.c ../../proxy/src/mc_proxy.c ../mc_provider.c ../mc_prov_ia.c ../mc_core.c -o /tmp/mc05_unit && /tmp/mc05_unit | tail -1
command -v powerpc-linux-gnu-gcc >/dev/null && powerpc-linux-gnu-gcc -std=c89 -O1 -static -I.. -I../../proxy/src \
  mc05_unit.c ../mc_stream.c ../../proxy/src/mc_proxy.c ../mc_provider.c ../mc_prov_ia.c ../mc_core.c -o /tmp/mc05_unit_ppc && qemu-ppc /tmp/mc05_unit_ppc | tail -1
