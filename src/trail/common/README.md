# common — 公共数据结构（C 维护）

本目录存放三个模块共用的数据结构，**只允许 C 修改**。
A、B 若需要改动接口，必须先与 C 沟通，禁止私自改动。

## 文件
- `trail_update_context.hpp`：每帧更新上下文（`dt` / `emitter_position` / `camera_position` / `emitting`）。
- `ribbon_mesh_data.hpp`：条带拖尾 CPU 网格数据（`positions` / `uvs` / `colors` / `indices`）。
- `particle_instance_data.hpp`：粒子实例数据（`position` / `size` / `color` / `normalized_age`）。

## 约定
- 所有坐标均为世界坐标系。
- `colors` / `color` 使用 RGBA（`Eigen::Vector4f`），A 通道用于拖尾透明度渐隐。
- 字段含义、单位与生命周期约定的完整说明见 `docs/INTERFACE.md`。

## 修改边界
- 修改本目录文件 = 修改公共接口，必须通知 A、B、C 三方。
- 新增字段需评估 GPU 上传方式（现有 `GL::ArrayBuffer<T,size>` / `GL::ElementArrayBuffer` 封装，
  见 `src/platform/gl.hpp`）。
