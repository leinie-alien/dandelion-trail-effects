# effects — GPU 渲染整合（C 负责）

## C 负责什么
- `TrailRenderer`：把 A、B 产出的 CPU 数据上传 GPU 并绘制。
- 拖尾 Shader 与纹理管理（资源位于 `resources/trail/`）。
- 拖尾的 GL 状态管理（混合、深度测试等）。

## 类接口（由 C 实现，A/B 不需要关心）

```cpp
// src/trail/effects/trail_renderer.hpp
#pragma once
#include <vector>
#include <Eigen/Core>
#include "../common/ribbon_mesh_data.hpp"
#include "../common/particle_instance_data.hpp"

class TrailRenderer
{
public:
    void initialize();                                                   // GL 上下文就绪后调用一次：创建 Shader 与 GL 资源
    void render_ribbon(const RibbonMeshData& data,
                       const Eigen::Matrix4f& view_projection);          // 上传并绘制条带（GL_TRIANGLES）
    void render_particles(const std::vector<ParticleInstanceData>& particles,
                          const Eigen::Matrix4f& view_projection,
                          const Eigen::Vector3f& camera_right,
                          const Eigen::Vector3f& camera_up);            // 粒子：Billboard 四边形（两个三角形/粒子）
    void shutdown();                                                     // 窗口销毁前调用：释放 GL 资源
};
```

### 每个函数的分工
| 函数 | 职责 | 调用时机 |
|---|---|---|
| `initialize` | 创建拖尾 Shader、VAO/VBO/EBO 等 GL 资源 | GL 上下文初始化后一次（参考 `PreviewRenderer::compile_shaders()` 的时机） |
| `render_ribbon` | 上传 `RibbonMeshData` 并绘制；`view_projection` 为 Matrix4f（与 Dandelion uniform 约定一致） | 每帧，A 更新之后 |
| `render_particles` | 把存活粒子渲染为面向相机的 Billboard 四边形（每个粒子两个三角形）；`camera_right/up` 由调用方从相机 view 矩阵行向量取得（`view.block<1,3>(0,0).transpose()` 为 right，`view.block<1,3>(1,0).transpose()` 为 up） | 每帧，B 更新之后 |
| `shutdown` | 释放 Shader 与 GL 缓冲 | `glfwDestroyWindow` 之前（参考 `delete_shaders()`/`delete_drawable_resources()`） |

### 数据交接关系
```
A ── RibbonMeshData ──┐
                      ├──> TrailRenderer（C）──> GPU
B ── vector<ParticleInstanceData> ──┘
```
- C **只读取** `RibbonMeshData` 与粒子数组，不访问 A / B 的内部算法状态。
- 空数据必须安全处理（直接返回，不绘制）。

## 接入位置（已在工程分析中确定）
- 新增 `TrailRenderer` 由 `PreviewRenderer` 持有。
- 绘制调用插入 `PreviewRenderer::render()` 中：选中物体线框之后、
  `glDisable(GL_DEPTH_TEST)`（`src/render/preview_renderer.cpp:150 / 153`）之前。
- 拖尾 Shader 在 `PreviewRenderer::compile_shaders()`（`src/render/preview_renderer.cpp:32`）中初始化。
- 需要新增的能力：纹理管线、`Shader::set_uniform` 的 int 重载、混合开关。

## 由 C 创建的文件
- `src/trail/effects/trail_renderer.hpp`
- `src/trail/effects/trail_renderer.cpp`
- `resources/trail/shaders/trail.vert` / `trail.frag`
- 纹理（`resources/trail/textures/`）

> 最小可运行示例见 `docs/INTERFACE.md` §"最小使用示例（C）"。
