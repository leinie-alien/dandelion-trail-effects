# Trail Effects 最终演示

适用分支：`feature/trail-final`。在源码根目录运行 `run_dandelion.bat`，脚本会从 `build/Release` 启动程序，并将工作目录设为 `build`。CMake 配置时会把 `resources/` 复制到 `build/resources/`；新增资源后请重新配置。

## 最短操作

1. 打开 Dandelion，进入 **Simulate → Trail Lab → Showcase Presets**。
2. 选择下表中的预设，点击 **Play Selected Preset**。它会应用算法和视觉参数、复位演示相机并开始播放。
3. 在 **Display & Style** 切换 Ribbon Only / Particle Only / Combined，观察同一条轨迹；这里的显示切换实时生效。
4. 在 **Rendering Settings** 调透明度、纹理流动速度、光晕和光照，可实时观察；修改 Motion / Ribbon / Particle 算法参数后点击 **Playback Controls → Apply & Restart**。
5. **Stop** 冻结，按住鼠标中键拖动旋转相机；**Start** 继续。**Restart Trajectory** 用已应用参数重播，**Reset** 清空并停止。预设默认开启 Auto Replay，周期随预设变化。

Render 页的 Trail Effects 与 Simulate 页使用同一份显示和渲染状态。演示时留在 Simulate 页即可。

**Trail Source** 位于 Showcase Presets 下方：默认 `Motion Emitter`（上表六套预设与 Motion Settings 保持不变）；切换为 `Scene Object` 后可绑定任意导入物体作为发射源，调整局部 Attach Offset 与 Enable Trail，勾选 **Mouse Drag** 后可在三维视口内左键直接拖动目标物体（松手停止、拖尾自然淡出）；切换为 `Mouse Cursor` 后移动鼠标即可在视口中绘制拖尾（静止/悬停 GUI/离开视口停发，重入不连线，发射球隐藏）。数据源与 Mouse Drag / Mouse Cursor 配置独立于预设，切换预设不会覆盖。步骤与验收见 [Trail Source 指南](TRAIL_SOURCE_GUIDE.md)。

## 六套预设

六套预设共用 MotionEmitter 和固定步进时钟；默认隐藏网格与坐标轴，并只在此时使用深蓝灰演示背景。Energy 保留原抛物线，Fire 改为较陡的上升弧线，Smoke、Star 与 Digital Dissolve 使用不同方向的抛物线，Hybrid 使用匀速直线。播放预设时自动恢复对应相机。所有预设仍可自由组合粒子类型、显示模式和视觉风格。

| 预设 | 显示 / 类型 / 风格 | 主要参数 | 效果 |
| --- | --- | --- | --- |
| Energy Trail | Combined / Billboard / Energy | 原抛物线，3.2 秒循环；Ribbon 宽 0.28、寿命 2.1 秒；粒子 115/s；UV 流速 0.28 | [最终实机](images/trail_showcase_final/final_energy.png) |
| Fire Trail | Combined / Billboard / Fire | 较陡抛物线，3.3 秒循环；Ribbon 宽 0.35；暖色火星 78/s、寿命 1.45 秒；UV 流速 0.42 | [最终实机](images/trail_showcase_final/final_fire.png) |
| Smoke Trail | Particle Only / Billboard / Natural | 400/s、寿命 2 秒、初始尺寸 0.17、末端扩大 1.55 倍；多尺度噪声、普通 Alpha 混合 | [最终实机](images/trail_material_final/smoke_enhanced_same_view.png) |
| Star & Glow | Particle Only / Star & Glow | 斜向抛物线，3.1 秒循环；星 12/s、圆点 24/s；近/远光晕 0.22 / 0.055；金色发射球 | [最终实机](images/trail_showcase_final/final_star.png) |
| Digital Dissolve (3D Cube) | Particle Only / 3D Cube | 纵深抛物线，2.8 秒循环；立方体 78/s、寿命 1.7 秒、尺寸 0.10–0.25、淡出起点 0.55；深蓝/银蓝/青蓝 Enhanced 材质 | [最终实机](images/trail_stardust_digital/cube_after_same_camera.png) |
| Hybrid Trail | Combined / Star & Glow / Energy | 匀速直线，3.4 秒循环；Ribbon 宽 0.33、青蓝外缘与浅青白核心；星 16/s（尺寸 0.10–0.15）、圆点 32/s；近/远光晕 0.15 / 0.028 | [最终实机](images/trail_stardust_digital/hybrid_combined.png) |

Smoke 复用成员 B 的 ParticleTrail，只在现有 Billboard Shader 中加入连续噪声、UV 翻滚和年龄明暗变化；它不是流体模拟。Star 复用 B2 的双纹理与形状相关近远光晕，倍率仍为 1.8 / 2.6，模糊半径 0.09，光晕采用加法混合。Cube 复用 B3 的实例化立方体和方向光，在 C 侧 Shader 中实现数字碎片材质。B2 的圆周运动不属于公共 MotionEmitter，本阶段沿用已有抛物线。[Smoke / Cube 同帧材质对照与暂停验收](TRAIL_MATERIAL_FINISH.md)。

## 星尘能量拖尾与数字碎片拖尾

### Hybrid Trail（Stardust Trail）

优化前后使用相同演示相机（位置 `(-0.45, 1.55, 6.4)`、目标 `(-0.95, 0.20, 0)`）与相同的约 2.2 秒模拟时刻：[优化前](images/trail_stardust_digital/hybrid_before_same_camera.png) → [优化后](images/trail_stardust_digital/hybrid_after_same_camera.png)。优化前是细蓝条带被大颗金色星星遮挡；优化后 Ribbon 加宽为 0.33 并成为主体，外缘为青蓝色、核心为浅青白色高亮，星尘缩小并收拢到条带附近，少量较老星尘继续向外漂移并随生命周期淡出。靠近能量核心的年轻星星由浅金过渡到冰青白色，较远的星尘保持柔和的浅香槟金；发射球改为浅青白色核心，替代原先的橙金色球体。

- 同帧切换 [Ribbon Only](images/trail_stardust_digital/hybrid_ribbon_only.png)、[Particle Only](images/trail_stardust_digital/hybrid_particle_only.png)、[Combined](images/trail_stardust_digital/hybrid_combined.png) 时轨迹与暂停位置保持一致。
- 关闭 **Emit New Trail** 与 **Auto Replay** 并继续播放约 0.5 秒后，[旧拖尾自然消散](images/trail_stardust_digital/hybrid_dispersed.png)：停止新增样本，已有条带与星尘按各自生命周期淡出；重新点击 **Play Selected Preset** 可恢复自动循环。
- **Stardust Blend** 滑块位于 **Rendering Settings → Hybrid Trail**：`0` 回到普通 Energy Ribbon 与原始星光配色，`1`（预设默认）启用青蓝外缘/浅青白核心与星尘配色。Energy、Fire、Smoke、Star & Glow 预设中该值为 `0`，渲染路径与之前一致。

### Digital Dissolve (3D Cube)

同一相机与约 2.2 秒模拟时刻的对照：[优化前](images/trail_stardust_digital/cube_before_same_camera.png) → [优化后](images/trail_stardust_digital/cube_after_same_camera.png)。仍使用成员 B 的真实三维立方体粒子、随机旋转、尺寸变化、寿命与 GPU 实例化绘制；Enhanced 材质统一为深蓝、银蓝、青蓝科幻色系，在原有 Lambert 漫反射之上加入 Blinn–Phong 高光、适度 Fresnel 与克制的青色边缘提亮。新生碎片偏银青且更密集明亮，随年龄过渡为深蓝并变暗、扩散、淡出；发射球同步改为青蓝色。这里实现的是数字碎片视觉风格，不包含真实网格分解算法。

- 同一暂停帧的 [Cube Material 0（Basic）](images/trail_stardust_digital/cube_basic_same_view.png) 与 [Cube Material 1（Enhanced）](images/trail_stardust_digital/cube_enhanced_same_view.png) 仅材质不同：Basic 保留原始 Lambert 漫反射与银灰色立方体外观，不改变粒子算法与轨迹。
- [旋转相机后的 Cube](images/trail_stardust_digital/cube_rotated.png) 可检查不同朝向立方体的面法线明暗、高光与边缘提亮。
- 关闭 **Emit New Trail** 与 **Auto Replay** 并继续播放后，[旧碎片自然消散](images/trail_stardust_digital/cube_dispersed.png)。
- Showcase Presets 中的显示名为 `Digital Dissolve (3D Cube)`，Particle Type 仍为 `3D Cube`。

### 回归检查

Energy、Fire、Smoke、Star & Glow 四套预设的算法与视觉参数未改变；实际启动最新版 GUI 逐套播放检查，外观与既有截图一致（见上表）。

## 视觉优化对照（前序阶段）

Energy 的对照使用同一轨迹、相机与约 1.2 秒的模拟时刻：[原 Ribbon](images/trail_visual_final/before_energy_ribbon.png) → [新版 Ribbon](images/trail_visual_final/after_energy_ribbon.png)；[原 Combined](images/trail_visual_final/before_energy_combined.png) → [新版 Combined](images/trail_visual_final/after_energy_combined.png)。新版减少纹理和 Shader 的周期亮度条纹，保留蓝青中心、软边与流动。

Fire 的对照使用同一相机与约 1.2 秒的模拟时刻；新版按演示需求改为更陡的轨迹：[原 Fire](images/trail_visual_final/before_fire_combined.png) → [新版 Fire](images/trail_visual_final/after_fire_combined.png)。新版使用连续噪声扰动外缘和亮度，降低火星密度并增强暖色辨识度。

[完整 GUI 画面](images/trail_showcase/gui_overview.png)。Module Defaults 保留 A/B 模块原始配置，Custom 允许自行调整参数。

## 建议录屏顺序

先展示 Energy 和 Fire 的动态 Shader，再播放 Smoke 的扩张淡出、Star & Glow 的双纹理与光晕。接着在 Digital Dissolve (3D Cube) 预设中 Stop、转动相机看立方体面法线和方向光，并可切换 Cube Material 对比 Basic/Enhanced；最后用 Hybrid Trail 展示青蓝 Ribbon 与星尘融合，并切换 Ribbon Only / Particle Only / Combined。录屏时把鼠标移开特效区域，尽量在每轮约 2 秒时比较；需要看尾部自然消散时关闭 **Emit New Trail** 和 **Auto Replay**，恢复演示可重新点击预设播放按钮。
