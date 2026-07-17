#include "rmcc_sniper_ef.h"

#include "compress/shm_ring.h"
#include "mqtt/mqtt_sender.h"
#include "serial/serial_tx.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> stop_requested{false};

void handle_signal(int) { stop_requested.store(true); }

void usage(const char* program) {
    std::fprintf(stderr,
        "Usage: %s [options]\n"
        "  --shm-input                  Read BGR frames from shared memory\n"
        "  --shm-name NAME              Default: /rmcc_sniper_ef_frames\n"
        "  -w, --width N                Test-pattern width, default: 192\n"
        "  -H, --height N               Test-pattern height, default: 192\n"
        "  -n, --frames N               0 means forever\n"
        "  --fps N                      Default: 50\n"
        "  -d, --device DEV             OpenVINO device, default: GPU\n"
        "  -m, --model PATH             EF-LIC OpenVINO IR\n"
        "  --mqtt-host HOST             Publish one CustomByteBlock per frame\n"
        "  --mqtt-port N                Default: 3333\n"
        "  --mqtt-topic TOPIC           Default: CustomByteBlock\n"
        "  --mqtt-client-id ID          Default: rmcc_sniper_ef\n"
        "  --mqtt-qos N                 Default: 0\n"
        "  -p, --port PORT              Serial output, default: auto\n"
        "  -b, --baudrate N             Default: 921600\n"
        "  --dry-run                    Encode without sending\n"
        "  --profile                    Print one-second timing summaries\n",
        program);
}

bool wait_for_shm(compress::ShmRing& ring, const char* name) {
    std::string error;
    while (!stop_requested.load()) {
        if (ring.open(name, &error)) return true;
        std::fprintf(stderr, "Waiting for %s: %s\n", name, error.c_str());
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return false;
}

void make_test_pattern(std::vector<uint8_t>& frame, int width, int height, int id) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset = static_cast<size_t>(y * width + x) * 3;
            frame[offset] = static_cast<uint8_t>((x + id * 3) & 0xff);
            frame[offset + 1] = static_cast<uint8_t>((y + id * 2) & 0xff);
            frame[offset + 2] = static_cast<uint8_t>((x + y + id) & 0xff);
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    int width = 192;
    int height = 192;
    int frames = 0;
    double fps = 50.0;
    const char* device = "GPU";
    const char* model = "models/eflic/eflic_encoder_192_force0.xml";
    bool shm_input = false;
    const char* shm_name = "/rmcc_sniper_ef_frames";
    const char* mqtt_host = nullptr;
    int mqtt_port = 3333;
    const char* mqtt_topic = "CustomByteBlock";
    const char* mqtt_client_id = "rmcc_sniper_ef";
    int mqtt_qos = 0;
    const char* serial_port = "auto";
    int baudrate = 921600;
    bool dry_run = false;
    bool profile = false;

    for (int i = 1; i < argc; ++i) {
        auto value = [&](const char* option) -> const char* {
            if (++i >= argc) {
                std::fprintf(stderr, "%s requires a value\n", option);
                std::exit(2);
            }
            return argv[i];
        };
        if (!std::strcmp(argv[i], "--shm-input")) shm_input = true;
        else if (!std::strcmp(argv[i], "--shm-name")) shm_name = value(argv[i]);
        else if (!std::strcmp(argv[i], "-w") || !std::strcmp(argv[i], "--width")) width = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "-H") || !std::strcmp(argv[i], "--height")) height = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "-n") || !std::strcmp(argv[i], "--frames")) frames = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "--fps")) fps = std::atof(value(argv[i]));
        else if (!std::strcmp(argv[i], "-d") || !std::strcmp(argv[i], "--device")) device = value(argv[i]);
        else if (!std::strcmp(argv[i], "-m") || !std::strcmp(argv[i], "--model")) model = value(argv[i]);
        else if (!std::strcmp(argv[i], "--mqtt-host")) mqtt_host = value(argv[i]);
        else if (!std::strcmp(argv[i], "--mqtt-port")) mqtt_port = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "--mqtt-topic")) mqtt_topic = value(argv[i]);
        else if (!std::strcmp(argv[i], "--mqtt-client-id")) mqtt_client_id = value(argv[i]);
        else if (!std::strcmp(argv[i], "--mqtt-qos")) mqtt_qos = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "-p") || !std::strcmp(argv[i], "--port")) serial_port = value(argv[i]);
        else if (!std::strcmp(argv[i], "-b") || !std::strcmp(argv[i], "--baudrate")) baudrate = std::atoi(value(argv[i]));
        else if (!std::strcmp(argv[i], "--dry-run")) dry_run = true;
        else if (!std::strcmp(argv[i], "--profile")) profile = true;
        else if (!std::strcmp(argv[i], "-h") || !std::strcmp(argv[i], "--help")) { usage(argv[0]); return 0; }
        else { std::fprintf(stderr, "Unknown option: %s\n", argv[i]); usage(argv[0]); return 2; }
    }
    if (width <= 0 || height <= 0 || fps <= 0 || frames < 0 || mqtt_qos < 0 || mqtt_qos > 2) {
        std::fprintf(stderr, "Invalid numeric option\n");
        return 2;
    }

    compress::ShmRing ring;
    std::vector<uint8_t> shm_frame;
    uint64_t last_sequence = 0;
    if (shm_input) {
        if (!wait_for_shm(ring, shm_name)) return 1;
        const auto* header = ring.header();
        width = static_cast<int>(header->width);
        height = static_cast<int>(header->height);
    }

    rmcc_sniper_ef_config_t config{model, device, width, height};
    rmcc_sniper_ef_encoder_t* encoder = rmcc_sniper_ef_encoder_create(&config);
    if (!encoder) return 1;

    rmcc_sniper_ef::mqtt::MqttCustomByteBlockSender mqtt(
        mqtt_host ? mqtt_host : "", mqtt_port, mqtt_topic, mqtt_client_id, mqtt_qos);
    SerialTx serial(serial_port, baudrate);
    if (!dry_run && mqtt_host) {
        if (!mqtt.open()) {
            std::fprintf(stderr, "MQTT open failed: %s\n", mqtt.last_error().c_str());
            rmcc_sniper_ef_encoder_destroy(encoder);
            return 1;
        }
    } else if (!dry_run && !serial.open()) {
        std::fprintf(stderr, "Serial open failed: %s\n", serial_port);
        rmcc_sniper_ef_encoder_destroy(encoder);
        return 1;
    }

    std::vector<uint8_t> frame(static_cast<size_t>(width) * height * 3);
    std::vector<uint8_t> payload(165);
    const auto interval = std::chrono::duration<double>(1.0 / fps);
    auto next_frame = std::chrono::steady_clock::now();
    double timing_sum = 0.0;
    double timing_max = 0.0;
    int timing_count = 0;
    auto profile_start = std::chrono::steady_clock::now();

    for (int frame_id = 0; !stop_requested.load() && (frames == 0 || frame_id < frames); ++frame_id) {
        if (shm_input) {
            compress::ShmFrameHeader frame_header{};
            while (!ring.read_latest(shm_frame, &frame_header, &last_sequence)) {
                if (stop_requested.load()) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (stop_requested.load()) break;
            if (shm_frame.size() < frame.size()) {
                std::fprintf(stderr, "Shared-memory frame is too small\n");
                break;
            }
            std::memcpy(frame.data(), shm_frame.data(), frame.size());
        } else {
            make_test_pattern(frame, width, height, frame_id);
        }

        int payload_length = static_cast<int>(payload.size());
        if (rmcc_sniper_ef_encode_frame(encoder, frame.data(), payload.data(), &payload_length) != 0 ||
            payload_length != 165) {
            std::fprintf(stderr, "Frame %d encode failed\n", frame_id);
            break;
        }
        const auto* stats = rmcc_sniper_ef_encoder_stats(encoder);
        timing_sum += stats->total_ms;
        timing_max = std::max(timing_max, static_cast<double>(stats->total_ms));
        ++timing_count;

        bool sent = true;
        if (!dry_run && mqtt_host) {
            sent = mqtt.send_payload(payload);
        } else if (!dry_run) {
            sent = serial.send_0310(payload.data(), payload_length) >= 0;
        }
        if (!sent) {
            std::fprintf(stderr, "Frame %d send failed\n", frame_id);
            break;
        }

        if (profile && (frame_id + 1) % std::max(1, static_cast<int>(fps)) == 0) {
            const auto now = std::chrono::steady_clock::now();
            const double seconds = std::chrono::duration<double>(now - profile_start).count();
            std::printf("frames=%d payload=165B avg=%.2fms max=%.2fms actual=%.1fHz target=%.1fHz\n",
                        frame_id + 1, timing_sum / timing_count, timing_max,
                        timing_count / seconds, fps);
            timing_sum = timing_max = 0.0;
            timing_count = 0;
            profile_start = now;
        }

        next_frame += std::chrono::duration_cast<std::chrono::steady_clock::duration>(interval);
        std::this_thread::sleep_until(next_frame);
        if (next_frame < std::chrono::steady_clock::now()) {
            next_frame = std::chrono::steady_clock::now();
        }
    }

    mqtt.close();
    serial.close();
    rmcc_sniper_ef_encoder_destroy(encoder);
    return 0;
}
