# =============================================================================
# 【demo_B TEST ONLY】 第 2 种例子：混合发光拖尾（星星 + 圆点）隔离演示 target
# -----------------------------------------------------------------------------
# 说明：本文件只负责构建独立的 trail_demo_B2.exe，不参与正式 dandelion 目标。
#   由根 CMakeLists.txt 末尾一行带【demo_B TEST ONLY】的 add_subdirectory 引入。
#   清理时删除本目录 + 根 CMakeLists 中对应那一行即可。
# 依赖：复用主工程已有的 deps（glfw / glad / imgui / stb / Eigen）；
#   数据层引用 B 的新模块 star_circle_trail.cpp；glfw 直接链接主工程的 glfw target。
# =============================================================================

set(TRAIL_DEMO_B2_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/demo_main.cpp
    ${PROJECT_SOURCE_DIR}/src/trail/particle/star_circle_trail.cpp
    ${PROJECT_SOURCE_DIR}/deps/glad/src/glad.c
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_draw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_tables.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_widgets.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_glfw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_opengl3.cpp
)

add_executable(trail_demo_B2 ${TRAIL_DEMO_B2_SOURCES})

# 可执行文件输出到与主程序一致的 build\Release，方便按习惯直接运行 build\Release\trail_demo_B2.exe
set_target_properties(trail_demo_B2 PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${PROJECT_BINARY_DIR}/Debug
    RUNTIME_OUTPUT_DIRECTORY_RELEASE ${PROJECT_BINARY_DIR}/Release
)

target_include_directories(trail_demo_B2 PRIVATE
    ${PROJECT_SOURCE_DIR}/deps
    ${PROJECT_SOURCE_DIR}/deps/glad/include
    ${PROJECT_SOURCE_DIR}/src
)

# glfw target 由根 CMakeLists 的 add_subdirectory(deps/glfw) 提供，这里直接复用。
target_link_libraries(trail_demo_B2 PRIVATE glfw)

target_compile_definitions(trail_demo_B2 PRIVATE
    $<$<CONFIG:Debug>:DEBUG>
    SPDLOG_USE_STD_FORMAT
    NOMINMAX
)

if (MSVC)
    # 演示程序不加 /W4 /WX，避免第三方头文件告警阻断构建；保留 /utf-8 保证中文注释编码正确。
    target_compile_options(trail_demo_B2 PRIVATE /utf-8)
endif()
