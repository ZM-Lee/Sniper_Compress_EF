#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
for f in models/eflic/eflic_encoder_192_force0.xml models/eflic/eflic_encoder_192_force0.bin; do
  [[ -f "${ROOT}/${f}" ]] || { echo "Missing ${f}" >&2; exit 1; }
done
"${ROOT}/scripts/build_sender.sh"
"${ROOT}/scripts/check_env.sh"
