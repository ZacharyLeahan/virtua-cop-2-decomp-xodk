#!/bin/bash
# Provision the two verification lanes on a fresh droplet (after setup-droplet.sh), as done for vc2-re-2.
# Expects: repo export in /work/src (git archive HEAD src tools cmake CMakeLists.txt), recordings in /work/recordings/<name>/input.vc2i
# (rsync from extract/recordings, input.vc2i + vcop2.ini only). Lanes: /work/lane-act (Xvfb :93), /work/lane-sys (Xvfb :94).
# NOTE: the FIRST game run in a fresh prefix differs from later ones (state divergence at tick 240, .data 0x4ea000).
# This script does one throw-away warm-up run per lane, so the cached baselines in $M1_ROOT/base are valid.
set -e
for L in act:93 sys:94; do
  n=${L%:*}; R=/work/lane-$n
  mkdir -p $R/repo; cp -a /work/wine/prefix $R/prefix; ln -sfn /work/recordings $R/recordings; cp -a /work/src/. $R/repo/
  (cd $R/repo && cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-i686-mingw.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null && ninja -C build >/dev/null)
  (cd $R/repo && export M1_ROOT=$R M1_DISPLAY=:${L#*:} && tools/m1/deploy.sh >/dev/null && . tools/m1/env.sh && echo none > "$GAMEDIR/vc2re_hooks.txt" &&
   VC2RE_MODE=replay VC2RE_MAXTICKS=300 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$R/recordings/arcade-stage1/input.vc2i tools/act/launch_act.sh $R/runs/warmup 120 | tail -1)
  rm -rf $R/base
done
