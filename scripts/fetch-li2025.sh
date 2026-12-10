#!/usr/bin/env bash
# fetches li2025's instances and their MALNS, which this repository doesn't carry.
#   instances/<name>.txt        the large instances: M20 from their main branch, M10 and M15 from UMRSRC.
#   external/li2025/MALNS.cpp   their MALNS, with patches/li2025-MALNS.patch applied (entry point and timing).
# usage: bash scripts/fetch-li2025.sh    from anywhere; needs git and curl.
# their UMRSRC branch keeps the M10 and M15 instances in git LFS: a clone without git-lfs gets only pointers,
# so each pointer is downloaded from GitHub's media address instead.

set -e

repo="$(cd "$(dirname "$0")/.." && pwd)"
source_url="https://github.com/19155162659/experimental-data-and-source-code.git"
media_url="https://media.githubusercontent.com/media/19155162659/experimental-data-and-source-code"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

git clone --quiet --depth 1 --branch main "$source_url" "$work/main"
GIT_LFS_SKIP_SMUDGE=1 git clone --quiet --depth 1 --branch UMRSRC "$source_url" "$work/UMRSRC"

# LFS pointers -> the files.
for file in "$work"/UMRSRC/Large-sized-instances1/*.txt "$work"/UMRSRC/Large-sized-instances2/*.txt; do
    if head -c 40 "$file" | grep -q "git-lfs"; then
        curl -fsSL "$media_url/UMRSRC/${file#"$work/UMRSRC/"}" -o "$file"
    fi
done

mkdir -p "$repo/instances" "$repo/external/li2025"

cp "$work"/main/Large-sized-instances3*/*.txt "$repo/instances/"
cp "$work"/UMRSRC/Large-sized-instances1/*.txt "$work"/UMRSRC/Large-sized-instances2/*.txt "$repo/instances/"
echo "instances: $(ls "$repo/instances" | wc -l)"

cp "$work/UMRSRC/MALNS.cpp" "$repo/external/li2025/MALNS.cpp"
cd "$repo"
git apply --unidiff-zero --ignore-whitespace --directory=external/li2025 patches/li2025-MALNS.patch
echo "MALNS: external/li2025/MALNS.cpp, patched"
