#pragma once

#include <openvino/openvino.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rmcc_sniper_ef::compress {

class EflicEncoder {
public:
    static constexpr int kImageSize = 192;
    static constexpr int kForceIndex = 0;
    static constexpr int kPayloadBytes = 165;
    static constexpr int kPayloadBits = 1314;

    bool load(const std::string& model_path, const std::string& device,
              int source_height, int source_width);
    std::vector<uint8_t> encode(const uint8_t* bgr, int height, int width);

    const std::string& device_name() const { return device_name_; }

private:
    static void append_bits(std::vector<uint8_t>& output, uint32_t value,
                            int width, int& bit_offset);

    ov::Core core_;
    ov::CompiledModel compiled_;
    ov::InferRequest request_;
    std::array<ov::Output<const ov::Node>, 5> outputs_;
    int source_height_ = 0;
    int source_width_ = 0;
    std::string device_name_;
};

}  // namespace rmcc_sniper_ef::compress
