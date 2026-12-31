#!/bin/sh
# Folder with the finished application, to be copied to the storage of the reader:
# tools/package.sh <build for allwinner> <build for rk3566> <target>
set -eu
cd "$(dirname "$0")/.."
own="$3/applications/market"
mkdir -p "$own"
cp assets/market.app "$3/applications/market.app"
cp assets/market.sh "$own/market"
cp "$1/market" "$own/market-allwinner"
cp "$2/market" "$own/market-rk3566"
cp LICENSE "$own/"
{
    for part in cjson/LICENSE miniz/LICENSE monocypher/LICENCE.md; do
        printf '===== %s =====\n\n' "$part"
        cat "third_party/$part"
        printf '\n'
    done
    printf '===== Icons in the catalogue =====\n\n'
    cat catalog/icons/CREDITS.txt
} > "$own/THIRD-PARTY-LICENSES"
# The reader shows files with these endings among the books, wherever they are.
books=$(find "$3" -type f | grep -iE '\.(txt|pdf|epub|fb2|html?|rtf|docx?|djvu?|chm|mobi|prc|azw3?|acsm|tcr|cb[rz]|zip|tar)$' || true)
if [ -n "$books" ]; then
    echo "These files would be shown among the books:" "$books" >&2
    exit 1
fi
chmod 755 "$3/applications/market.app" "$own/market" "$own/market-allwinner" "$own/market-rk3566"
