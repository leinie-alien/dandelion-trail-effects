# Trail Source — 场景物体与鼠标交互拖尾

适用分支：`feature/trail-final`。Trail Source 将拖尾的数据来源与渲染/算法解耦：保留原有 `MotionEmitter`，新增按稳定 ID 绑定场景物体的 `ObjectTrailSource`、视口内拖动目标物体的 `Mouse Drag`，以及第三种数据源 `Mouse Cursor`。A/B 拖尾算法、`TrailUpdateContext` 四字段、Shader 与纹理未因数据源扩展而改动。

## 一、GUI 使用说明

### 1. 导入模型

使用 `File → Import File as a Group`，可导入一个或多个 `.obj / .fbx / .dae` 模型（一个文件对应一个 Group，其中每个 mesh 是一个 Object）。

仓库自带两个示例模型：`examples/cube.obj`（`o Cube`，24 顶点 / 12 三角面，边长 0.8，导入后为 `Cube (ID: 0)`）与 `examples/bunny.obj`（`bunny.001_Bunny.001`，2503 顶点 / 5002 三角面，约 1.55×1.54×1.20；已旋转 180° 使脸部朝向 +X、水平居中、脚底位于 y≈0）。两者均可直接用于 Scene Object、Mouse Drag 与物理运动演示；Bunny 在标准 `Velocity X = 0.80` 下沿朝向 +X 前进。仓库没有自带 `cow.obj`；早期验收中使用的 Cow 为本地临时低模，仅用于多目标切换验证。

### 2. Trail Source 面板（Simulate → Trail → Trail Source）

- **Source Type**
  - `Motion Emitter`（默认）：原有预设轨迹。`Motion Mode` 可选 `Uniform Linear` / `Projectile` / `Wave` / `Helix`（后两者为 Silk Ribbon / Helix Trail 使用的解析三维波浪与螺旋轨迹，参数位于 **Advanced Parameters → Motion**）；`Motion Parameters` 的 `Edit Motion` 按钮展开并滚动到 **Advanced Parameters → Motion**。
  - `Scene Object`：按物体驱动发射，显示以下控件：
    - **Target Object**：列出场景全部物体，显示为 `名称 (ID: n)`；多 mesh 文件会列出多个目标。
    - **Attach Offset**：物体局部坐标系的 X / Y / Z 偏移（默认 0），通过 `Object::model()` 变换到世界坐标。
    - **Enable Trail**：勾选时按物体运动发射；取消勾选只停止新增样本/粒子，已有拖尾按生命周期淡出。
    - **Mouse Drag**：勾选后可在三维视口内左键拖动目标物体。
    - **Trail Scale**：Scene Object 拖尾视觉尺寸倍率，默认 `4.0`（针对约 1.5 单位尺寸的 Bunny 调校；Cube 等较小物体可调低至约 2.0），范围 `0.25–5.0`。仅作用于 Scene Object 数据源，统一缩放实际应用到拖尾系统的 Ribbon Width Start/Width End、Billboard 粒子尺寸、Star & Glow 星星/圆点尺寸与 3D Cube 碎片尺寸；修改后点击 `Apply & Restart` 生效。预设的基础参数保持原值，缩放始终基于基准配置重新计算，多次 `Apply & Restart` 不会累积倍率；切换预设保留 Trail Scale，不改变物体自身几何尺寸、位置与 Attach Offset。切换为 Motion Emitter 或 Mouse Cursor 时倍率不生效（视觉尺寸保持基准值），切回 Scene Object 后恢复该倍率。
  - `Mouse Cursor`：不依赖场景物体，也不要求启动场景模拟；提供 `Enable Trail` 开关，在视口内移动光标即可绘制拖尾。
- 数据源配置（Source Type / Target / Offset / Emit / Mouse Drag / Trail Scale / Mouse Cursor）独立于展示预设：在 **Effect Presets** 中选择或播放预设不会覆盖这些配置。
- 切换 Source Type 或更换 Target Object 时，集成层立即清空旧条带/粒子并复位采样与拖尾时钟，不会残留上一数据源的轨迹，也不会同时更新两个物体。
- 目标物体被删除或场景重置后，ID 无法解析，界面显示 `Missing object (ID: n)` 与 `Target missing`；发射球隐藏、不新增样本，已有拖尾继续衰减，不会访问悬空指针。新加入物体使用新的递增 ID，不会误绑定旧 ID。
- 全局底栏 `Emit New Trail` 与 `Enable Trail` 取与：任一关闭均停止新增发射，已有拖尾自然淡出。

界面截图见 `docs/images/ui_review_after/05_scene_object_drag.png`（Scene Object + Mouse Drag）与 `06_mouse_cursor.png`（Mouse Cursor；界面为新增 Ribbon 预设之前的布局，控件语义与当前版本一致）；历史详细验收截图保存在 `docs/images/trail_source/`；最终八套预设与 Ribbon Geometry Debug 截图见 `docs/images/ribbon_showcase/`；Trail Scale 与 Physical Properties 修复截图见 `docs/images/object_trail_refinement/`。

### 3. 鼠标拖动场景物体（Mouse Drag）

1. 导入模型并将 `Source Type` 设为 `Scene Object`，在 `Target Object` 选择目标物体，勾选 `Mouse Drag`。
2. 在三维视口内把鼠标移到目标物体上并**按住左键拖动**：
   - 通过当前相机逆向投影生成射线，对目标物体三角网格（经 `Object::model()` 变换到世界空间）求交；拖动平面经过初始拾取点且平行于相机视平面（法线为相机前向），并保持「拾取点 → 物体中心」的初始偏移，因此物体不会在开始拖动时跳变。
   - 物体跟随鼠标移动并持续发射当前物体的拖尾（Ribbon / Particle / Both 均适用）；若场景处于暂停/未开始状态，开始拖动时自动启动模拟。
   - 拖动期间目标物体的 `velocity`、`force` 保持为零，不与固定步物理模拟争夺控制权。
   - 快速拖动时，`PreviewRenderer` 把相邻固定步之间的发射点位移按 `0.10` 世界单位切分为最多 8 个子步并插值补采样，避免粒子聚团或条带断裂。
3. **松开左键**：拖拽立即结束，物体停在当前位置（速度为零），不再发射新样本，已有拖尾按各自生命周期自然淡出。
4. **冲突与安全处理**：
   - 在 GUI 面板上的点击/拖拽不会开始物体拖拽（`io.WantCaptureMouse`）；只命中三维视口中的目标物体才触发。
   - 按住 Alt/Ctrl 的左键拖动、鼠标中键拖动仍控制相机（旋转/平移），滚轮仍用于缩放，不触发物体拖拽；未命中目标物体时保持原有拾取/相机逻辑。
   - 拖拽进行期间屏蔽相机旋转/平移/缩放；窗口失焦、鼠标移出窗口、切换模式或切换数据源会取消拖拽。

### 4. 让物体按物理运动（Scene 子页）

1. 切到 **Simulate → Scene**，在场景树中选中目标 Object（视口显示黄色线框，下方出现 `Physical Properties`）。
2. 设置 `Velocity (m/s)` / `Force (N)` / `Mass`，点击 `Simulation Control` 的 `Start`。物体按 `Simulation FPS` 固定步长和 `Kinetic Solver` 推进，拖尾自动跟随物体。
3. 选中有效物体后 `Physical Properties` 始终显示：模拟运行期间保留 Mass / Velocity / Force 参数显示但置为只读（禁用编辑），并提示 `Stop simulation to edit properties.`；不会为了显示属性而自动停止模拟或清空拖尾。点击 `Stop` 后立即恢复编辑。
4. `Stop` 冻结场景与拖尾；暂停时把 Velocity 改回 0 再 `Start`，物体静止后不再新增采样/粒子，已有拖尾自然淡出；`Reset` 恢复本次 Start 前的位置/速度并清空拖尾。
5. 物理 Start/Stop 与底栏 `Emit New Trail`、`Auto Replay` 相互独立。

### 5. Mouse Cursor 数据源

1. 在 **Simulate → Trail → Trail Source** 将 `Source Type` 切换为 `Mouse Cursor`。
2. 在三维视口内移动鼠标即可绘制拖尾：鼠标像素坐标经相机逆投影（与 `Camera::view()` 使用相同的 right/up/forward 基与 `fov_y` / aspect），与经过 `camera.target`、垂直于相机前向的参考平面求交得到世界空间发射点；该点投影回屏幕与原光标像素重合，拖尾头部跟随光标。
3. **停止发射**：鼠标静止（屏幕像素与世界位移均低于阈值）、悬停在 GUI 面板上、离开三维视口/窗口或窗口失焦时停止新增样本/粒子，已有拖尾继续衰减淡出。
4. **离开后重新进入**：光标离开视口后旧拖尾先自然淡出；重新进入的首个有效采样只建立新锚点，并消费一次断点标记以清空 Ribbon 历史，因此不会产生跨越屏幕的异常长条带（旧粒子仍按生命周期淡出）。相机旋转/平移/缩放、窗口尺寸变化同样会断开旧轨迹。
5. 该模式下隐藏发射球；Display（Ribbon / Particle / Both、Particle Type、Visual Style）、Advanced 渲染参数与八套预设全部可用，且预设切换不会覆盖 Source Type 与 Mouse Cursor 配置。

## 二、数据流与模块架构

```
Scene / Object (center, rotation, scaling)      Camera + 视口鼠标像素
        │  Object::model()                             │ viewport_math
        ▼                                              ▼
ObjectTrailSource / ObjectDragController       MouseTrailSource
  ├─ find_object(scene, target_id)               ├─ 像素逆投影到相机参考平面
  ├─ compute_emitter_position()                  ├─ 静止/离开/禁用检测与断点标记
  ├─ sample / drag / build_context               └─ build_context
  └─ 输出 TrailUpdateContext { dt, emitter_position, camera_position, emitting }
        ▼
RibbonTrail / ParticleTrail / StarCircleTrail / CubeParticleTrail   （核心算法未改动）
        ▼
TrailRenderer（Shader / 纹理 / GPU 缓冲未改动）
```

关键设计：

- **稳定引用**：`ObjectTrailSourceConfig::target_object_id` 保存 `Object::id`（全局单调递增、不复用）；`find_object` 每帧遍历 `Scene::for_each_object` 解析；目标缺失时安全清空采样状态并返回 `emitting = false`。
- **局部偏移与变换**：`compute_emitter_position` 以齐次坐标 `Vector4f(offset, 1)` 乘 `Object::model()`，检查有限性与 `w` 后做透视除法，正确覆盖平移、旋转、非均匀缩放。`target_world_matrix` / `target_world_position` 提供物体世界矩阵与中心。
- **运动采样**：相邻采样位置差分 `velocity = Δposition / dt` 估计世界速度与单位运动方向；`motion_epsilon`（默认 `1e-4`）过滤静止微小抖动。场景物理固定步（默认 1/30 s）比拖尾固定步（1/60 s）粗，`ObjectTrailSource` 在两次变换更新之间用物体自身的 `velocity` 做短暂桥接（最多 0.05 s），保证粒子发射率连续且不出现拖尾断裂；物体速度清零后立刻停止发射。
- **静止与淡出**：物体静止时 `emitting = false`，不追加 Ribbon 采样（Ribbon 自身仍按 `sample_distance` 采样），不产生重复粒子；已有样本/粒子由原有生命周期自然清空。
- **状态重置**：`PreviewRenderer::update_trail_effects` 检测 Source Type / Target ID 变化时调用 `reset_trail_simulation()`（清空 Ribbon/三种粒子、数据源采样状态、拖尾时钟、MotionEmitter）。发射球位置与暂停时 camera-facing 网格刷新均使用当前生效的数据源位置；Scene Object 目标失效或 Mouse Cursor 模式下隐藏发射球。
- **最小物理运动学**：原 Dandelion 基座的 `Scene::simulation_update()`、`Object::update()` 与四个求解器是占位实现。本项目按原接口补齐最小运动学：固定 `time_step` 累加（单帧最多 8 步防追赶）、`Object::update` 调用既有 `Object::step`，求解器实现常量加速度积分（Forward Euler 默认；RK4 / Backward Euler / Symplectic Euler 均可工作）。不含碰撞检测与响应，不影响默认静止物体与原有 Layout / Model / Render 功能。

### 主要文件

| 文件 | 说明 |
| --- | --- |
| `src/trail/source/object_trail_source.hpp/.cpp` | `TrailSourceType`、`ObjectTrailSourceConfig`、`ObjectTrailSample`、`ObjectTrailSource` |
| `src/trail/source/mouse_trail_source.hpp/.cpp` | `MouseCursorConfig`、`MouseViewportInput`、`MouseTrailSample`、`MouseTrailSource`（`observe` / `sample` / `build_context` / `consume_restart` / `query_position` / `screen_to_world`） |
| `src/trail/source/viewport_math.hpp/.cpp` | 不依赖 GL/ImGui 的视口数学：`camera_basis`、`make_viewport_ray`、`intersect_ray_plane`、`intersect_ray_object`（模型局部空间 Möller–Trumbore 求交，支持平移/旋转/缩放、不做背面剔除）、`mouse_to_camera_plane` |
| `src/trail/source/object_drag_controller.hpp/.cpp` | 纯逻辑拖拽控制器：`begin` 射线拾取并记录拾取点、相机前向法线、初始偏移，清零目标速度/外力；`update` 求交鼠标射线与拖动平面并令 `center = plane_hit + initial_offset`；`cancel` 安全结束；目标失效自动取消 |
| `src/ui/controller.*` | `process_input` 在 ImGui 之后、相机/拾取之前接管物体拖拽：开始拖拽需满足 SIMULATE + SceneObject + Mouse Drag + 左键点击 + 命中目标 + 未捕获鼠标/未失焦/未按 Alt/Ctrl；自动 `start_simulation()`；拖拽中屏蔽相机并标记 `pointer_handled_by_object_drag`；`render` 构造 `MouseViewportInput` |
| `src/render/preview_renderer.*` | 接入 `ObjectTrailSource` / `MouseTrailSource`、按数据源切换/重置、交互源子步补采样（`kInteractiveMaxSegment = 0.10`、最多 8 段）、Mouse Cursor 重入/相机变化清空 Ribbon 并复位锚点、隐藏发射球、暂停/零子步刷新 camera-facing 网格；MotionEmitter 分支与 Auto Replay 周期重置保持不变 |
| `src/render/trail_lab_settings.hpp` | 新增 `source_type`、`object_source`、`mouse_cursor` 配置（独立于预设参数）；`select_preset` 不重置任何数据源配置 |
| `src/ui/toolbar.cpp` | Trail Source 区域：Source Type、MotionEmitter 的 Motion Mode / Edit Motion、Scene Object 的 Target / Attach Offset / Enable Trail / Mouse Drag / Trail Scale、Mouse Cursor 的 Enable Trail；Scene 子页 Physical Properties 始终显示、运行时禁用并显示提示 |
| `src/scene/scene.cpp`、`src/scene/object.cpp`、`src/simulation/solver.cpp` | 补齐现有接口的最小固定步运动学推进 |
| `CMakeLists.txt`、`test/CMakeLists.txt` | 登记数据源、鼠标交互源文件与测试 |
| `test/object_trail_source_tests.cpp`、`test/mouse_interaction_tests.cpp`、`test/trail_lab_settings_tests.cpp` | `[trail-source]`、`[mouse-input]` 与预设/数据源独立性测试 |

本阶段未改动：`src/trail/ribbon/`、`src/trail/particle/`、`src/trail/motion/`、`src/trail/effects/trail_renderer*`、`src/trail/common/trail_update_context.hpp`、所有 Shader 与纹理资源，以及当时已有的六套预设参数；后续 Ribbon 阶段新增的 Wave/Helix 运动模式、Silk Ribbon / Helix Trail 预设与 Geometry Debug 不改变上述数据源与鼠标交互接口。

## 三、验证结果

以下均为 Release 构建的实际 GUI 验证（详细过程截图见 `docs/images/trail_source/`，当前界面截图见 `docs/images/ui_review_after/`）：

- **Scene Object 绑定与变换**：导入 `examples/cube.obj`（或历史验收用的临时 Cube/Cow）后绑定 `Scene Object`；Cube 沿 Velocity X = 0.80 m/s 运动时 Energy 拖尾连续跟随；设置局部 `Attach Offset` 后在 Layout 页旋转物体，发射点随 `Object::model()` 旋转；Cube → Cow 切换目标立即清空旧拖尾；物体静止后不再发射并自然淡出；取消 `Enable Trail` 后物体运动但不产生新拖尾。
- **Mouse Drag**：拖动 Cube + Energy 拖尾与 Cow + Stardust 预设时物体跟随鼠标、拖尾连续生成，松手停在原处并在约 2.4 s 内淡出；切换预设后 Source Type / Target / Mouse Drag 保留；Alt/Ctrl + 左键与中键相机操作不触发物体拖拽；GUI 面板点击/拖拽不触发拖拽。
- **Mouse Cursor**：直线、圆形、波浪轨迹头部跟随光标，发射球隐藏；静止、悬停 GUI、点击 GUI、离开窗口均停发；从窗口外重新进入视口时旧 Ribbon 清空且无跨屏连线；Ribbon / Particle / Both 三种显示模式正常；切换 Motion Emitter 清空旧拖尾；相机旋转/平移/缩放与窗口尺寸变化后断开旧轨迹。
- **预设与物理回归**：Energy、Fire、Smoke、Star & Glow、Digital Dissolve、Stardust、Silk Ribbon、Helix Trail 八套预设 + MotionEmitter 逐套播放正常；Scene Object 物理运动（Velocity/Force、Start/Stop/Reset）与拖尾协同正常；Workspace / Showcase 视口切换不重置拖尾或数据源。
- **Trail Scale 与 Physical Properties**：使用 `examples/cube.obj` 验证 Energy Trail Scale = 1.0 / 2.0 / 3.0、Stardust = 1.0 / 2.0、Digital Dissolve = 1.0 / 2.0，拖尾宽度与粒子尺寸按倍率缩放且无断裂/遮挡；使用 `examples/bunny.obj`（默认 Trail Scale = 4.0，面向 +X，Velocity X = 0.80）验证 Bunny 拖尾比例与朝向/运动一致、无遮挡或断裂；Scene Object 自主运动与 Mouse Drag 正常；模拟运行时 Physical Properties 始终可见且只读并显示提示，Stop 后可编辑；Motion Emitter 八套预设与 Mouse Cursor 视觉尺寸不受 Trail Scale 影响；多次 Apply & Restart 不累积倍率；切换数据源与预设正常并保留 Trail Scale。截图见 `docs/images/object_trail_refinement/`。

自动化测试（修复后 Release 构建）：

| 测试过滤 | 用例 | 断言 | 结果 |
| --- | --- | --- | --- |
| `[trail-source]` | 6 | 382 | 全部通过 |
| `[mouse-input]` | 6 | 668 | 全部通过 |
| Trail 专项合计（含以上两项） | 49 | 7326 | 全部通过 |
| `[basic]` | 2 | 15 | 全部通过 |

`[mouse-input]` 覆盖：像素—射线—参考平面往返一致；物体变换后的射线求交；拖拽保持初始拾取偏移、平行于视平面的拖动、取消/未命中/目标失效；鼠标光标映射、静止/禁用/视口外停发；鼠标驱动 Ribbon/Particle 并在离开重入与相机变化时断开（重入后网格仅位于新位置附近，无跨屏连线）、等待后消散；拖拽 + ObjectTrailSource 连续拖尾及松手后速度为零、清空。`[trail-source]` 覆盖变换/齐次坐标、旋转跟随、运动估计与静止停发、快速运动连续性、生命周期淡出、目标切换与删除失效、最小运动学推进。

全量测试仍有 3 个既有失败，均因仓库未提供 `../input/` 官方样本（`Loop Subdivision`、`Rasterizer Renderer`、`Whitted Renderer`），与 Trail Source 改动无关；未修改测试掩盖问题，详见 [构建指南](BUILDING.md#测试结果与已知限制)。

## 四、已知边界

- 物体运动采用最小固定步运动学，不含 Dandelion 未完成的碰撞检测/动量响应；`Use BVH` 目前仍无碰撞效果。
- Object 没有角速度字段，GUI 中旋转通过 Layout 页修改模型旋转并回到 Simulate 验证；连续旋转由单元测试覆盖，未额外增加 Simulate 旋转编辑 UI。
- 当 `Attach Offset` 为零且物体仅自转（中心不动）时，发射点不位移，按静止处理不发射；需要偏移到局部非中心点才能看到旋转轨迹。
- 物体变换仅使用 `Object::model()`（平移 + ZYX 旋转 + 缩放）；不支持骨骼/蒙皮附着点、父子层级或多 mesh 文件中的子节点局部偏移（导入后每个 mesh 是独立 Object，可分别绑定）。
- `TrailUpdateContext` 保持原有四字段，未把估计速度/方向塞入公共结构；`ObjectTrailSource::current_velocity()` / `motion_direction()` / `estimated_speed()` 可供后续扩展读取。
- 场景重置/删除目标时旧拖尾按既有生命周期衰减而不强制瞬间清空（切换目标/数据源时会立即清空）；若希望删除目标也立即清空，可在后续集成层监听目标失效事件调用 `reset_trail_simulation()`。
- 视口模式（Workspace / Showcase）与 `Grid` / `Axes` 仅影响 Simulate 视口的背景、网格和坐标轴显示；Layout / Model / Render 仍使用原始背景与 ±1000 完整地面网格。

## 附录：驱动故障记录与恢复说明

2026-12-18 21:40（本地时间）左右，本机 Intel Arc 核显（Meteor Lake，无独立显卡）在后台 OBS 录屏与浏览器直播视频同时运行时反复报告 GPU 挂起（Windows 事件日志 `LKD_0x141_Tdr:6_IMAGE_igdkmdn64.sys_MTL_KMD_RINGHANG`）。此后任意 OpenGL 窗口（包括改动前旧版本可执行文件）都只能显示残缺画面（约 59 FPS、下半窗口花屏）。关闭 OBS、执行 `Win+Ctrl+Shift+B` 驱动重置均未恢复；用户重启电脑后同一 Release 构建恢复正常（约 2000 FPS），随后补齐全部实机验证。该故障属于主机驱动/会话状态问题，与代码无关，未为绕过故障修改渲染器或平台代码。

程序默认不限帧，正常时核显负载较高；若需配合 OBS 录屏，建议先关闭其他硬件加速视频，或后续在平台层提供可选的垂直同步/帧率上限开关以降低再次触发核显驱动 TDR 的风险（不在当前改动范围内）。
