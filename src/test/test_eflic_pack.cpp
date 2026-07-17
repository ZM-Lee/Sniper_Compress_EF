#include "compress/eflic_encoder.h"

#include <cstdint>
#include <string>
#include <vector>

#ifndef RMCC_SNIPER_EF_TEST_ROOT
#define RMCC_SNIPER_EF_TEST_ROOT .
#endif
#define STRINGIFY_IMPL(x) #x
#define STRINGIFY(x) STRINGIFY_IMPL(x)

int main() {
    using rmcc_sniper_ef::compress::EflicEncoder;
    static_assert(EflicEncoder::kPayloadBytes == 165);
    static_assert(EflicEncoder::kPayloadBits == 1314);
    if (9 * 10 + 36 * (10 + 9 + 8 + 7) != EflicEncoder::kPayloadBits) return 1;

    EflicEncoder encoder;
    const std::string model = std::string(STRINGIFY(RMCC_SNIPER_EF_TEST_ROOT)) +
        "/models/eflic/eflic_encoder_192_force0.xml";
    if (!encoder.load(model, "CPU", 192, 192)) return 2;
    std::vector<uint8_t> black(192 * 192 * 3, 0);
    const auto payload = encoder.encode(black.data(), 192, 192);

    const std::string expected_hex =
        "374dd374dd374dd374dd3754f53d4f53d4fee94f53d4f53d4fee94f53d4f53d4fee94f53d4f53d4f07d4f53d4f53fbaee94f53d4f53d4f07c72391c8e472391c8e472391c8e472391c8e472391c8e472391c8e472391c8e472391c8e472391c8e6eaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeaeae868d1a3468d1a3468d1a3468d1a3468d1a3468d1a3468d1a3468d1a3468d1a340";
    if (payload.size() * 2 != expected_hex.size()) return 3;
    constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < payload.size(); ++i) {
        if (digits[payload[i] >> 4] != expected_hex[i * 2]) return 4;
        if (digits[payload[i] & 0x0f] != expected_hex[i * 2 + 1]) return 5;
    }
    return 0;
}
