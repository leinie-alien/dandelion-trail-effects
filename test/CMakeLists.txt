cmake_minimum_required(VERSION 3.24)
project(test VERSION 2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_COLLADA_IMPORTER TRUE)
set(ASSIMP_BUILD_OBJ_IMPORTER TRUE)
set(ASSIMP_BUILD_FBX_IMPORTER TRUE)

# If zlib >= 1.3.2 exists in the system include path, assimp will fail to find unzip.h from minizip.
# See [issue 6576](https://github.com/assimp/assimp/issues/6576) for details.
set(ASSIMP_BUILD_ZLIB TRUE)
# Do not treat warnings from Assimp as errors
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
add_subdirectory(../deps/assimp ${PROJECT_BINARY_DIR}/deps/assimp)
add_subdirectory(../deps/nlohmann_json ${PROJECT_BINARY_DIR}/deps/nlohmann_json)

set(CATCH2_SOURCES
    ../deps/catch2/catch_amalgamated.cpp
)

set(DANDELION_SCENE_SOURCES
    ../src/scene/scene.cpp
    ../src/scene/group.cpp
    ../src/scene/object.cpp
    ../src/scene/camera.cpp
    ../src/scene/light.cpp
    ../src/scene/material.cpp
)
set(DANDELION_UTILS_SOURCES
    ../src/utils/stb_image_wrapper.cpp
    # 原教学工程通过预编译 ray/bvh 库链接，隔离集成改为直接编译源码。
    ../src/utils/ray.cpp
    ../src/utils/aabb.cpp
    ../src/utils/bvh.cpp
    ../src/utils/kinetic_state.cpp
    ../src/utils/logger.cpp
    ../src/utils/json_serialize.cpp
)
set(DANDELION_RENDER_SOURCES
    ../src/render/shader.cpp
    ../src/render/rasterizer.cpp
    ../src/render/rasterizer_renderer.cpp
    ../src/render/whitted_renderer.cpp
    ../src/render/render_engine.cpp
    ../src/render/triangle.cpp
)
set(DANDELION_GEOMETRY_SOURCES
    ../src/geometry/halfedge_mesh.cpp
    ../src/geometry/meshedit.cpp
    ../src/geometry/halfedge.cpp
    ../src/geometry/vertex.cpp
    ../src/geometry/edge.cpp
    ../src/geometry/face.cpp
    ../src/geometry/mesh.cpp
)
set(DANDELION_SIMULATION_SOURCES
    ../src/simulation/solver.cpp
)
set(DANDELION_TRAIL_SOURCES
    ../src/trail/particle/particle_trail.cpp
    ../src/trail/particle/star_circle_trail.cpp
    ../src/trail/particle/cube_particle_trail.cpp
    ../src/trail/motion/motion_emitter.cpp
    ../src/trail/source/object_trail_source.cpp
    ../src/trail/source/mouse_trail_source.cpp
    ../src/trail/source/viewport_math.cpp
    ../src/trail/source/object_drag_controller.cpp
    ../src/trail/ribbon/ribbon_trail.cpp
)
set(TEST_SOURCES
    basic_tests.cpp
    geometry_tests.cpp
    rendering_tests.cpp
    benchmark_tests.cpp
    trail_tests.cpp
    ribbon_tests.cpp
    trail_integration_tests.cpp
    trail_fixed_step_clock_tests.cpp
    trail_lab_settings_tests.cpp
    trail_particle_modes_tests.cpp
    object_trail_source_tests.cpp
    mouse_interaction_tests.cpp
)

set(SOURCES
    main.cpp
    ${DANDELION_SCENE_SOURCES}
    ${DANDELION_UTILS_SOURCES}
    ${DANDELION_RENDER_SOURCES}
    ${DANDELION_GEOMETRY_SOURCES}
    ${DANDELION_SIMULATION_SOURCES}
    ${DANDELION_TRAIL_SOURCES}
    ${TEST_SOURCES}
    ${GLAD_SOURCES}
    ${CATCH2_SOURCES}
)

add_executable(${PROJECT_NAME} ${SOURCES})
target_include_directories(${PROJECT_NAME}
    PRIVATE ../deps
)
target_link_directories(${PROJECT_NAME} PRIVATE ../deps)
target_link_libraries(${PROJECT_NAME}
    assimp
    nlohmann_json::nlohmann_json
    # debug dandelion-ray-debug
    # optimized dandelion-ray
    # debug dandelion-bvh-debug
    # optimized dandelion-bvh
)
target_compile_definitions(${PROJECT_NAME}
    PRIVATE $<$<CONFIG:Debug>:DEBUG>
    PRIVATE SPDLOG_USE_STD_FORMAT
    PRIVATE CATCH_AMALGAMATED_CUSTOM_MAIN
)

set(current_target ${PROJECT_NAME})
include(${CMAKE_CURRENT_SOURCE_DIR}/../CompilerFlags.cmake)
