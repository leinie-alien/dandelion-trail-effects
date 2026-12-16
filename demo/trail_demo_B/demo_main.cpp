// =============================================================================
// 【demo_B TEST ONLY】 粒子拖尾（Particle Trail）隔离演示程序 —— 成员 B 自测/演示用
// =============================================================================
// 归属与边界：
//   - 这是“自测/演示工具”，不属于正式渲染链路。正式渲染（Billboard 四边形、UV、
//     纹理采样、GPU 上传、混合/深度）归成员 C 的 TrailRenderer 负责。
//   - 本文件完全独立：只复用 B 的 ParticleTrail（CPU 粒子生成）模块，不修改任何
//     现有源码；不写回 src/、resources/ 等目录。
//   - 渲染做法从简：把每个粒子当作“点精灵”（GL_POINTS + gl_PointSize）画出来，
//     点精灵天然屏幕对齐，等价于一个最轻量的相机朝向 Billboard；片元里用圆形
//     软边 alpha 模拟白色圆点，无需任何贴图。
//   - 发射点运动在此内联实现（与 B 的 MotionEmitter 抛物线模式相同的前向欧拉积分）。
//     正式集成请改用 MotionEmitter.build_context()；这里内联是为了让演示程序完全不
//     依赖 Scene，从而不与现有场景头文件产生耦合，保持隔离。
//
// 清理方式（三处即可彻底移除，互不影响主工程）：
//   1) 删除本目录 demo/trail_demo_B/
//   2) 删除根 CMakeLists.txt 末尾带【demo_B TEST ONLY】的 add_subdirectory 一行
//   3) 重新 configure 一次（本工程开了 CMAKE_SUPPRESS_REGENERATION，需手动重配）
//
// 运行方式：build 目录内编译后执行 build\Release\trail_demo_B.exe
// =============================================================================

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <Eigen/Core>
#include <Eigen/Geometry>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>

#include "trail/particle/particle_trail.hpp"

// -----------------------------------------------------------------------------
// 内联 GLSL：点精灵版粒子渲染
//   - 顶点着色器：把世界坐标投到裁剪空间，并按“世界尺寸 / 到相机距离”
//     换算像素点径，从而让近处的粒子看起来更大、更符合透视。
//   - 片元着色器：用 gl_PointCoord 判断是否落在圆形内，做一圈软边 alpha。
// -----------------------------------------------------------------------------
static const char* kVertexShaderSource = R"GLSL(
#version 330 core
layout(location = 0) in vec3  a_position;   // 粒子世界坐标
layout(location = 1) in float a_size;       // 粒子世界尺寸（Billboard 边长）
layout(location = 2) in vec4  a_color;      // 粒子颜色（RGBA，A 用于淡出）

uniform mat4  u_view_projection;
uniform float u_point_scale;                // 像素尺寸换算系数 = 视口高 / (2*tan(fov/2))

out vec4 v_color;

void main()
{
    vec4 clip   = u_view_projection * vec4(a_position, 1.0);
    gl_Position = clip;
    float dist  = max(clip.w, 1e-4);        // 透视投影下 clip.w 就是到相机的距离
    gl_PointSize = clamp(a_size * u_point_scale / dist, 1.0, 128.0);
    v_color = a_color;
}
)GLSL";

static const char* kFragmentShaderSource = R"GLSL(
#version 330 core
in vec4 v_color;
out vec4 frag_color;

void main()
{
    // gl_PointCoord 范围 [0,1]，平移到中心后 length*2 得到归一化半径（中心 0，边缘 1）。
    vec2  d = gl_PointCoord - vec2(0.5);
    float r = length(d) * 2.0;
    if (r > 1.0) {
        discard;                            // 圆外丢弃，得到圆形粒子
    }
    float edge = 1.0 - smoothstep(0.6, 1.0, r); // 边缘柔化，避免硬边锯齿
    frag_color = vec4(v_color.rgb, v_color.a * edge);
}
)GLSL";

// 编译单个着色器并在失败时打印日志（演示程序，出错直接打到 stderr 便于排查）。
static GLuint compile_shader(GLenum type, const char* source, const char* label)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {
        char log[1024] = {0};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[trail_demo_B] %s 着色器编译失败:\n%s\n", label, log);
    }
    return shader;
}

// 链接一个完整的着色器程序并返回其句柄。
static GLuint link_program(const char* vs_source, const char* fs_source)
{
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_source, "vertex");
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_source, "fragment");

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (ok == GL_FALSE) {
        char log[1024] = {0};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[trail_demo_B] 着色器程序链接失败:\n%s\n", log);
    }

    // 链接后即可删除着色器对象（program 已持有其编译结果）。
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

// 构造透视投影矩阵（列主序，供 glUniformMatrix4fv 直接使用）。
static Eigen::Matrix4f make_perspective(float fovy_radians, float aspect, float near_plane, float far_plane)
{
    const float f = 1.0f / std::tan(fovy_radians * 0.5f);
    Eigen::Matrix4f m = Eigen::Matrix4f::Zero();
    m(0, 0) = f / aspect;
    m(1, 1) = f;
    m(2, 2) = (far_plane + near_plane) / (near_plane - far_plane);
    m(2, 3) = (2.0f * far_plane * near_plane) / (near_plane - far_plane);
    m(3, 2) = -1.0f;
    return m;
}

// 构造观察矩阵（右手系 look-at）。
static Eigen::Matrix4f make_look_at(
    const Eigen::Vector3f& eye, const Eigen::Vector3f& center, const Eigen::Vector3f& up)
{
    const Eigen::Vector3f f = (center - eye).normalized(); // 前向
    const Eigen::Vector3f s = f.cross(up).normalized();    // 右向
    const Eigen::Vector3f u = s.cross(f);                  // 上向

    Eigen::Matrix4f m = Eigen::Matrix4f::Identity();
    m(0, 0) = s.x();  m(0, 1) = s.y();  m(0, 2) = s.z();  m(0, 3) = -s.dot(eye);
    m(1, 0) = u.x();  m(1, 1) = u.y();  m(1, 2) = u.z();  m(1, 3) = -u.dot(eye);
    m(2, 0) = -f.x(); m(2, 1) = -f.y(); m(2, 2) = -f.z(); m(2, 3) = f.dot(eye);
    return m;
}

int main(int argc, char** argv)
{
    // 无缓冲输出：保证重定向/管道运行时日志即时可见（也便于自动化冒烟测试读取）。
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    // 可选参数：--seconds <秒>。用于自动化冒烟测试——运行指定秒数后读回帧缓冲、
    // 统计“非背景像素”，作为确实画出粒子的证据，然后自动退出。
    // 正常手动预览时不带此参数，窗口会一直开到用户关闭。
    float auto_exit_seconds = -1.0f;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--seconds") == 0) {
            auto_exit_seconds = static_cast<float>(std::atof(argv[i + 1]));
        }
    }
    const bool selftest = auto_exit_seconds > 0.0f;

    std::printf("[trail_demo_B] 粒子拖尾隔离演示程序启动【demo_B TEST ONLY】\n");

    // -------------------------------------------------------------------------
    // 1) 创建 GLFW 窗口与 OpenGL 3.3 Core 上下文
    // -------------------------------------------------------------------------
    if (glfwInit() == GLFW_FALSE) {
        std::fprintf(stderr, "[trail_demo_B] GLFW 初始化失败\n");
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        1100, 720, "trail_demo_B - 粒子拖尾预览 (B) 【demo_B TEST ONLY】", nullptr, nullptr);
    if (window == nullptr) {
        std::fprintf(stderr, "[trail_demo_B] 窗口创建失败（可能不支持 OpenGL 3.3）\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    if (gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) == 0) {
        std::fprintf(stderr, "[trail_demo_B] glad 加载 OpenGL 函数失败\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    std::printf("[trail_demo_B] OpenGL: %s\n", (const char*)glGetString(GL_VERSION));

    // -------------------------------------------------------------------------
    // 2) 初始化 Dear ImGui（默认字体即可，不必加载中文 TTF）
    // -------------------------------------------------------------------------
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // -------------------------------------------------------------------------
    // 3) 着色器程序 + 点精灵 VAO/VBO
    // -------------------------------------------------------------------------
    GLuint program   = link_program(kVertexShaderSource, kFragmentShaderSource);
    GLint  vp_loc    = glGetUniformLocation(program, "u_view_projection");
    GLint  scale_loc = glGetUniformLocation(program, "u_point_scale");

    GLuint vao = 0;
    GLuint vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 每个顶点 8 个 float：position(3) + size(1) + color(4)。属性指针只设一次，VAO 记住格式。
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)(4 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    // -------------------------------------------------------------------------
    // 4) 拖尾模块与参数（B 的 ParticleTrail；演示值经过调校以呈现清晰抛物线拖尾）
    // -------------------------------------------------------------------------
    // 内联发射点运动（等价于 MotionEmitter 的抛物线模式：v += g·dt; p += v·dt）。
    const Eigen::Vector3f emitter_start_position = Eigen::Vector3f(-6.0f, 1.0f, 0.0f);
    const Eigen::Vector3f emitter_start_velocity = Eigen::Vector3f(3.0f, 7.0f, 0.0f);
    const Eigen::Vector3f emitter_gravity        = Eigen::Vector3f(0.0f, -4.0f, 0.0f);

    Eigen::Vector3f emitter_position = emitter_start_position;
    Eigen::Vector3f emitter_velocity = emitter_start_velocity;

    // 重置发射点（位置/速度回到初值）。演示重置时应与 particles.clear() 成对调用。
    auto reset_emitter = [&]() {
        emitter_position = emitter_start_position;
        emitter_velocity = emitter_start_velocity;
    };

    ParticleConfig particle_config;
    particle_config.emit_rate     = 400.0f;
    particle_config.lifetime      = 2.0f;
    particle_config.size0         = 0.25f;
    particle_config.end_scale     = 1.5f;
    particle_config.start_alpha   = 1.0f;
    particle_config.max_particles = 4000;
    particle_config.initial_speed = 0.0f;
    particle_config.gravity       = Eigen::Vector3f(0.0f, -3.0f, 0.0f);
    particle_config.speed_spread  = 0.3f;

    ParticleTrail particles(particle_config);

    // 相机：固定斜俯视角，把整条抛物线收进视野。
    const Eigen::Vector3f camera_eye(0.0f, 5.0f, 20.0f);
    const Eigen::Vector3f camera_target(0.0f, 4.0f, 0.0f);
    const Eigen::Vector3f camera_up(0.0f, 1.0f, 0.0f);
    const float           fov_radians = 45.0f * 3.14159265358979323846f / 180.0f;

    // 面板交互状态
    bool emitting = true;
    bool paused   = false;

    // 复用的顶点数据缓冲（每帧重建），避免频繁分配。
    std::vector<float> vertex_data;
    vertex_data.reserve(particle_config.max_particles * 8 + 8);

    double last_time = glfwGetTime();

    // 自测统计用。
    const double start_time = last_time;
    long         frame_count = 0;
    std::size_t  max_alive   = 0;

    // -------------------------------------------------------------------------
    // 5) 主循环
    // -------------------------------------------------------------------------
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwPollEvents();

        // 计算本帧 dt：夹到 0.05s 以内，避免卡顿后一帧跑太远；
        // 暂停时 dt=0（粒子与发射点都不推进）。
        const double now = glfwGetTime();
        float        dt  = static_cast<float>(now - last_time);
        last_time        = now;
        if (dt > 0.05f) {
            dt = 0.05f;
        }
        if (paused) {
            dt = 0.0f;
        }

        // ---- ImGui 帧开始 ----
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("粒子拖尾参数 (B) 【demo_B TEST ONLY】");
        ImGui::Checkbox("发射 emitting", &emitting);
        ImGui::Checkbox("暂停 pause", &paused);

        // 任一参数被拖动就回写给 ParticleTrail
        // （set_config 会做安全夹取，且不影响已存活粒子的出生契约）。
        bool dirty = false;
        if (ImGui::SliderFloat("emit_rate (个/秒)", &particle_config.emit_rate, 0.0f, 2000.0f)) dirty = true;
        if (ImGui::SliderFloat("lifetime (秒)", &particle_config.lifetime, 0.1f, 6.0f)) dirty = true;
        if (ImGui::SliderFloat("size0 (世界尺寸)", &particle_config.size0, 0.01f, 1.0f)) dirty = true;
        if (ImGui::SliderFloat("end_scale", &particle_config.end_scale, 0.0f, 3.0f)) dirty = true;
        if (ImGui::SliderFloat("start_alpha", &particle_config.start_alpha, 0.0f, 1.0f)) dirty = true;
        if (ImGui::SliderFloat("initial_speed", &particle_config.initial_speed, 0.0f, 10.0f)) dirty = true;
        if (ImGui::SliderFloat("gravity.y", &particle_config.gravity[1], -20.0f, 5.0f)) dirty = true;
        if (dirty) {
            particles.set_config(particle_config);
        }
        if (ImGui::Button("重置 (reset_emitter + particles.clear)")) {
            reset_emitter();
            particles.clear();
        }
        ImGui::Separator();
        ImGui::Text("存活粒子: %zu", particles.get_particles().size());
        ImGui::Text("发射点: (%.2f, %.2f, %.2f)", emitter_position.x(), emitter_position.y(), emitter_position.z());
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::End();

        // ---- 推进发射点（抛物线，前向欧拉）----
        if (dt > 0.0f) {
            emitter_velocity += emitter_gravity * dt;
            emitter_position += emitter_velocity * dt;
        }

        // ---- 装配上下文并更新粒子 ----
        TrailUpdateContext context;
        context.dt               = dt;
        context.emitter_position = emitter_position;
        context.camera_position  = camera_eye;
        context.emitting         = emitting;
        particles.update(context);

        // 演示循环：发射点落到视野下方后自动复位，
        // 保证长时间运行时能一直看到完整抛物线。
        if (emitter_position.y() < -8.0f) {
            reset_emitter();
            particles.clear();
        }

        // ---- 组装顶点数据（每个粒子 8 float + 末尾 1 个发射点标记）----
        vertex_data.clear();
        for (const ParticleInstanceData& p : particles.get_particles()) {
            vertex_data.push_back(p.position.x());
            vertex_data.push_back(p.position.y());
            vertex_data.push_back(p.position.z());
            vertex_data.push_back(p.size);
            vertex_data.push_back(p.color.x());
            vertex_data.push_back(p.color.y());
            vertex_data.push_back(p.color.z());
            vertex_data.push_back(p.color.w());
        }
        // 发射点标记：一个稍大的亮黄色点，方便观察“发射点在哪、怎么动”。
        vertex_data.push_back(emitter_position.x());
        vertex_data.push_back(emitter_position.y());
        vertex_data.push_back(emitter_position.z());
        vertex_data.push_back(0.35f);
        vertex_data.push_back(1.0f);
        vertex_data.push_back(1.0f);
        vertex_data.push_back(0.0f);
        vertex_data.push_back(1.0f);

        const GLsizei vertex_count = static_cast<GLsizei>(vertex_data.size() / 8);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertex_data.size() * sizeof(float)),
                     vertex_data.data(), GL_DYNAMIC_DRAW);

        // ---- 渲染一帧 ----
        int fb_width  = 0;
        int fb_height = 0;
        glfwGetFramebufferSize(window, &fb_width, &fb_height);
        if (fb_height <= 0) {
            fb_height = 1;
        }
        if (fb_width <= 0) {
            fb_width = 1;
        }
        glViewport(0, 0, fb_width, fb_height);

        glClearColor(0.09f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 粒子是半透明叠加：关闭深度测试、打开 alpha 混合；点径由顶点着色器设置。
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_PROGRAM_POINT_SIZE);

        const float aspect = static_cast<float>(fb_width) / static_cast<float>(fb_height);
        const Eigen::Matrix4f view            = make_look_at(camera_eye, camera_target, camera_up);
        const Eigen::Matrix4f projection      = make_perspective(fov_radians, aspect, 0.1f, 200.0f);
        const Eigen::Matrix4f view_projection = projection * view;
        // 像素点径换算：距离为 1 个单位、世界尺寸为 1 时占据的像素数。
        const float point_scale = static_cast<float>(fb_height) / (2.0f * std::tan(fov_radians * 0.5f));

        glUseProgram(program);
        glUniformMatrix4fv(vp_loc, 1, GL_FALSE, view_projection.data());
        glUniform1f(scale_loc, point_scale);
        glBindVertexArray(vao);
        glDrawArrays(GL_POINTS, 0, vertex_count);
        glBindVertexArray(0);

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);

        // ---- 冒烟测试：达到指定时长后读回帧缓冲，统计非背景像素并退出 ----
        ++frame_count;
        const std::size_t alive = particles.get_particles().size();
        if (alive > max_alive) {
            max_alive = alive;
        }
        if (selftest && (glfwGetTime() - start_time) >= auto_exit_seconds) {
            std::vector<unsigned char> pixels(static_cast<std::size_t>(fb_width) * fb_height * 4);
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, fb_width, fb_height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            // 背景色约 (23,26,31)，三通道和约 80。统计明显亮于背景的像素，作为“确实画出了粒子”的证据。
            std::size_t lit = 0;
            for (std::size_t idx = 0; idx + 3 < pixels.size(); idx += 4) {
                const int r = pixels[idx + 0];
                const int g = pixels[idx + 1];
                const int b = pixels[idx + 2];
                if (r + g + b > 180) {
                    ++lit;
                }
            }
            std::printf(
                "[trail_demo_B][selftest] 运行 %.1fs, 渲染帧数=%ld, 峰值存活粒子=%zu, 非背景像素=%zu\n",
                auto_exit_seconds, frame_count, max_alive, lit);
            std::printf("[trail_demo_B][selftest] 结果: %s\n",
                        (lit > 100 && max_alive > 0) ? "PASS(检测到粒子像素)" : "FAIL(未见粒子像素)");
            break;
        }

        // ---- ImGui 绘制 ----
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    // -------------------------------------------------------------------------
    // 6) 清理
    // -------------------------------------------------------------------------
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    std::printf("[trail_demo_B] 退出\n");
    return 0;
}
