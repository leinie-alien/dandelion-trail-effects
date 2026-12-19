# Trail Effects — 公共接口规范（INTERFACE）

> 公共数据结构位于 `src/trail/common/`，**由 C 维护**。A / B 只读不改。
> 本文档是接口的权威说明；代码与文档冲突时，以代码为准并向 C 反馈。
>
> 本文档同时给出了**三类代码接口的完整定义**（RibbonTrail / ParticleTrail / TrailRenderer）、
> **数据约定**、**每帧调用流程**与**最小使用示例**。目标：A、B 读完即可独立开始编码，
> 最终由 C 集成。

---

## 一、公共数据结构

### 1. `TrailUpdateContext`（`common/trail_update_context.hpp`）

每帧由 motion 模块（或 C 的集成代码）构造，传给 A / B 的算法：

| 字段 | 类型 | 含义 | 单位 / 约定 |
|---|---|---|---|
| `dt` | `float` | 距上一帧时长 | 秒 |
| `emitter_position` | `Eigen::Vector3f` | 当前发射点位置 | 世界坐标系 |
| `camera_position` | `Eigen::Vector3f` | 当前相机位置 | 世界坐标系 |
| `emitting` | `bool` | 是否发射中 | `false` 时停止新增样本/粒子，已有数据继续衰减 |

### 2. `RibbonMeshData`（`common/ribbon_mesh_data.hpp`）

条带拖尾的 CPU 端网格数据，由 **A** 每帧填充，**C** 上传 GPU：

| 字段 | 类型 | 含义 | GPU 上传方式 |
|---|---|---|---|
| `positions` | `std::vector<Eigen::Vector3f>` | 顶点位置（世界坐标） | `GL::ArrayBuffer<float, 3>` |
| `uvs` | `std::vector<Eigen::Vector2f>` | 顶点纹理坐标 | `GL::ArrayBuffer<float, 2>` |
| `colors` | `std::vector<Eigen::Vector4f>` | 顶点颜色 RGBA，A 通道用于渐隐 | `GL::ArrayBuffer<float, 4>` |
| `indices` | `std::vector<unsigned int>` | 三角形索引 | `GL::ElementArrayBuffer<3>`（GL_UNSIGNED_INT） |

> **GPU 上传说明**：`GL::ArrayBuffer<T, size>` 的 `T` 必须是**基本数据类型**
> （参考 `src/platform/gl.hpp` 与 `GL::DrawableMesh` 的 `ArrayBuffer<float, N>` 用法）。
> CPU 端字段使用 `Eigen::Vector2f / Vector3f / Vector4f`；**C 在上传 GPU 前需把顶点属性
> 展平为 `float` 数组**（`GL::ArrayBuffer<float, N>`），索引保持 `GL::ElementArrayBuffer<3>`。

**不变量（A 保证，C 依赖）**：
- `positions` / `uvs` / `colors` 三个数组长度必须一致。
- `indices` 的每个值必须 `< positions.size()`。
- `indices.size()` 必须是 3 的倍数（按 `GL_TRIANGLES` 绘制）。
- 允许为空（无样本时各数组为空），C 必须跳过空数据的绘制。

### 3. `ParticleInstanceData`（`common/particle_instance_data.hpp`）

单个粒子的实例数据，由 **B** 每帧产生一个数组，**C** 上传 GPU：

| 字段 | 类型 | 含义 | 单位 / 约定 |
|---|---|---|---|
| `position` | `Eigen::Vector3f` | 粒子位置 | 世界坐标系 |
| `size` | `float` | 粒子在世界空间中的边长 | 世界空间单位；C 用它生成面向相机的 Billboard 四边形 |
| `color` | `Eigen::Vector4f` | 粒子颜色 RGBA | 各通道 [0, 1]，A 通道用于渐隐 |
| `normalized_age` | `float` | 归一化年龄 | 0 = 刚生成，1 = 寿命结束 |

**约定（B 保证）**：
- `normalized_age` 由 B 单调推进到 1；达到 1 的粒子由 B 移除。
- 无存活粒子时返回空数组，C 必须跳过空数据。
- **渲染方案（第一版）为 Billboard 四边形**：C 用相机 `right/up` 方向为每个粒子生成
  一个面向相机的四边形（两个三角形），并负责 UV、纹理、Shader 与透明度。**B 只提供
  `position / size / color / normalized_age`，不负责朝向计算。**

---

## 二、类接口定义

### 1. `RibbonTrail`（A 实现，`src/trail/ribbon/ribbon_trail.hpp`）

```cpp
#pragma once
#include "../common/trail_update_context.hpp"
#include "../common/ribbon_mesh_data.hpp"

class RibbonTrail
{
public:
    RibbonTrail();                                      // 条带配置（寿命、宽度、顶点上限等）由 A 在构造/内部定义
    void update(const TrailUpdateContext& context);     // 每帧推进
    const RibbonMeshData& get_mesh_data() const;        // 返回当前帧网格（供 C 渲染）
    void clear();                                       // 清空全部状态（样本历史 + 网格）
};
```

**各函数契约**：
- `update(context)`：
  - 输入：`dt`（秒）、`emitter_position`（世界坐标）、`camera_position`、`emitting`。
  - 行为：`emitting == true` 时记录当前发射点为新样本；否则不记录。用 `dt` 推进已有样本年龄，
    剔除超过寿命/顶点上限的样本，重建 `RibbonMeshData`（positions / uvs / colors / indices）。
  - 输出：更新内部网格，稍后由 `get_mesh_data` 暴露。
- `get_mesh_data()`：返回最近一次 `update` 产生的网格的 **const 引用**（下一次 `update`/`clear` 前有效）。
  无样本时返回空网格。
- `clear()`：清空样本历史与网格。用于场景清空/重置。

**内部应维护**（A 自定，不必暴露）：样本历史（位置 + 年龄）、当前 `RibbonMeshData`、条带配置。

### 2. `ParticleTrail`（B 实现，`src/trail/particle/particle_trail.hpp`）

```cpp
#pragma once
#include <vector>
#include "../common/trail_update_context.hpp"
#include "../common/particle_instance_data.hpp"

class ParticleTrail
{
public:
    ParticleTrail();                                                        // 粒子配置（发射速率、寿命、数量上限等）由 B 内部定义
    void update(const TrailUpdateContext& context);                          // 每帧推进
    const std::vector<ParticleInstanceData>& get_particles() const;         // 返回当前存活粒子
    void clear();                                                            // 清空所有粒子
};
```

**各函数契约**：
- `update(context)`：
  - 输入：同 `RibbonTrail::update`。
  - 行为：`emitting == true` 时按 B 内部发射速率从 `emitter_position` 生成新粒子；
    `emitting == false` 时只更新已有粒子、不生成。每个存活粒子按 B 内部物理推进位置、
    用 `dt` 推进年龄，更新 `normalized_age` / `color`；`update` 结束时移除 `normalized_age >= 1`
    的死亡粒子。
  - 输出：更新内部存活粒子数组。
- `get_particles()`：返回当前存活粒子数组的 **const 引用**（下一次 `update`/`clear` 前有效）。
  无存活粒子时返回空数组。
- `clear()`：清空所有粒子。

**内部状态**：B 的粒子容器（位置/速度/内部年龄/寿命/发射计时等）为**私有状态**，
**不允许 C 直接访问**。C 只能通过 `get_particles()` 拿到渲染所需的数据。

### 3. `TrailRenderer`（C 实现，`src/trail/effects/trail_renderer.hpp`）

```cpp
#pragma once
#include <vector>
#include <Eigen/Core>
#include "../common/ribbon_mesh_data.hpp"
#include "../common/particle_instance_data.hpp"

class TrailRenderer
{
public:
    void initialize();                                                    // GL 上下文就绪后调用一次
    void render_ribbon(const RibbonMeshData& data,
                       const Eigen::Matrix4f& view_projection);           // 条带：GL_TRIANGLES
    void render_particles(const std::vector<ParticleInstanceData>& particles,
                          const Eigen::Matrix4f& view_projection,
                          const Eigen::Vector3f& camera_right,
                          const Eigen::Vector3f& camera_up);              // 粒子：Billboard 四边形（两个三角形/粒子）
    void shutdown();                                                      // 窗口销毁前调用
};
```

**各函数契约**：
- `initialize()`：创建拖尾 Shader、VAO/VBO/EBO。GL 上下文初始化后调用一次
  （参考 `PreviewRenderer::compile_shaders()` 的时机，`src/render/preview_renderer.cpp:32`）。
- `render_ribbon(data, view_projection)`：把 CPU `RibbonMeshData` 上传 GPU（复用
  `GL::ArrayBuffer` / `GL::ElementArrayBuffer`，见 `src/platform/gl.hpp`），按
  `GL_TRIANGLES` + `GL_UNSIGNED_INT` 绘制。`view_projection` 为 `Matrix4f`，与 Dandelion
  每帧 uniform 约定一致（`preview_renderer.cpp:76`）。**空数据直接返回**。
- `render_particles(particles, view_projection, camera_right, camera_up)`：把存活粒子数组渲染为
  **面向相机的 Billboard 四边形**——每个粒子用 `camera_right / camera_up` 构造两个三角形，
  C 负责 UV、纹理、Shader 与透明度。`camera_right / camera_up` 由调用方从相机 view 矩阵的
  行向量取得（`view.block<1,3>(0,0).transpose()` 为 right，`view.block<1,3>(1,0).transpose()` 为 up）。**空数据直接返回**。
- `shutdown()`：释放 Shader 与 GL 缓冲。在 `glfwDestroyWindow` 之前调用
  （参考 `PreviewRenderer::delete_shaders()` / `delete_drawable_resources()`）。

---

## 三、数据约定

1. **坐标**：所有位置统一使用**世界坐标系**。
2. **时间**：`dt` 单位是**秒**。
3. **RGBA**：`colors` / `color` 各通道取值 **[0, 1]**（0 最小、1 最大），A 通道用于透明度渐隐
   （1 = 不透明，0 = 全透明）。
4. **`normalized_age`**：范围 **[0, 1]**，0 = 刚生成，1 = 寿命结束。
5. **粒子内部状态**：粒子的内部年龄、寿命、速度等由 **B 自行维护**，不外泄。
6. **A 的顶点属性数组长度**：`positions` / `uvs` / `colors` 长度必须一致。
7. **A 的索引合法性**：`indices` 每个值必须 `< positions.size()`。
8. **A 的索引数量**：`indices.size()` 必须是 3 的倍数。
9. **空数据**：A、B 都必须支持空数据（无样本/无存活粒子），C 必须跳过空绘制。
10. **`emitting = false`**：只停止新数据生成，**不立即销毁已有拖尾**（已有数据继续衰减至消亡）。
11. **每帧调用顺序**：先**更新**（A/B 的 `update`），后**渲染**（C 的 `render_*`）；见下节。

---

## 四、每帧调用流程

```
1. motion（或 C 的集成代码）构造 TrailUpdateContext ctx：
     ctx.dt               = 距上一帧时长（秒）
     ctx.emitter_position = 发射点世界坐标
     ctx.camera_position  = 当前相机位置
     ctx.emitting         = 是否发射中
2. 更新阶段：
     ribbon.update(ctx);            // A 的条带
     particles.update(ctx);         // B 的粒子
3. 渲染阶段（C）：
     const Eigen::Matrix4f vp =
         scene.main_camera.projection() * scene.main_camera.view();
     const Eigen::Matrix4f view    = scene.main_camera.view();
     const Eigen::Vector3f cam_rgt = view.block<1, 3>(0, 0).transpose();   // 相机 right
     const Eigen::Vector3f cam_up  = view.block<1, 3>(1, 0).transpose();   // 相机 up
     trail_renderer.render_ribbon(ribbon.get_mesh_data(), vp);
     trail_renderer.render_particles(particles.get_particles(), vp, cam_rgt, cam_up);
```

原则：**先全部更新、再全部渲染**。A / B 之间不互相调用，C 只消费两个 `get_*()` 的结果。

---

## 五、最小使用示例

> 示例与 `common/` 头文件的实际类型一致，类签名与上文一致。类文件由 A/B/C 各自创建。

### A —— 条带模块的最小使用（`ribbon` 内部视角）

```cpp
#include "../common/trail_update_context.hpp"
#include "../common/ribbon_mesh_data.hpp"
#include "ribbon_trail.hpp"          // 本模块：RibbonTrail

// 初始化一次
RibbonTrail ribbon;                  // 寿命/宽度/上限等由构造或内部配置

// 每帧
TrailUpdateContext ctx;
ctx.dt               = 1.0f / 60.0f;                    // 秒
ctx.emitter_position = Eigen::Vector3f(0.0f, 0.0f, 0.0f); // 来自发射点
ctx.camera_position  = Eigen::Vector3f(0.0f, 0.0f, 5.0f);
ctx.emitting         = true;                            // 或 false

ribbon.update(ctx);                                     // ① 更新
const RibbonMeshData& mesh = ribbon.get_mesh_data();    // ② 取网格
// ③ 把 mesh 交给 C：渲染由 C 的 TrailRenderer 负责（A 不负责渲染）
```

### B —— 粒子模块的最小使用（`particle` 内部视角）

```cpp
#include "../common/trail_update_context.hpp"
#include "../common/particle_instance_data.hpp"
#include "particle_trail.hpp"        // 本模块：ParticleTrail

// 初始化一次
ParticleTrail particles;

// 每帧
TrailUpdateContext ctx;
ctx.dt               = 1.0f / 60.0f;
ctx.emitter_position = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
ctx.camera_position  = Eigen::Vector3f(0.0f, 0.0f, 5.0f);
ctx.emitting         = true;

particles.update(ctx);                                              // ① 更新
const std::vector<ParticleInstanceData>& live = particles.get_particles(); // ② 取存活粒子
// ③ 把 live 交给 C：渲染（Billboard 朝向、UV、纹理等）由 C 的 TrailRenderer 负责（B 不负责渲染）
```

### C —— 渲染整合的最小使用（C 的集成代码视角）

```cpp
#include "../ribbon/ribbon_trail.hpp"
#include "../particle/particle_trail.hpp"
#include "../effects/trail_renderer.hpp"

// 初始化一次
RibbonTrail   ribbon;
ParticleTrail particles;
TrailRenderer trail_renderer;
trail_renderer.initialize();            // GL 上下文就绪后

// 每帧
TrailUpdateContext ctx = build_context();   // motion 或 C 提供（dt / emitter_position / camera_position / emitting）

ribbon.update(ctx);                    // ① 更新 A
particles.update(ctx);                 // ② 更新 B

const Eigen::Matrix4f vp =
    scene.main_camera.projection() * scene.main_camera.view();        // ③ 计算 VP
const Eigen::Matrix4f view    = scene.main_camera.view();
const Eigen::Vector3f cam_rgt = view.block<1, 3>(0, 0).transpose();  // 相机 right
const Eigen::Vector3f cam_up  = view.block<1, 3>(1, 0).transpose();  // 相机 up
trail_renderer.render_ribbon(ribbon.get_mesh_data(), vp);            // ④ 渲染条带
trail_renderer.render_particles(particles.get_particles(), vp, cam_rgt, cam_up); // ⑤ 渲染粒子

// 程序退出前
trail_renderer.shutdown();
```

---

## 五（续）、ObjectTrailSource（C 扩展，第一阶段）

- 新增 `src/trail/source/object_trail_source.hpp/.cpp`：从 `Scene` 中按 `Object::id` 解析目标物体，用 `Object::model()` 把局部 `Attach Offset` 经齐次变换转换到世界坐标，并按相邻采样估计速度/方向、检测静止；输出仍为未改动的 `TrailUpdateContext`（`dt / emitter_position / camera_position / emitting`）。
- `src/trail/common/trail_update_context.hpp` 未新增字段；A/B 模块、`TrailRenderer`、Shader 与纹理均未改动。
- `TrailSourceType`（MotionEmitter / SceneObject / MouseCursor）、`ObjectTrailSourceConfig`、`ObjectTrailSample` 与 `ObjectTrailSource` 属于 C 侧数据源适配层，由 `PreviewRenderer` 集成；GUI 位于 **Simulate → Trail → Trail Source** 区域。
- 数据源切换或 Target Object 改变时由集成层清空旧拖尾并复位状态；目标被删除或场景重置后 ID 失效，安全停止发射。

## 五（续二）、鼠标交互与 Mouse Cursor 数据源（C 扩展，第二阶段）

- `TrailSourceType` 增加 `MouseCursor`（第三项）；`ObjectTrailSourceConfig` 增加 `mouse_drag`（默认 `false`）；`TrailLabSettings` 增加独立的 `MouseCursorConfig mouse_cursor`（默认 `enabled = true`、`motion_epsilon = 1e-4`），`select_preset` 不重置 Source Type / Object / Mouse Cursor 配置。
- 新增 `src/trail/source/viewport_math.hpp/.cpp`：`camera_basis`（与 `Camera::view()` 同基）、`make_viewport_ray`（视口像素 → 世界射线）、`intersect_ray_plane`、`intersect_ray_object`（经 `Object::model()` 的三角面求交）、`mouse_to_camera_plane`（经过 `camera.target`、法线为相机前向的参考平面）；不依赖 OpenGL/ImGui。
- 新增 `src/trail/source/object_drag_controller.hpp/.cpp`：`ObjectDragController::begin/update/cancel`，按 ID 解析目标物体（不长期保存指针）、保持初始拾取点到物体中心的偏移、拖动平面平行于相机视平面、拖拽期间清零 `velocity`/`force`。
- 新增 `src/trail/source/mouse_trail_source.hpp/.cpp`：`MouseCursorConfig`、`MouseViewportInput`（视口尺寸、鼠标像素、`in_viewport`）、`MouseTrailSample` 与 `MouseTrailSource`（`observe`、`sample`、`build_context`、`consume_restart`、`query_position`、`screen_to_world`）；输出仍装配未改动的 `TrailUpdateContext`。
- `PreviewRenderer::update_trail_effects` 增加 `const MouseViewportInput&` 参数：Mouse Cursor 模式下拖尾时钟独立推进、交互源按 0.10 世界单位最多 8 段插值补采样、重入/相机变化时清空 Ribbon；`Controller::process_input()` 在 ImGui 之后接管 Scene Object + Mouse Drag 的左键拖拽并屏蔽相机冲突；`Controller::render()` 构造 `MouseViewportInput`。
- `TrailUpdateContext`、A/B 模块、`TrailRenderer`、Shader 与纹理均未改动。

## 五（续三）、Scene Object 朝向与展示扩展（C 扩展，第三阶段）

- `ObjectTrailSourceConfig` 增加 `bool orient_to_motion = false` 与 `float trail_scale = 2.0f`（夹取范围 0.25–5.0；仅 Scene Object 生效，缩放基于基准配置副本，不累积）。
- 新增 `src/trail/source/object_motion_orientation.hpp`（纯数学、header-only）：`object_motion_orientation::YawFollowState::update(rotation, center, dt, velocity)` 以相邻固定步世界 XZ 位移方向（位移不足时回退到物体自身水平速度）平滑更新物体绕世界 Y 轴的 yaw，局部 +X 为默认正前方；使用最短角差、指数平滑（10/s）、最大角速度（8 rad/s）与静止阈值（5e-4），以世界 Y 轴增量左乘四元数并归一化，不改变俯仰/滚转。`PreviewRenderer` 在每个固定步、`ObjectTrailSource::build_context` 之前调用，使附着点随旋转更新；关闭功能或重置时仅复位跟踪状态，不修改当前旋转。
- `PreviewRenderer::render` 在 `SIMULATE + trail_viewport_showcase` 下启用 `showcase_clean`：隐藏网格/坐标轴/半网格箭头/picking ray、BVH、选中线框与选择叠加、`scene.arrows` 及 Scene Object 附着点辅助球，但不改变场景选中状态、输入或物理属性；`render_ribbon_debug` 保持独立，用户开启的 Geometry Debug 在 Showcase 仍显示。
- `TrailUpdateContext`、A/B 核心 Ribbon/Particle 算法、`TrailRenderer`、Shader 与纹理均未改动。

## 六、接口变更规则

1. `src/trail/common/` 的任何改动 = 公共接口变更，**必须先与三方沟通**。
2. 变更优先向后兼容：新增字段需提供合理默认值，禁止改名 / 改类型导致编译失败。
3. 每个字段变更前评估 GPU 上传代价（`ArrayBuffer` 模板的 `size` 参数）。
4. 变更后同步更新本文档与对应模块的 `README.md`。
5. 未经 C 同意，A / B 不得绕过公共数据结构直接互相调用对方内部实现。

## 七、当前明确"不包含"的内容（未来候选，暂不实现）

- 拖尾参数结构（`TrailConfig`：寿命、顶点上限、宽度、开关等）——GUI 阶段在 common 或 effects 中定义。
- `TrailRenderMode`（RIBBON / PARTICLES 枚举）——effects 阶段按需定义。
- `TrailUpdateContext` 的相机朝向字段——粒子 Billboard 的 `camera_right / camera_up` 已通过
  `render_particles` 参数提供，`TrailUpdateContext` 不再需要。若**条带**后续需要面向相机，
  再考虑在 `TrailUpdateContext` 或 `render_ribbon` 中加入。
- CPU 数据的 `dirty` 标志（对应 `Mesh::modified` 的懒上传模式）——性能优化阶段再加。
- 条带与粒子各自模块的内部配置（由 A / B 自行定义）。
