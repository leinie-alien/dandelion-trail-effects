# Trail Effects

基于 [XJTU-Graphics Dandelion](https://github.com/XJTU-Graphics/dandelion) 的**实时拖尾特效系统**，计算机图形学课程三人小组大作业。

在 Dandelion 框架中实现多种实时拖尾效果：条带拖尾（Ribbon Trail）、粒子拖尾（Particle Trail），以及配套的生命周期管理、交互/物理运动、自定义 Shader、拖尾纹理与 GUI 参数控制。

---

## 1. 项目简介

拖尾（Trail）是游戏中常见且重要的视觉反馈手段：技能轨迹、高速运动残影、特效发射物等，都能通过拖尾增强动作的清晰度与观赏性。本项目的目标是在课程提供的 Dandelion 框架内，实现一套可复用的实时拖尾特效系统。

- **解决什么问题**：Dandelion 原生提供场景布局、离线渲染、网格编辑与基础模拟能力，但**没有实时拖尾能力**。本项目为它补齐这一块。条带、粒子两种方案**分别维护独立的数据结构和生成算法**，共享每帧的 `TrailUpdateContext`，并通过统一的 `TrailRenderer` 接入 Dandelion 的实时预览渲染。
- **为什么选择 Dandelion**：课程指定的教学框架，OpenGL 渲染管线、ImGui 界面、相机与场景管理都已就绪，可以聚焦于拖尾本身的算法与渲染，而非从零搭建引擎。
- **总体目标**：
  - 条带拖尾（Ribbon Trail）与粒子拖尾（Particle Trail）两种方案。
  - 拖尾生命周期管理（生成、衰减、消亡）。
  - 鼠标交互或物理运动驱动拖尾发射点。
  - 自定义 Shader 与拖尾纹理。
  - GUI 参数控制与最终效果演示。

## 2. 效果展示

> 截图 / GIF 尚未生成，待效果完成后补充。

| 效果 | 展示 |
|---|---|
| Ribbon Trail 条带拖尾 | TODO |
| Particle Trail 粒子拖尾 | TODO |
| 生命周期变化（生成 → 衰减 → 消亡） | TODO |
| 鼠标交互 / 物理运动驱动 | TODO |
| 动态 Shader 与纹理效果 | TODO |

## 3. 项目功能

### 已完成
- Dandelion 基础工程整理，Windows + MSVC + CMake 构建流程（见 [`docs/BUILDING.md`](docs/BUILDING.md)）。
- `Object::model()` —— 物体模型变换矩阵（`T · R · S`）。
- `Camera::projection()` —— 透视投影。
- 单元测试 `Transformation`、`Perspective Projection` 通过。
- Trail Effects 公共数据接口（`TrailUpdateContext`、`RibbonMeshData`、`ParticleInstanceData`）。
- Particle Trail CPU 基础实现、MotionEmitter 运动控制与对应单元测试（见 `src/trail/particle/`、`src/trail/motion/`）。

### 开发中
- Ribbon Trail 条带几何算法。
- TrailRenderer、Shader、纹理与 Preview 渲染接入。
- GUI 参数控制与效果演示。

### 后续集成
- 将 Ribbon / Particle 两类 CPU 输出接入统一渲染器。
- 完成生命周期、交互与物理运动的端到端演示。
- 整理效果截图 / GIF 与最终录屏。

## 4. 工程目录

```
src/trail/
├── common/    公共数据结构（TrailUpdateContext / RibbonMeshData / ParticleInstanceData）
├── ribbon/    条带拖尾算法
├── particle/  粒子拖尾算法
├── motion/    运动控制与发射点来源
├── effects/   GPU 渲染整合（TrailRenderer、Shader、纹理）
└── gui/       拖尾控制面板
resources/trail/
├── shaders/   拖尾 Shader
└── textures/  拖尾纹理
docs/
├── BUILDING.md     构建与运行说明
├── DEVELOPMENT.md  团队分工与协作规则
└── INTERFACE.md    公共接口说明
```

各目录职责详见对应 [`README`](src/trail/)：

| 目录 | 职责 | 维护人 |
|---|---|---|
| [`common`](src/trail/common/README.md) | 公共数据结构，接口由 C 统一维护 | C |
| [`ribbon`](src/trail/ribbon/README.md) | 条带拖尾几何算法 | A |
| [`particle`](src/trail/particle/README.md) | 粒子拖尾算法 | B |
| [`motion`](src/trail/motion/README.md) | 运动控制、发射点来源 | B |
| [`effects`](src/trail/effects/README.md) | GPU 渲染整合 | C |
| [`gui`](src/trail/gui/README.md) | 拖尾控制面板 | C |

## 5. 小组分工

| 成员 | 职责 |
|---|---|
| **A** | 条带拖尾（Ribbon Trail）、计算几何、动态网格生成、生命周期管理、几何算法优化 |
| **B** | 粒子拖尾（Particle Trail）、粒子生命周期、物理运动、运动控制 |
| **C** | 公共工程与接口、GPU 渲染整合（TrailRenderer）、Shader 与纹理、GUI、最终演示与录屏 |

协作规则见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md)，公共接口定义见 [`docs/INTERFACE.md`](docs/INTERFACE.md)。

## 6. 环境要求

当前工程**实测支持**的环境：

- **操作系统**：Windows 10 / 11（x64）。
- **编译器 / 工具链**：MSVC（Visual Studio 2022）。
- **构建工具**：CMake（≥ 3.24，项目 `CMakeLists.txt` 的最低要求；本机实测 4.2.0-rc3）+ MSBuild。
- **GPU / OpenGL**：≥ OpenGL 3.3 Core Profile（实测 4.6）。
- **第三方依赖**：Dandelion 原有依赖位于 `deps/`（GLFW、Assimp、Eigen、ImGui、Catch2、nlohmann/json 等），以及官方预编译静态库 `dandelion-ray` / `dandelion-bvh`（需从官方 Release 获取，见 [`docs/BUILDING.md`](docs/BUILDING.md) §4）。

> 未经验证的平台与编译器（如 Linux、macOS、MinGW/GCC/Clang）**不宣称支持**。源码目录需为全英文路径。

## 7. 编译与运行

新成员请**先阅读** [`docs/BUILDING.md`](docs/BUILDING.md)，其中包含：

- 首次 Clone 后的准备工作（含预编译库获取）。
- 首次 CMake Configure 与编译命令。
- 日常增量编译、运行、单元测试命令。
- 重新配置工程的注意事项（`/EHsc` 参数、`TEMP/TMP` 环境变量）。
- 常见编译错误与解决方法。

构建以 CMake 命令行统一驱动，不依赖任何特定 IDE。

## 8. 开发协作

- Git 分支约定：
  - `main` —— 稳定版本。
  - `feature/ribbon` —— A 的开发分支。
  - `feature/particle` —— B 的开发分支。
  - `feature/render` —— C 的开发分支。
- **公共接口由 C 维护**。`src/trail/common/` 的改动属于公共接口变更，必须先与三方沟通；具体规则见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) 与 [`docs/INTERFACE.md`](docs/INTERFACE.md)。
- CMakeLists.txt 由全体成员共同维护：新增模块或测试源文件的成员可以直接登记对应构建目标。
- 各成员尽量主要修改自己负责的模块目录。

## 9. 项目进度

- [x] Dandelion 基础工程整理（编译、运行、测试环境）
- [x] `Object::model()` 模型变换矩阵
- [x] `Camera::projection()` 透视投影
- [x] 基础单元测试通过（`Transformation`、`Perspective Projection`）
- [x] Trail 公共目录与初步数据接口
- [x] 团队开发文档（BUILDING / DEVELOPMENT / INTERFACE）
- [ ] Ribbon Trail 条带拖尾
- [x] Particle Trail CPU 基础实现与单元测试
- [x] MotionEmitter 基础运动控制
- [ ] 物理运动 / 鼠标交互驱动发射点（实际鼠标事件尚待集成）
- [ ] TrailRenderer 渲染整合与自定义 Shader
- [ ] 拖尾纹理
- [ ] GUI 控制面板
- [ ] 效果截图 / GIF 与最终演示

## 10. 致谢与开源声明

本项目为计算机图形学课程大作业，基于课程提供的 **XJTU-Graphics Dandelion** 框架开发。

- 原始框架仓库：<https://github.com/XJTU-Graphics/dandelion>（另有 Gitee 镜像：<https://gitee.com/xjtu-graphics/dandelion>）
- 本仓库保留原始工程许可证文件 [`LICENSE`](LICENSE)（**Mozilla Public License 2.0**），本项目遵循该许可证。
- Dandelion 的原始贡献者信息见原始仓库 `README.md` 的 Contributors 部分。
- 项目中额外使用的开源代码 / 资源将按实际情况在相应位置注明来源。
