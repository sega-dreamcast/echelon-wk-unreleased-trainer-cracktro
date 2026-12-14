#!/bin/sh
# Echelon trainer menu - build from a KallistiOS shell (DreamSDK): ./build.sh [cdi|clean|run|host]
cd "$(dirname "$0")" || exit 1
exec make -f Makefile.dc "$@"
