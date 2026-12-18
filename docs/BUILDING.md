# 构建、启动与验证

本指南对应 `feature/trail-final`。已验证环境：Windows 11、Visual Studio 2022 MSVC x64、CMake 3.24+、OpenGL 3.3+。源码路径使用英文字母。仓库自带 `deps/` 中的源码依赖；主程序和测试直接编译 `src/utils/ray.cpp`、`aabb.cpp`、`bvh.cpp`，不需要额外预编译库。

## 配置与 Release 构建

在源码根目录打开 PowerShell：

```powershell
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target dandelion --parallel 4
.\run_dandelion.bat
```

`run_dandelion.bat` 从任意调用目录都将工作目录设为本检出目录的 `build`，启动 `build/Release/dandelion.exe`，并在程序或 Trail 资源缺失时明确报错。CMake Configure 通过 `file(COPY ...)` 把 `resources/` 拷贝到 `build/resources/`；新增/修改纹理或 Shader 后重新执行 Configure。也可自行在 `build` 目录启动 `Release/dandelion.exe`，不要从另一个检出目录启动。

`demo/trail_demo_B*` 为 B 的独立验证程序，在主 CMake 中默认关闭；无需构建即可使用正式 Trail Lab。

## 测试

```powershell
cmake -S test -B build-test -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc" -DCMAKE_BUILD_TYPE=Release
cmake --build build-test --config Release --target test --parallel 4
Push-Location build-test
.\Release\test.exe '[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source],[mouse-input]'
.\Release\test.exe
Pop-Location
```

测试以 `build-test` 为工作目录；旧几何/渲染用例中的 `../input`、`../ans` 路径以此为基准。不要为了跑全量测试自行生成或替换参考样本。

## 验证结果与已知限制

2026-12-18 使用 `git archive` 从 `8df7c66` 导出仅含 Git 跟踪文件的干净副本，重新 Configure，Release 主程序和测试程序均构建成功；实际启动后五套预设及新增 Shader/纹理均正常。Trail 专项 **31 例、2466 条断言通过**。全量 **36 例中 33 例通过、3 例失败**（2481/2484 条断言通过）。原始 Dandelion 的 `Loop Subdivision`、`Rasterizer Renderer`、`Whitted Renderer` 三个用例依赖仓库未提供的 `input/` 和 `ans/` 样本：前者在加载 `../input/geometry/cube.obj` 时失败，后两者找不到 `../input/rendering`。核对已跟踪文件后确认样本目录不存在；单靠更改工作目录无法补齐样本。这不影响 Trail 专项测试，但不能声称全量通过。保留全部测试源码和失败结果；如课程提供官方样本，放在仓库根目录 `input/`、`ans/` 后按原路径重测。

最终视觉优化后，在 `feature/trail-final` 集成工作区重新构建 Release 主程序与测试目标，使用该目录的 `run_dandelion.bat` 实际启动并验收预设；Trail 专项 **31 例、2470 条断言通过**。新增断言只核对 Hybrid 粒子类型、直线运动及预设相机等配置。此轮没有重新导出干净副本，也没有重新运行缺少官方样本的全量测试；上段的干净构建和全量结果保留为此前验收记录。

六套预设最终验收时再次从当前集成 worktree 构建 Release 主程序与测试目标，使用 `run_dandelion.bat` 启动；Trail 专项 **31 例、2478 条断言通过**。新增 Smoke、Star 光晕与 Cube 参数的断言，不改变 A/B 核心算法。GUI 实机检查了六套预设、三种显示模式、暂停旋转、Reset、Auto Replay 和旧拖尾自然消散。此轮未重新导出干净副本，也未重跑缺失官方样本的全量测试。

2026-12-18 晚完成 Hybrid Trail（星尘能量拖尾）与 Digital Dissolve (3D Cube) 视觉优化后，在当前 `feature/trail-final` worktree 重新完成 Release 主程序与测试目标构建；Trail 专项 **31 例、2484 条断言通过**。新增断言核对 Hybrid 条带宽度大于星尘尺寸、星尘尺寸范围与圆点/星星比例、Stardust Blend 默认值以及 Cube Enhanced 材质默认开启等 C 侧预设配置。实际启动最新版 GUI，使用相同相机与相同等待时长（约 2.2 秒模拟时刻）分别截取 Hybrid 与 Cube 的优化前后画面；检查了 Hybrid 的 Ribbon Only / Particle Only / Combined 切换、Cube 的暂停旋转与 Basic/Enhanced 同帧对照、两者的拖尾生成/运动/扩散/自然消散，以及 Energy、Fire、Smoke、Star & Glow 四套预设的回归外观。对照截图见 `docs/images/trail_stardust_digital/` 与 [演示指南](TRAIL_SHOWCASE_GUIDE.md)。此轮同样未重新导出干净副本，也未重跑缺少官方样本的全量测试。

2026-12-18 Trail Source 第一阶段（ObjectTrailSource + Trail Lab Trail Source GUI）完成后，重新构建 Release 主程序与测试目标；在临时 Cube/Cow 测试模型上实际启动 GUI 验证：Cube 绑定 Energy 拖尾并沿 Velocity 运动、模型旋转后局部 Attach Offset 发射点随 `object.model()` 旋转、Cube→Cow 目标切换清空旧拖尾、物体停止运动后不再生成新点并自然淡出、Enable Trail 关闭停发，以及切回 Motion Emitter 后抛物线拖尾与 Ribbon Only / Particle Only / Combined 三种显示模式。Trail 专项 **38 例、2874 条断言通过**（新增 `[trail-source]` 6 例、382 条断言）。此轮为补齐 GUI 物体运动所需，按原接口实现了 `Scene::simulation_update()` / `Object::update()` / 四个求解器的最小固定步运动学（不含碰撞）；未重新导出干净副本，也未重跑缺少官方样本的全量测试。说明见 `docs/TRAIL_SOURCE_GUIDE.md`。

2026-12-18 Trail Source 第二阶段（Mouse Drag 与 Mouse Cursor）在 `ea94a3b` 上完成后，重新构建 Release 主程序与测试目标并运行测试：新增 `[mouse-input]` **6 例、668 条断言通过**；Trail 专项（含 `[mouse-input]`）**44 例、3553 条断言通过**；`[basic]` 2 例、15 条断言通过；全量仍为 3 个缺少 `../input/` 官方样本的既有失败。实机 GUI（本阶段 Release 构建）验证了 Cube Mouse Drag + Energy 拖尾与松手淡出、Cow Mouse Drag + Hybrid Trail 预设与松手淡出、预设切换保留数据源配置、Mouse Cursor 直线/圆形/波浪轨迹与发射球隐藏、Mouse Cursor 下 Ribbon Only / Particle Only / Combined、GUI 悬停停发、移出窗口后重入无跨屏连线、GUI 点击无发射、切换 Motion Emitter 清空旧拖尾并切回正常绘制、Alt/Ctrl/中键相机操作不触发物体拖拽，以及 Scene Object 物理运动（Velocity X 0.80 m/s）与六套预设 + MotionEmitter 逐套回归。21:40 起本机 Intel Arc 核显驱动曾因 OBS 录屏与浏览器直播视频负载反复 GPU 挂起（事件日志 `LKD_0x141_Tdr:6_IMAGE_igdkmdn64.sys_MTL_KMD_RINGHANG`），导致任意 OpenGL 窗口（含改动前 `cabce07` 旧版）残缺显示；关闭 OBS 与驱动重置无效，重启电脑后同一构建恢复正常，随后补齐全部实机项与截图。未为绕过故障修改渲染器或平台代码。详见 `docs/TRAIL_SOURCE_GUIDE.md` 第 5.4–5.5 节。

仅验证 Windows/MSVC 工具链。星星和圆点 PNG 的原始素材授权信息尚待提供者补充；公开发布前需核实。Cube 渲染使用程序化标准立方体，不依赖 `cube.obj`。
