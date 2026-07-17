#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
source "${ROOT}/config/sender.env"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --frames) FRAMES="$2"; shift 2 ;;
    --fps) FPS="$2"; shift 2 ;;
    --mqtt-host) MQTT_HOST="$2"; shift 2 ;;
    --mqtt-port) MQTT_PORT="$2"; shift 2 ;;
    --mqtt-topic) MQTT_TOPIC="$2"; shift 2 ;;
    --mqtt-client-id) MQTT_CLIENT_ID="$2"; shift 2 ;;
    --mqtt-qos) MQTT_QOS="$2"; shift 2 ;;
    --device|--tx-device) TX_DEVICE="$2"; shift 2 ;;
    --model) EF_MODEL="$2"; shift 2 ;;
    --serial-port|--port) SERIAL_PORT="$2"; shift 2 ;;
    --baudrate) BAUDRATE="$2"; shift 2 ;;
    --camera-index) CAMERA_INDEX="$2"; shift 2 ;;
    --camera-config) CAMERA_CONFIG="$2"; shift 2 ;;
    --camera-roi-mode) CAMERA_ROI_MODE="$2"; shift 2 ;;
    --roi-size) ROI_SIZE="$2"; CAMERA_ROI_MODE=fixed; shift 2 ;;
    --camera-fps) CAMERA_FPS="$2"; shift 2 ;;
    --exposure-us) EXPOSURE_US="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $0 [--mqtt-host HOST] [--frames N] [--device GPU|CPU] [camera options]"
      exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

CAMERA="${ROOT}/bin/rmcc_sniper_ef_camera"
SENDER="${ROOT}/bin/rmcc_sniper_ef_sender"
[[ -x "${CAMERA}" && -x "${SENDER}" ]] || { echo "Run ./scripts/build_sender.sh first" >&2; exit 1; }

export LD_LIBRARY_PATH="${ROOT}/bin:${LD_LIBRARY_PATH:-}"
export RMCC_SNIPER_EF_ROOT="${ROOT}"
rm -f "/dev/shm${SHM_NAME}" 2>/dev/null || true

camera_cmd=("${CAMERA}" --device-index "${CAMERA_INDEX}" --camera-config "${CAMERA_CONFIG}"
  --roi-mode "${CAMERA_ROI_MODE}" --fps "${CAMERA_FPS}" --exposure-us "${EXPOSURE_US}"
  --shm-name "${SHM_NAME}" --slots 4)
[[ "${CAMERA_ROI_MODE}" == fixed ]] && camera_cmd+=(--roi-size "${ROI_SIZE}")
"${camera_cmd[@]}" &
camera_pid=$!
trap 'kill "${sender_pid:-}" "${camera_pid:-}" 2>/dev/null || true' EXIT INT TERM

for _ in $(seq 1 15); do
  [[ -e "/dev/shm${SHM_NAME}" ]] && break
  sleep 1
done
[[ -e "/dev/shm${SHM_NAME}" ]] || { echo "Camera shared memory did not start" >&2; exit 1; }

sender_cmd=("${SENDER}" --shm-input --shm-name "${SHM_NAME}" --device "${TX_DEVICE}"
  --model "${EF_MODEL}" --fps "${FPS}" --frames "${FRAMES}" --profile)
if [[ -n "${MQTT_HOST}" ]]; then
  sender_cmd+=(--mqtt-host "${MQTT_HOST}" --mqtt-port "${MQTT_PORT}" --mqtt-topic "${MQTT_TOPIC}"
    --mqtt-client-id "${MQTT_CLIENT_ID}" --mqtt-qos "${MQTT_QOS}")
else
  sender_cmd+=(--port "${SERIAL_PORT}" --baudrate "${BAUDRATE}")
fi
"${sender_cmd[@]}" &
sender_pid=$!
wait "${sender_pid}"
