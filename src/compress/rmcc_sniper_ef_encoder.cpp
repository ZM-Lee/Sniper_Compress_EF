#include "rmcc_sniper_ef.h"

#include "compress/eflic_encoder.h"

#include <chrono>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <string>

#ifndef RMCC_SNIPER_EF_PROJECT_ROOT
#define RMCC_SNIPER_EF_PROJECT_ROOT /home/nuc/RMCC_Sniper_EF
#endif
#define RMCC_SNIPER_EF_STR_IMPL(x) #x
#define RMCC_SNIPER_EF_STR(x) RMCC_SNIPER_EF_STR_IMPL(x)

struct rmcc_sniper_ef_encoder_s {
    rmcc_sniper_ef::compress::EflicEncoder encoder;
    rmcc_sniper_ef_stats_t stats{};
    int width = 0;
    int height = 0;
};

static std::string resolve_path(const char* path) {
    if (path && path[0] == '/') return path;
    const char* root = std::getenv("RMCC_SNIPER_EF_ROOT");
    const std::string base = root && root[0]
        ? root : RMCC_SNIPER_EF_STR(RMCC_SNIPER_EF_PROJECT_ROOT);
    return base + "/" + (path && path[0]
        ? path : "models/eflic/eflic_encoder_192_force0.xml");
}

extern "C" {

rmcc_sniper_ef_encoder_t* rmcc_sniper_ef_encoder_create(
    const rmcc_sniper_ef_config_t* config) {
    if (!config || config->width <= 0 || config->height <= 0) return nullptr;
    auto* instance = new rmcc_sniper_ef_encoder_s();
    instance->width = config->width;
    instance->height = config->height;
    const std::string model = resolve_path(config->model_path);
    const std::string requested = config->device && config->device[0]
        ? config->device : "GPU";
    if (!instance->encoder.load(model, requested, config->height, config->width)) {
        if (requested == "CPU" ||
            !instance->encoder.load(model, "CPU", config->height, config->width)) {
            std::cerr << "Failed to load EF-LIC encoder: model=" << model
                      << " device=" << requested << std::endl;
            delete instance;
            return nullptr;
        }
        std::cerr << "OpenVINO device " << requested
                  << " unavailable; using CPU" << std::endl;
    }
    std::cerr << "rmcc_sniper_ef: EF-LIC 192x192 force_ind=0 device="
              << instance->encoder.device_name() << " payload=165B" << std::endl;
    return instance;
}

int rmcc_sniper_ef_encode_frame(rmcc_sniper_ef_encoder_t* instance,
                               const uint8_t* bgr,
                               uint8_t* output, int* output_length) {
    if (!instance || !bgr || !output || !output_length ||
        *output_length < rmcc_sniper_ef::compress::EflicEncoder::kPayloadBytes) {
        return -1;
    }
    try {
        const auto start = std::chrono::steady_clock::now();
        auto payload = instance->encoder.encode(bgr, instance->height, instance->width);
        const auto end = std::chrono::steady_clock::now();
        std::memcpy(output, payload.data(), payload.size());
        *output_length = static_cast<int>(payload.size());
        instance->stats.inference_ms =
            std::chrono::duration<float, std::milli>(end - start).count();
        instance->stats.pack_ms = 0.0f;
        instance->stats.total_ms = instance->stats.inference_ms;
        instance->stats.payload_bytes = *output_length;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "EF-LIC encode failed: " << e.what() << std::endl;
        return -1;
    }
}

const rmcc_sniper_ef_stats_t* rmcc_sniper_ef_encoder_stats(
    rmcc_sniper_ef_encoder_t* instance) {
    return instance ? &instance->stats : nullptr;
}

void rmcc_sniper_ef_encoder_destroy(rmcc_sniper_ef_encoder_t* instance) {
    delete instance;
}

}  // extern "C"
