# motion — 运动控制（B 负责）

## B 负责什么
- 为粒子系统（以及未来的条带）提供每帧运动信息。
- 发射点的位置来源：物理模拟驱动物体、鼠标拖动，或其他运动源。
- 运动相关算法（速度、受力等）。

## 输出
- 每帧构造 `TrailUpdateContext`（见 `../common/trail_update_context.hpp`），字段：
  - `dt`：距上一帧时长（秒）。
  - `emitter_position`：发射点世界坐标。
  - `camera_position`：当前相机位置（可直接读 `scene.main_camera.position`）。
  - `emitting`：是否处于发射状态。

## 每帧调用顺序（三个模块的协作关系）
```
1. motion（或 C 的集成代码）构造 TrailUpdateContext ctx
2. A：ribbon.update(ctx)     B：particle.update(ctx)     ← 更新阶段
3. C：renderer.render_ribbon(...) / renderer.render_particles(...)  ← 渲染阶段
```
原则：**先更新、后渲染**。`view_projection` 由 C 从场景相机计算
（`scene.main_camera.projection() * scene.main_camera.view()`）。

## 说明
- 当前 Dandelion 的物理模拟三函数仍是占位：
  - `Scene::simulation_update()`（`src/scene/scene.cpp:292`）
  - `Object::update()`（`src/scene/object.cpp:50`）
  - `forward_euler_step()`（`src/simulation/solver.cpp:16`）
  是否实现、如何驱动，由 B 决定并推进。
- 若采用"鼠标拖动物体"方案，发射点来源也在此模块实现。
- 相机位置可直接读取 `scene.main_camera.position`。

## 由 B 创建的文件（计划，待 B 补充）
- `emitter.hpp` / `emitter.cpp`（或其他运动源实现）
- 也可以只提供一个"构造 `TrailUpdateContext`"的辅助函数，由 C 在每帧调用
