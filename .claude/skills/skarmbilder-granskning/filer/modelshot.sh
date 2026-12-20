#!/bin/bash
# modelshot.sh <model> <out.png> <view1> [view2 ...]  (view = yaw,pitch,dist)
# Renderar i dubbel upplösning och skalar ner (kantutjämning), sätter ihop till ett ark.
set -e
model=$1; out=$2; shift 2
bin=${BIN:?sätt BIN till spelets linux-binär}
tmp=$(mktemp -d)
i=0
for v in "$@"; do
  xvfb-run -a -s "-screen 0 2000x1240x24" $bin --model "$model" --view "$v" --size 1920x1200 --frames 6 --shot $tmp/raw$i.png >/dev/null 2>&1
  convert $tmp/raw$i.png -resize 50% $tmp/s$i.png
  i=$((i+1))
done
if [ $i -eq 1 ]; then cp $tmp/s0.png "$out"; else montage $tmp/s*.png -tile 2x -geometry +4+4 -background '#222' "$out"; fi
rm -rf $tmp
