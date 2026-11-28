#!/bin/bash
# run-spike.sh <build dir> <shots dir> [extra game args]: auto-run the 3D view spike under Xvfb (inside omtbuild).
B=$1; S=$2; shift 2
mkdir -p "$S"
cd /var/mnt/Elements/Projects/f2-polish-run
F2_VIEW3D_AUTO="$S" SDL_AUDIODRIVER=dummy timeout ${TMO:-240} xvfb-run -a -s "-screen 0 1280x800x24" "$B/fallout2-ce" "$@"
