# =============================================================================
# 【demo_B TEST ONLY】 第 3 种例子：三维立方体粒子拖尾 隔离演示 target
# -----------------------------------------------------------------------------
# 说明：本文件只负责构建独立的 trail_demo_B3.exe，不参与正式 dandelion 目标。
#   由根 CMakeLists.txt 末尾一行带【demo_B TEST ONLY】的 add_subdirectory 引入。
#   清理时删除本目录 + 根 CMakeLists 中对应那一行即可。
# 依赖：复用主工程已有 deps（glfw / glad / imgui / stb / Eigen）；
#   数据层引用 B 的 cube_particle_trail.cpp；glfw 直接链接主工程的 glfw target。
# =============================================================================

set(TRAIL_DEMO_B3_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/demo_main.cpp
    ${PROJECT_SOURCE_DIR}/src/trail/particle/cube_particle_trail.cpp
    ${PROJECT_SOURCE_DIR}/deps/glad/src/glad.c
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_draw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_tables.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_widgets.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_glfw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_opengl3.cpp
)

add_executable(trail_demo_B3 ${TRAIL_DEMO_B3_SOURCES})

# 输出到与主程序一致的 build\Release。
set_target_properties(trail_demo_B3 PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${PROJECT_BINARY_DIR}/Debug
    RUNTIME_OUTPUT_DIRECTORY_RELEASE ${PROJECT_BINARY_DIR}/Release
)

target_include_directories(trail_demo_B3 PRIVATE
    ${PROJECT_SOURCE_DIR}/deps
    ${PROJECT_SOURCE_DIR}/deps/glad/include
    ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(trail_demo_B3 PRIVATE glfw)

target_compile_definitions(trail_demo_B3 PRIVATE
    $<$<CONFIG:Debug>:DEBUG>
    SPDLOG_USE_STD_FORMAT
    NOMINMAX
)

if (MSVC)
    target_compile_options(trail_demo_B3 PRIVATE /utf-8)
endif()
