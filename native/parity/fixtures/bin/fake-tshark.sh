#!/bin/sh
# 偽の tshark。引数の "host <宛先>" の先頭の名前で振る舞いを選ぶ
for arg in "$@"; do case "$arg" in "host "*) scene=${arg#host }; scene=${scene%.test} ;; esac; done
case "$scene" in
frames) printf '\nFrame 1: 60 bytes on wire\n    中身 1\r\nFrame 22: x\n Frame 3: 字下げ\nFrame x: 数でない\nFrame 4 : 間がある\nFrame 5: \n\n' ;;
quiet) printf 'Capturing on eth0\n0 packets captured\n' >&2 ;;
fails) printf '1\n2\n3\n4\n5\n6\n権限がありません\n\n' >&2; exit 2 ;;
fails-quietly) exit 3 ;;
fails-with-text) echo 'Frame 1: 途中まで'; echo だめ >&2; exit 4 ;;
dies) printf 'Frame 1: 途中まで\nFrame 2: '; kill -9 $$ ;;
dies-quietly) kill -9 $$ ;;
huge) printf 'Frame 1: '; head -c 400000 /dev/zero | tr '\0' x ;;
huge-wide) awk 'BEGIN { for (i = 0; i < 30000; i++) print "Frame " i ": long line"; }' ;;
broken-text) printf 'Frame 1: \377\376 \343\201 終わり\n\303' ;;
many-errors) awk 'BEGIN { for (i = 0; i < 20000; i++) print "失敗 " i; }' >&2 ;;
hangs) printf 'Frame 1: 途中まで\n'; exec sleep 30 ;;
hangs-quietly) echo 待っている >&2; exec sleep 30 ;;
*) printf 'Frame 1: args\n'; for arg in "$@"; do printf '[%s]\n' "$arg"; done; pwd >/dev/null ;;
esac
