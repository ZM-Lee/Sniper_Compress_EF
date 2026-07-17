#include "compress/eflic_encoder.h"

#include <openvino/core/preprocess/pre_post_process.hpp>
#include <openvino/runtime/properties.hpp>

#include <array>
#include <stdexcept>

namespace rmcc_sniper_ef::compress {

bool EflicEncoder::load(const std::string& model_path, const std::string& device,
                        int source_height, int source_width) {
    try {
        auto model = core_.read_model(model_path);
        ov::preprocess::PrePostProcessor ppp(model);
        auto& input = ppp.input("image");
        input.tensor()
            .set_element_type(ov::element::u8)
            .set_shape({1, source_height, source_width, 3})
            .set_layout("NHWC")
            .set_color_format(ov::preprocess::ColorFormat::BGR);
        auto& preprocess = input.preprocess();
        preprocess.convert_color(ov::preprocess::ColorFormat::RGB);
        if (source_height != kImageSize || source_width != kImageSize) {
            preprocess.resize(ov::preprocess::ResizeAlgorithm::RESIZE_LINEAR,
                              kImageSize, kImageSize);
        }
        preprocess.convert_element_type(ov::element::f32)
                  .scale(127.5f)
                  .mean(1.0f);
        input.model().set_layout("NCHW");
        model = ppp.build();

        const bool gpu = device.find("GPU") != std::string::npos;
        compiled_ = core_.compile_model(
            model, device,
            ov::hint::performance_mode(ov::hint::PerformanceMode::LATENCY),
            ov::hint::inference_precision(gpu ? ov::element::f16 : ov::element::f32),
            ov::streams::num(1));
        request_ = compiled_.create_infer_request();
        outputs_ = {compiled_.output("z"), compiled_.output("y0"),
                    compiled_.output("y1"), compiled_.output("y2"),
                    compiled_.output("y3")};
        source_height_ = source_height;
        source_width_ = source_width;
        device_name_ = device;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void EflicEncoder::append_bits(std::vector<uint8_t>& output, uint32_t value,
                               int width, int& bit_offset) {
    for (int shift = width - 1; shift >= 0; --shift, ++bit_offset) {
        if ((value >> shift) & 1U) {
            output[static_cast<size_t>(bit_offset >> 3)] |=
                static_cast<uint8_t>(1U << (7 - (bit_offset & 7)));
        }
    }
}

std::vector<uint8_t> EflicEncoder::encode(const uint8_t* bgr, int height, int width) {
    if (!bgr || height != source_height_ || width != source_width_) {
        throw std::invalid_argument("EF-LIC input geometry changed after model compilation");
    }

    ov::Tensor input(ov::element::u8,
                     {1, static_cast<size_t>(height), static_cast<size_t>(width), 3},
                     const_cast<uint8_t*>(bgr));
    request_.set_input_tensor(input);
    request_.infer();

    constexpr std::array<int, 5> widths{10, 10, 9, 8, 7};
    constexpr std::array<size_t, 5> counts{9, 36, 36, 36, 36};
    constexpr std::array<uint32_t, 5> limits{1024, 1024, 512, 256, 128};

    std::vector<uint8_t> payload(kPayloadBytes, 0);
    int bit_offset = 0;
    for (size_t output_index = 0; output_index < outputs_.size(); ++output_index) {
        ov::Tensor tensor = request_.get_tensor(outputs_[output_index]);
        if (tensor.get_element_type() != ov::element::i32 ||
            tensor.get_size() != counts[output_index]) {
            throw std::runtime_error("EF-LIC model output contract mismatch");
        }
        const int32_t* values = tensor.data<int32_t>();
        for (size_t i = 0; i < counts[output_index]; ++i) {
            if (values[i] < 0 || static_cast<uint32_t>(values[i]) >= limits[output_index]) {
                throw std::runtime_error("EF-LIC model produced an invalid codebook index");
            }
            append_bits(payload, static_cast<uint32_t>(values[i]),
                        widths[output_index], bit_offset);
        }
    }
    if (bit_offset != kPayloadBits) {
        throw std::runtime_error("EF-LIC packed bit count mismatch");
    }
    return payload;
}

}  // namespace rmcc_sniper_ef::compress
