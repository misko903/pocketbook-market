#!/bin/sh
# The installer for Windows, needs NSIS: tools/windows/build.sh <version> <folder of tools/package.sh> <target.exe>
set -eu
package=$(realpath "$2")
out=$(realpath "$3")
cd "$(dirname "$0")"
makensis -V2 -WX -INPUTCHARSET UTF8 -DVERSION="$1" -DPACKAGE="$package" -DOUT="$out" setup.nsi
