#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "node_system/inode_resolver.hpp"
#include "node_system/managers/name_manager.hpp"
#include "node_system/node_types.hpp"
#include "utils/json_reflector.hpp"
#include "utils/result.hpp"
#include "utils/uuid.hpp"

using namespace mole;

namespace {

class NullResolver : public INodeResolver {
public:
  Result<UUID> get_uuid(NodeID) const override { return UUID{}; }
  NodeID get_node_by_uuid(const UUID) const override { return NodeID::INVALID; }
};

} // anonymous

TEST_CASE("NameManager: required nodes get the default name and are indexed by it") {
  NameManager names;
  NodeID a = NodeID::from(0, 0);
  NodeID b = NodeID::from(1, 0);
  NodeID unnamed = NodeID::from(2, 0);

  names.on_node_require_manager(a);
  names.on_node_require_manager(b);

  CHECK(names.has_name(a));
  CHECK_FALSE(names.has_name(unnamed));
  CHECK_FALSE(names.has_name(NodeID::INVALID));
  REQUIRE(names.get_name(a).is_ok());
  CHECK(names.get_name(a).value() == "New Node");
  CHECK_FALSE(names.get_name(unnamed).is_ok());
  CHECK(names.get_nodes("New Node").size() == 2);
}

TEST_CASE("NameManager: renaming moves the node between name entries") {
  NameManager names;
  NodeID a = NodeID::from(0, 0);
  NodeID b = NodeID::from(1, 0);
  names.on_node_require_manager(a);
  names.on_node_require_manager(b);

  REQUIRE(names.set_name(a, "Player").is_ok());
  CHECK(names.get_name(a).value() == "Player");
  CHECK(names.get_nodes("Player") == std::vector<NodeID>{a});
  CHECK(names.get_nodes("New Node") == std::vector<NodeID>{b});

  REQUIRE(names.set_name(b, "Player").is_ok());
  CHECK(names.get_nodes("Player").size() == 2);
  CHECK(names.get_nodes("New Node").empty());

  CHECK_FALSE(names.set_name(NodeID::from(5, 0), "Ghost").is_ok());
  CHECK(names.get_nodes("Ghost").empty());
}

TEST_CASE("NameManager: destroying a node unlinks its name") {
  NameManager names;
  NodeID a = NodeID::from(0, 0);
  NodeID without_manager = NodeID::from(1, 0);
  names.on_node_require_manager(a);
  REQUIRE(names.set_name(a, "Enemy").is_ok());

  names.on_node_destroyed(without_manager); // Called for every node, must be a no-op here
  CHECK(names.get_nodes("Enemy") == std::vector<NodeID>{a});

  names.on_node_destroyed(a);
  CHECK_FALSE(names.has_name(a));
  CHECK(names.get_nodes("Enemy").empty());
}

TEST_CASE("NameManager: stale IDs are rejected once the slot is reused") {
  NameManager names;
  NodeID stale = NodeID::from(3, 0);
  NodeID current = NodeID::from(3, 1);
  names.on_node_require_manager(stale);
  names.on_node_destroyed(stale);
  names.on_node_require_manager(current);

  CHECK_FALSE(names.has_name(stale));
  CHECK(names.has_name(current));
  CHECK_FALSE(names.get_name(stale).is_ok());
  CHECK_FALSE(names.set_name(stale, "Stale").is_ok());
  CHECK(names.get_name(current).value() == "New Node");
  CHECK(names.get_nodes("New Node") == std::vector<NodeID>{current});
}

TEST_CASE("NameManager: scene clear removes every name") {
  NameManager names;
  NodeID a = NodeID::from(0, 0);
  names.on_node_require_manager(a);

  names.on_scene_clear();

  CHECK_FALSE(names.has_name(a));
  CHECK(names.get_nodes("New Node").empty());
}

TEST_CASE("NameManager: reflect round-trips the name and keeps the index in sync") {
  NullResolver resolver;
  NameManager names;
  NodeID a = NodeID::from(0, 0);
  names.on_node_require_manager(a);
  REQUIRE(names.set_name(a, "Camera").is_ok());

  nlohmann::json json;
  JsonWriteReflector writer(json);
  names.reflect(a, writer, resolver);
  CHECK(json["name"] == "Camera");

  SUBCASE("reading a new name re-indexes the node") {
    nlohmann::json input{
      {"name", "Main Camera"}
    };
    JsonReadReflector reader(input);
    names.reflect(a, reader, resolver);

    CHECK(names.get_name(a).value() == "Main Camera");
    CHECK(names.get_nodes("Main Camera") == std::vector<NodeID>{a});
    CHECK(names.get_nodes("Camera").empty());
  }

  SUBCASE("a missing key keeps the current name") {
    nlohmann::json input = nlohmann::json::object();
    JsonReadReflector reader(input);
    names.reflect(a, reader, resolver);

    CHECK(names.get_name(a).value() == "Camera");
    CHECK(names.get_nodes("Camera") == std::vector<NodeID>{a});
  }
}
