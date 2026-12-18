#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace mole {

/** @brief 128-bit UUID, string-compatible with Python's `uuid.uuid4()`. */
struct UUID {
  std::array<uint8_t, 16> data{};

  /** @brief Creates the nil (all-zero) UUID. */
  UUID() = default;

  explicit UUID(const std::array<uint8_t, 16>& data);

  /** @brief Generates a random RFC 4122 version 4 UUID. */
  [[nodiscard]] static UUID generate_v4();

  /** @brief Parses `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`; a malformed string gives the nil UUID. */
  [[nodiscard]] static UUID from_string(const std::string& str);

  /** @brief Formats as `xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx`, like Python's `str(uuid.uuid4())`. */
  [[nodiscard]] std::string to_string() const;

  /** @brief The first 8 hex digits, for short display. */
  [[nodiscard]] std::string string_identifier() const;

  [[nodiscard]] bool is_nil() const noexcept;

  bool operator==(const UUID& other) const = default;
};

} // mole

template <>
struct std::hash<mole::UUID> {
  std::size_t operator()(const mole::UUID& uuid) const noexcept;
};
