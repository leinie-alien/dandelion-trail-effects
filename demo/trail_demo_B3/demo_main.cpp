// =============================================================================
// 【demo_B TEST ONLY】 第 3 种例子：三维立方体粒子拖尾 隔离演示程序
// =============================================================================
// 归属与边界：
//   - 这是“自测/演示工具”，不属于正式渲染链路；正式渲染归成员 C。
//   - 数据层用 B 的 CubeParticleTrail（src/trail/particle/cube_particle_trail.*），
//     它只产出 {position, size, euler, color, normalized_age} 的 CPU 粒子数组。
//   - 本 demo 负责渲染：加载 resources/trail/textures/cube.obj，把每个粒子按
//     “位置 + 随机朝向 + 随机大小”实例化绘制成立方体；用简单方向光体现立体感，
//     不发光；末尾按生命周期淡出。相当于把第一种例子的“白色圆点”换成了三维立方体。
//   - 不修改任何现有源码；只读取 B 的模块与 deps。
//
// 运行：build\Release\trail_demo_B3.exe             （打开窗口手动观察/拖动参数）
//       build\Release\trail_demo_B3.exe --seconds 3  （自测：跑 3 秒后读回像素判定 PASS/FAIL 并导出截图）
// =============================================================================

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <Eigen/Core>
#include <Eigen/Geometry>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>

#include "trail/particle/cube_particle_trail.hpp"

// -----------------------------------------------------------------------------
// 实例化立方体着色器：
//   - 顶点属性 loc0/1 是网格本身的 position/normal（每个实例共用）；
//   - loc2..5 是每个实例的 model 矩阵四列，loc6 是每实例颜色（含淡出 alpha）。
//   - 简单方向光（Lambert）+ 环境光，让立方体面有明暗、体现立体感。
// -----------------------------------------------------------------------------
static const char* kMeshVS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 a_position;   // 网格顶点（立方体）
layout(location = 1) in vec3 a_normal;     // 网格法线（按面计算）
layout(location = 2) in vec4 i_m0;         // 实例 model 矩阵 第0列
layout(location = 3) in vec4 i_m1;         // 第1列
layout(location = 4) in vec4 i_m2;         // 第2列
layout(location = 5) in vec4 i_m3;         // 第3列
layout(location = 6) in vec4 i_color;      // 实例颜色（RGBA，A 已含末尾淡出）

uniform mat4 u_view_projection;

out vec3 v_normal;
out vec4 v_color;

void main()
{
    mat4 model = mat4(i_m0, i_m1, i_m2, i_m3);
    v_normal   = mat3(model) * a_normal;       // 旋转+等比缩放，方向正确（FS 里再归一化）
    v_color    = i_color;
    gl_Position = u_view_projection * model * vec4(a_position, 1.0);
}
)GLSL";

static const char* kMeshFS = R"GLSL(
#version 330 core
in vec3 v_normal;
in vec4 v_color;
uniform vec3 u_light_dir;
out vec4 frag_color;

void main()
{
    vec3  n   = normalize(v_normal);
    float dif = max(dot(n, normalize(u_light_dir)), 0.0);
    vec3  col = v_color.rgb * (0.35 + 0.65 * dif);  // 环境 + 漫反射，体现立体明暗
    frag_color = vec4(col, v_color.a);
}
)GLSL";

// 编译单个着色器（失败打印日志）。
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
        std::fprintf(stderr, "[trail_demo_B3] %s 着色器编译失败:\n%s\n", label, log);
    }
    return shader;
}

static GLuint link_program(const char* vs_source, const char* fs_source, const char* label)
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
        std::fprintf(stderr, "[trail_demo_B3] %s 程序链接失败:\n%s\n", label, log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

static Eigen::Matrix4f make_perspective(float fovy_radians, float aspect, float znear, float zfar)
{
    const float f = 1.0f / std::tan(fovy_radians * 0.5f);
    Eigen::Matrix4f m = Eigen::Matrix4f::Zero();
    m(0, 0) = f / aspect;
    m(1, 1) = f;
    m(2, 2) = (zfar + znear) / (znear - zfar);
    m(2, 3) = (2.0f * zfar * znear) / (znear - zfar);
    m(3, 2) = -1.0f;
    return m;
}

static Eigen::Matrix4f make_look_at(
    const Eigen::Vector3f& eye, const Eigen::Vector3f& center, const Eigen::Vector3f& up)
{
    const Eigen::Vector3f f = (center - eye).normalized();
    const Eigen::Vector3f s = f.cross(up).normalized();
    const Eigen::Vector3f u = s.cross(f);
    Eigen::Matrix4f m = Eigen::Matrix4f::Identity();
    m(0, 0) = s.x();  m(0, 1) = s.y();  m(0, 2) = s.z();  m(0, 3) = -s.dot(eye);
    m(1, 0) = u.x();  m(1, 1) = u.y();  m(1, 2) = u.z();  m(1, 3) = -u.dot(eye);
    m(2, 0) = -f.x(); m(2, 1) = -f.y(); m(2, 2) = -f.z(); m(2, 3) = f.dot(eye);
    return m;
}

// 欧拉角（弧度）-> 旋转矩阵（顺序 rz*ry*rx，任意一致即可，用于随机朝向）。
static Eigen::Matrix3f euler_to_matrix(const Eigen::Vector3f& e)
{
    const Eigen::AngleAxisf rx(e.x(), Eigen::Vector3f::UnitX());
    const Eigen::AngleAxisf ry(e.y(), Eigen::Vector3f::UnitY());
    const Eigen::AngleAxisf rz(e.z(), Eigen::Vector3f::UnitZ());
    return (rz * ry * rx).toRotationMatrix();
}

// 极简 OBJ 解析：读取 v（顶点）和 f（面），对每个三角面计算面法线，展开为“位置+法线”交错顶点。
// cube.obj 没有法线/UV，所以按面计算法线（硬边光照），足以体现立方体立体感。
static bool load_obj_cube(const std::string& path, std::vector<float>& out_vertices, int& out_vertex_count)
{
    std::ifstream in(path);
    if (!in) {
        return false;
    }
    std::vector<Eigen::Vector3f> positions;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;
        if (tag == "v") {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            ss >> x >> y >> z;
            positions.emplace_back(x, y, z);
        } else if (tag == "f") {
            std::vector<int> idx;
            std::string tok;
            while (ss >> tok) {
                // tok 形如 "5" / "5/3" / "5//2" / "5/3/2"，取第一个 '/' 前的顶点索引。
                const int vi = std::atoi(tok.c_str());
                if (vi > 0) {
                    idx.push_back(vi - 1);
                } else if (vi < 0) {
                    idx.push_back(static_cast<int>(positions.size()) + vi);
                }
            }
            // 扇形三角化（三角形只需一次，多边形也能正确展开）。
            for (std::size_t k = 1; k + 1 < idx.size(); ++k) {
                const Eigen::Vector3f p0 = positions[idx[0]];
                const Eigen::Vector3f p1 = positions[idx[k]];
                const Eigen::Vector3f p2 = positions[idx[k + 1]];
                Eigen::Vector3f n = (p1 - p0).cross(p2 - p0);
                if (n.norm() > 1e-12f) {
                    n.normalize();
                }
                const Eigen::Vector3f tri[3] = {p0, p1, p2};
                for (const Eigen::Vector3f& p : tri) {
                    out_vertices.push_back(p.x()); out_vertices.push_back(p.y()); out_vertices.push_back(p.z());
                    out_vertices.push_back(n.x()); out_vertices.push_back(n.y()); out_vertices.push_back(n.z());
                }
            }
        }
    }
    out_vertex_count = static_cast<int>(out_vertices.size() / 6);
    return out_vertex_count > 0;
}

// 创建“网格 + 实例”共用的 VAO：网格属性 divisor=0，实例属性 divisor=1。
struct InstancedMesh
{
    GLuint vao            = 0;
    GLuint mesh_vbo       = 0;
    GLuint instance_vbo   = 0;
    int    vertex_count   = 0;
};

static InstancedMesh build_instanced_mesh(const std::vector<float>& mesh_vertices, int vertex_count)
{
    InstancedMesh mesh;
    mesh.vertex_count = vertex_count;

    glGenVertexArrays(1, &mesh.vao);
    glBindVertexArray(mesh.vao);

    // 网格 VBO：位置(3)+法线(3)，交错。
    glGenBuffers(1, &mesh.mesh_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.mesh_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh_vertices.size() * sizeof(float)),
                 mesh_vertices.data(), GL_STATIC_DRAW);
    const GLsizei mesh_stride = 6 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, mesh_stride, (void*)(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, mesh_stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // 实例 VBO：model 矩阵 16 float + 颜色 4 float = 20 float/实例。
    glGenBuffers(1, &mesh.instance_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.instance_vbo);
    const GLsizei inst_stride = 20 * sizeof(float);
    for (GLuint col = 0; col < 4; ++col) { // model 四列 loc2..5
        glVertexAttribPointer(2 + col, 4, GL_FLOAT, GL_FALSE, inst_stride,
                              (void*)(col * 4 * sizeof(float)));
        glEnableVertexAttribArray(2 + col);
        glVertexAttribDivisor(2 + col, 1);
    }
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, inst_stride, (void*)(16 * sizeof(float)));
    glEnableVertexAttribArray(6);
    glVertexAttribDivisor(6, 1);

    glBindVertexArray(0);
    return mesh;
}

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    // --seconds N：自测模式，跑 N 秒后读回像素判定并导出截图，然后退出。
    float auto_exit_seconds = -1.0f;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--seconds") == 0) {
            auto_exit_seconds = static_cast<float>(std::atof(argv[i + 1]));
        }
    }
    const bool selftest = auto_exit_seconds > 0.0f;

    std::printf("[trail_demo_B3] 三维立方体粒子拖尾演示启动【demo_B TEST ONLY】\n");

    // ---- 窗口与 GL 上下文 ----
    if (glfwInit() == GLFW_FALSE) {
        std::fprintf(stderr, "[trail_demo_B3] GLFW 初始化失败\n");
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(
        1180, 760, "trail_demo_B3 - 立方体粒子拖尾 (B) 【demo_B TEST ONLY】", nullptr, nullptr);
    if (window == nullptr) {
        std::fprintf(stderr, "[trail_demo_B3] 窗口创建失败（可能不支持 OpenGL 3.3）\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    if (gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) == 0) {
        std::fprintf(stderr, "[trail_demo_B3] glad 加载 OpenGL 失败\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    std::printf("[trail_demo_B3] OpenGL: %s\n", (const char*)glGetString(GL_VERSION));

    // ---- ImGui ----
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // ---- 着色器 ----
    GLuint program   = link_program(kMeshVS, kMeshFS, "mesh");
    GLint  vp_loc    = glGetUniformLocation(program, "u_view_projection");
    GLint  light_loc = glGetUniformLocation(program, "u_light_dir");

    // ---- 加载 cube.obj（尝试多个相对路径，兼容不同工作目录）----
    const std::vector<std::string> obj_paths = {
        "resources/trail/textures/cube.obj",
        "../resources/trail/textures/cube.obj",
        "../../resources/trail/textures/cube.obj",
    };
    std::vector<float> mesh_vertices;
    int                mesh_vertex_count = 0;
    bool               mesh_loaded       = false;
    for (const std::string& p : obj_paths) {
        if (load_obj_cube(p, mesh_vertices, mesh_vertex_count)) {
            std::printf("[trail_demo_B3] 已加载网格 %s (顶点数=%d)\n", p.c_str(), mesh_vertex_count);
            mesh_loaded = true;
            break;
        }
    }
    if (!mesh_loaded) {
        std::fprintf(stderr, "[trail_demo_B3] cube.obj 加载失败\n");
    }
    InstancedMesh mesh = build_instanced_mesh(mesh_vertices, mesh_vertex_count);

    // ---- 数据层：B 的 CubeParticleTrail ----
    CubeTrailConfig     config;
    CubeParticleTrail   particles(config);

    // 相机（固定斜俯视，覆盖抛物线轨迹）。
    const Eigen::Vector3f camera_eye(0.0f, 5.0f, 20.0f);
    const Eigen::Vector3f camera_target(0.0f, 4.0f, 0.0f);
    const Eigen::Vector3f camera_up(0.0f, 1.0f, 0.0f);
    const float           fov = 45.0f * 3.14159265358979323846f / 180.0f;

    // 发射点做抛物线运动（与第一种例子一致的轨迹），粒子跟在其后形成拖尾。
    const Eigen::Vector3f emitter_start_pos(-6.0f, 1.0f, 0.0f);
    const Eigen::Vector3f emitter_start_vel(3.0f, 7.0f, 0.0f);
    const Eigen::Vector3f emitter_gravity(0.0f, -4.0f, 0.0f);
    Eigen::Vector3f emitter_pos = emitter_start_pos;
    Eigen::Vector3f emitter_vel = emitter_start_vel;
    auto reset_motion = [&]() { emitter_pos = emitter_start_pos; emitter_vel = emitter_start_vel; };

    bool emitting = true;
    bool paused   = false;

    std::vector<float> instance_data; // 每实例 20 float
    instance_data.reserve(config.max_particles * 20);

    double      last_time   = glfwGetTime();
    const double start_time = last_time;
    long        frame_count = 0;
    std::size_t max_alive   = 0;

    // -------------------------------------------------------------------------
    // 主循环
    // -------------------------------------------------------------------------
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwPollEvents();

        const double now = glfwGetTime();
        float        dt  = static_cast<float>(now - last_time);
        last_time        = now;
        if (dt > 0.05f) {
            dt = 0.05f;
        }
        if (paused) {
            dt = 0.0f;
        }

        // ---- ImGui 面板 ----
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::Begin("立方体粒子拖尾参数 (B) 【demo_B TEST ONLY】");
        ImGui::Checkbox("发射 emitting", &emitting);
        ImGui::Checkbox("暂停 pause", &paused);
        bool dirty = false;
        if (ImGui::SliderFloat("发射速率", &config.emit_rate, 0.0f, 200.0f)) dirty = true;
        if (ImGui::SliderFloat("寿命 lifetime", &config.lifetime, 0.3f, 4.0f)) dirty = true;
        if (ImGui::SliderFloat("大小下限", &config.size_min, 0.05f, 1.0f)) dirty = true;
        if (ImGui::SliderFloat("大小上限", &config.size_max, 0.05f, 1.2f)) dirty = true;
        if (ImGui::SliderFloat("淡出起点 fade_start", &config.fade_start, 0.0f, 0.95f)) dirty = true;
        if (dirty) {
            particles.set_config(config);
            config = particles.get_config();
        }
        if (ImGui::Button("重置 (reset_motion + particles.clear)")) {
            reset_motion();
            particles.clear();
        }
        ImGui::Separator();
        ImGui::Text("存活粒子: %zu", particles.get_particles().size());
        ImGui::Text("网格: %s (顶点 %d)", mesh_loaded ? "OK" : "缺失", mesh_vertex_count);
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::End();

        // ---- 推进发射点（抛物线）与粒子 ----
        if (dt > 0.0f) {
            emitter_vel += emitter_gravity * dt;
            emitter_pos += emitter_vel * dt;
        }
        TrailUpdateContext context;
        context.dt               = dt;
        context.emitter_position = emitter_pos;
        context.camera_position  = camera_eye;
        context.emitting         = emitting;
        particles.update(context);

        // 发射点落到视野下方后复位，循环演示整条抛物线。
        if (emitter_pos.y() < -8.0f) {
            reset_motion();
            particles.clear();
        }

        // ---- 组装实例数据（每颗立方体：model 矩阵 + 颜色）----
        instance_data.clear();
        const Eigen::Vector3f light_dir(0.4f, 0.9f, 0.5f);
        (void)light_dir;
        for (const CubeParticleInstance& p : particles.get_particles()) {
            Eigen::Matrix4f model = Eigen::Matrix4f::Identity();
            const Eigen::Matrix3f R = euler_to_matrix(p.euler);
            const float           s = p.size * 0.5f; // 网格半边长=1，最终边长=p.size
            model.block<3, 3>(0, 0) = R * s;
            model.block<3, 1>(0, 3) = p.position;
            const float* m = model.data(); // 列主序
            for (int i = 0; i < 16; ++i) {
                instance_data.push_back(m[i]);
            }
            instance_data.push_back(p.color.x());
            instance_data.push_back(p.color.y());
            instance_data.push_back(p.color.z());
            instance_data.push_back(p.color.w());
        }
        const GLsizei instance_count = static_cast<GLsizei>(instance_data.size() / 20);

        glBindBuffer(GL_ARRAY_BUFFER, mesh.instance_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(instance_data.size() * sizeof(float)),
                     instance_data.data(), GL_DYNAMIC_DRAW);

        // ---- 渲染 ----
        int fb_w = 0, fb_h = 0;
        glfwGetFramebufferSize(window, &fb_w, &fb_h);
        if (fb_w <= 0) {
            fb_w = 1;
        }
        if (fb_h <= 0) {
            fb_h = 1;
        }
        glViewport(0, 0, fb_w, fb_h);
        glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const float           aspect = static_cast<float>(fb_w) / static_cast<float>(fb_h);
        const Eigen::Matrix4f view   = make_look_at(camera_eye, camera_target, camera_up);
        const Eigen::Matrix4f proj   = make_perspective(fov, aspect, 0.1f, 200.0f);
        const Eigen::Matrix4f vp     = proj * view;

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // 末尾淡出需要 alpha 混合
        if (instance_count > 0 && mesh_loaded) {
            glUseProgram(program);
            glUniformMatrix4fv(vp_loc, 1, GL_FALSE, vp.data());
            glUniform3f(light_loc, 0.4f, 0.9f, 0.5f);
            glBindVertexArray(mesh.vao);
            glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.vertex_count, instance_count);
            glBindVertexArray(0);
        }
        glDisable(GL_BLEND);

        // ---- 自测 ----
        ++frame_count;
        const std::size_t alive = particles.get_particles().size();
        if (alive > max_alive) {
            max_alive = alive;
        }
        if (selftest && (glfwGetTime() - start_time) >= auto_exit_seconds) {
            std::vector<unsigned char> pixels(static_cast<std::size_t>(fb_w) * fb_h * 4);
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, fb_w, fb_h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            std::size_t lit = 0;
            for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) {
                if (pixels[i + 0] + pixels[i + 1] + pixels[i + 2] > 180) {
                    ++lit;
                }
            }
            {
                const int                  row_bytes = fb_w * 4;
                std::vector<unsigned char> flipped(pixels.size());
                for (int y = 0; y < fb_h; ++y) {
                    std::memcpy(&flipped[static_cast<std::size_t>(fb_h - 1 - y) * row_bytes],
                                &pixels[static_cast<std::size_t>(y) * row_bytes], row_bytes);
                }
                if (stbi_write_png("trail_demo_B3_shot.png", fb_w, fb_h, 4, flipped.data(),
                                   row_bytes) != 0) {
                    std::printf("[trail_demo_B3][selftest] 截图已保存: trail_demo_B3_shot.png\n");
                }
            }
            std::printf(
                "[trail_demo_B3][selftest] 运行 %.1fs, 帧数=%ld, 峰值存活=%zu, 亮像素=%zu\n",
                auto_exit_seconds, frame_count, max_alive, lit);
            const bool pass = (lit > 300) && (max_alive > 0) && mesh_loaded;
            std::printf("[trail_demo_B3][selftest] 结果: %s\n", pass ? "PASS" : "FAIL");
            break;
        }

        // ---- ImGui 绘制 ----
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    // ---- 清理 ----
    glDeleteBuffers(1, &mesh.mesh_vbo);
    glDeleteBuffers(1, &mesh.instance_vbo);
    glDeleteVertexArrays(1, &mesh.vao);
    glDeleteProgram(program);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    std::printf("[trail_demo_B3] 退出\n");
    return 0;
}
