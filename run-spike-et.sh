#!/bin/bash
# run-spike-et.sh <build dir> <shots dir> [game args]: auto-run the 3D view against Fallout Et Tu (Fallout 1 in CE).
B=$1; S=$2; shift 2
mkdir -p "$S"
cd /var/home/bill/Projects/f2ds-ettu-run/game/Fallout1in2
F2_VIEW3D_AUTO="$S" SDL_AUDIODRIVER=dummy timeout ${TMO:-240} xvfb-run -a -s "-screen 0 1280x800x24" "$B/fallout2-ce" "$@"
