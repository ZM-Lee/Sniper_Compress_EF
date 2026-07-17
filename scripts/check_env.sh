#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
source "${ROOT}/config/sender.env"

echo "=== RMCC Sniper EF environment ==="
echo "Host: $(hostname)  Arch: $(uname -m)  Kernel: $(uname -r)"
for f in bin/rmcc_sniper_ef_sender bin/librmcc_sniper_ef.so \
         models/eflic/eflic_encoder_192_force0.xml \
         models/eflic/eflic_encoder_192_force0.bin; do
  [[ -e "${ROOT}/${f}" ]] && echo "OK ${f}" || echo "MISSING ${f}"
done
echo "OpenVINO devices:"
python3 - <<'PY'
try:
    import openvino as ov
    print(ov.Core().available_devices)
except Exception as exc:
    print("probe failed:", exc)
PY
echo "Serial devices:"
find /dev -maxdepth 1 \( -name 'ttyUSB*' -o -name 'ttyACM*' \) -print 2>/dev/null || true
