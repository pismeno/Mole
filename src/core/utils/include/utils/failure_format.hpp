#pragma once

#include <string>
#include <string_view>

namespace mole {

class Failure;

/**
 * @brief Returns the part of a source path after the last "src/" or "tests/" (either slash), or the input unchanged.
 */
[[nodiscard]] std::string_view trim_source_path(std::string_view file);

/**
 * @brief Strips the return type, calling convention and parameter list from a std::source_location function name,
 * e.g. "mole::Result<void> __cdecl mole::Editor::init(void)" -> "mole::Editor::init". Brackets that are part of the
 * name, like "(anonymous namespace)", "`anonymous namespace'" or template arguments, are kept intact.
 */
[[nodiscard]] std::string_view short_function_name(std::string_view function);

/**
 * @brief Formats a failure's return trace, one 2-space indented line per frame, outermost hop first and the origin
 * (with the failure message) last. No trailing newline.
 */
[[nodiscard]] std::string format_failure(const Failure& failure);

} // mole
