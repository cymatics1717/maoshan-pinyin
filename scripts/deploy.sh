#!/bin/sh
# Copy the schema and (optionally) imported dictionaries into a Rime user
# directory, then run rime_deployer if it is available.
#
# Usage:
#   scripts/deploy.sh [RIME_USER_DIR]
#
# Environment:
#   RIME_USER_DIR         default: ~/.config/ibus/rime
#   RIME_SHARED_DATA_DIR  default: /usr/share/rime-data
#   GEN_DIR               imported dictionaries (default: build/sogou)
set -e

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
USER_DIR=${1:-${RIME_USER_DIR:-$HOME/.config/ibus/rime}}
SHARED_DIR=${RIME_SHARED_DATA_DIR:-/usr/share/rime-data}
GEN_DIR=${GEN_DIR:-"$ROOT/build/sogou"}

mkdir -p "$USER_DIR"

cp "$ROOT/data/maoshan_pinyin.schema.yaml" \
   "$ROOT/data/maoshan_pinyin.dict.yaml" \
   "$ROOT/data/maoshan_pinyin.base.dict.yaml" \
   "$USER_DIR/"

# ibus-rime frontend: show the pinyin being typed in the input field instead
# of a preview of the converted text (Windows / macOS Pinyin style).
cp "$ROOT/data/ibus_rime.custom.yaml" "$USER_DIR/"

if [ -f "$GEN_DIR/maoshan_pinyin.sogou.dict.yaml" ]; then
  cp "$GEN_DIR/maoshan_pinyin.sogou.dict.yaml" "$USER_DIR/"
else
  cp "$ROOT/data/maoshan_pinyin.sogou.dict.yaml" "$USER_DIR/"
fi

if [ -f "$GEN_DIR/maoshan_pinyin.assoc.txt" ]; then
  cp "$GEN_DIR/maoshan_pinyin.assoc.txt" "$USER_DIR/"
else
  cp "$ROOT/data/maoshan_pinyin.assoc.txt" "$USER_DIR/"
fi

# Character-bigram language model for sentence making (tools/build_lm.py).
LM_DIR=${LM_DIR:-"$ROOT/build/lm"}
if [ -f "$LM_DIR/maoshan_pinyin.lm.txt" ]; then
  cp "$LM_DIR/maoshan_pinyin.lm.txt" "$USER_DIR/"
fi

echo "Deployed Maoshan Pinyin to $USER_DIR"

if command -v rime_deployer >/dev/null 2>&1; then
  rime_deployer --build "$USER_DIR" "$SHARED_DIR"
  echo "Rebuilt Rime data with rime_deployer"
else
  echo "rime_deployer not found; redeploy from your Rime frontend"
fi
