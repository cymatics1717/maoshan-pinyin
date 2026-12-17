#!/bin/sh
# Import Sogou dictionaries into build/sogou (or $OUT).
#
# Examples:
#   scripts/import-sogou.sh --top 50 --top-words 20
#   scripts/import-sogou.sh --category 数学 --category 物理 --category-top 10
#   scripts/import-sogou.sh --deb /path/to/sogoupinyin_amd64.deb
#   scripts/import-sogou.sh --id 4
#
# All arguments are passed to tools/sogou_dict.py.
set -e

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${OUT:-"$ROOT/build/sogou"}

mkdir -p "$OUT"
exec python3 "$ROOT/tools/sogou_dict.py" --out "$OUT" --merge "$@"
