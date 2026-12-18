# Dandelion Trail Effects

基于 [XJTU-Graphics Dandelion](https://github.com/XJTU-Graphics/dandelion) 的计算机图形学课程项目。`feature/trail-final` 将条带拖尾、三种粒子拖尾、实时渲染和演示控制整合进同一个 Dandelion 主程序。

## 快速开始（Windows）

需要 Visual Studio 2022 C++ 工具链、CMake 3.24+ 和支持 OpenGL 3.3 的显卡。项目依赖源码位于 `deps/`，`ray.cpp`、`aabb.cpp`、`bvh.cpp` 均由源码编译；**无需下载 dandelion-ray/bvh 预编译库**。请使用全英文路径保存源码。

```powershell
git clone --branch feature/trail-final https://github.com/leinie-alien/dandelion-trail-effects.git dandelion
cd dandelion
cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target dandelion --parallel 4
.\run_dandelion.bat
```

启动脚本将工作目录设为 `build`；CMake 配置时复制 `resources/` 到 `build/resources/`。新增或更新资源后重新执行 Configure。完整命令、测试与常见问题见 [构建指南](docs/BUILDING.md)。

## 演示

进入 **Simulate → Trail Lab → Showcase Presets**，选择预设后点击 **Play Selected Preset**。演示预设会同时设置运动、算法、显示模式、视觉风格和渲染参数，并恢复演示相机。

| 预设 | 主要展示 | 截图 |
| --- | --- | --- |
| Energy Trail | 连续蓝青能量条带、柔和脉动与 Billboard 粒子 | [查看](docs/images/trail_showcase_final/final_energy.png) |
| Fire Trail | 噪声扰动的火焰条带、暖色火星与上升弧线 | [查看](docs/images/trail_showcase_final/final_fire.png) |
| Smoke Trail | 复用 ParticleTrail 的扩张与自然淡出；多尺度噪声形成灰白烟雾纹理 | [查看](docs/images/trail_material_final/smoke_enhanced_same_view.png) |
| Star & Glow | 星星/圆点双纹理、形状相关光晕与金色发射球 | [查看](docs/images/trail_showcase_final/final_star.png) |
| Digital Dissolve (3D Cube) | 随机尺寸和朝向、实例化立方体；深蓝/银蓝/青蓝数字碎片拖尾，Blinn–Phong 高光、Fresnel 与青蓝发射球 | [查看](docs/images/trail_stardust_digital/cube_after_same_camera.png) |
| Hybrid Trail | 青蓝外缘/浅青白核心的 Energy Ribbon 与围绕条带分布的浅金–冰青星尘（Stardust Trail） | [查看](docs/images/trail_stardust_digital/hybrid_combined.png) |

[完整控制界面](docs/images/trail_showcase/gui_overview.png) · [演示操作和录屏顺序](docs/TRAIL_SHOWCASE_GUIDE.md) · [Hybrid / Cube 优化前后对照与正式截图](docs/TRAIL_SHOWCASE_GUIDE.md#星尘能量拖尾与数字碎片拖尾)

[Smoke / Cube 同一时刻的 Basic 与 Enhanced 对照、暂停和旋转验收](docs/TRAIL_MATERIAL_FINISH.md)。在 **Rendering Settings** 中调节 **Smoke Detail**、**Cube Material** 或 **Hybrid Trail 的 Stardust Blend**，`0` 是此前的基础外观，`1` 是最终增强材质；三套预设默认使用 `1`。Cube 的 Particle Type 仍为 `3D Cube`，Basic 保持原始 Lambert 银灰外观。

**Display & Style** 可切换 Ribbon Only、Particle Only、Combined。Particle Type 有 Billboard、Star & Glow、3D Cube；Smoke 是 Billboard 的 Natural 视觉预设，没有新增数据层。Energy / Fire 作用于 Ribbon 和 Billboard，星光及立方体各自使用独立材质。**Motion / Ribbon / Particle Settings** 的算法参数修改后点击 **Apply & Restart**；显示和渲染参数可实时观察。**Stop / Start / Reset / Restart Trajectory / Auto Replay** 位于播放控制区。关闭 **Emit New Trail** 可观察旧拖尾自然消散；暂停时可旋转相机查看三维立方体。

**Trail Source（场景物体与鼠标交互拖尾）**：在 **Simulate → Trail Lab → Trail Source** 中，Source Type 支持 `Motion Emitter`（默认，原有预设轨迹）、`Scene Object` 与 `Mouse Cursor`。`Scene Object` 可按稳定 ID 绑定场景中任意导入物体，设置局部 **Attach Offset (Local)** 与 **Enable Trail**，并勾选 **Mouse Drag** 后在三维视口内左键拖动目标物体（保持初始拾取偏移、自动启动模拟、松手停在原处，拖尾自然淡出；Alt/Ctrl + 左键或中键仍控制相机）。`Mouse Cursor` 将视口内光标位置逆投影到经过相机目标点、垂直于相机前向的参考平面，移动光标即绘制拖尾；静止、悬停 GUI、离开视口/失焦或重入视口时不发射且不产生跨屏连线，发射球隐藏。数据源配置独立于展示预设。操作步骤、数据流和验收截图见 [Trail Source 指南](docs/TRAIL_SOURCE_GUIDE.md)。

## 实现和分工

| 成员 | 实际模块 |
| --- | --- |
| A | `src/trail/ribbon/`：轨迹采样、条带网格、生命周期、相机朝向 |
| B | `src/trail/particle/`、`src/trail/motion/`：普通粒子、星圆混合粒子、立方体粒子和运动发射源；`demo/trail_demo_B*` 为独立验证程序，默认不构建 |
| C | 公共接口、`src/trail/effects/` GPU 渲染、`src/trail/source/` 数据源与鼠标拖拽/光标交互、`src/render/preview_renderer.*` 主程序接入、`src/ui/toolbar.*` / `controller.*` GUI 与输入、Shader/资源管理、预设、集成测试和交付 |

`MotionEmitter` 或 `ObjectTrailSource` 产生统一发射位置；`TrailFixedStepClock` 在固定子步更新 Ribbon 和当前粒子数据层。`TrailRenderer` 使用动态缓冲与批量绘制渲染条带/Billboard、双纹理星光；立方体使用静态面法线网格和实例化绘制。渲染器保存并恢复修改过的 OpenGL 状态。目录详见 [接口文档](docs/INTERFACE.md) 和各模块 README。

## 验证与限制

在 Windows + VS 2022 上完成干净源码 Release 构建。Trail Source 第二阶段（Mouse Drag + Mouse Cursor）重新构建 Release 主程序与测试目标：Trail 专项（含新增 `[mouse-input]` 6 例 / 668 条断言）**44 例 / 3553 条断言通过**，`[basic]` 2 例 / 15 条断言通过；实机 GUI 验证了 Cube Mouse Drag + Energy 拖尾与松手淡出、Cow Mouse Drag + Hybrid Trail 预设（数据源配置跨预设保留）与松手淡出、Mouse Cursor 直线/圆形/波浪轨迹及发射球隐藏、Ribbon Only / Particle Only / Combined、GUI 悬停/离窗重入无连线/切源与 GUI 点击无异常发射、Alt/Ctrl/中键相机冲突，以及 Scene Object 物理运动与六套预设 + MotionEmitter 逐套回归。此前第一阶段完成了 Cube/Cow 绑定、旋转 Attach Offset、切换目标、停止淡出、Enable Trail 与 MotionEmitter 三种显示模式回归。原 Dandelion 的三个通用几何/渲染测试依赖仓库未提供的 `input/`、`ans/` 样本，保留测试并在 [构建指南](docs/BUILDING.md#验证结果与已知限制) 中说明。验收中途本机 Intel Arc 核显驱动曾因 OBS 录屏 + 浏览器直播视频负载出现 TDR（重启后恢复），已如实记录于 [Trail Source 指南](docs/TRAIL_SOURCE_GUIDE.md) 第 5.5 节。仅验证 Windows/MSVC。

## 许可与素材

保留原始 Dandelion 的 [MPL-2.0 许可](LICENSE)、原始源码与第三方 `deps/` 中的许可证；原框架及贡献者信息见 [上游仓库](https://github.com/XJTU-Graphics/dandelion)。星星和圆点 PNG 位于 `resources/trail/textures/`，由组内集成提交提供；其更早的原始素材作者/授权信息尚未取得，若公开再分发需由提供者补充来源。其他新增 Shader 和渲染代码为本组课程实现。
