#!/bin/bash
# run-play.sh <build dir> <shots dir> <map> [cwd]: scripted first-person play test under Xvfb (inside omtbuild).
# Both windows visible; a background loop grabs the whole X screen. The game ends on timeout (rc 124 is expected
# when a dialogue nested loop blocks the autotest).
B=$1; S=$2; MAP=$3; CWD=${4:-/var/mnt/Elements/Projects/f2-polish-run}
mkdir -p "$S"; cd "$CWD"
export F2_VIEW3D_AUTO="$S" F2_VIEW3D_PLAY=1 F2_VIEW3D_PLAY_LOAD="${LOADMAP:-}" F2_VIEW3D_SIZE=440x330 F2_VIEW3D_POS=1260,0 SDL_VIDEO_WINDOW_POS=0,0 SDL_AUDIODRIVER=dummy
xvfb-run -a -s "-screen 0 1700x620x24" bash -c '
 ( i=0; while true; do sleep 2; i=$((i+1)); import -window root "'"$S"'/screen_$(printf %03d $i).png" 2>/dev/null; done ) &
 G=$!
 timeout ${TMO:-150} "'"$B"'/fallout2-ce" '"${EXTRA:---dev-new-game --dev-map=$MAP}"'; rc=$?
 kill $G; exit $rc'
