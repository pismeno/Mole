#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

#include <doctest/doctest.h>

#include "utils/failure.hpp"
#include "utils/failure_format.hpp"
#include "utils/first_failure.hpp"
#include "utils/result.hpp"

using namespace mole;

namespace {

uint32_t fail_line = 0;
uint32_t try_line = 0;
uint32_t try_ctx_line = 0;
uint32_t try_assign_line = 0;

Result<int> make_failure() {
  fail_line = __LINE__; return mole::fail("boom");
}

Result<int> make_value() { return 7; }

Result<void> try_without_message() {
  try_line = __LINE__; MOLE_TRY(make_failure());
  return mole::ok();
}

Result<void> try_with_message() {
  try_ctx_line = __LINE__; MOLE_TRY(make_failure(), "asset {}", 42);
  return mole::ok();
}

Result<int> try_assign(bool should_fail) {
  try_assign_line = __LINE__; MOLE_TRY_ASSIGN(int value, should_fail ? make_failure() : make_value());
  return value * 2;
}

Result<int> try_assign_existing() {
  int value = 0;
  MOLE_TRY_ASSIGN(value, make_value());
  return value + 1;
}

Result<std::string> forward_after_side_effect(bool& side_effect) {
  Result<int> r_value = make_failure();
  if (!r_value) {
    side_effect = true;
  }
  MOLE_TRY_ASSIGN(int value, std::move(r_value), "ctx");
  return std::to_string(value);
}

Result<void> propagate_copy(Result<int> copy) {
  MOLE_TRY(std::move(copy), "copy");
  return mole::ok();
}

Result<void> outer() {
  MOLE_TRY(try_with_message(), "outer {}", 1);
  return mole::ok();
}

struct Base {
  virtual ~Base() = default;
};

struct Derived : Base {};

Result<std::unique_ptr<Derived>> make_derived(bool should_fail) {
  if (should_fail) return mole::fail("no derived");
  return std::make_unique<Derived>();
}

Result<std::unique_ptr<Base>> make_base(bool should_fail) {
  MOLE_TRY_ASSIGN(std::unique_ptr<Base> b, make_derived(should_fail));
  return b;
}

Result<void> fail_void() { return mole::fail("void boom"); }

Result<void> try_void() {
  MOLE_TRY(fail_void(), "outer");
  return mole::ok();
}

Result<void> aggregate_void() {
  FirstFailure failures;
  failures.keep(fail_void());
  MOLE_TRY(std::move(failures).take(), "agg");
  return mole::ok();
}

} // namespace

TEST_CASE("Result: fail records the origin frame") {
  Result<int> r = make_failure();
  REQUIRE(!r.is_ok());
  CHECK(r.error() == "boom");
  REQUIRE(r.failure().trace().size() == 1);

  const TraceFrame& origin = r.failure().trace()[0];
  CHECK(origin.line == fail_line);
  CHECK(trim_source_path(origin.file) == "result_test.cpp");
  CHECK(origin.context.empty());
}

TEST_CASE("Result: MOLE_TRY adds a frame at the macro line") {
  Result<void> r = try_without_message();
  REQUIRE(!r.is_ok());
  CHECK(r.error() == "boom");
  REQUIRE(r.failure().trace().size() == 2);

  const TraceFrame& hop = r.failure().trace()[1];
  CHECK(hop.line == try_line);
  CHECK(hop.context.empty());
  CHECK(std::string_view(hop.function).find("try_without_message") != std::string_view::npos);
}

TEST_CASE("Result: MOLE_TRY formats the context message") {
  Result<void> r = try_with_message();
  REQUIRE(!r.is_ok());
  REQUIRE(r.failure().trace().size() == 2);
  CHECK(r.failure().trace().back().context == "asset 42");
  CHECK(r.failure().trace().back().line == try_ctx_line);
}

TEST_CASE("Result: MOLE_TRY_ASSIGN") {
  SUBCASE("assigns on success") {
    Result<int> r = try_assign(false);
    REQUIRE(r.is_ok());
    CHECK(r.value() == 14);
  }

  SUBCASE("adds a frame on failure") {
    Result<int> r = try_assign(true);
    REQUIRE(!r.is_ok());
    REQUIRE(r.failure().trace().size() == 2);
    CHECK(r.failure().trace()[1].line == try_assign_line);
  }

  SUBCASE("assigns into an existing variable") {
    Result<int> r = try_assign_existing();
    REQUIRE(r.is_ok());
    CHECK(r.value() == 8);
  }
}

TEST_CASE("Result: two MOLE_TRY hops give origin + 2 frames") {
  Result<void> r = outer();
  REQUIRE(!r.is_ok());
  CHECK(r.error() == "boom");
  REQUIRE(r.failure().trace().size() == 3);
  CHECK(r.failure().trace()[1].context == "asset 42");
  CHECK(r.failure().trace()[2].context == "outer 1");
}

TEST_CASE("Result: MOLE_TRY_ASSIGN converts derived unique_ptr to base") {
  SUBCASE("success") {
    Result<std::unique_ptr<Base>> r = make_base(false);
    REQUIRE(r.is_ok());
    CHECK(r.value() != nullptr);
  }

  SUBCASE("failure") {
    Result<std::unique_ptr<Base>> r = make_base(true);
    REQUIRE(!r.is_ok());
    CHECK(r.failure().trace().size() == 2);
  }
}

TEST_CASE("Result: forward an existing result after a side effect") {
  bool side_effect = false;
  Result<std::string> r = forward_after_side_effect(side_effect);
  CHECK(side_effect);
  REQUIRE(!r.is_ok());
  CHECK(r.error() == "boom");
  REQUIRE(r.failure().trace().size() == 2);
  CHECK(r.failure().trace().back().context == "ctx");
}

TEST_CASE("Result: copying a failed result deep-copies the trace") {
  Result<int> original = make_failure();
  Result<void> r = propagate_copy(original);
  REQUIRE(!r.is_ok());
  CHECK(r.failure().trace().size() == 2);
  REQUIRE(!original.is_ok());
  CHECK(original.failure().trace().size() == 1);
}

TEST_CASE("Result<void>") {
  SUBCASE("default is ok with an empty error") {
    Result<void> r = mole::ok();
    CHECK(r.is_ok());
    CHECK(r.error().empty());
  }

  SUBCASE("failure propagates through MOLE_TRY") {
    Result<void> r = try_void();
    REQUIRE(!r.is_ok());
    CHECK(r.error() == "void boom");
    REQUIRE(r.failure().trace().size() == 2);
    CHECK(r.failure().trace()[1].context == "outer");
  }
}

TEST_CASE("FirstFailure") {
  SUBCASE("empty is ok") {
    FirstFailure f;
    CHECK(!f.has_failure());
    CHECK(std::move(f).take().is_ok());
  }

  SUBCASE("keeps the first failure") {
    FirstFailure f;
    f.keep(mole::ok());
    f.keep(mole::fail("first"));
    f.keep(mole::fail("second"));
    f.keep(mole::ok());
    CHECK(f.has_failure());
    Result<void> r = std::move(f).take();
    REQUIRE(!r.is_ok());
    CHECK(r.error() == "first");
  }

  SUBCASE("preserves the trace") {
    FirstFailure f;
    f.keep(try_void());
    Result<void> r = std::move(f).take();
    REQUIRE(!r.is_ok());
    CHECK(r.failure().trace().size() == 2);

    Result<void> r_agg = aggregate_void();
    REQUIRE(!r_agg.is_ok());
    REQUIRE(r_agg.failure().trace().size() == 2);
    CHECK(r_agg.failure().trace().back().context == "agg");
  }
}

TEST_CASE("Result: value_or") {
  CHECK(make_value().value_or(1) == 7);
  CHECK(make_failure().value_or(1) == 1);
  Result<int> r = make_failure();
  CHECK(r.value_or(3) == 3);
}

TEST_CASE("Result: format_failure") {
  Result<void> r = try_with_message();
  REQUIRE(!r.is_ok());
  std::string text = format_failure(r.failure());

  size_t newline = text.find('\n');
  REQUIRE(newline != std::string::npos);
  std::string first_line = text.substr(0, newline);
  std::string last_line = text.substr(text.rfind('\n') + 1);

  CHECK(first_line.find("asset 42") != std::string::npos);
  CHECK(last_line.find("boom") != std::string::npos);
  CHECK(text.find('\\') == std::string::npos);
  CHECK(text.find(":/") == std::string::npos);
  CHECK(text.back() != '\n');

  size_t line_count = 1;
  for (char c : text) {
    if (c == '\n') ++line_count;
  }
  CHECK(line_count == r.failure().trace().size());
}

TEST_CASE("Result: short_function_name") {
  CHECK(short_function_name("mole::Result<void> __cdecl mole::Editor::init(void)") == "mole::Editor::init");
  CHECK(short_function_name("plain") == "plain");
  CHECK(short_function_name("mole::Result<void> (anonymous namespace)::helper()") == "(anonymous namespace)::helper");
  CHECK(short_function_name("auto __cdecl `anonymous namespace'::helper(int)") == "`anonymous namespace'::helper");
  CHECK(short_function_name("std::pair<int, int> mole::Foo<int, float>::bar(std::pair<int, int>) const") == "mole::Foo<int, float>::bar");
}
