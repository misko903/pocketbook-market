#!/bin/sh
# Folder with the finished application, to be copied to the storage of the reader: tools/package.sh <build folder> <target>
set -eu
cd "$(dirname "$0")/.."
own="$2/applications/market"
mkdir -p "$own"
cp assets/market.app "$2/applications/market.app"
cp "$1/market" LICENSE "$own/"
{
    for part in cjson/LICENSE miniz/LICENSE monocypher/LICENCE.md MDI-LICENSE; do
        printf '===== %s =====\n\n' "$part"
        cat "third_party/$part"
        printf '\n'
    done
} > "$own/THIRD-PARTY-LICENSES.txt"
chmod 755 "$2/applications/market.app" "$own/market"
