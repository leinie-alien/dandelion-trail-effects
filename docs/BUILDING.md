# 构建、启动与验证

本指南对应 `feature/trail-final`。已验证环境：Windows 11、Visual Studio 2022 MSVC x64、CMake 3.24+、OpenGL 3.3+。源码路径请使用英文字母。仓库自带 `deps/` 源码依赖；主程序与测试直接编译 `src/utils/ray.cpp`、`aabb.cpp`、`bvh.cpp`，**不需要下载或链接 dandelion-ray / dandelion-bvh 预编译库**。

## 配置与 Release 构建

在源码根目录打开 PowerShell：

```powershell
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target dandelion --parallel 4
.\run_dandelion.bat
```

`run_dandelion.bat` 可从任意目录调用：它先检查 `build\Release\dandelion.exe` 与 `build\resources\trail\shaders\trail.vert` 是否存在，缺失时给出明确提示；随后将工作目录设为 `build` 并启动程序。CMake Configure 通过 `file(COPY ...)` 把 `resources/` 复制到 `build/resources/`（Shader、纹理、字体与图标）；新增或修改资源后需重新执行 Configure。也可以进入 `build` 目录手动运行 `Release\dandelion.exe`，但不要从其他工作目录启动，否则相对资源路径无法解析。

`demo/trail_demo_B`、`demo/trail_demo_B2`、`demo/trail_demo_B3` 是成员 B 的独立验证程序，在主 `CMakeLists.txt` 中默认注释关闭；正式 Trail Lab 功能完整集成在 `dandelion` 主程序中，无需构建这些 demo。

示例模型 `examples/cube.obj` 与 `examples/bunny.obj` 随仓库跟踪（`.gitignore` 的 `*.obj` 规则带 `!examples/cube.obj`、`!examples/bunny.obj` 例外；Bunny 已调整为面向 +X 并水平居中），可直接通过 `File → Import File as a Group` 导入用于 Scene Object / Mouse Drag 演示。Scene Object 通用 `Trail Scale` 默认为 2.0（Cube 推荐 2.0）；演示 Bunny 时在 GUI 中手动设置 `Attach Offset = (-0.72, 0.30, -0.12)`、`Trail Scale = 4.0`、`Orient to Motion = ON`（Mouse Drag 演示再勾选 `Mouse Drag`），不对文件名或包围盒做特殊缩放/偏移逻辑。

## 自动化测试

```powershell
cmake -S test -B build-test -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc" -DCMAKE_BUILD_TYPE=Release
cmake --build build-test --config Release --target test --parallel 4
Push-Location build-test
.\Release\test.exe '[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source],[mouse-input]'
.\Release\test.exe '[basic]'
.\Release\test.exe
Pop-Location
```

- 第一个过滤运行全部 Trail 专项用例，覆盖 `[trail-source]` 与 `[mouse-input]`。
- 第二个过滤运行基础用例。
- 不带过滤运行全量测试；必须在 `build-test` 目录下运行，因为原 Dandelion 几何/渲染用例使用 `../input`、`../ans` 相对路径。不要为了跑通全量测试自行生成或替换参考样本。
- Wave 曲率自适应对照的离线辅助程序位于 `tools/wave_adaptive_analysis/`，独立 CMake 目标直接复用 `src/trail/ribbon/ribbon_trail.cpp`；其参数、构建/运行命令、误差计算方法与预期输出见该目录 `README.md`，构建目录位于被忽略的 `build/` 下，不提交编译产物。

## GitHub Actions

`.github/workflows/windows-build-test.yml` 在 `windows-2022` runner 上执行：

1. `actions/checkout@v4`、`ilammy/msvc-dev-cmd@v1`、`lukka/get-cmake@latest`；
2. Configure 并构建 Release 主程序 `dandelion`；
3. Configure 并构建 Release 测试目标 `test`；
4. 运行全部 Trail 专项过滤（同上，含 `[trail-source]`、`[mouse-input]`）；
5. 运行 `[basic]` 过滤。

工作流不再下载官方预编译 Dandelion 库（`ray/aabb/bvh` 均由源码编译）。全量测试中依赖缺失官方样本的三个既有失败不在 CI 中运行，原因见下节；CI 因此只把 Trail 专项与基础用例作为通过门槛。

## 测试结果与已知限制

2026-12-19 最终交付阶段（v1.0.0）与 v1.1.0 阶段均用 `git archive HEAD` 导出仅含 Git 跟踪文件的干净目录，重新 Configure 并构建 Release 主程序与测试目标；在干净构建上启动 GUI 验证了八套预设、Scene Object 自主运动、Mouse Drag、Mouse Cursor、Geometry Debug 与参数修改功能，并验证 `tools/wave_adaptive_analysis/` 可复现预期输出。随后完成 Physical Properties 始终显示/运行时只读、Scene Object Trail Scale 修复，以及最新一轮 Bunny 尾部附件偏移、`Orient to Motion`、Showcase 编辑辅助隐藏与通用 Trail Scale 默认值恢复（2.0）。在当前 `feature/trail-final` 工作区重新构建 Release 主程序与测试目标，运行下表测试，并在真实 Release GUI 中验收 Bunny 八套预设配对、Mouse Drag S 形路径、自动转向/停止淡出、Workspace/Showcase 对比、Velocity/Force 自主运动、Cube 默认 2.0、Motion Emitter 八套预设与 Mouse Cursor：

| 范围 | 用例 | 断言 | 结果 |
| --- | --- | --- | --- |
| Trail 专项（`[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source],[mouse-input]`） | 50 | 7624 | 全部通过 |
| 其中 `[trail-source]` | 6 | 382 | 全部通过 |
| 其中 `[mouse-input]` | 6 | 668 | 全部通过 |
| `[basic]` | 2 | 15 | 全部通过 |
| 全量测试 | 55 | 7642 | 52 例通过 / 3 例失败；7639 条断言通过 / 3 条失败 |

三个既有失败均源于原 Dandelion 测试缺少仓库未提供的官方样本，与 Trail 改动无关：

1. `Loop Subdivision`：加载 `../input/geometry/cube.obj` 失败；
2. `Rasterizer Renderer`：找不到 `../input/rendering` 样本；
3. `Whitted Renderer`：找不到 `../input/rendering` 样本。

核对 Git 跟踪文件后确认 `input/`、`ans/` 目录不存在（`.gitignore` 也忽略 `test/input/`、`test/ans/`）。测试源码与失败输出均如实保留，未修改测试或伪造样本；因此**不能声称全量测试通过**。若课程提供官方样本，将其放到仓库根目录 `input/`、`ans/` 后按原路径重测即可。

其他限制：

- 仅验证 Windows / MSVC x64 工具链；未验证 Linux/macOS。
- 物体物理为最小固定步运动学（常量加速度积分，无碰撞检测/动量响应）；`Use BVH` 目前不改变碰撞行为。
- Object 无角速度字段；自转仍通过 Layout 页调整旋转，Scene Object 的 `Orient to Motion` 仅按实际水平位移绕世界 Y 轴平滑转向（不是物理角速度）；Attach Offset 为零时物体仅自转/原地转向不会发射拖尾。
- `examples/bunny.obj` 文件头仅有 Blender v3.0.1 导出信息，无作者/许可元数据（由使用者在课程工作区提供）；本仓库不推定其许可，公开再分发前需确认来源与授权。
- 星星/圆点 PNG 的原始素材作者与授权尚未确认；元数据无作者/许可字段（仅 ICC、350 DPI、Celsys Studio Tool），公开再分发前需由提供者补充确认，详见 `resources/trail/textures/README.md`。
- 程序默认不限帧；核显在 OBS 录屏与硬件加速视频同时运行的高负载下曾触发驱动 TDR，重启后恢复，未通过修改渲染器绕过，详见 [Trail Source 指南](TRAIL_SOURCE_GUIDE.md#附录驱动故障记录与恢复说明)。
