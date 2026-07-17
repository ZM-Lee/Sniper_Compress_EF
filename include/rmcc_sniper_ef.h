#pragma once

#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct rmcc_sniper_ef_encoder_s rmcc_sniper_ef_encoder_t;

typedef struct {
    const char* model_path;
    const char* device;
    int width;
    int height;
} rmcc_sniper_ef_config_t;

typedef struct {
    float inference_ms;
    float pack_ms;
    float total_ms;
    int payload_bytes;
} rmcc_sniper_ef_stats_t;

rmcc_sniper_ef_encoder_t* rmcc_sniper_ef_encoder_create(
    const rmcc_sniper_ef_config_t* config);
int rmcc_sniper_ef_encode_frame(rmcc_sniper_ef_encoder_t* encoder,
                               const uint8_t* bgr,
                               uint8_t* output, int* output_length);
const rmcc_sniper_ef_stats_t* rmcc_sniper_ef_encoder_stats(
    rmcc_sniper_ef_encoder_t* encoder);
void rmcc_sniper_ef_encoder_destroy(rmcc_sniper_ef_encoder_t* encoder);

#ifdef __cplusplus
}
#endif
