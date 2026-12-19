#pragma once

#include <cstddef>

#include <Eigen/Core>

/*!
 * \ingroup utils
 * \file utils/rendering.hpp
 * \~chinese
 * \brief 这个文件定义了一些和渲染（离线渲染或场景预览）相关的常量、枚举等。
 */

// MSVC defines the macro RGB, undefine it.
#ifdef _WIN32
    #undef RGB
#endif
/*!
 * \ingroup utils
 * \~chinese
 * 将整数形式的颜色转换成浮点数，便于传入 Eigen::Vector3f 的构造函数。
 */
#define RGB_COLOR(r, g, b) (float)r / 255.0f, (float)g / 255.0f, (float)b / 255.0f

///@{
/*!
 * \ingroup utils
 * \~chinese
 * 预览场景时，GLSL shader 中各输入变量的位置。相应的变量定义参考 resources/shaders
 * 中的 shader 代码。
 */
constexpr unsigned int vertex_position_location = 0;
constexpr unsigned int vertex_normal_location   = 1;
///@}

/*!
 * \~chinese
 * 预览场景时用 OpenGL 绘制的点大小。
 */
constexpr float point_size = 8.0f;
/*!
 * \~chinese
 * 预览场景时用 OpenGL 绘制的线宽。
 */
constexpr float line_width = 2.0f;

/*! \~chinese 默认线框颜色（黄色）。 */
const Eigen::Vector3f default_wireframe_color(RGB_COLOR(255, 194, 75));
/*! \~chinese 默认面片颜色（中灰色）。 */
const Eigen::Vector3f default_face_color(RGB_COLOR(255, 255, 255));
/*! \~chinese 高亮线框颜色（浅蓝色）。 */
const Eigen::Vector3f highlight_wireframe_color(RGB_COLOR(115, 206, 244));
/*! \~chinese 高亮面片颜色（浅蓝色）。 */
const Eigen::Vector3f highlight_face_color(RGB_COLOR(115, 206, 244));

/*!
 * \~chinese
 * 预览场景时使用的渲染模式，与 Dandelion 的工作模式一一对应。
 */
enum class WorkingMode
{
    LAYOUT,
    MODEL,
    RENDER,
    SIMULATE
};

/*!
 * \~chinese
 * \brief 允许拾取物体的模式。
 *
 * 这个常量数组指定允许拾取物体（直接在屏幕上点击选取物体）的工作模式，
 * 当前为布局模式（用于操纵物体）和物理模拟模式（用于修改物理属性）。
 */
constexpr WorkingMode picking_enabled_modes[] = {
    WorkingMode::LAYOUT, WorkingMode::MODEL, WorkingMode::SIMULATE
};

/*!
 * \~chinese
 * \brief 判断指定模式是否允许拾取物体。
 *
 * \param mode 表示当前的工作模式。
 */
inline bool check_picking_enabled(WorkingMode mode)
{
    for (auto enabled_mode: picking_enabled_modes) {
        if (mode == enabled_mode) {
            return true;
        }
    }
    return false;
}

/*!
 * \~chinese
 * \brief 拖尾渲染的显示模式，用于单独观察条带或粒子效果。
 */
enum class TrailDisplayMode
{
    RibbonOnly,
    ParticleOnly,
    Combined
};

enum class TrailVisualStyle
{
    Energy,
    Fire,
    Natural, // 白色柔边 Billboard 使用原始粒子颜色，不经过 Energy / Fire 映射。
    /*! \~chinese Silk Ribbon 专用轻量柔光丝带材质（不作为普通粒子效果）。 */
    Silk,
    /*! \~chinese Star & Glow 展示发射体专用：暖金白径向光点（不作为 GUI 可选风格）。 */
    StarGlowEmitter
};

enum class ParticleRepresentation
{
    Billboard,
    GlowSprite
};

/*! \~chinese C 侧拖尾渲染参数；默认值与原有渲染效果一致。 */
struct TrailRenderingParameters
{
    float ribbon_opacity = 1.0f;
    float ribbon_flow_speed = 0.15f;
    float particle_size_scale = 1.0f;
    float particle_opacity = 1.0f;
    float glow_near_intensity = 0.12f;
    float glow_far_intensity = 0.035f;
    float cube_light_intensity = 0.8f;
    float smoke_detail = 0.0f; // 0 = original soft disc, 1 = layered smoke.
    float cube_material = 0.0f; // 0 = original Lambert, 1 = silver-blue highlights.
    float stardust_blend = 0.0f; // Hybrid only: pale energy core and young star tint.
};

/*!
 * \~chinese
 * \brief 当前 RibbonTrail 的真实几何统计（由渲染器每帧写入，供 GUI 只读显示）。
 */
struct TrailGeometryStats
{
    std::size_t raw_samples = 0;
    std::size_t centerline_points = 0;
    std::size_t vertices = 0;
    std::size_t triangles = 0;
};

/*!
 * \~chinese
 * \brief 辅助调试的 GUI 选项。
 */
struct DebugOptions
{
    /*! \~chinese 显示进行拾取时生成的虚拟光线。 */
    bool show_picking_ray = false;
    /*! \~chinese 显示所有物体的 BVH 结构。 */
    bool show_BVH = false;
    /*! \~chinese 拖尾渲染的显示模式，默认同时显示。 */
    TrailDisplayMode trail_display = TrailDisplayMode::Combined;
    TrailVisualStyle trail_visual_style = TrailVisualStyle::Energy;
    ParticleRepresentation particle_representation = ParticleRepresentation::Billboard;
    bool trail_show_ribbon = true;
    bool trail_show_particles = true;
    bool trail_show_emitter = true;
    /*! \~chinese Simulate 视口模式：false = Workspace，true = Showcase。独立于展示预设。 */
    bool trail_viewport_showcase = false;
    /*! \~chinese Workspace 视口中分别控制地面网格与坐标轴显示。 */
    bool trail_show_grid = true;
    bool trail_show_axes = true;
    bool trail_emitting = true;
    /*! \~chinese Ribbon Geometry Debug 图层（默认全部关闭）。 */
    bool trail_geometry_wireframe = false;
    bool trail_geometry_sample_points = false;
    bool trail_geometry_centerline = false;
    /*! \~chinese 当前 RibbonTrail 的真实几何统计（只读显示，由渲染器更新）。 */
    TrailGeometryStats trail_geometry_stats;
    /*! \~chinese 拖尾渲染参数，由 Simulate 页实时编辑。 */
    TrailRenderingParameters trail_rendering;
};
