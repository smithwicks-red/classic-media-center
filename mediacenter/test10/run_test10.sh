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
# (F11) type size + layout fit of the 1.0 scenes (the .runs the skin renderer writes), and the dialog text sizes in the source
T06=../test06
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -I.. -o /tmp/mc_skin_render_f11 $T06/mc_skin_render.c ../mc_demo.c ../mc_layout.c ../mc_skin.c || { echo "FAIL build skin renderer"; exit 1; }
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -I.. -DMC_VARIANT_G3=$V -o /tmp/mc_dlg_render mc_dlg_render.c ../mc_layout.c ../mc_skin.c ../mc_opts.c || { echo "FAIL build dialog renderer"; exit 1; }
rm -rf /tmp/mc_f11_raw; mkdir -p /tmp/mc_f11_raw
/tmp/mc_skin_render_f11 /tmp/mc_f11_raw > /dev/null || { echo "FAIL skin render"; exit 1; }
/tmp/mc_dlg_render /tmp/mc_f11_raw || { echo "FAIL dialog render"; exit 1; }
python3 -I ../../font/test_fonts.py || { echo "FAIL font tests"; exit 1; }
python3 -I fit_test.py /tmp/mc_f11_raw > /tmp/mc_f11_fit.txt || { cat /tmp/mc_f11_fit.txt; exit 1; }; echo "fit: $(cat /tmp/mc_f11_fit.txt | tail -1)"
if grep -nE 'TextSize\(([0-9]|1[01])\)' ../MediaCenter.c; then echo "FAIL: a TextSize below 12 in MediaCenter.c"; exit 1; fi
echo "f11 dialogs: every TextSize literal in MediaCenter.c is >= 12"
if grep -nE "TextSize\(12\)" ../MediaCenter.c; then echo "FAIL: a hard-coded TextSize(12) in MediaCenter.c (use the layout body size)"; exit 1; fi
echo "f12: no hard-coded TextSize(12) left in MediaCenter.c"
