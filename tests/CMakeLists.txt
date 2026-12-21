# Enables CTest
enable_testing()

add_executable(MoleTests
        test_main.cpp
        test_test.cpp
        transform_manager_test.cpp
        name_manager_test.cpp
        material_pool_test.cpp
        material_packer_test.cpp
        bindless_texture_registry_test.cpp
        material_shader_layout_reflector_test.cpp
        material_buffer_allocator_test.cpp
        file_system_test.cpp
        asset_manager_test.cpp
        scene_material_asset_test.cpp
        slot_map_test.cpp
        scene_test.cpp
        gatherer_test.cpp
        result_test.cpp
        logger_test.cpp
        editor_commands_test.cpp
        node_operations_test.cpp
        action_registry_test.cpp
        project_assets_test.cpp
        command_timeline_test.cpp
        asset_commands_test.cpp
        material_editor_test.cpp
        scene_document_test.cpp
)

# Editor command code only depends on MoleCore, so it is compiled into the tests directly (no ImGui, no Vulkan)
set(MOLE_EDITOR_DIR ${CMAKE_SOURCE_DIR}/src/editor)
target_sources(MoleTests
        PRIVATE
        ${MOLE_EDITOR_DIR}/states/workspace/asset_tree.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/command_history.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/command_timeline.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/node_operations.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/scene_document.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/material_document.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/scene_selection.cpp
        ${MOLE_EDITOR_DIR}/actions/action_registry.cpp
        ${MOLE_EDITOR_DIR}/actions/asset_actions.cpp
        ${MOLE_EDITOR_DIR}/actions/edit_actions.cpp
        ${MOLE_EDITOR_DIR}/actions/node_actions.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/edit_node_manager_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/destroy_node_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/reparent_node_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/rename_node_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/create_node_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/rename_asset_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/delete_asset_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/commands/edit_material_command.cpp
        ${MOLE_EDITOR_DIR}/states/workspace/project_assets.cpp
)

target_compile_options(MoleTests PRIVATE ${MOLE_COMPILE_OPTIONS})

target_include_directories(MoleTests

        PRIVATE
        ${MOLE_EDITOR_DIR}/include
        ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(MoleTests
        PRIVATE
        MoleCore
        doctest::doctest
)

add_test(NAME MoleTestSuite COMMAND MoleTests)
