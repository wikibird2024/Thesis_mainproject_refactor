#!/bin/bash
# Build the firmware. Args go to idf.py instead of "build", e.g.:
#   ./build.sh flash monitor -p /dev/ttyUSB0
set -e
cd "$(dirname "$0")"
source tools/env.sh > /dev/null
[ -f sdkconfig ] || idf.py set-target esp32
idf.py "${@:-build}"
