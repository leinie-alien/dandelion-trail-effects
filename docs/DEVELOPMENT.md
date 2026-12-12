# Trail Effects — 团队开发说明（DEVELOPMENT）

项目：XJTU-Graphics 计算机图形学课程大作业 · Dandelion 框架

> **构建与运行说明**：本工程统一用 CMake 命令行构建，与 IDE 无关。
> 所有 configure / 编译 / 运行 / 测试命令，以及预编译库获取、常见错误解决，
> 请以 **`docs/BUILDING.md`** 为准（首次构建先读它）。

## 一、三人分工

| 成员 | 负责模块 | 目录 |
|---|---|---|
| A | Ribbon Trail 条带拖尾、轨迹采样、条带网格生成、生命周期、几何优化 | `src/trail/ribbon/` |
| B | Particle Trail 粒子拖尾、粒子生成/更新、粒子生命周期、物理运动与运动控制 | `src/trail/particle/`、`src/trail/motion/` |
| C | 公共工程与接口、GPU 渲染整合（TrailRenderer）、Shader 与纹理、GUI、最终演示 | `src/trail/common/`、`src/trail/effects/`、`src/trail/gui/`、`resources/trail/` |

## 二、目录职责

```
src/trail/
  common/    公共数据结构（C 维护，其他成员不得私自改动）
  ribbon/    条带算法（A）
  particle/  粒子算法（B）
  motion/    运动控制 / 发射点来源（B）
  effects/   GPU 渲染整合（C）
  gui/       拖尾控制面板（C）
resources/trail/
  shaders/   拖尾 Shader（C）
  textures/  拖尾纹理（C）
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
- 各成员在自己分支上开发，涉及公共接口 / CMake 的修改先沟通，再合入 `main`。

## 四、文件修改边界

- `src/trail/common/` 与根 `CMakeLists.txt` 的公共修改：**只由 C 改**。
- A 尽量只改 `src/trail/ribbon/`。
- B 尽量只改 `src/trail/particle/` 与 `src/trail/motion/`。
- C 改 `src/trail/effects/`、`src/trail/gui/`、`resources/trail/`、`docs/BUILDING.md`、`docs/INTERFACE.md`。

## 五、公共接口修改规则

- 公共数据结构（`src/trail/common/`）与接口文档（`docs/INTERFACE.md`）的权威定义以 **`docs/INTERFACE.md`** 为准。
- 修改 `src/trail/common/` = 修改公共接口，**必须先与三方沟通**。
- 变更优先向后兼容；变更后同步更新 `docs/INTERFACE.md` 与相关模块 README。
- 未经 C 同意，A / B 不得绕过公共数据结构直接互相调用对方内部实现。

## 六、代码提交规范

- **不要提交**：`build/`、`build-test/`、`*.exe`、`*.obj`、日志文件、临时文件。
- `.gitignore` 已覆盖：`build/`、`build-test/`、`*.exe`、`deps/dandelion-*.lib`、`*.log`。
- 预编译库（`deps/dandelion-*.lib`）被 Git 忽略，**不要提交**；获取方式见 `docs/BUILDING.md` §4。
- 提交前检查 `git status`：只应包含你本模块的文件。
- Commit message 用中文或英文，须说明改动内容（如 `feat: ...` / `fix: ...`）。
- 涉及公共接口或 CMakeLists 的改动，先沟通再合入。
