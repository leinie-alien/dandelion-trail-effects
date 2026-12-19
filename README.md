# Dandelion Trail Effects

基于 [XJTU-Graphics Dandelion](https://github.com/XJTU-Graphics/dandelion) 的计算机图形学课程项目。`feature/trail-final` 将条带拖尾、三种粒子拖尾、场景物体/鼠标交互拖尾、实时渲染与紧凑的图形化编辑控制整合进同一个 Dandelion 主程序。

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

## 功能清单

- **八套展示预设**：原六套 Energy、Fire、Smoke、Star & Glow、Digital Dissolve（3D Cube）、Stardust（Hybrid Trail），以及两套纯 Ribbon 展示预设 **Silk Ribbon**（固定 Up 的三维波浪丝带）与 **Helix Trail**（三维螺旋能量条带）；完整设置运动轨迹、拖尾参数、显示模式、视觉风格与渲染参数。Motion Emitter 演示发射体随预设切换（Energy 青蓝能量球、Fire 橙黄发光核心、Smoke 默认隐藏、Star & Glow 暖金白色柔和发光光点、Digital Dissolve 缓慢自转的银蓝 3D 立方体、Stardust 冰青发光球、Silk Ribbon 默认隐藏球形发射体、Helix Trail 小型青白色发光光点），自定义参数变为 Custom 时保留当前发射体样式。
- **Wave / Helix 运动模式**：在原有 Uniform Linear、Projectile 基础上新增解析三维波浪（Wave）与螺旋（Helix）轨迹；与已有粒子系统和固定步进时钟共用同一 `TrailUpdateContext`。
- **Ribbon Geometry Debug**：Advanced → Ribbon → Geometry Debug 可显示实际三角形网格线框、原始历史采样点、平滑中心线，并实时显示 Raw Samples / Centerline Points / Vertices / Triangles 真实统计。
- **三种拖尾数据源**：`Motion Emitter`（原有预设轨迹）、`Scene Object`（任意场景物体）、`Mouse Cursor`（视口光标）。Scene Object 面板提供独立 `Trail Scale`（默认 `2.0`，范围 0.25–5.0；通用默认与 Cube 推荐 2.0，`examples/bunny.obj` 推荐手动设为 4.0，无按文件名/包围盒自动缩放），仅缩放 Scene Object 拖尾视觉尺寸，不影响 Motion Emitter / Mouse Cursor。另提供 `Orient to Motion` 复选框（默认关闭）：按物体真实运动方向平滑绕世界 Y 轴转向，使本地 +X 正前方跟随 Velocity/Force 或 Mouse Drag，保持直立、静止保持朝向、关闭保留当前旋转，不影响 Motion Emitter / Mouse Cursor。
- **鼠标交互**：`Scene Object + Mouse Drag` 可在视口中左键直接拖动目标物体并生成拖尾；`Mouse Cursor` 可在视口中移动光标绘制拖尾，静止、悬停 GUI、离开视口时停发，重入不产生跨屏连线。
- **条带与粒子**：Ribbon / Particle / Both 三种显示模式；Billboard、Star & Glow、3D Cube 三种粒子类型；Energy / Fire / Natural (Smoke) / Silk 四种视觉风格；Smoke Detail、Cube Material、Stardust Blend 等 Basic/Enhanced 材质参数。
- **场景物理运动**：补齐最小固定步运动学（Forward Euler / RK4 / Backward Euler / Symplectic Euler，Simulation FPS 可调），通过 Scene 子页的 Physical Properties 设置 Velocity / Force 驱动物体，供 Scene Object 拖尾跟随真实物理运动；选中有效物体后 Physical Properties 始终显示，模拟运行时只读并提示 `Stop simulation to edit properties.`，点击 Stop 后立即恢复编辑。
- **视口与界面**：紧凑石墨风格 GUI，Tools 左侧固定标签（Layout / Model / Render / Simulate）、Simulate 下 Trail / Scene 子页、属性表、固定播放控制区；Simulate 视口工具栏提供 `Workspace | Showcase | Grid | Axes | Restore Camera`，Workspace 使用有限范围细网格与暗色坐标轴并保留编辑辅助标记；Showcase 隐藏网格、坐标轴、选中线框、Velocity/Force 箭头与辅助标记且不重置拖尾；切换模式不影响选中、Physical Properties、Mouse Drag 或用户主动开启的 Geometry Debug。
- **交付与验证**：`examples/cube.obj` 示例模型、`run_dandelion.bat` 启动脚本、Trail 专项 Catch2 自动化测试与 GitHub Actions Windows 构建测试。

## 界面与演示操作

启动后左侧 **Tools** 面板顶部为 `Layout`、`Model`、`Render`、`Simulate` 四个主标签。拖尾编辑位于 **Simulate → Trail**（默认子页）；**Simulate → Scene** 负责场景物理模拟。原有 Layout / Model / Render 页面的背景、范围 ±1000 的全尺寸地面网格与操作保持不变。

### 1. Effect Presets（预设选择）

- 2×4 按钮：`Energy` / `Fire`、`Smoke` / `Star & Glow`、`Digital Dissolve` / `Stardust`、`Silk Ribbon` / `Helix Trail`。点击按钮选择预设并写入算法草稿参数（含 Auto Replay 与 Cycle Duration）。两套新增预设为纯 Ribbon 展示（Ribbon Only），底部 Geometry Debug 与原有六套预设共用同一 RibbonTrail 输出。
- `More Presets...` 下拉提供 `Module Defaults`、`Integrated Showcase`、`Custom` 三种额外状态。
- **Play Preset**：应用当前预设的算法、显示与渲染参数，重启拖尾并开始场景模拟；仅 `Motion Emitter` 会恢复展示相机，`Scene Object` 与 `Mouse Cursor` 保持当前相机。
- **Apply & Restart**（固定底栏主按钮）：应用当前草稿参数、显示模式、粒子类型与渲染设置，并使用当前数据源重启拖尾；修改 Advanced Parameters 后使用。
- **Restart Trajectory**：按上一次已应用的算法参数重播拖尾，不重置数据源配置。

### 2. Trail Source（数据源）

- `Source Type`：`Motion Emitter`（默认）/ `Scene Object` / `Mouse Cursor`。
- **Motion Emitter**：`Motion Mode` 可选 `Uniform Linear`、`Projectile`、`Wave`、`Helix`；`Edit Motion` 按钮跳转到 **Advanced Parameters → Motion**。Linear / Projectile 使用 Start Position、Initial Velocity（Projectile 另含 Gravity）；Wave 使用 Center Position、Wave Span、Wave Amplitude、Wave Depth、Wave Frequency；Helix 使用 Center Position、Helix Radius、Angular Speed、Axial Speed；开启 Auto Replay 时均显示 Cycle Duration。Wave / Helix 仅作为 Motion Emitter 轨迹；Scene Object 与 Mouse Cursor 切换两套纯 Ribbon 预设时仍使用各自数据源，不会强制进入 Wave/Helix 运动。
- **Scene Object**：`Target Object` 按稳定 ID 列出场景物体（`名称 (ID: n)`）；`Attach Offset` 为物体局部 XYZ 偏移，经 `Object::model()` 变换到世界坐标（平移、旋转、缩放均生效；物体旋转或开启 `Orient to Motion` 后附着点随旋转更新）。`Enable Trail` 控制是否为运动物体发射；勾选 `Mouse Drag` 后可在三维视口中左键拖动目标物体，保持初始拾取偏移、自动启动模拟，松手后停在原处并让已有拖尾自然淡出。`Orient to Motion`（默认关闭）根据物体中心在固定步中的实际水平位移方向（支持 Velocity/Force 自主运动与 Mouse Drag）驱动绕世界 Y 轴的 yaw，使物体局部 +X 正前方平滑跟随运动方向；使用最短角差、指数平滑、最大角速度限制与静止阈值，避免抖动、瞬间翻转与翻滚并保持直立；静止时保持上一朝向；关闭时只停止自动转向、不重置当前旋转；拖尾历史保持世界空间，附着点随旋转移动时沿用交互子步插值补采样。Alt/Ctrl + 左键或中键仍用于相机操作。`Trail Scale`（默认 `2.0`，范围 `0.25–5.0`；通用默认与 Cube 推荐 2.0，Bunny 推荐手动设为 4.0）仅作用于 Scene Object 数据源，统一缩放实际应用到拖尾系统的 Ribbon Width Start / Width End、Billboard 粒子尺寸、Star & Glow 星星/圆点尺寸与 3D Cube 碎片尺寸；基础预设参数保持原值，缩放始终基于基准配置计算，多次 Apply & Restart 不累积倍率；切换预设保留 Trail Scale，不改变物体几何/位置/Attach Offset，也不影响 Motion Emitter 与 Mouse Cursor。修改后点击 `Apply & Restart` 生效。Showcase 下隐藏附着点辅助球，Workspace 保留。
- **Mouse Cursor**：`Enable Trail` 控制是否发射。在视口内移动光标即可绘制，位置逆投影到经过相机目标点、垂直于相机前向的参考平面；静止、悬停 GUI、离开视口/窗口失焦时停止新增发射，重新进入视口后不产生跨屏连线；该模式下隐藏发射球。
- 数据源配置（Source Type / Target / Offset / Mouse Drag / Mouse Cursor）独立于展示预设，切换预设不会覆盖；切换数据源或目标时立即清空旧拖尾，目标缺失时显示 `Missing object (ID: n)` 并安全停发。

**用示例 Cube 演示 Scene Object 与 Mouse Drag：**

1. `File → Import File as a Group`，选择仓库中的 `examples/cube.obj`（导入后物体显示为 `Cube (ID: 0)`）。
2. 进入 **Simulate → Trail**，将 `Source Type` 设为 `Scene Object`，`Target Object` 选择 `Cube (ID: 0)`，按需要勾选 `Enable Trail` 与 `Mouse Drag`。
3. 在三维视口内按住左键拖动 Cube：Cube 跟随鼠标移动并持续生成当前预设的拖尾；松开左键后 Cube 停在原处，旧拖尾按生命周期淡出。
4. 若改用物理运动：切到 **Simulate → Scene**，在场景树中选中 Cube，在 `Physical Properties` 设置 `Velocity (m/s)`，点击 `Start`（`Stop` 冻结、`Reset` 恢复并清空拖尾）。物理 Start/Stop 与底栏 `Emit New Trail` 相互独立。选中有效物体后 `Physical Properties` 始终可见：模拟运行期间以只读方式显示并提示 `Stop simulation to edit properties.`，不会自动停止模拟或清空拖尾；点击 `Stop` 后立即恢复 Mass / Velocity / Force 编辑。



**用示例 Bunny 演示：** 仓库同时提供 `examples/bunny.obj`（约 1.55×1.53×1.20，面向 +X、水平居中、脚底位于 y=0），导入后按同一流程选择 `Source Type = Scene Object` 与目标 `bunny.001_Bunny.001` 即可。Bunny 推荐参数（仅为演示建议，不是内置默认，也不对文件名或包围盒做特殊处理）：`Attach Offset = (-0.72, 0.30, -0.12)`（尾部附着点）、`Trail Scale = 4.0`、`Orient to Motion = ON`；演示 Mouse Drag 时同时勾选 `Mouse Drag`。通用默认 `Trail Scale = 2.0` 保持不变，Cube 推荐 2.0。物理运动设置 `Velocity X = 0.80` 或 Mouse Drag 向右拖动时 Bunny 朝 +X 运动方向前进，拖尾从尾部自然出发并位于身后；开启 `Orient to Motion` 后向左拖动会平滑转向并保持直立，松手停在原处、保持朝向，旧拖尾自然淡出。最终展示截图见 `docs/images/bunny_showcase/`（例如 [Energy](docs/images/bunny_showcase/01_energy.png)、[Stardust](docs/images/bunny_showcase/06_stardust.png)、[Silk Ribbon](docs/images/bunny_showcase/07_silk_ribbon.png)）。

详细步骤、数据流与验收截图见 [Trail Source 指南](docs/TRAIL_SOURCE_GUIDE.md)。

### 3. Display（显示）

- `Display Mode`：`Ribbon` / `Particle` / `Both` 三段按钮，实时生效。
- `Particle Type`：`Billboard` / `Star & Glow` / `3D Cube`；修改后需点击 `Apply & Restart` 应用。
- `Visual Style`：`Energy` / `Fire` / `Natural (Smoke)` / `Silk`，作用于条带与 Billboard；`Silk` 为 Silk Ribbon 的柔和半透明丝带材质分支。
- `Billboard Appearance`：仅 `Particle Type = Billboard` 时显示（`Billboard` / `Glow Sprite`）。
- `Show Emitter`：显示或隐藏演示发射体。Mouse Cursor 模式始终隐藏；Scene Object 继续使用导入物体自身并在 Attach Offset 位置显示辅助球（Showcase 下自动隐藏，Workspace 保留）；Smoke 与 Silk Ribbon 预设默认关闭（Smoke 手动恢复为柔和烟团），Helix Trail 使用小型青白色发光光点。

### 4. Advanced Parameters（高级参数）

四个分组默认折叠：

- **Motion**（仅 Motion Emitter）：按 Motion Mode 仅显示相关参数（Linear / Projectile：Start Position、Initial Velocity、Gravity；Wave：Center Position、Wave Span / Amplitude / Depth / Frequency；Helix：Center Position、Helix Radius / Angular Speed / Axial Speed）；`Auto Replay` 开启时显示 Cycle Duration。
- **Ribbon**：宽度起止、寿命、采样距离/角度、最大样本数、Catmull-Rom 平滑细分、曲率自适应采样、宽度曲线/幂次、Camera Facing、Arc Length UV、渐隐/颜色/透明度等。
- **Geometry Debug**（位于 Ribbon 分组内，默认折叠）：`Show Wireframe` 显示 Ribbon 实际三角形网格线框（低饱和青色细线）；`Show Sample Points` 显示原始历史采样点（暖黄色小点）；`Show Centerline` 显示平滑后的中心线（细白线）；下方以属性表显示 Raw Samples、Centerline Points、Vertices、Triangles。三个调试层默认全部关闭；与材质叠加时可直接观察，也可在 Rendering 中关闭 `Show Ribbon` 单独观察调试几何。
- **Particles**：发射率、寿命、尺寸、透明度、颜色、初速度/方向、重力等（随粒子类型显示对应参数）。
- **Rendering**：`Show Ribbon`、`Show Particles`（图层开关）、Ribbon Opacity、Ribbon Flow Speed、Particle Opacity、Particle Size Scale、Near/Far Glow Intensity、`Stardust Blend`、Cube Light Intensity、`Smoke Detail`、`Cube Material` 及 `Reset Rendering Parameters`。渲染参数调整可实时观察。

### 5. 固定播放控制区与 Scene 子页

- Trail 子页底部固定两行：`Apply & Restart`、`Restart Trajectory`；`Emit New Trail`（全局停发开关）、`Auto Replay`（仅在 Motion Emitter 数据源显示）。关闭 `Emit New Trail` 可观察旧拖尾自然消散。
- **Simulate → Scene**：`Kinetic Solver`、`Simulation FPS`、`Use BVH`、`Simulation Control`（`Start` / `Stop` / `Reset`）、场景树与 `Physical Properties`（Mass、Velocity (m/s)、Force (N)）。选中有效物体后 `Physical Properties` 始终显示；模拟运行时只读并显示 `Stop simulation to edit properties.`，点击 `Stop` 后立即恢复编辑。Reset 同时清空拖尾；该页的 Start/Stop 控制物理模拟，不替代拖尾发射开关。

### 6. 视口模式（Simulate 右上角工具栏）

`Workspace | Showcase | Grid | Axes | Restore Camera` 仅出现在 Simulate 视口，切换不重置拖尾、不修改数据源或相机：

- **Workspace**：背景 `#1C2128`，有限范围（±14）地面网格，颜色 `#272E36`、约 1 个物理像素细线；世界坐标轴使用柔和配色；`Grid` / `Axes` 可分别开关；保留选中线框、速度/受力箭头、半网格选择线与 Scene Object 附着点辅助球等编辑辅助标记。
- **Showcase**：背景 `#101217`，隐藏地面网格、世界坐标轴、普通物体选中线框、三角网格/半网格选择线、picking ray / BVH、Velocity/Force 箭头与 Scene Object 附着点辅助球，`Grid` / `Axes` 置灰；保留物体实体、材质、光照、全部拖尾与所选物体的当前状态。隐藏辅助标记不会取消选中，也不影响 Mouse Drag、Target Object 或 Physical Properties；用户主动开启的 Ribbon Geometry Debug 仍正常显示。
- **Restore Camera**：将相机恢复到当前预设的展示机位。
- 视口模式独立于展示预设：选择预设不会自动切换 Workspace/Showcase 或覆盖 Grid/Axes 开关。
- 切换 Workspace / Showcase 不会重置拖尾、改变物体位置或停止模拟。

## 动态展示（GIF）

以下 GIF 均由 Release 构建真实运行录制（无 AI 生成动画或静态拼接）：纯视觉预设统一为 960×640 / 20 FPS 的 Showcase 视口画面；其余 10 个完整 GUI / 算法 / 相机环绕 GIF 为 1280×726 / 20 FPS，体积较大，在下方以链接形式展示。全部 18 个 GIF 保存在 `docs/images/gifs/`，原始 1922×1090 / 30 FPS H.264 MP4 保存在本地 `build/showcase_recordings/`（未纳入 Git）。

### 八套视觉预设（Motion Emitter · Showcase）

| Energy | Fire |
| --- | --- |
| ![Energy](docs/images/gifs/01_energy.gif) | ![Fire](docs/images/gifs/02_fire.gif) |

| Smoke | Star & Glow |
| --- | --- |
| ![Smoke](docs/images/gifs/03_smoke.gif) | ![Star & Glow](docs/images/gifs/04_star_glow.gif) |

| Digital Dissolve | Stardust |
| --- | --- |
| ![Digital Dissolve](docs/images/gifs/05_digital_dissolve.gif) | ![Stardust](docs/images/gifs/06_stardust.gif) |

| Silk Ribbon（Wave） | Helix Trail（Helix） |
| --- | --- |
| ![Silk Ribbon](docs/images/gifs/07_silk_ribbon.gif) | ![Helix Trail](docs/images/gifs/08_helix_trail.gif) |

### Object Trail（Bunny）

| 动态演示 | GIF | 动态演示 | GIF |
| --- | --- | --- | --- |
| Energy · 自主运动（Workspace） | [09_bunny_autonomous_motion.gif](docs/images/gifs/09_bunny_autonomous_motion.gif) | Stardust · Mouse Drag 与自动转向（Showcase） | [10_bunny_mouse_drag_stardust.gif](docs/images/gifs/10_bunny_mouse_drag_stardust.gif) |
| Silk Ribbon · 连续弧线拖动（Trail Scale 1.5） | [11_bunny_silk_ribbon.gif](docs/images/gifs/11_bunny_silk_ribbon.gif) | Digital Dissolve · 拖动后自然淡出 | [12_bunny_digital_dissolve_fade.gif](docs/images/gifs/12_bunny_digital_dissolve_fade.gif) |

### Mouse Interaction

| 动态演示 | GIF | 动态演示 | GIF |
| --- | --- | --- | --- |
| Star & Glow · Mouse Cursor（Showcase） | [13_mouse_cursor_star_glow.gif](docs/images/gifs/13_mouse_cursor_star_glow.gif) | Energy · Mouse Cursor（Workspace） | [14_mouse_cursor_energy.gif](docs/images/gifs/14_mouse_cursor_energy.gif) |

### Ribbon 核心算法：Adaptive Sampling 与 Geometry Debug（Workspace）

| 动态演示 | GIF | 动态演示 | GIF |
| --- | --- | --- | --- |
| Adaptive Sampling OFF → ON（真实读数 Raw 58 / 150） | [15_adaptive_sampling.gif](docs/images/gifs/15_adaptive_sampling.gif) | Ribbon Geometry Debug（Wireframe / Sample Points / Centerline） | [16_ribbon_geometry_debug.gif](docs/images/gifs/16_ribbon_geometry_debug.gif) |

### 三维条带多视角展示

| 动态演示 | GIF | 动态演示 | GIF |
| --- | --- | --- | --- |
| Helix Trail · 暂停后相机环绕（Workspace） | [17_helix_camera_orbit.gif](docs/images/gifs/17_helix_camera_orbit.gif) | Silk Ribbon · 暂停后相机环绕（Showcase，Camera Facing 关闭） | [18_silk_ribbon_camera_orbit.gif](docs/images/gifs/18_silk_ribbon_camera_orbit.gif) |

## 展示预设

原六套预设共用 Motion Emitter 与固定步进时钟；按钮名与完整名称对应关系见下表。两套新增纯 Ribbon 预设（Silk Ribbon、Helix Trail）分别使用 Wave / Helix 运动模式，由 Motion Emitter 持续移动发射点、经 RibbonTrail 历史采样与动态网格生成，不使用静态螺旋/丝带网格。下图为 Release 构建在 Showcase 视口下逐套运行时的实机截图（约 1.5–3 秒模拟时刻）。

| 预设按钮 / 名称 | 显示 / 类型 / 风格 | 主要参数 | 最终实机截图 |
| --- | --- | --- | --- |
| `Energy` / Energy Trail | Both / Billboard / Energy | 原抛物线，3.2 秒循环；Ribbon 宽 0.16、寿命 2.1 秒；粒子 115/s；UV 流速 0.28；青蓝能量球发射体 | [查看](docs/images/visual_polish_final/01_energy.png) |
| `Fire` / Fire Trail | Both / Billboard / Fire | 较陡上升抛物线，3.3 秒循环；Ribbon 宽 0.24；暖色火星 78/s、寿命 1.45 秒；UV 流速 0.42；橙黄发光核心 | [查看](docs/images/visual_polish_final/02_fire.png) |
| `Smoke` / Smoke Trail | Particle / Billboard / Natural (Smoke) | 400/s、寿命 2 秒、初始尺寸 0.17、末端扩大 1.55 倍；多尺度噪声、普通 Alpha 混合；默认隐藏发射体 | [查看](docs/images/visual_polish_final/03_smoke.png) |
| `Star & Glow` | Particle / Star & Glow / Energy | 斜向抛物线，3.1 秒循环；星 20/s（尺寸 0.09–0.18）、圆点 36/s（尺寸 0.025–0.06）；近/远光晕 0.12 / 0.025；暖金白色发光光点发射体（无星形/球体轮廓） | [查看](docs/images/visual_polish_final/04_star_glow.png) |
| `Digital Dissolve` / Digital Dissolve (3D Cube) | Particle / 3D Cube | 纵深抛物线，2.8 秒循环；立方体 90/s、寿命 1.4 秒、尺寸 0.035–0.10、初速 0.10 / 扩散 0.22、重力 (0, -0.20, 0)、淡出起点 0.40；深蓝/银蓝/青蓝 Enhanced 材质（Cube Material = 1）；缓慢自转的银蓝 3D 立方体发射体 | [查看](docs/images/visual_polish_final/05_digital_dissolve.png) |
| `Stardust` / Hybrid Trail | Both / Star & Glow / Energy | 匀速直线，3.4 秒循环；Ribbon 宽 0.20、青蓝外缘与浅青白核心；星 16/s（尺寸 0.10–0.15）、圆点 32/s；近/远光晕 0.15 / 0.028；Stardust Blend = 1；冰青发光球发射体 | [查看](docs/images/visual_polish_final/06_stardust.png) |
| `Silk Ribbon` | Ribbon Only / Billboard / Silk | Wave 非平面三维波段，4.2 秒循环；Ribbon 宽 0.30→0.04、寿命 3.9 秒、Linear 曲线、Width Power 1.0；Camera Facing 关闭（固定 Up = (0,1,0)）、Catmull-Rom 细分 3、自适应采样、Arc Length UV；淡紫→青蓝渐变；默认隐藏发射体；Showcase 相机 (-1.30, 4.0, 5.8) → 目标 (-1.30, 0.15, -0.35) | [查看](docs/images/ribbon_showcase/silk_ribbon_final.png) |
| `Helix Trail` | Ribbon Only / Billboard / Energy | Helix 三维螺旋，4.4 秒循环；Ribbon 宽 0.13、寿命 4.1 秒（约 2.3 圈完整螺旋）、Sine 曲线；Camera Facing 开启、Catmull-Rom 细分 3、自适应采样、Arc Length UV；青蓝→蓝紫渐变；小型青白色发光光点发射体；Showcase 相机 (0.75, 0.75, 5.12) → 目标 (-0.95, -0.12, 0.32)（距目标约 5.17，较原机位约 6.88 缩短约 25%） | [查看](docs/images/ribbon_showcase/helix_trail_final.png) |

技术说明：Smoke 复用成员 B 的 ParticleTrail，在 Billboard Shader 中加入连续噪声、UV 翻滚与年龄明暗变化，并非流体模拟；Star & Glow 复用 B2 的双纹理与形状相关近/远光晕（倍率 1.8 / 2.6，模糊半径 0.09，加法混合）；Digital Dissolve 复用 B3 的实例化立方体与方向光，在 C 侧 Shader 实现深蓝/银蓝/青蓝数字碎片材质、Blinn–Phong 高光与 Fresnel，它属于视觉材质风格而非真实网格分解算法；Hybrid Trail 将青蓝外缘/浅青白核心的 Energy Ribbon 与浅金–冰青星尘结合，`Stardust Blend`（Advanced → Rendering）可从 `0` 的原始配色连续过渡到 `1` 的最终配色。Basic/Enhanced 同帧对照、暂停旋转与自然消散见 [材质验收说明](docs/TRAIL_MATERIAL_FINISH.md) 与 [演示指南](docs/TRAIL_SHOWCASE_GUIDE.md)。

视觉一致性优化前后对照（相同相机、Showcase 背景、窗口尺寸与约 1.5 秒模拟时刻）：

- Energy：[优化前](docs/images/visual_polish_final/before_energy.png) → [优化后](docs/images/visual_polish_final/after_energy.png)
- Star & Glow：[优化前](docs/images/visual_polish_final/before_star_glow.png) → [优化后](docs/images/visual_polish_final/after_star_glow.png)
- Star & Glow 头部发射体微调（五角星 → 暖金白色发光光点）：[修改前](docs/images/visual_polish_final/before_star_glow_emitter.png) → [修改后](docs/images/visual_polish_final/after_star_glow_emitter.png)；最终运行画面见 [Workspace](docs/images/visual_polish_final/star_glow_workspace.png) 与 [Showcase](docs/images/visual_polish_final/star_glow_showcase.png)
- Digital Dissolve：[优化前](docs/images/visual_polish_final/before_digital_dissolve.png) → [优化后](docs/images/visual_polish_final/after_digital_dissolve.png)

### Ribbon 展示与几何算法调试

`docs/images/ribbon_showcase/` 保存两套纯 Ribbon 预设及 Geometry Debug 的真实 Release 界面截图：

- 最终展示：[Silk Ribbon（最终展示相机）](docs/images/ribbon_showcase/silk_ribbon_final.png)、[Silk Ribbon 旋转相机](docs/images/ribbon_showcase/silk_ribbon_rotated_camera.png)、[Helix Trail（最终展示相机）](docs/images/ribbon_showcase/helix_trail_final.png)、[Helix Trail 旋转相机](docs/images/ribbon_showcase/03_helix_rotated_camera.png)
- Silk 修改前后对照（相同相机、相同脚本与固定步进模拟时刻）：[修改前](docs/images/ribbon_showcase/silk_before.png) → [修改后](docs/images/ribbon_showcase/silk_after.png)。修改前截图由 `7c89f74` 源构建，仅将 Silk Ribbon 的默认展示相机常量替换为最终相机；轨迹、参数与材质未改动。修改后采用新 Wave 轨迹与最终 Silk 参数。
- 调试层：[网格线框](docs/images/ribbon_showcase/04_ribbon_wireframe.png)、[原始采样点](docs/images/ribbon_showcase/05_sample_points.png)、[平滑中心线](docs/images/ribbon_showcase/06_centerline.png)
- 算法对照：[Smoothing = 0](docs/images/ribbon_showcase/07_smoothing_off.png) / [Smoothing = 4](docs/images/ribbon_showcase/08_smoothing_on.png)；原 Helix 曲率自适应 [Adaptive Off](docs/images/ribbon_showcase/09_adaptive_off.png) / [Adaptive On](docs/images/ribbon_showcase/10_adaptive_on.png)；Wave 曲率自适应 [Adaptive Off](docs/images/ribbon_showcase/wave_adaptive_off.png) / [Adaptive On](docs/images/ribbon_showcase/wave_adaptive_on.png)；[Camera Facing On](docs/images/ribbon_showcase/11_camera_facing_on.png) / [Off](docs/images/ribbon_showcase/12_camera_facing_off.png)；宽度曲线 [Linear](docs/images/ribbon_showcase/13_width_linear.png)、[Sine](docs/images/ribbon_showcase/14_width_sine.png)、[Ease In](docs/images/ribbon_showcase/15_width_ease_in.png)、[Ease Out](docs/images/ribbon_showcase/16_width_ease_out.png)、[Triangle](docs/images/ribbon_showcase/17_width_triangle.png)
- 生命周期：[关闭 Emit New Trail](docs/images/ribbon_showcase/18_lifecycle_emit_off.png) → [逐渐缩短/淡出](docs/images/ribbon_showcase/19_lifecycle_fading.png) → [动态网格清空](docs/images/ribbon_showcase/20_lifecycle_empty.png)

Wave 轨迹在 `MotionEmitter` 中的解析公式（`start_position = (0, 0.25, 0)`，Silk 预设 `span = 1.25`、`amplitude = 0.55`、`depth = 0.35`、`ω = 1.5 rad/s`）：

- 位置：`p(t) = start + (span·sin(ωt), amplitude·sin(2ωt), depth·(cos(ωt) − 1))`
- 速度：`v(t) = (span·ω·cos(ωt), 2·amplitude·ω·cos(2ωt), −depth·ω·sin(ωt))`

Z 项采用 `cos(ωt) − 1` 而非建议示例中的 `cos(2ωt) − 1`：后者在 `ωt = π/2` 处 `x' = z' = 0`，切线竖直，固定 Up 条带的 `切线 × up` 退化并出现翻面/细线；当前公式保持独立深度变化与闭合非平面曲线，同时避免竖直切线。`t = 0` 时位置回到 `start_position`；`Auto Replay` 触发 `MotionEmitter::reset()` 后从起点重新开始。Wave/Helix 解析位置、速度、`dt = 0`、`reset` 与非法参数稳定性由 `MotionEmitter Wave and Helix analytic trajectories` 测试覆盖。

实际 GUI 记录的统计（Geometry Debug 面板真实值）：Catmull-Rom 对照（同轨迹，Sample Distance = 0.10，Raw Samples = 109）：Smoothing 0 → Centerline 109 / Vertices 218 / Triangles 216；Smoothing 4 → Centerline 433 / Vertices 866 / Triangles 864。原 Helix 曲率自适应对照（Sample Distance = 0.10、Sample Angle = 0.04）：Adaptive Off → Raw Samples 73 / Vertices 434；Adaptive On → Raw Samples 216 / Vertices 1292。生命周期对照（Silk Ribbon，停发后）：Raw Samples 151 → 39 → 0，网格最终清空。

Wave 曲率自适应对照（Silk Ribbon，Wave 轨迹、同一相机、模拟时间、固定步进 1/60 s、寿命 3.9 s、Smoothing = 0、Sample Distance = 0.10、Sample Angle = 0.05、Auto Replay 关闭并暂停；唯一变量为 Adaptive Sampling，开启 Show Sample Points）：GUI 面板读数 Adaptive Off → Raw Samples 58 / Centerline 58 / Vertices 116 / Triangles 114；Adaptive On → Raw Samples 150 / Centerline 150 / Vertices 300 / Triangles 298。使用相同 `RibbonTrail` 实现与解析 Wave 的离线复核（固定步进 230–232 步，约 3.83–3.87 s 时与 GUI 统计完全一致）表明：高曲率区（解析曲率 κ > 2.0）平均采样间距由 0.1135 降至 0.0232（约 8.81 → 43.17 样本/世界单位，约 4.9 倍），低曲率区（κ < 0.5）保持 0.1189（约 8.41 样本/单位）不变；关闭样条平滑时采样折线相对解析 Wave 的距离误差总体均值由 0.001650 降至 0.000249、最大误差由 0.004584 降至 0.001086（高曲率区均值 0.002862 → 0.000134，约降至 4.7%；低曲率区保持 0.000297 / 0.000724）。代价是总体样本/顶点/三角形数增至约 2.6 倍，该结果仅说明高曲率处几何拟合误差降低，不构成性能提升结论。离线复核程序、完整参数、误差计算方法、构建运行命令与实际输出保存在 [tools/wave_adaptive_analysis](tools/wave_adaptive_analysis/README.md)（构建产物不纳入 Git）。

Camera Facing 对照（`11` / `12`）使用 Helix Trail：同一预设、同一暂停模拟时刻、同一相机旋转操作，仅 `Camera Facing` 开关不同；`Auto Replay` 均关闭，`Apply & Restart` 前对 Camera Facing 复选框做对称切换使两边预设状态一致。

### Scene Object 拖尾比例与 Physical Properties 修复

`docs/images/object_trail_refinement/` 保存本轮的 Release 实机截图：

- Physical Properties：[模拟运行中（只读 + 提示）](docs/images/object_trail_refinement/01_physical_properties_running.png)、[Stop 后可编辑](docs/images/object_trail_refinement/02_physical_properties_stopped.png)、[编辑 Velocity 后](docs/images/object_trail_refinement/03_physical_properties_stopped_edited.png)
- Energy Trail Scale：[1.0](docs/images/object_trail_refinement/04_energy_trail_scale_1.0.png) / [2.0](docs/images/object_trail_refinement/05_energy_trail_scale_2.0.png) / [3.0](docs/images/object_trail_refinement/06_energy_trail_scale_3.0.png)
- Stardust Trail Scale：[1.0](docs/images/object_trail_refinement/07_stardust_trail_scale_1.0.png) / [2.0](docs/images/object_trail_refinement/08_stardust_trail_scale_2.0.png)
- Digital Dissolve Trail Scale：[1.0](docs/images/object_trail_refinement/09_digital_dissolve_trail_scale_1.0.png) / [2.0](docs/images/object_trail_refinement/10_digital_dissolve_trail_scale_2.0.png)
- Scene Object 物理运动：[自主运动](docs/images/object_trail_refinement/11_scene_object_autonomous_motion.png)；Mouse Drag：[拖动后](docs/images/object_trail_refinement/12_scene_object_mouse_drag.png)

以上 Trail Scale 对照均使用 `examples/cube.obj`、相同预设机位、Scene Object 物理运动（Velocity X = 0.80）与相同截图时刻，仅改变 Trail Scale 值。通用默认 Trail Scale 现恢复为 2.0（Cube 推荐 2.0；Bunny 推荐手动设为 4.0）。Motion Emitter、Mouse Cursor 与八套预设基础参数未被修改；重复 Apply & Restart 与数据源/预设切换通过自动化测试和真实 GUI 检查验证。

### Bunny 拖尾视觉与交互优化

`docs/images/bunny_showcase/` 保存本轮真实 Release GUI 的全窗口截图（未裁剪、未拼接、未后处理），统一使用 `examples/bunny.obj`、推荐参数 `Attach Offset = (-0.72, 0.30, -0.12)`、`Trail Scale = 4.0`、`Orient to Motion = ON` 与 Showcase 视口：

- 八套拖尾配对：[Energy](docs/images/bunny_showcase/01_energy.png)、[Fire](docs/images/bunny_showcase/02_fire.png)、[Smoke](docs/images/bunny_showcase/03_smoke.png)、[Star & Glow](docs/images/bunny_showcase/04_star_glow.png)、[Digital Dissolve](docs/images/bunny_showcase/05_digital_dissolve.png)、[Stardust](docs/images/bunny_showcase/06_stardust.png)、[Silk Ribbon（Mouse Drag S 形路径）](docs/images/bunny_showcase/07_silk_ribbon.png)、[Helix Trail](docs/images/bunny_showcase/08_helix_trail.png)
- 自动转向与停止淡出：[起始朝右](docs/images/bunny_showcase/09_auto_turn_right.png)、[平滑转向中](docs/images/bunny_showcase/10_auto_turn_mid.png)、[已转向左侧](docs/images/bunny_showcase/11_auto_turn_left.png)、[松手约 1 s 旧拖尾淡出](docs/images/bunny_showcase/12_mouse_stop_fade_1s.png)、[松手约 3 s 拖尾清空且保持朝向](docs/images/bunny_showcase/13_mouse_stop_faded_3s.png)
- Workspace / Showcase 对比：[Workspace 保留选中线框、网格、坐标轴与辅助标记](docs/images/bunny_showcase/14_workspace_helpers.png)、[同一暂停状态的 Showcase 干净画面](docs/images/bunny_showcase/15_showcase_clean.png)、[Showcase 中主动开启 Ribbon Geometry Debug](docs/images/bunny_showcase/16_showcase_geometry_debug.png)
- 自主运动与回归：[Velocity 驱动自动转向](docs/images/bunny_showcase/17_velocity_auto_turn.png)、[Force 驱动自动转向](docs/images/bunny_showcase/18_force_auto_turn.png)、[Cube 默认 Trail Scale 2.0](docs/images/bunny_showcase/19_cube_default_trail_scale_2.png)、[关闭 Orient to Motion 后保持当前旋转且不再自动转向](docs/images/bunny_showcase/20_orient_off_keeps_rotation.png)

## 最终界面截图

`docs/images/visual_polish_final/` 为视觉一致性优化的六套原预设实机截图及前后对照；`docs/images/ribbon_showcase/` 为新增 Silk Ribbon / Helix Trail 预设与 Geometry Debug / 算法对照截图；`docs/images/object_trail_refinement/` 为 Scene Object Trail Scale 与 Physical Properties 修复截图；`docs/images/bunny_showcase/` 为 Bunny 尾部附着、八套预设配对、Orient to Motion、停止淡出与 Workspace/Showcase 对比截图；以下截图位于 `docs/images/ui_review_after/`，为 GUI 设计验收截图（部分为 Ribbon 预设之前的界面）；`docs/images/final_delivery/` 保留更早一轮交付截图。

| 画面 | 截图 | 画面 | 截图 |
| --- | --- | --- | --- |
| Trail 默认页（Workspace） | [01](docs/images/ui_review_after/01_trail_default.png) | Workspace 运行 Energy | [02](docs/images/ui_review_after/02_workspace_energy.png) |
| Workspace 运行 Stardust | [03](docs/images/ui_review_after/03_workspace_stardust.png) | Showcase 运行 Stardust | [04](docs/images/ui_review_after/04_showcase_stardust.png) |
| Scene Object + Mouse Drag | [05](docs/images/ui_review_after/05_scene_object_drag.png) | Mouse Cursor 轨迹 | [06](docs/images/ui_review_after/06_mouse_cursor.png) |
| Advanced → Motion | [07](docs/images/ui_review_after/07_advanced_motion.png) | Advanced → Ribbon | [08](docs/images/ui_review_after/08_advanced_ribbon.png) |
| Advanced → Particles | [09](docs/images/ui_review_after/09_advanced_particles.png) | Advanced → Rendering | [10](docs/images/ui_review_after/10_advanced_rendering.png) |
| Scene 子页与物理属性 | [11](docs/images/ui_review_after/11_scene_subpage.png) | Layout 页面（原网格） | [12](docs/images/ui_review_after/12_layout_normal.png) |
| Render → Trail Effects | [13](docs/images/ui_review_after/13_render_tab_trail_effects.png) | 缩小窗口布局 | [14](docs/images/ui_review_after/14_resized_window.png) |

`docs/images/ui_review/` 保存 GUI 改造前的 26 张设计审查截图，作为历史记录保留；`docs/images/trail_*` 保存各阶段视觉与交互验收截图。

## 示例模型

仓库提供 [examples/cube.obj](examples/cube.obj)（`o Cube`，24 个顶点、12 个三角面、边长 0.8）与 [examples/bunny.obj](examples/bunny.obj)（`bunny.001_Bunny.001`，2503 个顶点、5002 个三角面，包围盒约 1.55×1.54×1.20，已旋转 180° 面向 +X 并水平居中，脚底保持在 y≈0）作为 Scene Object / Mouse Drag / 物理运动示例，均可被 Assimp 直接导入。`.gitignore` 默认忽略 `*.obj`（编译产物），本项目以 `!examples/cube.obj`、`!examples/bunny.obj` 显式保留并纳入 Git 跟踪。导入方式见上文 [Trail Source](#2-trail-source数据源)。

**Bunny 来源与许可说明**：`examples/bunny.obj` 由使用者在课程工作区中提供；文件头仅包含 `# Blender v3.0.1 OBJ File: ''` 与 `# www.blender.org`，没有作者、来源或授权元数据。其文件名与几何形态通常对应 Stanford Bunny，但仅凭该文件无法确认具体下载来源与许可条款；本仓库不对此文件声明或推定任何许可，公开再分发前需由提供者确认来源与授权。

## 实现和分工

| 成员 | 实际模块 |
| --- | --- |
| A | `src/trail/ribbon/`：轨迹采样、条带网格、生命周期、相机朝向 |
| B | `src/trail/particle/`、`src/trail/motion/`：普通粒子、星圆混合粒子、立方体粒子和运动发射源；`demo/trail_demo_B*` 为独立验证程序，默认不构建 |
| C | 公共接口、`src/trail/effects/` GPU 渲染、`src/trail/source/` 数据源与鼠标拖拽/光标交互、`src/render/preview_renderer.*` 主程序接入、`src/ui/toolbar.*` / `controller.*` GUI 与输入、Shader/资源管理、预设、集成测试和最终交付 |

`MotionEmitter`、`ObjectTrailSource` 或 `MouseTrailSource` 产生统一发射位置；`TrailFixedStepClock` 在固定子步更新 Ribbon 和当前粒子数据层。`TrailRenderer` 使用动态缓冲与批量绘制渲染条带/Billboard、双纹理星光；立方体使用静态面法线网格和实例化绘制；渲染器保存并恢复修改过的 OpenGL 状态。目录与接口详见 [接口文档](docs/INTERFACE.md)、[开发说明](docs/DEVELOPMENT.md) 和各模块 README。

## 验证与限制

2026-12-19 最终交付阶段与 v1.1.0 阶段均从 Git 跟踪文件导出仅含源码/资源的干净副本，重新 Configure 并构建 Release 主程序与测试目标；在干净构建上实际启动 GUI 验证八套预设、Scene Object 自主运动、Mouse Drag、Mouse Cursor、Geometry Debug 与参数修改功能，并完成 Wave 曲率自适应离线辅助程序复现。随后在 `feature/trail-final` 完成 Physical Properties 始终显示/运行时只读与 Scene Object `Trail Scale` 修复，并在最新一轮完成 Bunny 尾部附着偏移、Scene Object `Orient to Motion`、Showcase 编辑辅助隐藏与通用 Trail Scale 默认值恢复（2.0）。当前工作区重新构建 Release 主程序与测试目标，运行下表测试，并在真实 Release GUI 中验收 Bunny 八套拖尾配对、Mouse Drag S 形路径、自动转向/停止淡出、Workspace/Showcase 切换、Velocity/Force 自主运动、Cube 默认 2.0、Motion Emitter 八套预设与 Mouse Cursor，采集 `docs/images/bunny_showcase/` 全窗口截图。自动化测试结果：

- Trail 专项（`[trail],[ribbon],[trail-integration],[trail-clock],[trail-lab],[trail-modes],[trail-source],[mouse-input]`）：**50 例 / 7624 条断言全部通过**（新增 `Orient to Motion` 默认关闭、预设保留、绕世界 Y 轴转向平滑/限速/静止保持与速度方向补充测试）。
- `[basic]`：2 例 / 15 条断言通过。
- 全量测试：**55 例中 52 例通过、3 例失败；7642 条断言中 7639 条通过、3 条失败**。三个既有失败均为原 Dandelion 用例缺少仓库未提供的官方样本：`Loop Subdivision` 加载 `../input/geometry/cube.obj` 失败，`Rasterizer Renderer` 与 `Whitted Renderer` 找不到 `../input/rendering`。样本目录不在 Git 跟踪文件中，未修改测试、未伪造样本，也不声称全量通过；如课程提供 `input/`、`ans/` 可按原路径重测。详见 [构建指南](docs/BUILDING.md#测试结果与已知限制)。

GitHub Actions（`.github/workflows/windows-build-test.yml`）在 `windows-2022` 上从源码构建主程序与测试，已移除不需要的官方预编译 Dandelion 库下载步骤，并运行上述全部 Trail 专项过滤与 `[basic]` 测试。

其他已知限制：仅验证 Windows + MSVC x64；物体物理为最小固定步运动学，不含碰撞检测/动量响应，`Use BVH` 目前不影响碰撞；Object 没有角速度字段，自转仍通过 Layout 页调整旋转，Scene Object 可选 `Orient to Motion` 仅按实际水平位移绕世界 Y 轴平滑转向（不是物理角速度），且 Attach Offset 为零时物体仅自转/原地转向不发射；不支持骨骼/蒙皮附着点、父子层级或子节点局部偏移，多 mesh 文件导入后每个 mesh 是独立 Object；目标被删除/场景重置时旧拖尾按既有生命周期淡出（切换数据源/目标则立即清空）；`examples/bunny.obj` 无作者/许可元数据（见上文来源说明），星星/圆点 PNG 的更早原始素材作者与授权信息尚未取得，公开再分发前需由提供者补充；程序默认不限帧，核显在 OBS 录屏与硬件加速视频同时运行的高负载下曾出现驱动 TDR，重启后恢复且未修改渲染器绕过，详见 [Trail Source 指南](docs/TRAIL_SOURCE_GUIDE.md) 附录。

## 文档导航

- [构建、启动与验证](docs/BUILDING.md)
- [最终演示指南](docs/TRAIL_SHOWCASE_GUIDE.md)
- [Trail Source（场景物体与鼠标交互）指南](docs/TRAIL_SOURCE_GUIDE.md)
- [Smoke 与 Cube 最终材质验收](docs/TRAIL_MATERIAL_FINISH.md)
- [Trail Lab 旧入口](docs/TRAIL_LAB_GUIDE.md)（重定向）
- [接口文档](docs/INTERFACE.md) · [开发说明](docs/DEVELOPMENT.md) · [成员 B 贡献记录](docs/logB/.README.md)

## 许可与素材

保留原始 Dandelion 的 [MPL-2.0 许可](LICENSE)、原始源码与第三方 `deps/` 中的许可证；原框架及贡献者信息见 [上游仓库](https://github.com/XJTU-Graphics/dandelion)。`resources/trail/textures/white circle.png` 与 `yellow star.png` 由成员 B 的演示提交纳入集成（`75718c9` / `55fbfd5`）；两份 PNG 元数据仅含 sRGB ICC、350 DPI 与 `Software=Celsys Studio Tool`，无作者、来源或授权声明，原始素材作者与许可尚未确认，公开再分发前必须由提供者补充确认，详见该目录 README。其他新增 Shader 和渲染代码、`examples/cube.obj` 为本组课程实现；`examples/bunny.obj` 的提供方式与许可状态见上文“Bunny 来源与许可说明”（无作者/许可元数据，不推定许可，公开再分发前需确认）。
