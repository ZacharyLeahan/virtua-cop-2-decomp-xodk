#!/bin/bash
# usage: compare.sh REF_RUN REF_PREFIX TEST_RUN TEST_PREFIX OUTDIR
# For every REF_PREFIX_<frame>.bmp: PNGs, a side-by-side (ref | test), an amplified diff, and
# metrics (PSNR, share of pixels differing by more than 10%). With TEST_RUN/gl_hi_<frame>.bmp also
# a hi-res side-by-side (ref scaled up | internal GL frame). Writes OUTDIR/metrics.txt.
A=$1; PA=$2; B=$3; PB=$4; O=$5
mkdir -p "$O"
: > "$O/metrics.txt"
for fa in "$A"/${PA}_*.bmp; do
  n=$(basename "$fa" .bmp); n=${n##*_}
  fb="$B/${PB}_$n.bmp"; [ -f "$fb" ] || continue
  convert "$fa" "$O/${PA}_$n.png"; convert "$fb" "$O/${PB}_$n.png"
  convert "$O/${PA}_$n.png" "$O/${PB}_$n.png" +append "$O/sbs_${PA}_${PB}_$n.png"
  convert "$O/${PA}_$n.png" "$O/${PB}_$n.png" -compose difference -composite -level 0%,25% "$O/diff_${PA}_${PB}_$n.png"
  psnr=$(compare -metric PSNR "$O/${PA}_$n.png" "$O/${PB}_$n.png" null: 2>&1 | cut -d' ' -f1)
  ae=$(compare -fuzz 10% -metric AE "$O/${PA}_$n.png" "$O/${PB}_$n.png" null: 2>&1 | cut -d' ' -f1)
  tot=$(identify -format "%[fx:w*h]" "$O/${PA}_$n.png")
  printf "frame %s  PSNR %6s dB  pixels >10%% off: %s / %s (%.2f%%)\n" "$n" "$psnr" "$ae" "$tot" \
    "$(echo "scale=4; 100*$ae/$tot" | bc)" | tee -a "$O/metrics.txt"
  if [ -f "$B/gl_hi_$n.bmp" ]; then
    convert "$B/gl_hi_$n.bmp" "$O/gl_hi_$n.png"
    sz=$(identify -format "%wx%h" "$O/gl_hi_$n.png")
    convert \( "$O/${PA}_$n.png" -filter point -resize "$sz!" \) "$O/gl_hi_$n.png" +append "$O/hires_${PA}_gl_$n.png"
    # 1:1 crop of the centre at native hi-res next to the reference upscaled (nearest)
    convert \( "$O/${PA}_$n.png" -crop 213x160+213+160 +repage -filter point -resize 300% \) \
            \( "$O/gl_hi_$n.png" -gravity center -crop 640x480+0+0 +repage \) +append "$O/hicrop_${PA}_gl_$n.png"
  fi
done
