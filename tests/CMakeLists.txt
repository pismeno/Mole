# Enables CTest
enable_testing()

add_executable(MoleTests
        test_main.cpp
        test_test.cpp
        transform_manager_test.cpp
        material_pool_test.cpp
        material_packer_test.cpp
        material_buffer_allocator_test.cpp
        file_system_test.cpp
        asset_manager_test.cpp
        scene_material_asset_test.cpp
        slot_map_test.cpp
        scene_test.cpp
        result_test.cpp
        logger_test.cpp
)

target_link_libraries(MoleTests
        PRIVATE
        MoleCore
        doctest::doctest
)

add_test(NAME MoleTestSuite COMMAND MoleTests)