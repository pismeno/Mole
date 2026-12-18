#include "node_system/inode_manager.hpp"

namespace mole {

void INodeManager::on_node_destroyed(NodeID) noexcept {}

void INodeManager::on_node_created(NodeID) noexcept {}

void INodeManager::on_node_require_manager(NodeID) noexcept {}

void INodeManager::on_node_reparented(NodeID, NodeID, NodeID) noexcept {}

void INodeManager::on_update() noexcept {}

void INodeManager::on_frame_end() noexcept {}

void INodeManager::on_scene_clear() noexcept {}

} // mole
