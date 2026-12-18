#include <chrono>
#include <format>
#include <iostream>
#include <memory>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "osal/console_sink.hpp"
#include "osal/ilog_sink.hpp"
#include "osal/logger.hpp"
#include "utils/failure.hpp"
#include "utils/failure_format.hpp"
#include "utils/result.hpp"

using namespace mole;

namespace {

Result<void> fail_origin() {
  return mole::fail("boom");
}

Result<void> fail_with_context() {
  MOLE_TRY(fail_origin(), "asset {}", 42);
  return mole::ok();
}

struct Entry {
  ELogLevel level;
  std::string message;
  std::chrono::system_clock::time_point time;
};

struct Captured {
  std::vector<Entry> entries;
  int flush_count = 0;
};

class CaptureSink : public ILogSink {
public:
  explicit CaptureSink(Captured* captured) : captured(captured) {}

  void write(ELogLevel level, std::string_view message, std::chrono::system_clock::time_point time) override {
    captured->entries.push_back(Entry{
      .level = level,
      .message = std::string(message),
      .time = time
    });
  }

  void flush() override { ++captured->flush_count; }

private:
  Captured* captured;
};

int format_calls = 0;

struct CountingFormat {};

/** Swaps std::cout / std::cerr buffers for string streams; restores them even when a REQUIRE aborts the test. */
class StreamCapture {
public:
  StreamCapture() :
    old_cout(std::cout.rdbuf(out.rdbuf())),
    old_cerr(std::cerr.rdbuf(err.rdbuf())) {}

  ~StreamCapture() {
    std::cout.rdbuf(old_cout);
    std::cerr.rdbuf(old_cerr);
  }

  StreamCapture(const StreamCapture&) = delete;
  StreamCapture& operator=(const StreamCapture&) = delete;

  std::ostringstream out;
  std::ostringstream err;

private:
  std::streambuf* old_cout;
  std::streambuf* old_cerr;
};

void check_timestamp_shape(const std::string& line) {
  REQUIRE(line.size() > 12);
  CHECK(line[2] == ':');
  CHECK(line[5] == ':');
  CHECK(line[8] == '.');
}

} // namespace

template <>
struct std::formatter<CountingFormat> : std::formatter<std::string_view> {
  auto format(const CountingFormat&, std::format_context& ctx) const {
    ++format_calls;
    return std::formatter<std::string_view>::format("counted", ctx);
  }
};

TEST_CASE("Logger forwards records to every sink in order") {
  Captured first;
  Captured second;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&first));
  logger.add_sink(std::make_unique<CaptureSink>(&second));

  logger.info("a");
  logger.warn("b");

  for (const Captured* captured : {&first, &second}) {
    REQUIRE(captured->entries.size() == 2);
    CHECK(captured->entries[0].level == ELogLevel::Info);
    CHECK(captured->entries[0].message == "a");
    CHECK(captured->entries[1].level == ELogLevel::Warn);
    CHECK(captured->entries[1].message == "b");
  }
}

TEST_CASE("Logger formats arguments") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));

  logger.warn("x {} {}", 1, "y");

  REQUIRE(captured.entries.size() == 1);
  CHECK(captured.entries[0].message == "x 1 y");
}

TEST_CASE("Logger min level filters before formatting") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));
  logger.set_min_level(ELogLevel::Warn);

  CHECK_FALSE(logger.is_enabled(ELogLevel::Trace));
  CHECK_FALSE(logger.is_enabled(ELogLevel::Info));
  CHECK(logger.is_enabled(ELogLevel::Warn));
  CHECK(logger.is_enabled(ELogLevel::Error));

  logger.trace("t");
  logger.info("i");
  logger.warn("w");
  logger.error("e");

  REQUIRE(captured.entries.size() == 2);
  CHECK(captured.entries[0].level == ELogLevel::Warn);
  CHECK(captured.entries[0].message == "w");
  CHECK(captured.entries[1].level == ELogLevel::Error);
  CHECK(captured.entries[1].message == "e");

  format_calls = 0;
  CountingFormat counting;
  logger.info("{}", counting);
  CHECK(format_calls == 0);

  logger.warn("{}", counting);
  CHECK(format_calls == 1);
}

TEST_CASE("Logger flushes sinks on Error") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));

  logger.info("fine");
  CHECK(captured.flush_count == 0);

  logger.error("bad");
  CHECK(captured.flush_count == 1);
}

TEST_CASE("Logger flushes sinks on destruction") {
  Captured captured;
  {
    Logger logger;
    logger.add_sink(std::make_unique<CaptureSink>(&captured));
    CHECK(captured.flush_count == 0);
  }
  CHECK(captured.flush_count == 1);
}

TEST_CASE("Logger passes explicit time through") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));

  auto fixed_time = std::chrono::system_clock::time_point(std::chrono::milliseconds(1'700'000'000'123));
  logger.log(ELogLevel::Info, "t", fixed_time);

  REQUIRE(captured.entries.size() == 1);
  CHECK(captured.entries[0].time == fixed_time);
}

TEST_CASE("ConsoleSink routes by level without color") {
  StreamCapture capture;
  ConsoleSink sink(false);
  auto now = std::chrono::system_clock::now();

  sink.write(ELogLevel::Trace, "hello", now);
  std::string trace_line = capture.out.str();
  sink.write(ELogLevel::Info, "hello", now);
  std::string info_line = capture.out.str().substr(trace_line.size());

  sink.write(ELogLevel::Warn, "hello", now);
  std::string warn_line = capture.err.str();
  sink.write(ELogLevel::Error, "hello", now);
  std::string error_line = capture.err.str().substr(warn_line.size());

  CHECK(trace_line.ends_with("[TRACE] hello\n"));
  CHECK(info_line.ends_with("[INFO] hello\n"));
  CHECK(warn_line.ends_with("[WARN] hello\n"));
  CHECK(error_line.ends_with("[ERROR] hello\n"));

  for (const std::string& line : {trace_line, info_line, warn_line, error_line}) {
    check_timestamp_shape(line);
  }

  CHECK(capture.out.str().find('\x1b') == std::string::npos);
  CHECK(capture.err.str().find('\x1b') == std::string::npos);
}

TEST_CASE("Logger logs formatted failures") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));

  Result<void> r = fail_with_context();
  REQUIRE(!r.is_ok());

  logger.log(ELogLevel::Error, r.failure());
  logger.log(ELogLevel::Warn, "Loading scene", r.failure());

  REQUIRE(captured.entries.size() == 2);
  CHECK(captured.entries[0].level == ELogLevel::Error);
  CHECK(captured.entries[0].message == format_failure(r.failure()));
  CHECK(captured.entries[1].level == ELogLevel::Warn);
  CHECK(captured.entries[1].message == "Loading scene:\n" + format_failure(r.failure()));
  CHECK(captured.flush_count == 1); // Error flushes
}

TEST_CASE("Logger failure overloads append the trace") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));

  Result<void> r = fail_with_context();
  REQUIRE(!r.is_ok());

  logger.warn(r.failure(), "Failed to load {} ({})", "tex.png", 7);
  logger.error(r.failure(), "Plain context");

  REQUIRE(captured.entries.size() == 2);
  CHECK(captured.entries[0].level == ELogLevel::Warn);
  CHECK(captured.entries[0].message == "Failed to load tex.png (7):\n" + format_failure(r.failure()));
  CHECK(captured.entries[1].level == ELogLevel::Error);
  CHECK(captured.entries[1].message == "Plain context:\n" + format_failure(r.failure()));
}

TEST_CASE("Logger failure overloads respect the min level") {
  Captured captured;
  Logger logger;
  logger.add_sink(std::make_unique<CaptureSink>(&captured));
  logger.set_min_level(ELogLevel::Error);

  Result<void> r = fail_with_context();
  REQUIRE(!r.is_ok());

  format_calls = 0;
  CountingFormat counting;
  logger.warn(r.failure(), "{}", counting);

  CHECK(captured.entries.empty());
  CHECK(format_calls == 0);
}
