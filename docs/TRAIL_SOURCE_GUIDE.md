# Trail Source — 场景物体与鼠标交互拖尾（第一、二阶段）

适用分支：`feature/trail-final`（第一阶段在 `6ca03b6` 基础上扩展；第二阶段在 `ea94a3b` 基础上扩展）。本阶段把拖尾的数据来源与渲染/算法解耦：保留原有 `MotionEmitter`，新增 `ObjectTrailSource`，可按稳定 ID 绑定 Dandelion 场景中的任意 `Object`，跟随其世界变换生成条带与粒子拖尾；第二阶段进一步加入 **Mouse Drag**（在视口中直接拖动目标物体）与第三种数据源 **Mouse Cursor**（视口鼠标移动绘制拖尾）。不改动 A/B 的拖尾算法、Shader、纹理与既有预设视觉。

> 第一阶段（ObjectTrailSource / Trail Source GUI）的操作与验收见下方第一至四节；第二阶段（鼠标交互）的操作说明、实现与验收结果见文末 **第五节**。

## 一、GUI 使用说明

1. **导入模型**：`File → Import File as a Group`，可导入一个或多个 `.obj / .fbx / .dae` 模型（一个文件对应一个 Group，其中每个 mesh 是一个 Object）。
2. 进入 **Simulate → Trail Lab → Trail Source**。
   - **Source Type**：`Motion Emitter`（默认，原有预设轨迹）或 `Scene Object`。
   - 选择 `Scene Object` 后出现：
     - **Target Object**：列出场景全部物体，显示为 `名称 (ID: n)`；Obj 文件中存在多个 mesh 时会列出多个目标。
     - **Attach Offset (Local)**：物体局部坐标系下的 X / Y / Z 偏移，例如 `(0, 0, -2)`；最终通过 `object.model()` 变换到世界坐标。
     - **Enable Trail**：勾选时按物体运动发射；取消勾选只停止新增样本/粒子，已有拖尾按生命周期淡出。
3. **让物体运动**（沿用 Dandelion 的 Simulate 机制）：
   - 在下方 **Scene** 树中展开 Group 并点击目标 Object（选中后视口显示黄色线框、下方出现 **Physical Properties**）。
   - 在 **Physical Properties** 中设置 **Velocity / Force / Mass**，点击 **Start**；物体按固定步长（Simulation FPS）和当前 Kinetic Solver 推进，拖尾自动跟随物体。
   - **Stop** 冻结场景与拖尾（原有语义）；暂停时可把 Velocity 改回 `0` 再 **Start**，物体静止后不再新增采样/粒子，已有拖尾自然淡出；**Reset** 恢复本次 Start 前的位置/速度并清空拖尾。
4. **显示与渲染**：Display & Style（Ribbon Only / Particle Only / Combined、Particle Type、Trail Visual Style）与 Rendering Settings 与原有 MotionEmitter 预设完全共用；`Emit New Trail` 仍作为全局停发开关与 `Enable Trail` 取与。
5. **切换与失效处理**：
   - 切换 Source Type 或更换 Target Object 时，集成层立即清空旧条带/粒子并复位采样与拖尾时钟，不会残留上一数据源的轨迹，也不会同时更新两个物体。
   - 目标物体被删除或场景重置后，ID 无法解析，界面显示 `Missing object (ID: n)` 与提示文字；发射球隐藏、不新增样本，已有拖尾继续衰减，不会访问悬空指针。新加入物体使用新的递增 ID，不会误绑定到旧 ID。
   - Trail Source 配置独立于 Showcase Presets：切换 Energy/Fire 等预设不会覆盖已选的 Source Type / Target / Offset；预设默认均为 Motion Emitter，保持原有行为。
   - Scene Object 模式下忽略 **Auto Replay** 的周期重置（该功能只属于 Motion Emitter 预设轨迹）。

![Trail Source 面板](images/trail_source/source_panel.png)

## 二、数据流与模块架构

```
Scene / Object (center, rotation, scaling)
        │  Object::model()  (T · Rx · Ry · Rz · S)
        ▼
ObjectTrailSource
  ├─ find_object(scene, target_id)        按稳定 ID 每帧重新解析，不长期保存 Object*
  ├─ compute_emitter_position()           model * (local_offset, 1)，齐次除法 w
  ├─ sample(dt, scene)                    运动检测 / 速度与方向估计 / emitting
  └─ build_context(dt, scene, camera)     装配既有 TrailUpdateContext（字段不新增）
        │  { dt, emitter_position, camera_position, emitting }
        ▼
RibbonTrail / ParticleTrail / StarCircleTrail / CubeParticleTrail   （核心算法未改动）
        ▼
TrailRenderer（Shader / 纹理 / GPU 缓冲未改动）
```

关键设计：

- **稳定引用**：`ObjectTrailSourceConfig::target_object_id` 保存 `Object::id`（全局单调递增、不复用）；`find_object` 每帧遍历 `Scene::for_each_object` 解析；目标缺失时安全清空采样状态并返回 `emitting = false`。
- **局部偏移与变换**：`compute_emitter_position` 以齐次坐标 `Vector4f(offset, 1)` 乘 `Object::model()`，检查有限性与 `w` 后做透视除法，正确覆盖平移、旋转、非均匀缩放。`target_world_matrix` / `target_world_position` 提供物体世界矩阵与中心。
- **运动采样**：相邻采样位置差分 `velocity = Δposition / dt` 估计世界速度与单位运动方向（供 GUI/测试/后续扩展）；`motion_epsilon`（默认 `1e-4`）过滤静止微小抖动。场景物理固定步（默认 1/30 s）比拖尾固定步（1/60 s）粗，`ObjectTrailSource` 在两次变换更新之间用物体自身的 `velocity` 做短暂桥接（最多 0.05 s），保证粒子发射率连续且不出现拖尾断裂；物体速度清零后立刻停止发射。
- **静止与淡出**：物体静止时 `emitting = false`，不追加 Ribbon 采样（Ribbon 自身仍按 `sample_distance` 采样），不产生重复粒子；已有样本/粒子由原有生命周期自然清空。
- **状态重置**：`PreviewRenderer::update_trail_effects` 检测 Source Type / Target ID 变化时调用 `reset_trail_simulation()`（清空 Ribbon/三种粒子、`ObjectTrailSource` 采样状态、拖尾时钟、MotionEmitter）。发射球位置与暂停时 camera-facing 网格刷新均使用当前生效的数据源位置；Scene Object 目标失效时隐藏发射球。
- **物体运动的最小补齐**：原 Dandelion 基座的 `Scene::simulation_update()`、`Object::update()` 与四个求解器是占位实现，无法在 GUI 中通过既有 Velocity/Force 驱动物体。本阶段按原接口补齐最小运动学：固定 `time_step` 累加（单帧最多 8 步防追赶）、`Object::update` 调用既有 `Object::step`，求解器实现常量加速度积分（Forward Euler 默认；RK4 / Backward Euler / Symplectic Euler 均可工作）。不含碰撞检测与响应，不影响默认静止物体与原有三套能力。

### 新增 / 修改文件

| 文件 | 说明 |
| --- | --- |
| `src/trail/source/object_trail_source.hpp/.cpp` | 新增 `TrailSourceType`、`ObjectTrailSourceConfig`、`ObjectTrailSample`、`ObjectTrailSource` |
| `src/render/preview_renderer.h/.cpp` | 数据源切换与重置、ObjectTrailSource 上下文接入、发射球/暂停网格使用活动源 |
| `src/render/trail_lab_settings.hpp` | 新增 `source_type` 与 `object_source` 配置（独立于预设参数） |
| `src/ui/toolbar.cpp/.h` | Trail Lab 新增 **Trail Source** 折叠区与 Target/Object/Offset/Enable 控件 |
| `src/scene/scene.cpp`、`src/scene/object.cpp`、`src/simulation/solver.cpp` | 补齐现有接口的最小固定步运动学推进 |
| `CMakeLists.txt`、`test/CMakeLists.txt` | 登记新源文件与新测试 |
| `test/object_trail_source_tests.cpp`、`test/trail_lab_settings_tests.cpp` | 6 个新数据源测试用例 + 预设/数据源独立性断言 |
| `docs/TRAIL_SOURCE_GUIDE.md`、`docs/images/trail_source/*` | 本指南与验收截图 |
| `README.md`、`docs/TRAIL_SHOWCASE_GUIDE.md`、`docs/BUILDING.md`、`docs/INTERFACE.md` | 入口与说明同步 |

未改动：`src/trail/ribbon/`、`src/trail/particle/`、`src/trail/motion/`、`src/trail/effects/trail_renderer*`、`src/trail/common/trail_update_context.hpp`、所有 Shader 与纹理资源。

## 三、验收测试与实机结果

测试用临时模型：`cube.obj`（单 mesh `Cube`）、`cow.obj`（单 mesh `Cow`，由多个盒组合的低模）。以下截图均来自实际启动的 Release 版 Dandelion GUI。

### 测试 1：Cube 绑定拖尾
导入 `cube.obj` → Source Type = Scene Object → Target = `Cube (ID: 0)` → 在 Scene 树选中 Cube，于 Physical Properties 将 Velocity X 拖到 `0.80 m/s` → Start 约 1.5 s。立方体沿 +X 移动，Energy Ribbon 与粒子从初始位置连续跟随到 Cube，无断裂。
![Cube 绑定 Energy 拖尾](images/trail_source/test1_cube_follow.png)

额外验证 `Enable Trail`：取消勾选后以同样 0.80 m/s 运动，Cube 正常移动但不产生任何新拖尾。
![Enable Trail 关闭](images/trail_source/enable_trail_disabled.png)

### 测试 2：模型旋转与局部 Attach Offset
- 设置 Attach Offset (Local) X = `0.66`，发射球出现在未旋转 Cube 的局部 +X 方向世界位置：![旋转前](images/trail_source/test2_offset_before.png)
- 在 Layout 页将 Cube 的 yaw 旋转到 `30.0 deg`：![Layout 旋转](images/trail_source/test2_rotation_layout.png)
- 回到 Simulate 页，发射球随模型旋转到新的局部 +X 世界位置（偏移向量由旋转矩阵变换）：![旋转后发射点](images/trail_source/test2_emitter_rotated.png)

连续旋转（每步改变四元数并采样）由单元测试 `ObjectTrailSource rotates the attach point with model rotation` 验证：发射点保持半径 1 的圆周、方向为切线方向、速度为正；缩放/平移/旋转组合由 `ObjectTrailSource transforms local offset with object model matrix` 验证（含 `(0,0,-2)` 偏移与齐次除法）。

### 测试 3：更换目标物体
同时导入 `cube.obj` 与 `cow.obj`，目标先为 Cube，让 Cube 移动产生拖尾：
![Cube 目标移动](images/trail_source/test3_cube_target.png)

在 Target Object 中切换为 `Cow (ID: 1)`：旧 Cube 拖尾立即清空，不会残留或同时采样两个物体：
![切换目标后旧拖尾清空](images/trail_source/test3_switched_target.png)

将 Cow 的 Velocity X 设为 `-0.80 m/s` 并 Start，拖尾仅从 Cow 的路径生成（Cube 在右侧继续移动但没有拖尾）：
![Cow 目标移动](images/trail_source/test3_cow_follow.png)

### 测试 4：停止运动
沿用测试 1 的 Cube 拖尾；Stop 后在 Physical Properties 将 Velocity X 改回 `0.00 m/s`，再次 Start：
- 物体静止后 `ObjectTrailSource` 立即 `emitting = false`，无新采样/新粒子；约 0.6 s 时旧拖尾缩短并淡出：
![停止后淡出中](images/trail_source/test4_mid_fade.png)
- 继续播放约 2.7 s 后旧拖尾完全消失，立方体静止在原处：
![停止后拖尾清空](images/trail_source/test4_stopped.png)

单元测试 `ObjectTrailSource emits valid fast trails and drains after stop` 同时断言：Fast motion（8 units/s）下 Ribbon 网格有效且索引合法；冻结物体后每次 `emitting == false`、粒子数量不增、最终 Ribbon 与粒子均清空。

### 测试 5：MotionEmitter 兼容性与三种显示模式
从 Scene Object 切回 Motion Emitter 后点击 Play Selected Preset（Integrated Showcase），原有抛物线 Energy 拖尾正常运行；在同一暂停帧切换 Display Mode：
- Ribbon Only：![Motion Ribbon Only](images/trail_source/test5_motion_ribbon.png)
- Particle Only：![Motion Particle Only](images/trail_source/test5_motion_particle.png)
- Combined：![Motion Combined](images/trail_source/test5_motion_combined.png)

原有 Energy / Fire / Smoke / Star & Glow 预设与六套展示预设的参数、Shader 路径均未改变；`test/trail_lab_settings_tests.cpp` 断言数据源默认 Motion Emitter 且切换预设不会覆盖 Scene Object 配置。

### 自动化测试结果

- 新增 `[trail-source]`：**6 个用例、382 条断言全部通过**（变换/齐次坐标、旋转跟随、运动估计与静止停发、快速运动连续性、生命周期淡出、目标切换与删除失效、最小运动学推进）。
- Trail 专项（`[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source]`）：**38 个用例、2874 条断言全部通过**。
- Release 主程序构建成功；`git diff --check` 通过。

## 四、已知边界与尚未解决的问题

- 物体运动采用最小固定步运动学，不含 Dandelion 未完成的碰撞检测/动量响应；`Use BVH to accelerate collision` 目前仍无碰撞效果。
- Object 没有角速度字段，GUI 中旋转通过 Layout 页修改模型旋转并回到 Simulate 验证；连续旋转由单元测试覆盖，未额外增加 Simulate 旋转编辑 UI。
- 当 `Attach Offset` 为零且物体仅自转（中心不动）时，发射点不位移，按静止处理不发射；需要偏移到局部非中心点才能看到旋转轨迹。
- 当前物体变换仅使用 `Object::model()`（平移 + ZYX 旋转 + 缩放）；不支持骨骼/蒙皮附着点、父子层级或多 mesh 文件中的子节点局部偏移（导入后每个 mesh 是独立 Object，可分别绑定）。
- `TrailUpdateContext` 保持原有四字段，未把估计速度/方向塞入公共结构（当前 A/B 算法不需要）；`ObjectTrailSource::current_velocity()/motion_direction()/estimated_speed()` 可供后续扩展读取。
- 场景重置/删除目标时旧拖尾按既有生命周期衰减而不强制瞬间清空（切换目标/数据源时会立即清空）；若希望删除目标也立即清空，可在后续集成层监听目标失效事件调用 `reset_trail_simulation()`。

---

## 五、第二阶段：鼠标交互（Mouse Drag 与 Mouse Cursor）

第二阶段在 `ea94a3b` 的 ObjectTrailSource 基础上扩展 Source 层与输入系统，新增「在三维视口内左键拖动场景物体」和第三种数据源 `Mouse Cursor`；A/B 拖尾算法、`TrailUpdateContext` 四字段、Shader、纹理与六套预设参数保持不变。

### 5.1 操作说明

#### 鼠标拖动场景物体（Mouse Drag）

1. `File → Import File as a Group` 导入模型；进入 **Simulate → Trail Lab → Trail Source**，将 **Source Type** 设为 `Scene Object`，在 **Target Object** 选择目标物体。
2. 在 Trail Source 面板勾选 **Mouse Drag**（位于 Enable Trail 下方；如未显示可向下滚动 Tools 面板），可同时选择展示预设与显示模式。
3. 在三维视口内把鼠标移到目标物体上并**按住左键拖动**：
   - 使用逆向投影射线对目标物体三角网格（经 `Object::model()` 变换）求交；拖动平面经过初始拾取点且平行于相机视平面（法线为相机前向），并保持「拾取点 → 物体中心」初始偏移，因此物体不会在开始拖动时跳变。
   - 物体跟随鼠标移动并持续发射当前物体的拖尾（Ribbon / Particle / Combined 均适用）；若场景处于暂停/未开始状态，开始拖动时自动启动模拟。
   - 拖动期间目标物体的 `velocity`、`force` 保持为零，不与固定步物理模拟争夺控制权，也不需要反复编辑 Velocity/Force。
   - 快速拖动时，`PreviewRenderer` 把相邻固定步之间的发射点位移按 `0.10` 世界单位切分为最多 8 个子步并插值补采样，避免粒子聚团或条带断裂。
4. **松开左键**：拖拽立即结束，物体停在当前位置（速度为零），不再发射新样本，已有拖尾按各自生命周期自然淡出。
5. **冲突处理**：
   - 在 GUI 面板（Tools 等）上的点击/拖拽不会开始物体拖拽（`io.WantCaptureMouse`）；只命中三维视口中的目标物体才触发。
   - 按住 Alt/Ctrl 的左键拖动、鼠标中键拖动仍用于相机旋转/平移，滚轮仍用于缩放，不会触发物体拖拽。
   - 拖拽进行期间屏蔽相机旋转/平移/缩放，避免相机与物体同时响应；窗口失焦、鼠标移出窗口、切换模式或切换数据源会安全取消拖拽。
   - 左键点击未命中目标物体时保持原有拾取/相机逻辑。

![Trail Source 面板与 Mouse Drag 选项](images/trail_source/p2_mouse_drag_ui.png)

#### Mouse Cursor 数据源

1. 在 Trail Lab → Trail Source 将 **Source Type** 切换为第三项 **Mouse Cursor**；该模式不依赖任何场景物体，也不要求启动场景模拟。
2. 在三维视口内移动鼠标即可绘制拖尾：鼠标像素坐标经相机逆投影（与 `Camera::view()` 相同的 right/up/forward 基与 `fov_y`/aspect），与经过 `camera.target`、垂直于相机前向的参考平面求交得到世界空间发射点；该点投影回屏幕与原光标像素重合，拖尾头部跟随光标。
3. **停止发射**：鼠标静止（屏幕像素与世界位移均低于阈值）、悬停在 GUI 面板上、离开三维视口/窗口或窗口失焦时停止新增样本/粒子，已有拖尾继续衰减淡出。
4. **离开后重新进入**：光标离开视口后旧拖尾先自然淡出；重新进入的首个有效采样只建立新锚点，并消费一次断点标记以清空 Ribbon 历史，因此不会产生跨越屏幕的异常长条带（旧粒子仍按生命周期淡出）。相机旋转/平移/缩放、窗口尺寸变化同样会断开旧轨迹。
5. 发射球演示网格在该模式下隐藏；Display & Style（Ribbon Only / Particle Only / Combined、Particle Type、Trail Visual Style）、Rendering Settings 与六套 Showcase Presets 全部可用，预设切换不会覆盖 Source Type 与 Mouse Cursor 配置。
6. 关闭 **Enable Trail** 只停止新增发射，旧拖尾继续淡出；鼠标再次移动/重新勾选后继续以当前光标位置为新起点。

![Mouse Cursor 直线轨迹](images/trail_source/p2_mouse_cursor_line.png)

![Mouse Cursor 圆形轨迹](images/trail_source/p2_mouse_cursor_circle.png)

### 5.2 实现要点

| 模块 | 说明 |
| --- | --- |
| `src/trail/source/viewport_math.*` | 不依赖 GL/ImGui 的视口数学：`camera_basis`（与 `Camera::view()` 一致）、`make_viewport_ray`（像素 → 世界射线）、`intersect_ray_plane`、`intersect_ray_object`（把射线变换到模型局部空间后做 Möller–Trumbore 三角面求交，支持平移/旋转/缩放、不做背面剔除）、`mouse_to_camera_plane`。现有 `generate_ray`/BVH 为占位实现，故在 Source 层补齐。 |
| `src/trail/source/object_drag_controller.*` | 纯逻辑拖拽控制器：`begin` 做射线拾取并记录拾取点、相机前向法线、初始偏移，清零目标速度/外力；`update` 求交鼠标射线与拖动平面并令 `center = plane_hit + initial_offset`；`cancel` 安全结束；目标被删除/失效自动取消。 |
| `src/trail/source/mouse_trail_source.*` | `MouseTrailSource`：参考平面世界坐标、有效性/相机签名检测、静止/离开/禁用停发、速度与方向估计、`consume_restart()` 断点标记（仅在重新有效时消费，离开视口期间保留以便先淡出旧拖尾）、`build_context` 装配既有 `TrailUpdateContext`。 |
| `src/ui/controller.*` | `process_input` 在 ImGui 处理之后、相机/拾取之前接管物体拖拽：拖拽中持续更新或取消，屏蔽相机并标记 `pointer_handled_by_object_drag`；开始拖拽需满足 SIMULATE + SceneObject + Mouse Drag + 左键点击 + 命中目标 + 未捕获鼠标/未失焦/未按 Alt/Ctrl；自动 `start_simulation()`；`render` 构造 `MouseViewportInput`（视口内、非 GUI、未失焦、未拖拽物体）传给渲染器；安全返回时取消拖拽。 |
| `src/render/preview_renderer.*` | 接入 `MouseTrailSource`、按数据源切换/重置、拖尾时钟在 Mouse Cursor 模式下始终运行；交互源子步补采样（`kInteractiveMaxSegment = 0.10`、最多 8 段）；Mouse Cursor 重入/相机变化时清空 Ribbon 并复位采样锚点；隐藏 Mouse Cursor 模式的发射球；暂停/零子步时用当前源位置刷新 camera-facing 网格。MotionEmitter 分支逻辑与原有 Auto Replay 周期重置保持不变。 |
| `src/trail/source/object_trail_source.hpp`、`src/render/trail_lab_settings.hpp` | `TrailSourceType` 增加 `MouseCursor`；`ObjectTrailSourceConfig` 增加 `mouse_drag`；`TrailLabSettings` 增加独立的 `mouse_cursor` 配置；`select_preset` 不重置任何数据源配置。 |
| `src/ui/toolbar.cpp` | Source Type 下拉加入 `Mouse Cursor`；Mouse Cursor 分支提供 Enable Trail 与提示；Scene Object 分支新增 `Mouse Drag` 复选框与冲突说明。 |

### 5.3 第二阶段新增 / 修改文件

| 文件 | 说明 |
| --- | --- |
| `src/trail/source/viewport_math.hpp/.cpp` | 新增视口射线、平面/物体求交工具 |
| `src/trail/source/object_drag_controller.hpp/.cpp` | 新增物体拖拽逻辑控制器 |
| `src/trail/source/mouse_trail_source.hpp/.cpp` | 新增 Mouse Cursor 数据源 |
| `src/trail/source/object_trail_source.hpp` | `TrailSourceType::MouseCursor`、`ObjectTrailSourceConfig::mouse_drag` |
| `src/render/trail_lab_settings.hpp` | 新增 `mouse_cursor` 配置（独立于预设） |
| `src/render/preview_renderer.h/.cpp` | 交互源接入、子步补采样、重入断点、隐藏光标发射球、暂停刷新 |
| `src/ui/controller.h/.cpp` | 物体拖拽事件处理与 Mouse Cursor 视口输入构造 |
| `src/ui/toolbar.cpp` | Mouse Cursor / Mouse Drag GUI 控件 |
| `CMakeLists.txt`、`test/CMakeLists.txt` | 登记新源文件与测试 |
| `test/mouse_interaction_tests.cpp` | 新增 `[mouse-input]` 6 个用例 / 668 条断言 |
| `test/trail_lab_settings_tests.cpp` | 扩展数据源默认值、预设/显示模式独立性断言 |
| `docs/images/trail_source/p2_*.png` | 第二阶段实机截图 |
| `docs/TRAIL_SOURCE_GUIDE.md`、`docs/BUILDING.md`、`docs/TRAIL_SHOWCASE_GUIDE.md`、`docs/INTERFACE.md`、`docs/DEVELOPMENT.md`、`README.md` | 文档同步 |

未改动：`src/trail/ribbon/`、`src/trail/particle/`、`src/trail/motion/`、`src/trail/common/trail_update_context.hpp`、`src/trail/effects/trail_renderer*`、所有 Shader 与纹理资源，以及原有六套预设参数。

### 5.4 验收结果

以下截图均来自第二阶段 Release 版 Dandelion 的实际 GUI 运行（`feature/trail-final` 提交 `0c65b97` 的构建）。21:40 之前的截图在驱动故障前采集；其余实机项于 2026-12-19 00:35–00:45 重启恢复显卡驱动后在同一 Release 构建上补测并截图；Cube / Cow 拖动淡出也在重启后重新复测。

- **拖动 Cube + Energy 拖尾**：导入 `cube.obj`，Scene Object / Target = `Cube (ID: 0)` / 勾选 Mouse Drag，在视口中按住左键拖动 Cube。Cube 跟随鼠标移动，Energy 条带与粒子从运动路径持续生成；松开左键后 Cube 停在原处，约 2.4 s 后拖尾自然消失。
  ![Mouse Drag Cube](images/trail_source/p2_mouse_drag_cube.png)
  ![Mouse Drag Cube 松手淡出](images/trail_source/p2_mouse_drag_cube_faded.png)
- **拖动 Cow + Hybrid Stardust 预设**：导入 `cow.obj`，切换展示预设为 `Hybrid Trail`（确认 Source Type 仍为 Scene Object、Target 仍为 Cow、Mouse Drag 仍勾选，预设切换未覆盖数据源），拖动 Cow 产生 Hybrid 拖尾；松手后淡出。
  ![Mouse Drag Cow Hybrid](images/trail_source/p2_mouse_drag_cow_hybrid.png)
  ![Mouse Drag Cow 松手淡出](images/trail_source/p2_mouse_drag_cow_hybrid_faded.png)
- **Mouse Cursor 自由轨迹**：Source Type = Mouse Cursor，在视口内移动光标绘制直线、圆形与波浪（不规则）轨迹；拖尾头部跟随光标，发射球隐藏。
  ![Mouse Cursor 直线](images/trail_source/p2_mouse_cursor_line.png)
  ![Mouse Cursor 圆形](images/trail_source/p2_mouse_cursor_circle.png)
  ![Mouse Cursor 波浪轨迹](images/trail_source/p2_mouse_cursor_wave.png)
- **Mouse Cursor 显示模式**：保持 Mouse Cursor 数据源与同一波浪轨迹，在 Display & Style 切换 Display Mode 后分别绘制并截图：Ribbon Only 仅显示条带，Particle Only 仅显示粒子，Combined 同时显示两者；切换显示模式不影响数据源配置。
  ![Mouse Cursor Ribbon Only](images/trail_source/p2_mouse_cursor_ribbon.png)
  ![Mouse Cursor Particle Only](images/trail_source/p2_mouse_cursor_particle.png)
  ![Mouse Cursor Combined](images/trail_source/p2_mouse_cursor_combined.png)
- **光标离开 / 重入与 GUI 悬停**：先绘制左侧波浪轨迹，随后把光标移到 Tools 面板悬停：停发新样本，旧拖尾只淡出、不跟随 GUI 光标；再把光标移出窗口后从右上方重新进入视口并绘制，首帧仅建立锚点并清空旧 Ribbon，新轨迹只出现在右上区域，与左侧旧轨迹之间没有任何跨屏连线。
  ![Mouse Cursor GUI 悬停停发](images/trail_source/p2_cursor_gui_hover.png)
  ![Mouse Cursor 重入无连线](images/trail_source/p2_cursor_reenter.png)
- **GUI 操作与数据源切换**：在 Mouse Cursor 绘制轨迹后切换 Source Type = Motion Emitter，旧光标拖尾立即清空且不产生异常发射；切回 Mouse Cursor 时光标停在 GUI 面板上、点击面板区域均不发射；移入视口静止不发射，开始移动后才从视口内位置生成新轨迹。
  ![切换为 Motion Emitter 清空旧拖尾](images/trail_source/p2_source_switch_motion.png)
  ![GUI 点击无发射](images/trail_source/p2_cursor_gui_click_no_emit.png)
  ![切回 Mouse Cursor 后正常绘制](images/trail_source/p2_source_switch_back_draw.png)
- **相机冲突处理**：在 Scene Object + Mouse Drag 开启且勾选目标 Cube 时，Alt + 左键拖动旋转相机、Ctrl + 左键拖动平移相机、中键拖动旋转相机，Cube 均不被拖动且不发射拖尾；未按修饰键在目标物体上按住左键才进入物体拖拽。
- **物理运动回归（Scene Object）**：导入 `cube.obj` 并绑定 Scene Object 后，在 Physical Properties 将 Velocity X 设为 `0.80 m/s`，点击 Start 运行约 1.5 s：Cube 沿 +X 移动，Energy 拖尾按原固定步物理运动连续跟随；Source Type / Target 工程保持不变。
  ![Scene Object 物理运动回归](images/trail_source/p2_regression_physics.png)
- **六套预设 + MotionEmitter 回归**：逐套选择并 Play Selected Preset 后 Stop 暂停截图（同一 Release 构建、Motion Emitter 数据源）：Energy Trail、Fire Trail、Smoke Trail、Star & Glow、Digital Dissolve (3D Cube)、Hybrid Trail 均正常显示各自 Ribbon / 粒子效果。
  ![六套预设回归](images/trail_source/p2_regression_presets.png)

自动化测试（Release 测试目标）：

- 新增 `[mouse-input]`：**6 个用例、668 条断言全部通过**。覆盖：像素—射线—参考平面往返一致；物体变换后的射线求交；拖拽保持初始拾取偏移、平行于视平面的拖动、取消/未命中/目标失效；鼠标光标映射、静止/禁用/视口外停发；鼠标驱动 Ribbon/Particle 并在离开重入与相机变化时断开（重入后网格仅位于新位置附近，无跨屏连线）、等待后消散；拖拽 + ObjectTrailSource 连续拖尾及松手后速度为零、清空。
- Trail 专项（`[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source],[mouse-input]`）：**44 个用例、3553 条断言全部通过**。
- `[basic]`：2 个用例、15 条断言通过。全量测试仍有 3 个既有失败用例，均因仓库未提供 `../input/` 官方样本（`Loop Subdivision`、`Rasterizer Renderer`、`Whitted Renderer`），与本次改动无关。
- Release 主程序与测试目标构建成功。

### 5.5 驱动故障记录与恢复说明

2026-12-18 21:40（本地时间）左右，本机 Intel Arc 核显（Meteor Lake，无独立显卡）在后台 OBS 录屏与浏览器直播视频同时运行时反复报告 GPU 挂起（Windows 事件日志 `LKD_0x141_Tdr:6_IMAGE_igdkmdn64.sys_MTL_KMD_RINGHANG`）。此后任意 OpenGL 窗口（包括本阶段改动前已构建的 `cabce07` 旧版可执行文件）都只能显示残缺画面（约 59 FPS、下半窗口花屏）。关闭 OBS、发送 `Win+Ctrl+Shift+B` 显卡驱动重置均未能恢复 WGL 呈现状态。用户重启电脑后，同一 Release 构建恢复正常（约 2000 FPS），随后补齐了上述全部实机验证与截图；该故障属于主机驱动/会话状态问题，与本阶段代码无关，未为绕过故障修改渲染器或平台代码。

该程序默认不限帧，正常时核显负载较高；若需配合 OBS 录屏，建议先关闭其他硬件加速视频（浏览器直播/视频），或后续在平台层提供可选的垂直同步/帧率上限开关，以降低再次触发核显驱动 TDR 的风险（不在本阶段改动范围内）。
