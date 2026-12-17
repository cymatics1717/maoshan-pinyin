#!/bin/sh
# Import Sogou dictionaries into build/sogou (or $OUT).
#
# Downloads are cached in build/sogou-cache (or $SOGOU_CACHE_DIR) and reused
# on the next run. Pass --refresh to re-download, --no-cache to disable.
#
# Examples:
#   scripts/import-sogou.sh --top 50 --top-words 20
#   scripts/import-sogou.sh --category 数学 --category 物理 --category-top 10
#   scripts/import-sogou.sh --deb /path/to/sogoupinyin_amd64.deb
#   scripts/import-sogou.sh --id 4
#   scripts/import-sogou.sh --top 50 --refresh
#
# All arguments are passed to tools/sogou_dict.py.
set -e

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${OUT:-"$ROOT/build/sogou"}
CACHE=${SOGOU_CACHE_DIR:-"$ROOT/build/sogou-cache"}

mkdir -p "$OUT"
exec python3 "$ROOT/tools/sogou_dict.py" \
    --out "$OUT" --merge --cache-dir "$CACHE" "$@"
