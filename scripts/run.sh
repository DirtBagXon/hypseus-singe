#!/bin/bash

HYPSEUS_BIN=hypseus.bin
HYPSEUS_SHARE=~/.hypseus

function STDERR () {
	/bin/cat - 1>&2
}

POSITIONAL=()

while [[ $# -gt 0 ]]; do

    key="$1"

    case $key in
      -blanking)
        BLANK="-blank_searches -blank_skips -min_seek_delay 500"
        shift
        ;;
      -blend)
        BLEND="-blend"
        shift
        ;;
      -fullscreen)
        FULLSCREEN="-fullscreen"
        shift
        ;;
      -gamepad)
        GAMEPAD="-gamepad"
        shift
        ;;
      -linear)
        LINEAR="-linear_scale"
        shift
        ;;
      -nobezel)
        NO_BEZEL=1
        shift
        ;;
      -nolog)
        LOG="-nolog"
        shift
        ;;
      -overlay)
        OVERLAY="-original_overlay"
        shift
        ;;
      -scanlines)
        SCANLINES="-scanlines"
        shift
        ;;
      -scoreboard)
        SCOREBOARD="-scorepanel"
        shift
        ;;
      *)
        POSITIONAL+=("$1")
        shift
        ;;

    esac
done

set -- "${POSITIONAL[@]}"

if [ -z "$1" ] ; then
    echo "Specify a game to try: " | STDERR
    echo
    echo  -e "$0 [-fullscreen] [-blanking] [-blend] [-gamepad] [-linear] [-prototype] [-scanlines] [-scoreboard] <gamename>" | STDERR

    for game in ace aceeuro ace91 astron badlands badlandp bega blazer cliff cliffalt cliffalt2 cliff_ox cobra cobraab cobraconv cobram3 dle21 esh eshalt eshalt2 eshfix7 eshfix7alt eshfix7alt2 firefox firefoxa galaxy galaxyp gpworld gtg interstellar lair laireuro lair_ita lair2 lair2e mach3 roadblaster sae sdq sdqshort sdqshortalt superdon tq tq_alt tq_swear uvt; do
	if ls $HYPSEUS_SHARE/vldp/$game >/dev/null 2>&1; then
	    installed="$installed $game"
	else
	    uninstalled="$uninstalled $game"
	fi
    done
    if [ "$uninstalled" ]; then
	echo
	echo "Games not found in $HYPSEUS_SHARE/vldp: " | STDERR
	echo "$uninstalled" | fold -s -w60 | sed 's/^ //; s/^/    /' | STDERR
	echo
    fi
    if [ -z "$installed" ]; then
	cat <<EOF

Error: Please put the required files in $HYPSEUS_SHARE/vldp/gamename/
EOF
    else
	echo
	echo "Games available: " | STDERR
	echo "$installed" | fold -s -w60 | sed 's/^ //; s/^/    /' | STDERR
	echo
    fi
    exit 1
fi

if [ ! -f $HYPSEUS_SHARE/vldp/$1/$1.txt ]; then
        echo
        echo "Missing frame file: $HYPSEUS_SHARE/vldp/$1/$1.txt ?" | STDERR
        echo
        exit 1
fi

if [[ -z ${NO_BEZEL+x} && -f "$HYPSEUS_SHARE/bezels/$1.png" ]]; then
	BEZEL="-bezel $1.png"
fi

$HYPSEUS_BIN $1 vldp \
$FULLSCREEN \
$GAMEPAD \
$LINEAR \
$BLANK \
$BLEND \
$OVERLAY \
$LOG \
$ROTATE \
$SCANLINES \
$SCALE \
$SCOREBOARD \
$TOPOVERLAY \
$BEZEL \
-framefile $HYPSEUS_SHARE/vldp/$1/$1.txt \
-homedir $HYPSEUS_SHARE \
-datadir $HYPSEUS_SHARE

EXIT_CODE=$?

if [ "$EXIT_CODE" -ne "0" ] ; then
       echo "HypseusLoader failed to start, returned: $EXIT_CODE." | STDERR
fi
exit $EXIT_CODE
