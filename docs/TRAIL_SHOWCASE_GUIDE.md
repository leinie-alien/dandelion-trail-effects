# Trail Effects 最终演示指南

适用分支：`feature/trail-final`。在源码根目录运行 `run_dandelion.bat`，脚本会从 `build/Release` 启动程序，并将工作目录设为 `build`。CMake 配置时会把 `resources/` 复制到 `build/resources/`；新增资源后请重新配置。

## 最短操作

1. 打开 Dandelion，进入 **Simulate → Trail**（默认子页）。
2. 在 **Effect Presets** 的 2×4 按钮（`Energy` / `Fire`、`Smoke` / `Star & Glow`、`Digital Dissolve` / `Stardust`、`Silk Ribbon` / `Helix Trail`）中选择预设，再点击 **Play Preset**。Play Preset 会应用该预设的算法、显示与渲染参数，开始模拟并重播拖尾；数据源为 `Motion Emitter` 时还会恢复展示相机，`Scene Object` 与 `Mouse Cursor` 保持当前相机。仅点击预设按钮只更新草稿参数，需要再点 **Apply & Restart** 或 **Play Preset** 才会生效。
3. 视口右上角工具栏 `Workspace | Showcase | Grid | Axes | Restore Camera` 控制显示环境：`Workspace` 为 `#1C2128` 背景、有限范围细网格与柔和坐标轴，并保留选中线框、Velocity/Force 箭头、半网格选择线与 Scene Object 附着点辅助球等编辑辅助；`Showcase` 为 `#101217` 干净背景，隐藏网格、坐标轴、普通选中线框、三角网格/半网格选择线、picking ray / BVH、Velocity/Force 箭头与 Scene Object 附着点辅助球，但保留物体实体/材质/光照、全部拖尾、选中状态、Mouse Drag、Target Object、Physical Properties 与用户主动开启的 Ribbon Geometry Debug。切换视口模式不会重置拖尾、改变物体位置、停止模拟，也不会被预设切换覆盖。
4. 在 **Display** 切换 `Display Mode`：`Ribbon` / `Particle` / `Both`，实时观察同一条轨迹；`Particle Type`（Billboard / Star & Glow / 3D Cube）修改后点击 **Apply & Restart**；`Visual Style`（Energy / Fire / Natural (Smoke) / Silk）与 `Billboard Appearance` 可实时调整。
5. 展开 **Advanced Parameters** → **Rendering**，调透明度、纹理流动速度、光晕、Smoke Detail、Cube Material 或 Stardust Blend，可实时观察；修改 **Motion** / **Ribbon** / **Particles** 算法参数后点击底栏 **Apply & Restart**。`Motion` 会按 Motion Mode 仅显示相关参数（Uniform Linear / Projectile、Wave、Helix）；`Cycle Duration` 仅在开启 `Auto Replay` 时显示。**Advanced → Ribbon → Geometry Debug** 可展开显示线框、采样点、中心线与真实几何统计（默认折叠且调试层默认关闭）。
6. 底栏固定按钮：**Apply & Restart**、**Restart Trajectory**、**Emit New Trail**、**Auto Replay**（仅 Motion Emitter 显示）。关闭 `Emit New Trail` 与 `Auto Replay` 可观察旧拖尾自然消散；**Simulate → Scene** 的 `Start` / `Stop` / `Reset` 控制场景物理模拟，与拖尾发射相互独立。选中有效物体后 `Physical Properties` 始终显示：模拟运行时只读并提示 `Stop simulation to edit properties.`，点击 `Stop` 后立即恢复编辑。Scene Object 数据源提供 `Trail Scale`（默认 2.0，范围 0.25–5.0，`Apply & Restart` 生效；Cube 推荐 2.0，Bunny 推荐手动设为 4.0），仅缩放 Scene Object 拖尾宽度与粒子尺寸，不影响 Motion Emitter / Mouse Cursor、物体自身变换或预设基础参数；另有 `Orient to Motion`（默认关闭），按 Velocity/Force 或 Mouse Drag 的实际运动方向平滑绕世界 Y 轴转向（本地 +X 为正前方），静止保持朝向、关闭保留旋转。修复截图见 `docs/images/object_trail_refinement/`，Bunny 展示截图见 `docs/images/bunny_showcase/`。按住鼠标中键或 Alt/Ctrl + 左键可旋转/平移相机，滚轮缩放；`Restore Camera` 恢复当前预设展示机位。

Render 页的 **Trail Effects → Rendering Settings** 与 Simulate 页使用同一份显示和渲染状态；演示时留在 Simulate 页即可。

**Trail Source** 位于 Effect Presets 下方：默认 `Motion Emitter`；切换为 `Scene Object` 后可绑定任意导入物体（例如仓库自带的 `examples/bunny.obj` 与 `examples/cube.obj`），设置局部 `Attach Offset` 与 `Enable Trail`，勾选 **Mouse Drag** 后可在三维视口内左键直接拖动目标物体（松手停止、拖尾自然淡出）；勾选 **Orient to Motion** 后物体按真实运动方向平滑绕世界 Y 轴转向（本地 +X 为默认正前方，支持 Velocity/Force 与 Mouse Drag，保持直立、静止保持朝向）；切换为 `Mouse Cursor` 后移动鼠标即可在视口中绘制拖尾（静止/悬停 GUI/离开视口停发，重入不连线，发射球隐藏）。数据源及 Mouse Drag / Orient to Motion / Mouse Cursor 配置独立于预设，切换预设不会覆盖。演示 Bunny 时推荐手动设置 `Attach Offset = (-0.72, 0.30, -0.12)`、`Trail Scale = 4.0`、`Orient to Motion = ON`（Mouse Drag 演示再勾选 `Mouse Drag`）；完整步骤见 [Trail Source 指南](TRAIL_SOURCE_GUIDE.md)，实机截图见 `docs/images/bunny_showcase/`。

## 展示预设

原六套预设共用 Motion Emitter 与固定步进时钟，均开启 Auto Replay（周期随预设变化），各自定义轨迹、算法、显示模式与渲染参数；两套新增纯 Ribbon 预设（Silk Ribbon、Helix Trail）分别由 Wave / Helix 解析轨迹驱动 Motion Emitter，再经 RibbonTrail 采样与动态网格生成。预设不会自动切换 Workspace/Showcase 或覆盖 Grid/Axes 开关。下图为 Release 构建在 Showcase 视口下逐套点击 `Play Preset` 的实机截图（约 1.5–3 秒模拟时刻）。

| 预设（按钮 / 完整名） | 显示 / 类型 / 风格 | 主要参数 | 最终实机截图 |
| --- | --- | --- | --- |
| Energy Trail（`Energy`） | Both / Billboard / Energy | 原抛物线，3.2 秒循环；Ribbon 宽 0.16、寿命 2.1 秒；粒子 115/s；UV 流速 0.28；青蓝能量球发射体 | [截图](images/visual_polish_final/01_energy.png) |
| Fire Trail（`Fire`） | Both / Billboard / Fire | 较陡上升抛物线，3.3 秒循环；Ribbon 宽 0.24；暖色火星 78/s、寿命 1.45 秒；UV 流速 0.42；橙黄发光核心 | [截图](images/visual_polish_final/02_fire.png) |
| Smoke Trail（`Smoke`） | Particle / Billboard / Natural (Smoke) | 400/s、寿命 2 秒、初始尺寸 0.17、末端扩大 1.55 倍；多尺度噪声、普通 Alpha 混合；默认隐藏发射体 | [截图](images/visual_polish_final/03_smoke.png) |
| Star & Glow（`Star & Glow`） | Particle / Star & Glow / Energy | 斜向抛物线，3.1 秒循环；星 20/s（尺寸 0.09–0.18）、圆点 36/s（尺寸 0.025–0.06）；近/远光晕 0.12 / 0.025；暖金白色发光光点发射体（无星形/球体轮廓） | [截图](images/visual_polish_final/04_star_glow.png) |
| Digital Dissolve (3D Cube)（`Digital Dissolve`） | Particle / 3D Cube | 纵深抛物线，2.8 秒循环；立方体 90/s、寿命 1.4 秒、尺寸 0.035–0.10、初速 0.10 / 扩散 0.22、重力 (0, -0.20, 0)、淡出起点 0.40；Enhanced 数字碎片材质（Cube Material = 1）；缓慢自转的银蓝 3D 立方体发射体 | [截图](images/visual_polish_final/05_digital_dissolve.png) |
| Hybrid Trail（`Stardust`） | Both / Star & Glow / Energy | 匀速直线，3.4 秒循环；Ribbon 宽 0.20、青蓝外缘与浅青白核心；星 16/s（尺寸 0.10–0.15）、圆点 32/s；近/远光晕 0.15 / 0.028；Stardust Blend = 1；冰青发光球发射体 | [截图](images/visual_polish_final/06_stardust.png) |
| Silk Ribbon（`Silk Ribbon`） | Ribbon Only / Billboard / Silk | Wave 非平面三维波段，4.2 秒循环；Ribbon 宽 0.30→0.04、寿命 3.9 秒、Linear 曲线、Width Power 1.0、固定 Up、Catmull-Rom 细分 3、自适应采样、Arc Length UV；淡紫→青蓝；默认隐藏发射体；Showcase 相机 (-1.30, 4.0, 5.8) → (-1.30, 0.15, -0.35) | [截图](images/ribbon_showcase/silk_ribbon_final.png) |
| Helix Trail（`Helix Trail`） | Ribbon Only / Billboard / Energy | Helix 三维螺旋，4.4 秒循环；Ribbon 宽 0.13、寿命 4.1 秒（约 2.3 圈）、Camera Facing 开启、Catmull-Rom 细分 3、自适应采样、Arc Length UV；青蓝→蓝紫；青白色小光点发射体；Showcase 相机 (0.75, 0.75, 5.12) → (-0.95, -0.12, 0.32) | [截图](images/ribbon_showcase/helix_trail_final.png) |

`More Presets...` 下拉提供 `Module Defaults`（保留 A/B 模块原始配置，关闭 Auto Replay）、`Integrated Showcase`（原集成场景演示轨迹）与 `Custom`（调参后由界面标记为自定义）。

### 实现说明

- **Smoke** 复用成员 B 的 `ParticleTrail`，仅在现有 Billboard Shader 中加入连续噪声、UV 翻滚和年龄明暗变化；它是粒子视觉风格，不是流体模拟。`Smoke Detail` 位于 Advanced → Rendering（仅当 Particle Type = Billboard、Visual Style = Natural (Smoke) 时显示）。
- **Star & Glow** 复用 B2 的双纹理与形状相关近远光晕，倍率仍为 1.8 / 2.6，模糊半径 0.09，光晕采用加法混合。B2 的圆周运动不属于公共 `MotionEmitter`，正式预设沿用抛物线。
- **Digital Dissolve** 复用 B3 的实例化立方体和方向光，在 C 侧 Shader 中实现深蓝 / 银蓝 / 青蓝数字碎片材质，在 Lambert 漫反射之上加入 Blinn–Phong 高光、适度 Fresnel 与克制的青色边缘提亮。它不包含真实网格分解算法。
- **Hybrid Trail（Stardust）** 在 Energy Ribbon 路径上加入青蓝外缘、浅青白核心与围绕条带分布的浅金–冰青星尘，由 `Stardust Blend` 控制最终配色混合权重。
- **Silk Ribbon** 使用独立轻量 `Silk` 材质分支（柔和半透明丝带、无中心强发光/噪声/火焰），Camera Facing 关闭、由固定 Up 构建真实空间条带；**Helix Trail** 由 Helix 解析轨迹驱动发射点，通过 RibbonTrail 历史采样与动态网格生成（非静态螺旋网格）。
- **Wave 轨迹**（MotionEmitter）：`p(t) = start + (span·sin(ωt), amplitude·sin(2ωt), depth·(cos(ωt) − 1))`，`v(t) = (span·ω·cos(ωt), 2·amplitude·ω·cos(2ωt), −depth·ω·sin(ωt))`；Silk 预设 `start = (0, 0.25, 0)`、`span = 1.25`、`amplitude = 0.55`、`depth = 0.35`、`ω = 1.5 rad/s`。Z 项使用 `cos(ωt) − 1` 以避免 `ωt = π/2` 处切线竖直导致固定 Up 条带叉乘退化；`reset()` 回到起点并归零速度/计时，`Auto Replay` 轮转时清空旧条带后从新起点开始。
- **展示相机**：Silk Ribbon 采用约 32° 俯角正面机位 `(-1.30, 4.0, 5.8) → (-1.30, 0.15, -0.35)`，使固定 Up 条带大部分带面可见并居中于右侧视口；Helix Trail 相机 `(0.75, 0.75, 5.12) → (-0.95, -0.12, 0.32)` 距目标约 5.17（原机位约 6.88，缩短约 25%），完整螺旋居中于右侧视口。仅修改默认展示机位，不改变轨迹、宽度、材质、寿命或发射体尺寸。
- **展示与对照截图**见 `docs/images/ribbon_showcase/`：Silk 前后对照（相同相机与固定脚本模拟时刻；修改前由 `7c89f74` 构建且仅替换展示相机常量）[silk_before.png](images/ribbon_showcase/silk_before.png) → [silk_after.png](images/ribbon_showcase/silk_after.png)；最终展示 [silk_ribbon_final.png](images/ribbon_showcase/silk_ribbon_final.png)、[silk_ribbon_rotated_camera.png](images/ribbon_showcase/silk_ribbon_rotated_camera.png)、[helix_trail_final.png](images/ribbon_showcase/helix_trail_final.png)。Wave 自适应采样对照（同一轨迹、相机、时刻、Sample Distance = 0.10、Sample Angle = 0.05、Smoothing = 0、寿命 3.9 s）：[wave_adaptive_off.png](images/ribbon_showcase/wave_adaptive_off.png)（Raw 58 / Centerline 58 / Vertices 116 / Triangles 114）与 [wave_adaptive_on.png](images/ribbon_showcase/wave_adaptive_on.png)（Raw 150 / Centerline 150 / Vertices 300 / Triangles 298）；高曲率区采样密度约由 8.81 提升至 43.17 样本/单位、低曲率区保持 8.41 样本/单位，采样折线对解析 Wave 的总体平均/最大误差由 0.001650 / 0.004584 降至 0.000249 / 0.001086（详细数据见 README，离线复现程序见 `tools/wave_adaptive_analysis/`）。Camera Facing 对照 [on](images/ribbon_showcase/11_camera_facing_on.png) / [off](images/ribbon_showcase/12_camera_facing_off.png) 使用相同 Helix 状态、相机与模拟时刻，仅该开关不同。

## 星尘能量拖尾与数字碎片拖尾

以下前后对照使用相同相机与约 2.2 秒模拟时刻，为视觉优化阶段保存的验收图（界面为当时版本，当前界面路径以本页上文为准）。

### Hybrid Trail（Stardust Trail）

优化前后：[优化前](images/trail_stardust_digital/hybrid_before_same_camera.png) → [优化后](images/trail_stardust_digital/hybrid_after_same_camera.png)。Ribbon 加宽为 0.33 并成为主体，外缘为青蓝色、核心为浅青白色高亮，星尘缩小并收拢到条带附近，少量较老星尘继续向外漂移并随生命周期淡出。靠近能量核心的年轻星星由浅金过渡到冰青白色，较远的星尘保持柔和的浅香槟金；发射球改为浅青白色核心。

- 同一暂停帧切换 [Ribbon Only](images/trail_stardust_digital/hybrid_ribbon_only.png)、[Particle Only](images/trail_stardust_digital/hybrid_particle_only.png)、[Combined](images/trail_stardust_digital/hybrid_combined.png) 时轨迹与暂停位置保持一致。
- 关闭 **Emit New Trail** 与 **Auto Replay** 并继续播放约 0.5 秒后，[旧拖尾自然消散](images/trail_stardust_digital/hybrid_dispersed.png)；重新点击对应预设的 **Play Preset** 可恢复自动循环。
- **Stardust Blend** 滑块位于 **Advanced Parameters → Rendering**（Particle Type = Star & Glow 且 Visual Style = Energy 时显示）：`0` 回到普通 Energy Ribbon 与原始星光配色，`1`（Stardust 预设默认）启用青蓝外缘/浅青白核心与星尘配色。其余预设中该值为 `0`。

### Digital Dissolve (3D Cube)

同一相机与约 2.2 秒模拟时刻的对照：[优化前](images/trail_stardust_digital/cube_before_same_camera.png) → [优化后](images/trail_stardust_digital/cube_after_same_camera.png)。沿用成员 B 的真实三维立方体粒子、随机旋转、尺寸变化、寿命与 GPU 实例化绘制；Enhanced 材质统一为深蓝、银蓝、青蓝科幻色系。新生碎片偏银青且更密集明亮，随年龄过渡为深蓝并变暗、扩散、淡出；发射球同步改为青蓝色。

- 同一暂停帧的 [Cube Material 0（Basic）](images/trail_stardust_digital/cube_basic_same_view.png) 与 [Cube Material 1（Enhanced）](images/trail_stardust_digital/cube_enhanced_same_view.png) 仅材质不同；Basic 保留原始 Lambert 漫反射与银灰色外观。
- [旋转相机后的 Cube](images/trail_stardust_digital/cube_rotated.png) 可检查不同朝向立方体的面法线与高光。
- 关闭 **Emit New Trail** 与 **Auto Replay** 并继续播放后，[旧碎片自然消散](images/trail_stardust_digital/cube_dispersed.png)。
- 预设按钮显示名为 `Digital Dissolve`，完整名称为 `Digital Dissolve (3D Cube)`，`Particle Type` 为 `3D Cube`；`Cube Material` 位于 Advanced → Rendering。

### Smoke 与 Cube 材质对照

同一暂停时刻的 Basic / Enhanced 对照、Smoke 暂停/恢复与自然消散见 [Smoke 与 Cube 最终材质验收](TRAIL_MATERIAL_FINISH.md)。

## 前序视觉优化对照

Energy 的对照使用同一轨迹、相机与约 1.2 秒的模拟时刻：[原 Ribbon](images/trail_visual_final/before_energy_ribbon.png) → [新版 Ribbon](images/trail_visual_final/after_energy_ribbon.png)；[原 Combined](images/trail_visual_final/before_energy_combined.png) → [新版 Combined](images/trail_visual_final/after_energy_combined.png)。新版减少纹理和 Shader 的周期亮度条纹，保留蓝青中心、软边与流动。

Fire 的对照使用同一相机与约 1.2 秒的模拟时刻；新版按演示需求改为更陡的轨迹：[原 Fire](images/trail_visual_final/before_fire_combined.png) → [新版 Fire](images/trail_visual_final/after_fire_combined.png)。新版使用连续噪声扰动外缘和亮度，降低火星密度并增强暖色辨识度。

最终界面与八套预设实机截图见 [README](../README.md#最终界面截图)、`docs/images/visual_polish_final/`、`docs/images/ribbon_showcase/`（含 Silk Ribbon / Helix Trail 及 Geometry Debug、宽度曲线、生命周期对照）与 `docs/images/bunny_showcase/`（Bunny 与八套预设配对、Orient to Motion 自动转向/停止淡出、Workspace/Showcase 对比及回归截图）。

## 建议录屏顺序

先展示 Energy 和 Fire 的动态 Shader，再播放 Smoke 的扩张淡出、Star & Glow 的双纹理与光晕。接着在 Digital Dissolve (3D Cube) 预设中 `Stop` 或暂停物理模拟，转动相机查看立方体面法线/高光，并可在 Advanced → Rendering 切换 `Cube Material` 对比 Basic/Enhanced；随后用 Stardust 展示青蓝 Ribbon 与星尘融合，并切换 Ribbon / Particle / Both。需要录 Scene Object 与鼠标交互时，按 [Trail Source 指南](TRAIL_SOURCE_GUIDE.md) 导入 `examples/cube.obj` 或 `examples/bunny.obj`，演示 Mouse Drag 与 Mouse Cursor；Bunny 可使用推荐参数与 `Orient to Motion` 演示左右拖动平滑转向及 Workspace/Showcase 切换。录屏时把鼠标移开特效区域，尽量在每轮约 2 秒时比较；需要看尾部自然消散时关闭 **Emit New Trail** 和 **Auto Replay**，恢复演示可重新点击预设的 **Play Preset**。
