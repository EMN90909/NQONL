#!/usr/bin/env bash
set -euo pipefail
for tok in name=demo version=1.0 private=true; do
  [[ "$tok" == *=* ]] || exit 1
done
echo "BASH_NQONL_OK"
