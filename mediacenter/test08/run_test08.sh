#!/bin/sh
# run_test08.sh -- (0.8) variant, options, depth state machine, Depth Switch
# helpers, smooth-first order, YouTube mark. Host only.
#   sh test08/run_test08.sh [0|1]      MC_VARIANT_G3 (default: both)
cd "$(dirname "$0")/.." || exit 1
SRC="mc_core.c mc_provider.c mc_prov_ia.c mc_prov_iac.c mc_prov_nasa.c mc_prov_pt.c mc_prov_yt.c mc_opts.c mc_depth.c test08/mc_test08.c"
for V in ${1:-0 1}; do
  gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined \
    -fno-sanitize-recover=undefined -DMC_VARIANT_G3=$V -I. $SRC -o /tmp/mc_test08_$V && /tmp/mc_test08_$V . || exit 1
  if command -v powerpc-linux-gnu-gcc >/dev/null; then
    powerpc-linux-gnu-gcc -std=c89 -O1 -static -DMC_VARIANT_G3=$V -I. $SRC -o /tmp/mc_test08_ppc_$V \
      && qemu-ppc /tmp/mc_test08_ppc_$V . | sed 's/^mc_test08 /mc_test08 (qemu-ppc) /' || exit 1
  fi
done
# the LCD hint on the controller (mc_ui.c)
gcc -std=c89 -pedantic -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  -I. test08/mc_test08_ui.c mc_ui.c mc_layout.c mc_skin.c mc_core.c mc_depth.c -o /tmp/mc_test08_ui && /tmp/mc_test08_ui || exit 1
