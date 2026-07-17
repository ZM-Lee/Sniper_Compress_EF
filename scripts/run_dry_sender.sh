#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
source "${ROOT}/config/sender.env"
export LD_LIBRARY_PATH="${ROOT}/bin:${LD_LIBRARY_PATH:-}"
export RMCC_SNIPER_EF_ROOT="${ROOT}"

exec "${ROOT}/bin/rmcc_sniper_ef_sender" \
  --dry-run --profile \
  --device "${TX_DEVICE}" \
  --model "${EF_MODEL}" \
  --fps "${FPS}" \
  --frames "${1:-50}"
