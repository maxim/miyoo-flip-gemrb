#!/bin/bash
# spruceOS 4.7 sets up ALSA and the CPU before running the port.
controlfolder="${XDG_DATA_HOME:-/mnt/SDCARD/Persistent/portmaster}/PortMaster"
source "$controlfolder/control.txt" || exit 1
[ ! -f "$controlfolder/mod_${CFW_NAME}.txt" ] || source "$controlfolder/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/@FOLDER@"
cd "$GAMEDIR" || exit 1
exec >log.txt 2>&1
set -e

mkdir -p user /tmp/@FOLDER@-cache
[ -e game/@SETTINGS@ ] || cp defaults.ini game/@SETTINGS@

# Our settings arrive with every update. A copy in user/ takes their place.
config=GemRB.cfg
[ ! -e user/GemRB.cfg ] || config=user/GemRB.cfg

# Raw pad in the engine. No mapper, exit hotkey or background process.
# spruce's own path finds the Flip's SDL first. muOS's SDL can't open this screen.
export LD_LIBRARY_PATH="$PWD/lib:$LD_LIBRARY_PATH"
export SDL_RENDER_DRIVER=opengles2 SDL_RENDER_SCALE_QUALITY=0
export GCONV_PATH="$PWD/lib"
export ALSOFT_CONF="$PWD/alsoft.conf"
export PYTHONUTF8=1 PYTHONHOME="$PWD" PYTHONPATH="$PWD/lib/python311.zip" PYTHONDONTWRITEBYTECODE=1 PYTHONNOUSERSITE=1
exec ./gemrb -c "$config"
