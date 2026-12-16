# =============================================================================
# 【demo_B TEST ONLY】 粒子拖尾隔离演示 target（成员 B 自测/演示用）
# -----------------------------------------------------------------------------
# 说明：本文件只负责构建独立的 trail_demo_B.exe，不参与正式 dandelion 目标。
#   由根 CMakeLists.txt 末尾一行带【demo_B TEST ONLY】的 add_subdirectory 引入。
#   清理时删除本目录 + 根 CMakeLists 中对应那一行即可。
# 依赖：复用主工程已有的 deps（glfw / glad / imgui / Eigen / spdlog），
#   其中 glfw 直接链接主工程的 glfw target；B 的两个 CPU 模块直接引用源文件。
# =============================================================================

set(TRAIL_DEMO_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/demo_main.cpp
    ${PROJECT_SOURCE_DIR}/src/trail/particle/particle_trail.cpp
    ${PROJECT_SOURCE_DIR}/deps/glad/src/glad.c
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_draw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_tables.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_widgets.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_glfw.cpp
    ${PROJECT_SOURCE_DIR}/deps/imgui/imgui_impl_opengl3.cpp
)

add_executable(trail_demo_B ${TRAIL_DEMO_SOURCES})

# 可执行文件输出到与主程序一致的 build\Release，方便按习惯直接运行 build\Release\trail_demo_B.exe
set_target_properties(trail_demo_B PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${PROJECT_BINARY_DIR}/Debug
    RUNTIME_OUTPUT_DIRECTORY_RELEASE ${PROJECT_BINARY_DIR}/Release
)

target_include_directories(trail_demo_B PRIVATE
    ${PROJECT_SOURCE_DIR}/deps
    ${PROJECT_SOURCE_DIR}/deps/glad/include
    ${PROJECT_SOURCE_DIR}/src
)

# glfw target 由根 CMakeLists 的 add_subdirectory(deps/glfw) 提供，这里直接复用。
target_link_libraries(trail_demo_B PRIVATE glfw)

target_compile_definitions(trail_demo_B PRIVATE
    $<$<CONFIG:Debug>:DEBUG>
    SPDLOG_USE_STD_FORMAT
    NOMINMAX
)

if (MSVC)
    # 演示程序不加 /W4 /WX，避免第三方头文件（scene.h 链路引入）的告警阻断构建；
    # 仍保留 /utf-8，保证源码中的中文注释与字符串正确编码。
    target_compile_options(trail_demo_B PRIVATE /utf-8)
endif()
