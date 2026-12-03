#include "utils/failure_format.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "utils/failure.hpp"

namespace mole {

std::string_view trim_source_path(std::string_view file) {
  constexpr std::array<std::string_view, 4> ROOTS = {
    "src/",
    "src\\",
    "tests/",
    "tests\\"
  };

  size_t best_end = std::string_view::npos;
  for (std::string_view root : ROOTS) {
    size_t pos = file.rfind(root);
    if (pos == std::string_view::npos) continue;
    size_t end = pos + root.size();
    if (best_end == std::string_view::npos || end > best_end) best_end = end;
  }

  return best_end == std::string_view::npos ? file : file.substr(best_end);
}

std::string_view short_function_name(std::string_view function) {
  std::string_view name = function.substr(0, function.find('('));
  size_t last_space = name.rfind(' ');
  return last_space == std::string_view::npos ? name : name.substr(last_space + 1);
}

std::string format_failure(const Failure& failure) {
  const std::vector<TraceFrame>& trace = failure.trace();

  std::string out;
  for (size_t i = trace.size(); i-- > 0;) {
    const TraceFrame& frame = trace[i];

    std::string file(trim_source_path(frame.file));
    for (char& c : file) {
      if (c == '\\') c = '/';
    }

    out += std::format("  {}:{} {}", file, frame.line, short_function_name(frame.function));

    if (i == 0) {
      out += ": " + failure.message();
      if (!frame.context.empty()) out += " (" + frame.context + ")";
    } else if (!frame.context.empty()) {
      out += ": " + frame.context;
    }

    if (i != 0) out += '\n';
  }

  return out;
}

} // mole
