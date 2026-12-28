#!/bin/sh
# On the Mac: test, build, install and start. Use this after every change.
set -e; cd "$(dirname "$0")"; ./test.sh; ./build.sh; bash install.sh
