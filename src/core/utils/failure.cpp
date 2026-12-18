#include "utils/failure.hpp"

#include <memory>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

namespace mole {

struct Failure::FailureData {
  std::string message;
  std::vector<TraceFrame> trace;
};

Failure::Failure(std::string message, std::source_location loc) :
  data(std::make_unique<FailureData>()) {
  data->message = std::move(message);
  data->trace.push_back(TraceFrame{
    .file = loc.file_name(),
    .function = loc.function_name(),
    .line = loc.line()
  });
}

Failure::Failure(const Failure& other) :
  data(std::make_unique<FailureData>(*other.data)) {}

Failure& Failure::operator=(const Failure& other) {
  if (this != &other) {
    data = std::make_unique<FailureData>(*other.data);
  }
  return *this;
}

Failure::Failure(Failure&& other) noexcept = default;
Failure& Failure::operator=(Failure&& other) noexcept = default;
Failure::~Failure() = default;

const std::string& Failure::message() const { return data->message; }

const std::vector<TraceFrame>& Failure::trace() const { return data->trace; }

void Failure::push_frame(std::source_location loc, std::string context) {
  data->trace.push_back(TraceFrame{
    .file = loc.file_name(),
    .function = loc.function_name(),
    .line = loc.line(),
    .context = std::move(context)
  });
}

Failure fail(std::string message, std::source_location loc) { return Failure(std::move(message), loc); }

} // mole
