#!/bin/sh
# Switches to the branch "novy-katalog", where the next catalogue is prepared: the one that already waits for its
# signature, with main merged into it, or a new one from main.
set -eu
git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
git fetch -q origin main
if git fetch -q origin novy-katalog && ! git merge-base --is-ancestor FETCH_HEAD origin/main; then
    git checkout -q -B novy-katalog FETCH_HEAD
    git merge -q --no-edit origin/main
else
    git checkout -q -B novy-katalog origin/main
fi
