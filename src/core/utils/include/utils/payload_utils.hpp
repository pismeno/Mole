#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace mole {

enum class EPayloadFormat {
  Json,
  Binary
};

/** @brief Json when the first non-whitespace byte (after an optional UTF-8 BOM) opens an object or array, else Binary. */
[[nodiscard]] EPayloadFormat detect_payload_format(std::span<const uint8_t> payload);

[[nodiscard]] bool is_json_payload(std::span<const uint8_t> payload);
[[nodiscard]] bool is_json_payload(const std::vector<uint8_t>& payload);
[[nodiscard]] bool is_json_payload(std::string_view payload);

} // mole
