#!/bin/sh
# run_test091.sh [HOSTDIR] -- (0.9.1) YouTube's separate picture + sound, host only.
#   mc_frag.c: fragmented MP4s made here by ffmpeg are joined and compared with
#   ffmpeg's own joining; damaged files (fuzz) and failing memory, all under
#   ASan+UBSan and (join) as big-endian PowerPC under qemu-ppc. With HOSTDIR
#   (tls18/host, mc05_host already built) also the end-to-end test.
cd "$(dirname "$0")/.." || exit 1
W=$(mktemp -d /tmp/mc091.XXXXXX) || exit 1
trap 'rm -rf "$W"' EXIT
F="-std=c89 -pedantic -Wall -Wextra -Werror -I. mc_frag.c test091/frag_tool.c"
gcc $F -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -o "$W/ft" || exit 1
PPC=""
if command -v powerpc-linux-gnu-gcc >/dev/null; then powerpc-linux-gnu-gcc $F -O1 -static -o "$W/ftp" && PPC=1 || exit 1; fi
M="-movflags +dash+default_base_moof+global_sidx"
V="-c:v libx264 -profile:v main -g 50 -pix_fmt yuv420p"
ffmpeg -loglevel error -f lavfi -i testsrc2=size=160x120:rate=25:duration=12 $V -bf 2 $M+frag_keyframe "$W/b.mp4" || exit 1
ffmpeg -loglevel error -f lavfi -i testsrc2=size=160x120:rate=30:duration=7 $V -bf 0 $M+frag_keyframe "$W/n.mp4" || exit 1
ffmpeg -loglevel error -f lavfi -i testsrc2=size=160x120:rate=25:duration=12 $V -bf 3 $M+frag_keyframe+negative_cts_offsets "$W/g.mp4" || exit 1
ffmpeg -loglevel error -f lavfi -i sine=frequency=440:sample_rate=44100:duration=12 -c:a aac -b:a 96k $M -frag_duration 3000000 "$W/a.mp4" || exit 1
P=0; N=0
md() { ffmpeg -v error -i "$1" -map "0:$2" $3 -f framemd5 - 2>&1 | grep -v '^#' | cut -d, -f3,6; }
ok() { if [ "$1" = 0 ]; then P=$((P + 1)); else N=$((N + 1)); echo "FAIL $2"; fi; }
for v in b n g; do
  for s in 1 2 3; do "$W/ft" join "$W/$v.mp4" "$W/a.mp4" "$W/j$s.mov" $s >/dev/null; ok $? "join $v $s"; done
  cmp -s "$W/j1.mov" "$W/j2.mov" && cmp -s "$W/j1.mov" "$W/j3.mov"; ok $? "$v: the splits change nothing"
  if [ -n "$PPC" ]; then qemu-ppc "$W/ftp" join "$W/$v.mp4" "$W/a.mp4" "$W/jp.mov" 5 >/dev/null && cmp -s "$W/j1.mov" "$W/jp.mov"; ok $? "$v: ppc == x86"; fi
  "$W/ft" join "$W/$v.mp4" - "$W/jv.mov" 4 >/dev/null
  [ "$(md "$W/jv.mov" v)" = "$(md "$W/$v.mp4" v)" ]; ok $? "$v: decoded pictures and times == the source's"
  [ "$(md "$W/j1.mov" v | cut -d, -f2)" = "$(md "$W/$v.mp4" v | cut -d, -f2)" ]; ok $? "$v: pictures, with sound"
  [ "$(md "$W/j1.mov" a "-c copy" | cut -d, -f2)" = "$(md "$W/a.mp4" a "-c copy" | cut -d, -f2)" ]; ok $? "$v: sound packets"
done
# a film whose clock starts at 5 s (every tfdt + 5 s): the same movie; only the sound late: a lead
shift5() { python3 -I - "$1" "$2" "$3" <<'P'
import struct, sys
b = bytearray(open(sys.argv[1], 'rb').read()); i = 0; ts = int(sys.argv[3])
while True:
    i = b.find(b'tfdt', i)
    if i < 0: break
    v = b[i + 4]; f = '>Q' if v else '>I'
    struct.pack_into(f, b, i + 8, struct.unpack_from(f, b, i + 8)[0] + 5 * ts); i += 4
open(sys.argv[2], 'wb').write(b)
P
}
ts() { ffprobe -v error -show_entries stream=time_base -of csv=p=0 "$1" | cut -d/ -f2; }
shift5 "$W/b.mp4" "$W/b5.mp4" "$(ts "$W/b.mp4")"; shift5 "$W/a.mp4" "$W/a5.mp4" "$(ts "$W/a.mp4")"
"$W/ft" join "$W/b.mp4" - "$W/z0.mov" 1 >/dev/null; "$W/ft" join "$W/b5.mp4" - "$W/z5.mov" 1 >/dev/null
[ "$(md "$W/z0.mov" v)" = "$(md "$W/z5.mov" v)" ]; ok $? "clock from 5 s: no hole"
"$W/ft" join "$W/b5.mp4" "$W/a5.mp4" "$W/z6.mov" 1 >/dev/null; "$W/ft" join "$W/b.mp4" "$W/a.mp4" "$W/z7.mov" 1 >/dev/null
[ "$(tail -c 9000 "$W/z6.mov" | md5sum)" = "$(tail -c 9000 "$W/z7.mov" | md5sum)" ]; ok $? "both from 5 s: the same header"
"$W/ft" join "$W/b.mp4" "$W/a5.mp4" "$W/z8.mov" 1 >/dev/null
[ "$(ffprobe -v error -select_streams a -show_entries stream=start_time -of csv=p=0 "$W/z8.mov" | cut -c1-3)" = "5.0" ]; ok $? "sound 5 s later: kept"
for v in b g a; do "$W/ft" fuzz "$W/$v.mp4" ${ROUNDS:-4000} 7 > "$W/o" 2>&1; ok $? "fuzz $v: $(tail -3 "$W/o")"; done
"$W/ft" oom "$W/b.mp4" >/dev/null; ok $? "oom"
echo "mc_test091: $P passed, $N failed"
[ $N = 0 ] || exit 1
[ -n "$1" ] || exit 0
python3 -I test091/yt091_e2e.py "$(cd "$1" && pwd)" - ${BASE_PORT:-26743} ${PROXY_PORT:-26180}
