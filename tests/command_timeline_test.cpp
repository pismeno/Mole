#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "editor/states/workspace/command_history.hpp"
#include "editor/states/workspace/command_timeline.hpp"
#include "editor/states/workspace/icommand.hpp"
#include "utils/result.hpp"

using namespace mole;

namespace {

/** @brief Appends "+name" to the log on execute and "-name" on undo. */
class LogCommand : public ICommand {
public:
  LogCommand(std::vector<std::string>* log, std::string name) :
    log(log),
    name(std::move(name)) {}

  Result<void> execute() override {
    log->push_back("+" + name);
    return mole::ok();
  }

  Result<void> undo() override {
    log->push_back("-" + name);
    return mole::ok();
  }

private:
  std::vector<std::string>* log;
  std::string name;
};

} // anonymous

TEST_CASE("CommandTimeline: undo and redo follow the edit order across histories") {
  std::vector<std::string> log;
  CommandTimeline timeline;
  CommandHistory scene(&timeline);
  CommandHistory assets(&timeline);

  CHECK_FALSE(timeline.can_undo());
  CHECK_FALSE(timeline.can_redo());
  REQUIRE(timeline.undo().is_ok()); // nothing to undo is a no-op

  REQUIRE(scene.push(std::make_unique<LogCommand>(&log, "s1")).is_ok());
  REQUIRE(assets.push(std::make_unique<LogCommand>(&log, "a1")).is_ok());
  REQUIRE(scene.push(std::make_unique<LogCommand>(&log, "s2")).is_ok());
  log.clear();

  REQUIRE(timeline.undo().is_ok());
  REQUIRE(timeline.undo().is_ok());
  REQUIRE(timeline.undo().is_ok());
  CHECK(log == std::vector<std::string>{"-s2", "-a1", "-s1"});
  CHECK_FALSE(timeline.can_undo());
  CHECK(timeline.can_redo());

  log.clear();
  REQUIRE(timeline.redo().is_ok());
  REQUIRE(timeline.redo().is_ok());
  REQUIRE(timeline.redo().is_ok());
  CHECK(log == std::vector<std::string>{"+s1", "+a1", "+s2"});
  CHECK_FALSE(timeline.can_redo());

  // Interleaved undo and redo keep the order too
  log.clear();
  REQUIRE(timeline.undo().is_ok());
  REQUIRE(timeline.undo().is_ok());
  REQUIRE(timeline.redo().is_ok());
  REQUIRE(timeline.undo().is_ok());
  CHECK(log == std::vector<std::string>{"-s2", "-a1", "+a1", "-a1"});
}

TEST_CASE("CommandTimeline: a new edit discards the redo of every history") {
  std::vector<std::string> log;
  CommandTimeline timeline;
  CommandHistory scene(&timeline);
  CommandHistory assets(&timeline);

  REQUIRE(scene.push(std::make_unique<LogCommand>(&log, "s1")).is_ok());
  REQUIRE(assets.push(std::make_unique<LogCommand>(&log, "a1")).is_ok());
  REQUIRE(timeline.undo().is_ok());
  REQUIRE(timeline.undo().is_ok());
  REQUIRE(scene.can_redo());
  REQUIRE(assets.can_redo());

  // An edit in the scene makes the undone asset edit unreachable, as in a single history
  REQUIRE(scene.push(std::make_unique<LogCommand>(&log, "s2")).is_ok());
  CHECK_FALSE(scene.can_redo());
  CHECK_FALSE(assets.can_redo());
  CHECK_FALSE(timeline.can_redo());

  log.clear();
  REQUIRE(timeline.undo().is_ok());
  CHECK(log == std::vector<std::string>{"-s2"});
  CHECK_FALSE(timeline.can_undo());
}

TEST_CASE("CommandTimeline: a history that goes away (a scene switch) leaves the others") {
  std::vector<std::string> log;
  CommandTimeline timeline;
  CommandHistory assets(&timeline);

  REQUIRE(assets.push(std::make_unique<LogCommand>(&log, "a1")).is_ok());
  {
    CommandHistory scene(&timeline);
    REQUIRE(scene.push(std::make_unique<LogCommand>(&log, "s1")).is_ok());
  }

  log.clear();
  CHECK(timeline.can_undo());
  REQUIRE(timeline.undo().is_ok());
  CHECK(log == std::vector<std::string>{"-a1"});

  // A new scene's history joins the same timeline
  CommandHistory next_scene(&timeline);
  REQUIRE(next_scene.push(std::make_unique<LogCommand>(&log, "s2")).is_ok());
  CHECK_FALSE(assets.can_redo());
  log.clear();
  REQUIRE(timeline.undo().is_ok());
  CHECK(log == std::vector<std::string>{"-s2"});
}
