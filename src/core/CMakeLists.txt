if (APPLE)
    add_compile_definitions(MOLE_PLATFORM_APPLE)
elseif (UNIX AND NOT APPLE)
    add_compile_definitions(MOLE_PLATFORM_LINUX)
elseif (WIN32)
    add_compile_definitions(MOLE_PLATFORM_WINDOWS)
endif()

add_compile_definitions(SPIRV_CROSS_EXCEPTIONS_TO_ASSERTIONS=1)
add_compile_options(${MOLE_COMPILE_OPTIONS})


add_library(MoleUtils STATIC)

target_sources(MoleUtils PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/json_read_reflector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/json_write_reflector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/failure.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/failure_format.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/first_failure.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/uuid.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/payload_utils.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/string_hash.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/result.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/first_failure.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/failure.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/failure_format.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/string_hash.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/payload_utils.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/counter.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/uuid.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/creflector.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/json_reflector.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/include/utils/slot_map.hpp
)

target_include_directories(MoleUtils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/utils/include "${CMAKE_SOURCE_DIR}/external/json/include")
target_link_libraries(MoleUtils PUBLIC glm::glm)

add_library(MoleOSAL STATIC)

target_sources(MoleOSAL
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/windowing/glfw_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/windowing/glfw_window.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/windowing/iwindow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/inputs/glfw_inputs.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/inputs/glfw_inputs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/file_system/ifile_system.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/file_system/windows_file_system.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/file_system/windows_file_system.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/win32/win32_result.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/logging/logger.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/logging/console_sink.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/logging/ilog_sink.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/iwindow.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/iinputs.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/input_codes.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/ifile_system.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/os_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/ilog_sink.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/logger.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/console_sink.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include/osal/win32_result.hpp
)

target_include_directories(MoleOSAL PUBLIC 
        ${CMAKE_CURRENT_SOURCE_DIR}/osal/include
        "${CMAKE_SOURCE_DIR}/external/json/include"
)
target_include_directories(MoleOSAL PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(MoleOSAL PUBLIC
        glm::glm
        MoleUtils
)

target_link_libraries(MoleOSAL PRIVATE
        glfw
)

add_library(MoleResources STATIC)

target_sources(MoleResources
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/asset_pool.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/asset_pool.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/asset_types.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/asset_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/asset_handle.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/stbi_image.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/material_pool.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/render_commands.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/asset_handle.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/asset_types.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/asset_manager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/resources_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/material.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/material_types.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/include/resources/material_pool.hpp
)

target_include_directories(MoleResources PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/resources/include)
target_include_directories(MoleResources PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${CMAKE_SOURCE_DIR}/external/stb"
)

target_link_libraries(MoleResources PUBLIC
        MoleOSAL
        MoleUtils
)

add_library(MoleNodeSystem STATIC)

target_sources(MoleNodeSystem
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/render_gatherer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/material_gatherer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/scene.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/scene_factory.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/managers/drawable_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/managers/transform_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/managers/camera_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/managers/name_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/inode_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/node.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/inode_resolver.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/inode_manager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/cmanager_serializable.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/render_gatherer.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/material_gatherer.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/node_types.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/scene.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/scene_factory.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/manager_reflector_binder.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/managers/drawable_manager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/managers/transform_manager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/managers/camera_manager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include/node_system/managers/name_manager.hpp
      
)

target_include_directories(MoleNodeSystem PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/node_system/include)
target_include_directories(MoleNodeSystem PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${CMAKE_SOURCE_DIR}/external/json/include"
)

target_link_libraries(MoleNodeSystem PUBLIC MoleResources)

target_link_libraries(MoleNodeSystem PRIVATE
        glm::glm
)

add_library(MoleRendering STATIC)

target_sources(MoleRendering
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/irenderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_renderer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_renderer.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vk_mem_alloc.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_context.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_context.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_memory_allocator.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_memory_allocator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_swapchain.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_swapchain.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_presenter.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_presenter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_render_target.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_render_target.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_pipeline.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_pipeline.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_pipeline_cache.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_pipeline_cache.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_material_handler.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_material_handler.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_result.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/vulkan_result.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/quad.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/combined_shader_key.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/combined_shader_key.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/vulkan/render_batch.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/bindless_texture_registry.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/material_shader_layout_reflector.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/material_packer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/material_buffer_allocator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/material_shader_layout_registry.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/renderer_types.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/irenderer.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/packed_material.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/bindless_texture_registry.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/material_shader_layout_reflector.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/material_shader_layout_registry.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/material_packer.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/material_buffer_allocator.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include/rendering/vertex.hpp
)

target_compile_definitions(MoleRendering PRIVATE
        VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
        VULKAN_HPP_NO_EXCEPTIONS
        VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
        "VULKAN_HPP_ASSERT_ON_RESULT=(void)"
)

if(WIN32)
    target_compile_definitions(MoleRendering PRIVATE
            NOMINMAX
            VK_USE_PLATFORM_WIN32_KHR
    )
endif()

target_include_directories(MoleRendering PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/rendering/include)
target_include_directories(MoleRendering PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${CMAKE_SOURCE_DIR}/external/stb"
        "${CMAKE_SOURCE_DIR}/external/Vulkan-Headers/include"
)

target_link_libraries(MoleRendering PUBLIC MoleResources)

target_link_libraries(MoleRendering PRIVATE
        glm::glm
        spirv-cross-core
        spirv-cross-glsl
        spirv-cross-msl
        glslang
        glslang-default-resource-limits
        SPIRV
        GPUOpen::VulkanMemoryAllocator
        VulkanMemoryAllocator-Hpp::VulkanMemoryAllocator-Hpp
)

add_library(MoleCore INTERFACE)

target_link_libraries(MoleCore INTERFACE
        MoleNodeSystem
        MoleRendering
        MoleResources
        MoleOSAL
)

if (WIN32)
    find_package(Vulkan REQUIRED)
endif()

target_link_libraries(MoleCore
        INTERFACE
        glm::glm
)

if (Vulkan_FOUND)
    target_link_libraries(MoleCore INTERFACE Vulkan::Vulkan)
endif()

target_include_directories(MoleCore INTERFACE
        "${CMAKE_SOURCE_DIR}/external/glslang"
        "${CMAKE_SOURCE_DIR}/external/spirv-cross"
        "${CMAKE_SOURCE_DIR}/external"
        "${CMAKE_SOURCE_DIR}/external/stb"
        "${CMAKE_SOURCE_DIR}/external/json/include"
        "${CMAKE_SOURCE_DIR}/external/Vulkan-Headers/include"
        ${CMAKE_CURRENT_SOURCE_DIR}
)