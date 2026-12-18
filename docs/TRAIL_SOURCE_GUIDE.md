# Trail Source — 场景物体拖尾（第一阶段）

适用分支：`feature/trail-final`（在 `6ca03b6` 基础上扩展）。本阶段把拖尾的数据来源与渲染/算法解耦：保留原有 `MotionEmitter`，新增 `ObjectTrailSource`，可按稳定 ID 绑定 Dandelion 场景中的任意 `Object`，跟随其世界变换生成条带与粒子拖尾。不改动 A/B 的拖尾算法、Shader、纹理与既有预设视觉。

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
