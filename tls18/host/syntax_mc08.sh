#!/bin/sh
# syntax_mc08.sh -- HOST ONLY (0.8). gcc -fsyntax-only over the Mac-only
# files 0.8 adds: mc_depth_mac.c and tools/depthswitch/DepthSwitch.c,
# against host/machdr + host/macstub05/06 (types and prototypes only), and
# MediaCenter.c for BOTH variants. Needs NO -m32: this container has no
# 32-bit libc headers (syntax_mc06.sh's -m32 stops at stdint.h here, so its
# "0 errors" is vacuous in this container; this script drops -m32 and
# counts any "error" including "fatal error").
#   sh host/syntax_mc08.sh [path/to/0.7b/MediaCenter.c]
cd "$(dirname "$0")/.."
BASE=${1:-/dev/null}
FLAGS="-std=c89 -fsyntax-only -Wall -Wextra -Wno-unused-parameter -Wno-multichar -Wno-unknown-pragmas -Wno-sign-compare -Wno-missing-field-initializers -Wno-pointer-sign -include host/host_prefix.h -Ihost/machdr -include host/macstub06/mc06_syntax.h -Ihost/macstub06 -Ihost/macstub05 -I. -Imactls/os9 -Imactls/bearssl/inc -I../mediacenter -I../proxy/src"
NERR=0
for V in 0 1; do
  gcc $FLAGS -DMC_VARIANT_G3=$V ../mediacenter/MediaCenter.c 2>&1 | grep -E "error|implicit declaration of function '(mc|mcu|mcp|mcf|mpo|mcs|mcd|mdm|mo|mcv|mpt|mcpt)_" > /tmp/mc08_syn_mc_$V.txt   # (F10) project implicit declarations fail too
  gcc $FLAGS -DMC_VARIANT_G3=$V ../mediacenter/mc_depth_mac.c 2>&1 | grep -E "error|warning" > /tmp/mc08_syn_dm_$V.txt
  gcc $FLAGS -DMC_VARIANT_G3=$V -I../mediacenter ../tools/depthswitch/DepthSwitch.c 2>&1 | grep -E "error|warning" > /tmp/mc08_syn_ds_$V.txt
  E1=$(wc -l < /tmp/mc08_syn_mc_$V.txt); E2=$(wc -l < /tmp/mc08_syn_dm_$V.txt); E3=$(wc -l < /tmp/mc08_syn_ds_$V.txt)
  echo "MC_VARIANT_G3=$V: MediaCenter.c errors $E1; mc_depth_mac.c diagnostics $E2; DepthSwitch.c diagnostics $E3"
  [ "$E1$E2$E3" = "000" ] || { cat /tmp/mc08_syn_mc_$V.txt /tmp/mc08_syn_dm_$V.txt /tmp/mc08_syn_ds_$V.txt | head -20; NERR=1; }
done
exit $NERR
