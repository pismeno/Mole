#include "utils/uuid.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <random>
#include <string>

namespace mole {

namespace {

constexpr const char* UUID_FORMAT = "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x";
constexpr size_t UUID_STRING_LENGTH = 36;

} // namespace

UUID::UUID(const std::array<uint8_t, 16>& data) :
  data(data) {}

UUID UUID::generate_v4() {
  // thread_local avoids locking around the generator
  thread_local std::random_device rd;
  thread_local std::mt19937_64 gen(rd());
  std::uniform_int_distribution<uint64_t> dis;

  UUID id;

  // Fill the 16 bytes using two 64-bit random numbers
  uint64_t* p = reinterpret_cast<uint64_t*>(id.data.data());
  p[0] = dis(gen);
  p[1] = dis(gen);

  // Apply RFC 4122 Version 4 bitmasks
  id.data[6] = (id.data[6] & 0x0F) | 0x40; // Version 4
  id.data[8] = (id.data[8] & 0x3F) | 0x80; // Variant 1

  return id;
}

UUID UUID::from_string(const std::string& str) {
  UUID id;
  if (str.length() != UUID_STRING_LENGTH) {
    return id;
  }

  // %x writes a full unsigned int, so parse into ints first; writing into uint8_t directly would corrupt memory.
  std::array<unsigned int, 16> b{};
  int matched = sscanf_s(str.c_str(), UUID_FORMAT, &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7], &b[8], &b[9], &b[10], &b[11], &b[12], &b[13], &b[14], &b[15]);
  if (matched != 16) {
    return id;
  }

  for (size_t i = 0; i < b.size(); ++i) {
    id.data[i] = static_cast<uint8_t>(b[i]);
  }
  return id;
}

std::string UUID::to_string() const {
  const std::array<uint8_t, 16>& d = data;
  char buf[UUID_STRING_LENGTH + 1];
  snprintf(buf, sizeof(buf), UUID_FORMAT, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], d[11], d[12], d[13], d[14], d[15]);
  return std::string(buf);
}

std::string UUID::string_identifier() const { return to_string().substr(0, 8); }

bool UUID::is_nil() const noexcept {
  for (uint8_t b : data) {
    if (b != 0) return false;
  }
  return true;
}

} // mole

std::size_t std::hash<mole::UUID>::operator()(const mole::UUID& uuid) const noexcept {
  // Combine the two 64-bit halves
  const uint64_t* p = reinterpret_cast<const uint64_t*>(uuid.data.data());
  return std::hash<uint64_t>()(p[0]) ^ (std::hash<uint64_t>()(p[1]) << 1);
}
