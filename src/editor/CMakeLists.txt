set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/external/imgui")

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
)

target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

add_executable(MoleEditor)

target_sources(MoleEditor
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/project.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/asset_tree.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/project_assets.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/file_watcher.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/subprocess.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/ieditor_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/workspace_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/project_selection_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/process_orchestrator.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/project_asset_pipeline.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/iim_gui_bridge.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/ifile_dialogs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/idesktop_shell.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/iworkspace_modals.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/iscene_modals.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/idocument_opener.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/iopen_documents.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/icommand.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/command_history.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/command_timeline.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/ieditor_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/ieditor_tab.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/scene_selection.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/scene_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/scene_session.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/scene_document.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/material_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/material_session.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/material_document.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/node_operations.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/im_gui_reflector.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/im_gui_scopes.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/im_gui_modals.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/asset_type_name.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor_log.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/context_menus.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/action.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/action_registry.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/edit_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/node_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/scene_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/asset_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor_log_sink.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/im_gui_workspace_modals.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/im_gui_scene_modals.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/game_viewport_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/scene_hierarchy_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/node_inspector_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/asset_browser_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/logs_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/material_preview_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/material_shaders_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/panels/material_properties_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/edit_node_manager_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/reparent_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/destroy_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/create_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/rename_asset_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/delete_asset_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace/commands/edit_material_command.hpp

        ${CMAKE_CURRENT_SOURCE_DIR}/editor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/editor_styles.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/project.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/asset_tree.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/project_assets.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/file_watcher.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/subprocess.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/workspace_state.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/project_selection_state.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/process_orchestrator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/project_asset_pipeline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/command_history.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/command_timeline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/scene_selection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/scene_session.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/scene_document.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/material_session.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/material_document.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/node_operations.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/context_menus.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/actions/action_registry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/actions/edit_actions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/actions/node_actions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/actions/scene_actions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/actions/asset_actions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/editor_log.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/editor_log_sink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_bridge/iim_gui_bridge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_bridge/win32_vulkan_im_gui_bridge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_bridge/win32_vulkan_im_gui_bridge.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/file_dialogs/ifile_dialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/desktop_shell/idesktop_shell.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/im_gui_workspace_modals.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/im_gui_scene_modals.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/game_viewport_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/scene_hierarchy_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/node_inspector_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/asset_browser_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/logs_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/material_preview_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/material_shaders_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/panels/material_properties_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_reflector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/asset_type_name.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_scopes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_modals.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/edit_node_manager_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/reparent_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/destroy_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/create_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/rename_asset_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/delete_asset_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace/commands/edit_material_command.cpp
)

target_compile_options(MoleEditor PRIVATE ${MOLE_COMPILE_OPTIONS})

target_link_libraries(MoleEditor
        PRIVATE

        MoleCore
        glfw
        reproc++
        imgui
)

target_include_directories(MoleEditor
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
        PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/external/watcher/include
)

if(WIN32)
    target_compile_definitions(MoleEditor PRIVATE NOMINMAX MOLE_PLATFORM_WINDOWS)
    target_sources(MoleEditor PRIVATE
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
        ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/file_dialogs/win32_file_dialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/file_dialogs/win32_file_dialogs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/desktop_shell/win32_desktop_shell.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/desktop_shell/win32_desktop_shell.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/win32/win32_result.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/win32/win32_result.hpp
    )
    target_link_libraries(MoleEditor PRIVATE ole32 shell32 uuid)
endif()

if(APPLE)
    target_compile_definitions(MoleEditor PRIVATE MOLE_PLATFORM_APPLE)
    target_link_libraries(MoleEditor
            PRIVATE
            "-framework Cocoa"
            "-framework QuartzCore"
            "-framework CoreGraphics"
            "-framework CoreFoundation"
            "-framework CoreServices"
    )
endif()

set(EDITOR_RUNTIME_OUTPUTS)

function(add_editor_runtime_files source_root exe_dir)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS RELATIVE ${source_root} ${ARGN})
    foreach(file ${files})
        add_custom_command(
                OUTPUT ${exe_dir}/${file}
                COMMAND ${CMAKE_COMMAND} -E copy_if_different ${source_root}/${file} ${exe_dir}/${file}
                DEPENDS ${source_root}/${file}
                COMMENT "Copying ${file}"
        )
        list(APPEND EDITOR_RUNTIME_OUTPUTS ${exe_dir}/${file})
    endforeach()
    set(EDITOR_RUNTIME_OUTPUTS ${EDITOR_RUNTIME_OUTPUTS} PARENT_SCOPE)
endfunction()

add_editor_runtime_files(${CMAKE_SOURCE_DIR}/engine_data ${CMAKE_CURRENT_BINARY_DIR}/engine_data ${CMAKE_SOURCE_DIR}/engine_data/*)
add_editor_runtime_files(${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tools/*.py)

add_custom_target(MoleEditorRuntimeFiles DEPENDS ${EDITOR_RUNTIME_OUTPUTS})
add_dependencies(MoleEditor MoleEditorRuntimeFiles)

# Embedded Python runtime in exe://python/, set up at configure time
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SetupPython.cmake)
