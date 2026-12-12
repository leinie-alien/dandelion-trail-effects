# Trail Effects 工程构建与运行说明（BUILDING）

> 本说明以 **CMake 命令行**为统一、权威的构建方式，与具体 IDE 无关。
> IDE（VS Code / Visual Studio / CLion 等）只负责编辑、调试与代码导航；
> 配置、编译、链接、测试统一用下面这些命令完成。
>
> 默认以**当前已经实测通过的 Windows + MSVC（Visual Studio 2022）+ CMake** 环境为例。
> 未经实测的命令会明确标注【未实测】。

## 0. 工具链角色澄清（先读这一节）

| 角色 | 在本工程中是什么 | 谁负责 |
|---|---|---|
| IDE | 编辑、调试、代码导航。**不参与构建** | 各成员自选（VS Code / VS / CLion 均可） |
| CMake | 工程配置与构建组织（生成构建工程） | 命令统一执行 |
| 编译器 | 实际编译 C++ 代码 | MSVC（Visual Studio 2022） |
| 构建工具 | 在 CMake 生成后实际驱动编译/链接 | MSBuild（Visual Studio 生成器自带） |
| 第三方依赖 | 编译与链接所需的库 | 见 §4 |

> **兼容性边界（必须如实说明）**：本工程当前链接的预编译库（`dandelion-ray/bvh`，见 §4）
> 是 **MSVC 格式**的静态库，因此团队构建默认要求 **MSVC（VS 2022）工具链**。
> 我们不宣称已支持 GCC / Clang。若某个成员要用 MinGW/GCC/Clang，
> 必须先从官方 Release 下载对应编译器版本的预编译库（见 §4），且该路径**尚未实测**。

## 1. 项目构建环境

- **操作系统**：Windows 10 / 11（x64）。（官方也支持 macOS / Linux，但本团队以 Windows 为准）
- **GPU / 驱动**：支持 OpenGL ≥ 3.3 Core Profile（实测环境为 OpenGL 4.6）。
- **官方限制**（来自 `docs/build.dox`）：
  - 源码目录**必须位于全英文路径**下（源码含 UTF-8 中文，Windows 默认 GBK 会引发问题）。
  - 不建议虚拟机 / WSL 运行（OpenGL 支持不可靠）。
  - 仅支持 Debug 与 Release 两种构建类型。

## 2. 必需工具及版本

| 工具 | 要求 | 本机实测版本 |
|---|---|---|
| Visual Studio | 2022（含"C++ 桌面开发"工作负载，即 MSVC + MSBuild） | VS 2022 Community，MSVC 14.44.35207，MSBuild 17.14 |
| CMake | ≥ 3.24（根 `CMakeLists.txt` 与 `test/CMakeLists.txt` 的 `cmake_minimum_required`） | 4.2.0-rc3（本机实测版本） |
| Git | 任意可用版本 | — |
| 终端 | PowerShell 或 CMD 均可（推荐 Windows Terminal + PowerShell） | — |

> 不要求安装任何 IDE。只装 "Visual Studio Build Tools" 也可以（含 MSVC 命令行编译器）。

## 3. 首次 Clone 后的准备工作

以三人的 `main` 分支为例（分支约定见 `DEVELOPMENT.md`）：

```bash
git clone <你的仓库地址> dandelion
cd dandelion
```

然后逐项检查：

1. **工具就绪**：VS 2022（MSVC）、CMake、Git 已安装（§2）。
2. **目录检查**：
   ```bash
   ls deps/          # 应看到 Eigen/assimp/catch2/glad/glfw/imgui/nlohmann_json/spdlog/stb + portable-file-dialogs.h
   ls resources/     # 应看到 icons/、shaders/、字体
   ls src/trail/     # 应有 common/ribbon/particle/motion/effects/gui 六个目录
   ```
   注意：`build/` 与 `build-test/` 是构建产物，克隆后**不存在**，这是正常的。
3. **获取预编译库**：`deps/` 中的 `dandelion-ray/bvh` 四个 `.lib` 被 Git 忽略，克隆后**不存在**，必须先补齐（§4）。
4. **环境变量**：确保 `TEMP` / `TMP` 指向长路径（§5 有命令）。
5. **路径检查**：确认整个项目路径为全英文。

## 4. 第三方依赖获取

**已随源码提供的依赖**（`deps/` 目录，不需要额外下载）：
- GLFW、Assimp、nlohmann/json、Eigen、Dear ImGui、glad、stb_image、spdlog、Catch2、portable-file-dialogs。
- 其中 GLFW / Assimp / nlohmann_json 由 CMake 从源码编译；ImGui / glad 直接编译进主程序。

**需要单独获取的预编译静态库（重点）**：

| 文件 | 用途 | 是否在 deps/ | 说明 |
|---|---|---|---|
| `dandelion-ray.lib` | 射线求交实现（Release） | 需自行放入 | 官方预编译 |
| `dandelion-ray-debug.lib` | 射线求交实现（Debug） | 需自行放入 | 官方预编译 |
| `dandelion-bvh.lib` | BVH 加速（Release） | 需自行放入 | 官方预编译 |
| `dandelion-bvh-debug.lib` | BVH 加速（Debug） | 需自行放入 | 官方预编译 |

- **来源**：官方文档（`docs/build.dox` §dependencies）说明这些库由 `aabb.cpp / bvh.cpp / ray.cpp` 编译而来，
  需从 **XJTU-Graphics/dandelion 的 GitHub 或 Gitee Release** 下载与操作系统 / 编译器匹配的版本：
  - GitHub：`https://github.com/XJTU-Graphics/dandelion` → Releases
  - Gitee：`https://gitee.com/xjtu-graphics/dandelion` → Releases
  - Windows 的 MSVC（VS2022）版本与当前工程匹配。带 `-debug` 后缀的用于 Debug 模式。
- **放置**：四个文件都放到 `deps/` 目录下（CMakeLists 已写好链接指令）。
- **兼容性**：这些库必须与编译器匹配（MSVC 版 / GCC 版 / Clang 版不同）。当前工程用 MSVC。
- **许可证**：Dandelion 工程许可证为 **MPL-2.0**（仓库 `LICENSE`）。允许团队成员使用与内部共享（保留出处）；
  若公开分发需遵守 MPL 条款（文件级 copyleft、提供源码）。具体这批文件的获取批次【待确认】。

**团队共享方案建议**：
- 首选：每个成员按上面从官方 Release 下载（保证版本一致、来源可靠）。
- 备选：由 C 把四个 `.lib` 放到团队私有网盘 / 聊天群里，成员手动放入各自 `deps/`（内部共享符合 MPL-2.0）。
- **不要提交到 GitHub 仓库**（`deps/dandelion-*.lib` 已在 `.gitignore` 中忽略）。

## 5. 首次 CMake Configure

> 两个工程（主程序 `dandelion` 与测试程序 `test`）是**两个独立的 CMake 项目**，需要分别 configure。
> 主程序构建目录 `build`，测试程序构建目录 `build-test`。

**步骤 0 —— 环境变量（重要）**：

部分 shell（如 Git Bash）里 `TEMP`/`TMP` 可能是 8.3 短路径（如 `C:\Users\LEINIE~2\...`），
会导致 MSBuild 报 `MSB4018 / E_ACCESSDENIED`（FileTracker 错误）。构建前设置成长路径：

PowerShell：
```powershell
$env:TEMP = "$env:LOCALAPPDATA\Temp"
$env:TMP  = "$env:LOCALAPPDATA\Temp"
```
CMD：
```bat
set TEMP=%LOCALAPPDATA%\Temp
set TMP=%LOCALAPPDATA%\Temp
```

**步骤 1 —— Configure（必须带 `/EHsc`，已实测）**：

PowerShell / CMD 均可（命令一致）：
```powershell
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
cmake -S test -B build-test -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
```

> 为什么必须带 `/EHsc`（已实测）：当前环境（CMake 4.2.0-rc3）configure 时不加该参数，
> MSVC 编译 Dandelion 源码时因未启用异常处理产生警告 **C4530**，被工程 `/WX`（警告即错误）
> 升级为致命错误 **C2220**，构建直接失败。官方 `build.dox` 的命令未含此参数，可能与 CMake 版本行为
> 差异有关；团队统一显式指定以保证稳定。**删除 build 目录重建时不能漏掉此参数。**

Configure 成功后应看到类似：
```
Configuring done
Generating done
Build files have been written to: .../build
```

## 6. 主程序编译

```powershell
cmake --build build --config Release --parallel 8
```
- 首次编译会先编译 GLFW / Assimp / zlib / nlohmann_json（从源码），耗时较长（约 10–25 分钟）。
- 可指定目标：`cmake --build build --config Release --target dandelion --parallel 8`。
- 切换构建类型（Multi-config / MSBuild）不需要重新 configure，改 `--config` 即可：
  `--config Debug` 或 `--config Release`。

## 7. 测试程序编译

```powershell
cmake --build build-test --config Release --parallel 8
```
- 测试程序只链接 Assimp / nlohmann_json / 预编译库 / Catch2，不含 GUI 与平台代码。

## 8. 日常增量编译

改代码后，只重新编译对应工程（增量编译，很快）：

| 情况 | 命令 |
|---|---|
| 只改主程序相关源码 | `cmake --build build --config Release --parallel 8` |
| 只改测试相关源码 | `cmake --build build-test --config Release --parallel 8` |
| 两个都要 | 上面两条都执行 |

## 9. 主程序运行

**必须在 `build` 目录下运行**（资源按"当前工作目录"相对路径加载，`resources/` 被拷贝到 `build/`）：

PowerShell：
```powershell
cd build
.\Release\dandelion.exe
```
CMD：
```bat
cd build
Release\dandelion.exe
```
- 若从其他目录启动，会报 "Failed to compile shader" 等资源加载错误。
- 日志输出是调试的重要参考，建议在终端里运行（官方推荐）。

## 10. 单元测试运行

```powershell
# 单个测试（本次基础实验的验收测试）
.\build-test\Release\test.exe "Transformation"
.\build-test\Release\test.exe "Perspective Projection"

# 查看全部测试名
.\build-test\Release\test.exe --list-tests

# 运行全部测试
.\build-test\Release\test.exe
```
- 全部通过时输出 `All tests passed`，退出码 0。
- 测试程序共 5 个用例：Transformation、Perspective Projection、Loop Subdivision、
  Rasterizer Renderer、Whitted Renderer（后两者当前为占位实现，测试可能失败/相关功能未完成）。

## 11. 重新配置工程

**删除了 build 目录 / 更换环境 / 想干净重建时**：先删除目录，再重新 configure（必须带 `/EHsc`）。

> 注意：删除目录的命令在 PowerShell 与 CMD 中**不同**——`Remove-Item` 是 PowerShell 命令，
> **不是 CMD 命令**；CMD 请用 `rmdir`。

PowerShell：
```powershell
# 主程序
Remove-Item -Recurse -Force build
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
cmake --build build --config Release --parallel 8

# 测试程序
Remove-Item -Recurse -Force build-test
cmake -S test -B build-test -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
cmake --build build-test --config Release --parallel 8
```

CMD：
```bat
REM 主程序
rmdir /s /q build
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
cmake --build build --config Release --parallel 8

REM 测试程序
rmdir /s /q build-test
cmake -S test -B build-test -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
cmake --build build-test --config Release --parallel 8
```

**修改了 `CMakeLists.txt`（如新增 .cpp 文件）**：不需要删目录。直接重新 configure 一次即可
（CMake 会在下次构建时自动检测，显式执行更稳妥）：
```powershell
cmake -S . -B build
cmake -S test -B build-test
```
> 注意：显式重新 configure 时如果**不带** `-DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"`，
> 缓存中的旧值会被保留（首次设置过就在缓存里）。**只有删除 build 目录后才必须重新带上该参数。**

## 12. 新增 .cpp 文件后的 CMake 修改

`CMakeLists.txt` 用显式源码列表组织（主程序 `dandelion` 与测试 `test` 是两套）。**根 `CMakeLists.txt` 由 C 统一维护**。

- **主程序（根 `CMakeLists.txt`）**：新增的 Trail `.cpp` **必须**加入主程序源码列表，
  否则不会被编译。在对应的源码列表变量中追加新文件路径，例如 `src/trail/effects/` 下的新文件可加到：
  ```cmake
  set(DANDELION_TRAIL_SOURCES
      src/trail/effects/trail_renderer.cpp
      ...
  )
  ```
  并确保该变量出现在 `set(SOURCES ...)` 中，然后重新 configure + build。
- **测试程序（`test/CMakeLists.txt`）**：**只在需要编译相关模块或编写单元测试时**，
  才把对应源文件加入 `set(TEST_SOURCES ...)` 或 `SOURCES`。平时不需要的模块源文件不必加入测试工程。
- 头文件（`.hpp`）不需要登记到 CMakeLists，被 `#include` 即可。

## 13. 常见编译错误及解决方法

| 现象 | 原因 | 解决 |
|---|---|---|
| `MSB4018` / `E_ACCESSDENIED` / FileTracker / MSBuild 无法启动 CL.exe | `TEMP`/`TMP` 是 8.3 短路径 | 设置长路径（§5 步骤 0） |
| `C4530`（未启用异常处理）被 `C2220` 升级为错误 | configure 时漏了 `/EHsc` | 带 `-DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"` 重新 configure |
| 链接报找不到 `dandelion-ray.lib` / `dandelion-bvh.lib` | 预编译库未放入 `deps/` | 按 §4 获取四个 `.lib` 放入 `deps/` |
| 启动后日志报 "Failed to compile shader" | 不在 `build` 目录运行，找不到 `resources/` | 在 `build` 目录下运行（§9） |
| 启动即崩溃（退出码 0xC0000409） | 工作目录不对导致资源/日志写入失败 | 从 `build` 目录启动 |
| 编译警告 C4819（代码页问题） | 源码含中文但未用 `/utf-8`，或路径含非英文 | 确认路径为全英文；项目已用 `/utf-8`（`CompilerFlags.cmake`） |
| Render 页签"Render to Image/Save Image"闪退 | 离线渲染（Rasterizer/Whitted）仍是课程占位实现 | 拖尾不依赖该功能；如需使用需先实现对应实验（不属于本次构建问题） |

---

## 附：关于 IDE 的说明

- 三个成员可以使用**不同的 IDE**，只要都基于同一个 CMake 工程配置即可：
  - **Visual Studio**：打开 `build\dandelion.sln`，选择 Release 配置后 F5 / Ctrl+F5 运行。
    注意不要用 VS 重新配置 CMake（会丢掉 `/EHsc`）；日常构建仍用命令行。
  - **VS Code / CLion**：指向 CMake 生成的构建目录，或按命令行的 configure/build 流程操作。
- 无论哪种 IDE，**权威构建流程始终是上面这些 CMake 命令行命令**。IDE 只是入口，不改变工程本身。
- 若在 IDE 里运行主程序报 shader 加载失败，把运行工作目录设为 `build` 目录。
