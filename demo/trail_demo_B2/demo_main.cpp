// =============================================================================
// 【demo_B TEST ONLY】 第 2 种例子：混合发光拖尾（黄色星星 + 白色圆点）隔离演示程序
// =============================================================================
// 归属与边界：
//   - 这是“自测/演示工具”，不属于正式渲染链路。正式渲染（Billboard、纹理、外发光 Shader、
//     加法混合、GPU 上传）归成员 C 的 TrailRenderer。本程序只是让 B 的数据层能被直观预览。
//   - 数据层用 B 的 StarCircleTrail（src/trail/particle/star_circle_trail.*），它只产出
//     {position,size,color,normalized_age,kind} 的 CPU 粒子数组；不写任何渲染代码。
//   - 本 demo 独立实现渲染：加载 resources/trail/textures 下的 yellow star.png 与
//     white circle.png；核心粒子按纹理着色，外发光采用“按原形状做模糊外扩 + 径向渐隐”的方式，
//     让光晕从粒子原始轮廓向外扩散并自然融入背景，相邻光晕通过加法叠加＋双层柔光熔合。
//   - 不修改任何现有源码；只读取 B 的模块与 deps。
//
// 运行：build\Release\trail_demo_B2.exe             （打开窗口手动观察/拖动参数）
//       build\Release\trail_demo_B2.exe --seconds 3  （自测：跑 3 秒后读回像素判定 PASS/FAIL 并导出截图）
// =============================================================================

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <Eigen/Core>
#include <Eigen/Geometry>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>

#include "trail/particle/star_circle_trail.hpp"

// -----------------------------------------------------------------------------
// 顶点着色器（核心与光晕共用）：点精灵 + 按“世界尺寸/到相机距离”换算像素点径。
// -----------------------------------------------------------------------------
static const char* kParticleVS = R"GLSL(
#version 330 core
layout(location = 0) in vec3  a_position;   // 世界坐标
layout(location = 1) in float a_size;       // 世界尺寸
layout(location = 2) in vec4  a_color;      // RGBA（核心：颜色+A；光晕：浅黄+强度）

uniform mat4  u_view_projection;
uniform float u_point_scale;

out vec4 v_color;

void main()
{
    vec4 clip    = u_view_projection * vec4(a_position, 1.0);
    gl_Position  = clip;
    float dist   = max(clip.w, 1e-4);
    gl_PointSize = clamp(a_size * u_point_scale / dist, 1.0, 512.0);
    v_color      = a_color;
}
)GLSL";

// -----------------------------------------------------------------------------
// 核心片元着色器：直接采样粒子纹理（star/circle），用纹理 alpha 塑形，保留原色（黄星/白圆）。
// 用普通 alpha 混合，避免核心无限叠加过曝。
// -----------------------------------------------------------------------------
static const char* kCoreFS = R"GLSL(
#version 330 core
in vec4 v_color;
uniform sampler2D u_texture;
out vec4 frag_color;

void main()
{
    vec4 tex = texture(u_texture, gl_PointCoord);
    float a  = tex.a * v_color.a;
    if (a <= 0.001) {
        discard;
    }
    frag_color = vec4(v_color.rgb * tex.rgb, a);
}
)GLSL";

// -----------------------------------------------------------------------------
// 光晕片元着色器：让光晕“从原始形状的边缘向外扩散”，并向外平滑渐隐融入背景。
//   1) 以粒子自身纹理的 alpha 作为形状遮罩——星形粒子得到星形光晕、圆点得到圆形光晕，
//      所以光晕不是固定的圆，而是贴合原形状。
//   2) 在若干方向/半径上多次采样该 alpha 并取加权平均（多 tap 模糊），使轮廓向外“晕开”。
//   3) 再乘一个径向衰减 falloff（中心 1、边缘 0，且取平方更柔和），让外缘透明度递增到 0，
//      自然融入背景，而不是出现生硬的圆形边界。
//   4) 配合加法混合（在渲染端设置），多颗光晕叠加处更亮；加“近/远双层”后相邻光晕的柔和
//      尾部在中间相互叠加，形成平滑连接的“熔合圆角”观感。
// -----------------------------------------------------------------------------
static const char* kGlowFS = R"GLSL(
#version 330 core
in vec4 v_color;
uniform sampler2D u_texture;
uniform float     u_blur;      // 模糊采样半径（UV 空间）
out vec4 frag_color;

void main()
{
    // 到中心的归一化半径：中心 0，点精灵边缘 1。
    vec2  d = gl_PointCoord - vec2(0.5);
    float r = length(d) * 2.0;

    // (2) 多方向、多半径的“小半径”模糊采样原形状 alpha：
    //     半径小是为了让星角等特征在向外晕开时仍能保住轮廓，而不是被抹成一个圆。
    float shape = 0.0;
    float wsum  = 0.0;
    const int DIRS = 12;
    for (int ring = 1; ring <= 3; ++ring) {
        float rad = u_blur * (float(ring) / 3.0);          // 由内到外三层小半径
        float w   = 1.0 / float(ring);                     // 内圈权重大，优先保形
        for (int i = 0; i < DIRS; ++i) {
            float ang = 6.2831853 * float(i) / float(DIRS);
            vec2  off = vec2(cos(ang), sin(ang)) * rad;
            shape += texture(u_texture, gl_PointCoord + off).a * w;
            wsum  += w;
        }
    }
    shape /= wsum;

    // 原始形状 alpha 作为“实心底”，让光晕中心更贴合形状。
    float core = texture(u_texture, gl_PointCoord).a;

    // (1) 以“模糊后的形状”为主、原形状为辅：星角得以向外延伸，而不是收成一个圆。
    float intensity = mix(shape, core, 0.35);

    // (3) 径向衰减只在最外缘兜底（避免点精灵方形边界出现硬边）；中段几乎不压，
    //     从而让光晕沿着原始形状的边缘“向外扩散”，外缘再平滑淡出融入背景。
    float falloff = 1.0 - smoothstep(0.72, 1.15, r);

    float alpha = intensity * falloff * v_color.a;

    if (alpha <= 0.001) {
        discard;
    }
    // 光晕颜色统一取顶点色（浅黄），只用纹理 alpha 决定形状，保证“浅黄色半透明光”。
    frag_color = vec4(v_color.rgb, alpha);
}
)GLSL";

// -----------------------------------------------------------------------------
// 物体（立方体）着色器：简单方向光（Lambert），便于观察光晕落上去的提亮。
// -----------------------------------------------------------------------------
static const char* kObjectVS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;

uniform mat4 u_model;
uniform mat4 u_view_projection;

out vec3 v_normal;

void main()
{
    v_normal    = mat3(u_model) * a_normal;
    gl_Position = u_view_projection * u_model * vec4(a_position, 1.0);
}
)GLSL";

static const char* kObjectFS = R"GLSL(
#version 330 core
in vec3 v_normal;
uniform vec3 u_color;
uniform vec3 u_light_dir;
out vec4 frag_color;

void main()
{
    vec3  n   = normalize(v_normal);
    float dif = max(dot(n, normalize(u_light_dir)), 0.0);
    vec3  col = u_color * (0.22 + 0.78 * dif);
    frag_color = vec4(col, 1.0);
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
        std::fprintf(stderr, "[trail_demo_B2] %s 着色器编译失败:\n%s\n", label, log);
    }
    return shader;
}

// 链接一个完整着色器程序。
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
        std::fprintf(stderr, "[trail_demo_B2] %s 程序链接失败:\n%s\n", label, log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

// 透视投影矩阵（列主序）。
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

// 观察矩阵（右手系 look-at）。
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

// 加载单张 PNG 为 GL 纹理；失败返回 0。
static GLuint load_texture(const char* path, int* out_w, int* out_h)
{
    int            w = 0, h = 0, channels = 0;
    unsigned char* data = stbi_load(path, &w, &h, &channels, 4);
    if (data == nullptr) {
        return 0;
    }
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(data);
    if (out_w != nullptr) {
        *out_w = w;
    }
    if (out_h != nullptr) {
        *out_h = h;
    }
    return tex;
}

// 依次尝试多个相对路径加载纹理（兼容从 build/ 或 build/Release/ 等不同工作目录运行）。
static GLuint load_texture_any(const std::vector<std::string>& candidates, const char* label)
{
    for (const std::string& path : candidates) {
        int    w = 0, h = 0;
        GLuint tex = load_texture(path.c_str(), &w, &h);
        if (tex != 0) {
            std::printf("[trail_demo_B2] 已加载纹理 %s (%dx%d) <- %s\n", label, w, h, path.c_str());
            return tex;
        }
    }
    std::fprintf(stderr, "[trail_demo_B2] 纹理加载失败: %s\n", label);
    return 0;
}

// 立方体渲染资源（位置 + 法线，交错存储）。
struct CubeResources
{
    GLuint  vao         = 0;
    GLuint  vbo         = 0;
    GLuint  ebo         = 0;
    GLsizei index_count = 0;
};

// 构建一个边长 2*half 的立方体（每个面 4 顶点各自独立法线，保证硬边光照）。
static CubeResources build_cube(float half)
{
    const float h = half;
    const float vertices[] = {
        // +X
        h, -h, -h,  1, 0, 0,   h, -h, h,  1, 0, 0,   h, h, h,  1, 0, 0,   h, h, -h,  1, 0, 0,
        // -X
        -h, -h, h, -1, 0, 0,  -h, -h, -h, -1, 0, 0,  -h, h, -h, -1, 0, 0,  -h, h, h, -1, 0, 0,
        // +Y
        -h, h, -h,  0, 1, 0,   h, h, -h,  0, 1, 0,   h, h, h,  0, 1, 0,  -h, h, h,  0, 1, 0,
        // -Y
        -h, -h, h,  0, -1, 0,  h, -h, h,  0, -1, 0,  h, -h, -h, 0, -1, 0, -h, -h, -h, 0, -1, 0,
        // +Z
        -h, -h, h,  0, 0, 1,  -h, h, h,   0, 0, 1,   h, h, h,   0, 0, 1,  h, -h, h,  0, 0, 1,
        // -Z
        -h, h, -h,  0, 0, -1,  h, h, -h,  0, 0, -1,  h, -h, -h, 0, 0, -1, -h, -h, -h, 0, 0, -1,
    };
    unsigned int indices[36];
    for (unsigned int face = 0; face < 6; ++face) {
        const unsigned int base = face * 4;
        const unsigned int o    = face * 6;
        indices[o + 0] = base + 0; indices[o + 1] = base + 1; indices[o + 2] = base + 2;
        indices[o + 3] = base + 0; indices[o + 4] = base + 2; indices[o + 5] = base + 3;
    }

    CubeResources cube;
    glGenVertexArrays(1, &cube.vao);
    glGenBuffers(1, &cube.vbo);
    glGenBuffers(1, &cube.ebo);
    glBindVertexArray(cube.vao);

    glBindBuffer(GL_ARRAY_BUFFER, cube.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cube.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    const GLsizei stride = 6 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    cube.index_count = 36;
    return cube;
}

// 顶点数据是 8 个 float：position(3)+size(1)+color(4)。用于向缓冲追加一个点精灵顶点。
static void push_vertex(std::vector<float>& out, const Eigen::Vector3f& pos, float size,
                        float r, float g, float b, float a)
{
    out.push_back(pos.x()); out.push_back(pos.y()); out.push_back(pos.z()); out.push_back(size);
    out.push_back(r);       out.push_back(g);       out.push_back(b);       out.push_back(a);
}

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    // --seconds N：自测模式，跑 N 秒后读回像素判定是否真的画出了发光粒子，然后自动退出。
    float auto_exit_seconds = -1.0f;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--seconds") == 0) {
            auto_exit_seconds = static_cast<float>(std::atof(argv[i + 1]));
        }
    }
    const bool selftest = auto_exit_seconds > 0.0f;

    std::printf("[trail_demo_B2] 混合发光拖尾（星星+圆点）演示启动【demo_B TEST ONLY】\n");

    // ---- 窗口与 GL 上下文 ----
    if (glfwInit() == GLFW_FALSE) {
        std::fprintf(stderr, "[trail_demo_B2] GLFW 初始化失败\n");
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(
        1180, 760, "trail_demo_B2 - 混合发光拖尾 (B) 【demo_B TEST ONLY】", nullptr, nullptr);
    if (window == nullptr) {
        std::fprintf(stderr, "[trail_demo_B2] 窗口创建失败（可能不支持 OpenGL 3.3）\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    if (gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) == 0) {
        std::fprintf(stderr, "[trail_demo_B2] glad 加载 OpenGL 失败\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    std::printf("[trail_demo_B2] OpenGL: %s\n", (const char*)glGetString(GL_VERSION));

    // ---- ImGui ----
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // ---- 纹理：黄色星星 / 白色圆点 ----
    const std::vector<std::string> star_paths = {
        "resources/trail/textures/yellow star.png",
        "../resources/trail/textures/yellow star.png",
        "../../resources/trail/textures/yellow star.png",
    };
    const std::vector<std::string> circle_paths = {
        "resources/trail/textures/white circle.png",
        "../resources/trail/textures/white circle.png",
        "../../resources/trail/textures/white circle.png",
    };
    GLuint star_tex   = load_texture_any(star_paths, "yellow star");
    GLuint circle_tex = load_texture_any(circle_paths, "white circle");

    // ---- 着色器程序：核心（原色）与光晕（形状外扩 + 渐隐）+ 物体 ----
    GLuint core_program = link_program(kParticleVS, kCoreFS, "core");
    GLint  c_vp_loc     = glGetUniformLocation(core_program, "u_view_projection");
    GLint  c_scale_loc  = glGetUniformLocation(core_program, "u_point_scale");
    GLint  c_tex_loc    = glGetUniformLocation(core_program, "u_texture");

    GLuint glow_program = link_program(kParticleVS, kGlowFS, "glow");
    GLint  g_vp_loc     = glGetUniformLocation(glow_program, "u_view_projection");
    GLint  g_scale_loc  = glGetUniformLocation(glow_program, "u_point_scale");
    GLint  g_tex_loc    = glGetUniformLocation(glow_program, "u_texture");
    GLint  g_blur_loc   = glGetUniformLocation(glow_program, "u_blur");

    GLuint object_program = link_program(kObjectVS, kObjectFS, "object");
    GLint  o_model_loc    = glGetUniformLocation(object_program, "u_model");
    GLint  o_vp_loc       = glGetUniformLocation(object_program, "u_view_projection");
    GLint  o_color_loc    = glGetUniformLocation(object_program, "u_color");
    GLint  o_light_loc    = glGetUniformLocation(object_program, "u_light_dir");

    CubeResources cube = build_cube(0.6f);

    // ---- 粒子点精灵 VAO/VBO（每帧重建数据）----
    GLuint particle_vao = 0;
    GLuint particle_vbo = 0;
    glGenVertexArrays(1, &particle_vao);
    glGenBuffers(1, &particle_vbo);
    glBindVertexArray(particle_vao);
    glBindBuffer(GL_ARRAY_BUFFER, particle_vbo);
    const GLsizei p_stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, p_stride, (void*)(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, p_stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, p_stride, (void*)(4 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    // ---- 数据层：B 的 StarCircleTrail ----
    StarCircleConfig config;
    StarCircleTrail  particles(config);

    // 相机（固定斜俯视，覆盖半径 3 的圆环轨迹）。
    const Eigen::Vector3f camera_eye(0.0f, 4.6f, 12.5f);
    const Eigen::Vector3f camera_target(0.0f, 1.6f, 0.0f);
    const Eigen::Vector3f camera_up(0.0f, 1.0f, 0.0f);
    const float           fov = 45.0f * 3.14159265358979323846f / 180.0f;

    // 光晕渲染参数（可在面板调）。u_blur 为 UV 空间的模糊半径；近/远两层不同强度/尺寸。
    float glow_blur       = 0.09f;  // 模糊采样半径（UV，小半径用于保形外扩）
    float glow_near_mul   = 1.8f;   // 近层光晕点径倍率（相对核心尺寸）
    float glow_near_alpha = 0.22f;  // 近层光晕强度
    float glow_far_mul    = 2.6f;   // 远层光晕点径倍率（更大更淡，帮助相邻光晕熔合）
    float glow_far_alpha  = 0.055f; // 远层光晕强度
    const Eigen::Vector3f glow_color(1.0f, 0.95f, 0.62f); // 浅黄

    // 发射点（=立方体）做水平圆周运动，拖尾随之画成一圈光环。
    const float orbit_radius = 3.0f;
    const float orbit_speed  = 0.7f;
    const float orbit_base_y = 1.6f;
    float       orbit_angle  = 0.0f;
    auto emitter_position = [&]() {
        return Eigen::Vector3f(
            orbit_radius * std::cos(orbit_angle),
            orbit_base_y + 0.5f * std::sin(2.0f * orbit_angle),
            orbit_radius * std::sin(orbit_angle));
    };
    auto reset_motion = [&]() { orbit_angle = 0.0f; };

    bool emitting = true;
    bool paused   = false;

    // 每帧重建的顶点缓冲：核心（按纹理分 star/circle）与光晕（近/远双层，按纹理分）。
    std::vector<float> star_core_v, circle_core_v, star_glow_v, circle_glow_v, combined_v;
    combined_v.reserve(config.max_particles * 8 * 6);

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

        ImGui::Begin("混合发光拖尾参数 (B) 【demo_B TEST ONLY】");
        ImGui::Checkbox("发射 emitting", &emitting);
        ImGui::Checkbox("暂停 pause", &paused);

        bool dirty = false;
        if (ImGui::SliderFloat("星星速率", &config.star_emit_rate, 0.0f, 120.0f)) dirty = true;
        if (ImGui::SliderFloat("圆点速率", &config.circle_emit_rate, 0.0f, 120.0f)) dirty = true;
        if (ImGui::SliderFloat("星星尺寸下限", &config.star_size_min, 0.05f, 1.2f)) dirty = true;
        if (ImGui::SliderFloat("星星尺寸上限", &config.star_size_max, 0.05f, 1.5f)) dirty = true;
        if (ImGui::SliderFloat("圆点尺寸上限", &config.circle_size_max, 0.01f, 0.3f)) dirty = true;
        if (ImGui::SliderFloat("圆点透明度下限", &config.circle_alpha_min, 0.0f, 1.0f)) dirty = true;
        if (ImGui::SliderFloat("圆点透明度上限", &config.circle_alpha_max, 0.0f, 1.0f)) dirty = true;
        if (dirty) {
            particles.set_config(config);
            config = particles.get_config();
        }
        ImGui::Separator();
        ImGui::Text("光晕 glow");
        ImGui::SliderFloat("模糊半径 blur", &glow_blur, 0.05f, 0.5f);
        ImGui::SliderFloat("近层强度", &glow_near_alpha, 0.0f, 1.0f);
        ImGui::SliderFloat("远层强度", &glow_far_alpha, 0.0f, 0.1f);
        if (ImGui::Button("重置 (reset_motion + particles.clear)")) {
            reset_motion();
            particles.clear();
        }
        ImGui::Separator();
        ImGui::Text("存活粒子: %zu", particles.get_particles().size());
        ImGui::Text("纹理: star=%s circle=%s", star_tex ? "OK" : "缺失", circle_tex ? "OK" : "缺失");
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::End();

        // ---- 推进发射点（圆周）与粒子 ----
        if (dt > 0.0f) {
            orbit_angle += orbit_speed * dt;
        }
        const Eigen::Vector3f emitter_pos = emitter_position();

        TrailUpdateContext context;
        context.dt               = dt;
        context.emitter_position = emitter_pos;
        context.camera_position  = camera_eye;
        context.emitting         = emitting;
        particles.update(context);

        // ---- 组装顶点 ----
        star_core_v.clear();
        circle_core_v.clear();
        star_glow_v.clear();
        circle_glow_v.clear();
        std::size_t star_n = 0, circle_n = 0;
        for (const GlowParticleInstance& p : particles.get_particles()) {
            const float a = p.color.w(); // 已含“随机基础透明度 × 生命淡出”
            if (p.kind == SpriteKind::Star) {
                // 核心：原色（黄星），尺寸=粒子尺寸。
                push_vertex(star_core_v, p.position, p.size,
                            p.color.x(), p.color.y(), p.color.z(), a);
                // 光晕近层 + 远层：浅黄，形状靠纹理 alpha（star 纹理），外层更大更淡。
                push_vertex(star_glow_v, p.position, p.size * glow_near_mul,
                            glow_color.x(), glow_color.y(), glow_color.z(), glow_near_alpha * a);
                push_vertex(star_glow_v, p.position, p.size * glow_far_mul,
                            glow_color.x(), glow_color.y(), glow_color.z(), glow_far_alpha * a);
                ++star_n;
            } else {
                push_vertex(circle_core_v, p.position, p.size,
                            p.color.x(), p.color.y(), p.color.z(), a);
                push_vertex(circle_glow_v, p.position, p.size * glow_near_mul,
                            glow_color.x(), glow_color.y(), glow_color.z(), glow_near_alpha * a);
                push_vertex(circle_glow_v, p.position, p.size * glow_far_mul,
                            glow_color.x(), glow_color.y(), glow_color.z(), glow_far_alpha * a);
                ++circle_n;
            }
        }

        // 缓冲分段顺序：星核心 / 圆核心 / 星光晕 / 圆光晕。
        const GLint star_core_n   = static_cast<GLint>(star_n);
        const GLint circle_core_n = static_cast<GLint>(circle_n);
        const GLint star_glow_n   = static_cast<GLint>(star_glow_v.size() / 8);
        const GLint circle_glow_n = static_cast<GLint>(circle_glow_v.size() / 8);
        const GLint off_circle_core = star_core_n;
        const GLint off_star_glow   = off_circle_core + circle_core_n;
        const GLint off_circle_glow = off_star_glow + star_glow_n;

        combined_v.clear();
        combined_v.insert(combined_v.end(), star_core_v.begin(), star_core_v.end());
        combined_v.insert(combined_v.end(), circle_core_v.begin(), circle_core_v.end());
        combined_v.insert(combined_v.end(), star_glow_v.begin(), star_glow_v.end());
        combined_v.insert(combined_v.end(), circle_glow_v.begin(), circle_glow_v.end());
        glBindBuffer(GL_ARRAY_BUFFER, particle_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(combined_v.size() * sizeof(float)),
                     combined_v.data(), GL_DYNAMIC_DRAW);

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
        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const float           aspect = static_cast<float>(fb_w) / static_cast<float>(fb_h);
        const Eigen::Matrix4f view   = make_look_at(camera_eye, camera_target, camera_up);
        const Eigen::Matrix4f proj   = make_perspective(fov, aspect, 0.1f, 200.0f);
        const Eigen::Matrix4f vp     = proj * view;
        const float           point_scale =
            static_cast<float>(fb_h) / (2.0f * std::tan(fov * 0.5f));

        // 1) 立方体（不透明，写深度），作为被光晕照亮的物体。
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUseProgram(object_program);
        Eigen::Matrix4f model = Eigen::Matrix4f::Identity();
        const Eigen::AngleAxisf spin(orbit_angle * 1.5f, Eigen::Vector3f::UnitY());
        model.block<3, 3>(0, 0) = spin.toRotationMatrix();
        model.block<3, 1>(0, 3) = emitter_pos;
        glUniformMatrix4fv(o_vp_loc, 1, GL_FALSE, vp.data());
        glUniformMatrix4fv(o_model_loc, 1, GL_FALSE, model.data());
        glUniform3f(o_color_loc, 0.20f, 0.22f, 0.30f);
        glUniform3f(o_light_loc, 0.4f, 0.9f, 0.6f);
        glBindVertexArray(cube.vao);
        glDrawElements(GL_TRIANGLES, cube.index_count, GL_UNSIGNED_INT, (void*)0);
        glBindVertexArray(0);

        // 2) 粒子核心：普通 alpha 混合，保留黄星/白圆原色，不过曝。
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(core_program);
        glUniformMatrix4fv(c_vp_loc, 1, GL_FALSE, vp.data());
        glUniform1f(c_scale_loc, point_scale);
        glUniform1i(c_tex_loc, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(particle_vao);
        if (star_core_n > 0) {
            glBindTexture(GL_TEXTURE_2D, star_tex);
            glDrawArrays(GL_POINTS, 0, star_core_n);
        }
        if (circle_core_n > 0) {
            glBindTexture(GL_TEXTURE_2D, circle_tex);
            glDrawArrays(GL_POINTS, off_circle_core, circle_core_n);
        }

        // 3) 粒子光晕：按原形状模糊外扩 + 径向渐隐，加法混合（交叠更亮、可熔合、可照亮物体）。
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glUseProgram(glow_program);
        glUniformMatrix4fv(g_vp_loc, 1, GL_FALSE, vp.data());
        glUniform1f(g_scale_loc, point_scale);
        glUniform1i(g_tex_loc, 0);
        glUniform1f(g_blur_loc, glow_blur);
        if (star_glow_n > 0) {
            glBindTexture(GL_TEXTURE_2D, star_tex);      // 星形光晕用星星纹理做形状
            glDrawArrays(GL_POINTS, off_star_glow, star_glow_n);
        }
        if (circle_glow_n > 0) {
            glBindTexture(GL_TEXTURE_2D, circle_tex);    // 圆形光晕用圆点纹理做形状
            glDrawArrays(GL_POINTS, off_circle_glow, circle_glow_n);
        }
        glBindVertexArray(0);

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);

        // ---- 自测：达到指定时长后读回像素判定 ----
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
                if (pixels[i + 0] + pixels[i + 1] + pixels[i + 2] > 200) {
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
                if (stbi_write_png("trail_demo_B2_shot.png", fb_w, fb_h, 4, flipped.data(),
                                   row_bytes) != 0) {
                    std::printf("[trail_demo_B2][selftest] 截图已保存: trail_demo_B2_shot.png\n");
                }
            }
            std::printf(
                "[trail_demo_B2][selftest] 运行 %.1fs, 帧数=%ld, 峰值存活=%zu, 星=%zu 圆=%zu, "
                "亮像素=%zu\n",
                auto_exit_seconds, frame_count, max_alive, star_n, circle_n, lit);
            const bool pass = (lit > 300) && (star_n > 0) && (circle_n > 0)
                           && (star_tex != 0) && (circle_tex != 0);
            std::printf("[trail_demo_B2][selftest] 结果: %s\n", pass ? "PASS" : "FAIL");
            break;
        }

        // ---- ImGui 绘制 ----
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    // ---- 清理 ----
    glDeleteBuffers(1, &particle_vbo);
    glDeleteVertexArrays(1, &particle_vao);
    glDeleteBuffers(1, &cube.vbo);
    glDeleteBuffers(1, &cube.ebo);
    glDeleteVertexArrays(1, &cube.vao);
    glDeleteProgram(core_program);
    glDeleteProgram(glow_program);
    glDeleteProgram(object_program);
    if (star_tex != 0) {
        glDeleteTextures(1, &star_tex);
    }
    if (circle_tex != 0) {
        glDeleteTextures(1, &circle_tex);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    std::printf("[trail_demo_B2] 退出\n");
    return 0;
}
