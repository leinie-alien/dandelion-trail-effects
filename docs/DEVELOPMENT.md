# Trail Effects — 团队开发说明（DEVELOPMENT）

项目：XJTU-Graphics 计算机图形学课程大作业 · Dandelion 框架

> **构建与运行说明**：本工程统一用 CMake 命令行构建，与 IDE 无关。
> 所有 configure / 编译 / 运行 / 测试命令及常见错误解决，
> 请以 **`docs/BUILDING.md`** 为准（首次构建先读它）。

## 一、三人分工

| 成员 | 负责模块 | 目录 |
|---|---|---|
| A | Ribbon Trail 条带拖尾、轨迹采样、条带网格生成、生命周期、几何优化 | `src/trail/ribbon/` |
| B | Particle Trail 粒子拖尾、粒子生成/更新、粒子生命周期、物理运动与运动控制 | `src/trail/particle/`、`src/trail/motion/` |
| C | 公共工程与接口、GPU 渲染整合（TrailRenderer）、Shader 与纹理、GUI、最终演示 | `src/trail/common/`、`src/trail/effects/`、`src/trail/gui/`、`resources/trail/` |

**自主设计边界**：本文档与各模块 README 只约定——各成员**要交付什么**（任务）、**哪些文件归谁**、
**公共数据与接口约定**、**每帧交接方式**、**基础验收标准**。**不规定内部算法**：
条带截面构造、轨迹采样算法、条带方向/UV 计算、粒子运动方程、初速度分布、颜色/大小变化曲线、
样条曲线等，均由对应成员自主设计与实现。

## 二、目录职责

```
src/trail/
  common/    公共数据结构（C 维护，其他成员不得私自改动）
  ribbon/    条带算法（A）
  particle/  粒子算法（B）
  motion/    运动控制 / 发射点来源（B）
  source/    数据源与鼠标交互：ObjectTrailSource、MouseTrailSource、ObjectDragController、viewport_math（C 扩展）
  effects/   GPU 渲染整合（C）
  gui/       拖尾控制面板（C）
resources/trail/
  shaders/   拖尾 Shader（C）
  textures/  拖尾纹理（B 提供粒子贴图，C 负责正式渲染接入）
docs/
  BUILDING.md     构建与运行说明（团队统一执行）
  INTERFACE.md    公共接口权威说明
  DEVELOPMENT.md  本文件（分工与协作规则）
```

每个模块的 README 说明了输入 / 输出 / 文件归属，先读 `src/trail/<模块>/README.md`。

## 三、Git 分支约定

- `main`：稳定版本，只有经过验证的改动才能合入。
- `feature/ribbon`：A 的开发分支。
- `feature/particle`：B 的开发分支。
- `feature/render`：C 的开发分支。
- `feature/trail-final`：最终集成与交付分支；主程序、资源和演示指南均以此分支为准。
- 各成员在自己分支上开发；涉及公共接口的修改先沟通。CMake 修改由实际新增/调整源文件的成员同步完成，提交时说明影响的构建目标。

## 四、文件修改边界

- `src/trail/common/` 的公共数据结构由 C 维护；其他成员修改前先与三方沟通。
- A 尽量主要修改 `src/trail/ribbon/`。
- B 尽量主要修改 `src/trail/particle/` 与 `src/trail/motion/`。
- C 主要修改 `src/trail/effects/`、`src/trail/gui/`、`resources/trail/`，并负责最终渲染集成。
- **CMakeLists.txt 由全体成员共同维护**：谁新增或调整 `.cpp` / 测试源文件，谁就可以同步登记到根 `CMakeLists.txt` 或 `test/CMakeLists.txt`；提交时说明对应构建目标。
- **A / B 不负责 OpenGL 渲染**：渲染统一由 C 的 `TrailRenderer`（`src/trail/effects/`）完成；A / B 只需产出 CPU 数据（`RibbonMeshData` / 粒子数组）。

## 五、公共接口修改规则

- 公共数据结构（`src/trail/common/`）与接口文档（`docs/INTERFACE.md`）的权威定义以 **`docs/INTERFACE.md`** 为准。
- 修改 `src/trail/common/` = 修改公共接口，**必须先与三方沟通**。
- 变更优先向后兼容；变更后同步更新 `docs/INTERFACE.md` 与相关模块 README。
- 未经 C 同意，A / B 不得绕过公共数据结构直接互相调用对方内部实现。

## 六、基础验收标准

仅规定最终效果与交付要求，不规定实现方式：

**A（条带）**
- 能够生成连续的条带拖尾。
- 能够正确管理轨迹生命周期。
- 停止发射后，已有拖尾能自然消失。
- 输出符合 `RibbonMeshData` 的数据约定。

**B（粒子）**
- 能够持续生成粒子。
- 粒子能够正常运动。
- 能够正确管理粒子生命周期。
- 停止发射后，已有粒子能自然消失。
- 输出符合 `ParticleInstanceData` 的数据约定。

**C（渲染整合）**
- 能够用合成数据完成最小渲染验证。
- 能够接入 A、B 的实际输出。
- 能够在 Dandelion Preview 中展示效果。

## 七、代码提交规范

- **不要提交**：`build/`、`build-test/`、`*.exe`、`*.obj`、日志文件、临时文件。
- `.gitignore` 已覆盖：`build/`、`build-test/`、`*.exe`、`deps/dandelion-*.lib`、`*.log`。
- 当前主程序与测试直接编译 `ray/aabb/bvh` 源码，无需 `deps/dandelion-*.lib`。旧库仍被 Git 忽略，不要提交。
- 提交前检查 `git status`：只应包含你本模块的文件。
- Commit message 用中文或英文，须说明改动内容（如 `feat: ...` / `fix: ...`）。
- 涉及公共接口的改动先沟通；CMakeLists 改动不限定由 C 负责，但必须确保主程序 / 测试目标登记完整，并在提交说明中标明。
