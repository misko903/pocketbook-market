#!/bin/sh
# Firmware 6.11 and newer refuses libinkview.so (executable stack) in other than its own applications.
export GLIBC_TUNABLES="${GLIBC_TUNABLES}${GLIBC_TUNABLES:+:}glibc.rtld.execstack=2"
exec /mnt/ext1/applications/market/market "$@"
