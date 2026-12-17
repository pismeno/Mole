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
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/asset_tree.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/project_assets.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/file_watcher.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/subprocess.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/ieditor_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/workspace_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/states/project_selection_state.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/process_orchestrator.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/project_asset_pipeline.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/iim_gui_bridge.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/ifile_dialogs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/idesktop_shell.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/iworkspace_dialogs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/iscene_switcher.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/icommand.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/command_history.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/command_timeline.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/ieditor_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/scene_selection.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/scene_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/scene_session.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/scene_document.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/node_operations.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/im_gui_reflector.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/im_gui_scopes.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/asset_type_name.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor_log.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/context_menus.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/action.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/action_registry.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/edit_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/node_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/scene_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/actions/asset_actions.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/editor_log_sink.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/dialogs/im_gui_workspace_dialogs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/panels/game_viewport_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/panels/scene_hierarchy_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/panels/node_inspector_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/panels/asset_browser_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/panels/logs_panel.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/edit_node_manager_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/reparent_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/destroy_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/create_node_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/rename_asset_command.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/editor/commands/delete_asset_command.hpp

        ${CMAKE_CURRENT_SOURCE_DIR}/editor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/editor_styles.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/project.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/asset_tree.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/project_assets.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/file_watcher.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/subprocess.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/workspace_state.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/states/project_selection_state.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/process_orchestrator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/project_asset_pipeline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/command_history.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/command_timeline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/scene_selection.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/scene_session.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/scene_document.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_operations.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/context_menus.cpp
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
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_workspace_dialogs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/panels/game_viewport_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/panels/scene_hierarchy_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/panels/node_inspector_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/panels/asset_browser_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/panels/logs_panel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_reflector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/asset_type_name.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/im_gui_scopes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/edit_node_manager_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/reparent_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/destroy_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/create_node_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/rename_asset_command.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/commands/delete_asset_command.cpp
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
