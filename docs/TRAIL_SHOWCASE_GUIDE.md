# Trail Effects 最终演示

适用分支：`feature/trail-final`。在源码根目录运行 `run_dandelion.bat`，脚本会从 `build/Release` 启动程序，并将工作目录设为 `build`。CMake 配置时会把 `resources/` 复制到 `build/resources/`；新增资源后请重新配置。

## 最短操作

1. 打开 Dandelion，进入 **Simulate → Trail Lab → Showcase Presets**。
2. 选择下表中的预设，点击 **Play Selected Preset**。它会应用算法和视觉参数、复位演示相机并开始播放。
3. 在 **Display & Style** 切换 Ribbon Only / Particle Only / Combined，观察同一条轨迹；这里的显示切换实时生效。
4. 在 **Rendering Settings** 调透明度、纹理流动速度、光晕和光照，可实时观察；修改 Motion / Ribbon / Particle 算法参数后点击 **Playback Controls → Apply & Restart**。
5. **Stop** 冻结，按住鼠标中键拖动旋转相机；**Start** 继续。**Restart Trajectory** 用已应用参数重播，**Reset** 清空并停止。预设默认开启 Auto Replay，周期随预设变化。

Render 页的 Trail Effects 与 Simulate 页使用同一份显示和渲染状态。演示时留在 Simulate 页即可。

## 六套预设

六套预设共用 MotionEmitter 和固定步进时钟；默认隐藏网格与坐标轴，并只在此时使用深蓝灰演示背景。Energy 保留原抛物线，Fire 改为较陡的上升弧线，Smoke、Star 与 Cube 使用不同方向的抛物线，Hybrid 使用匀速直线。播放预设时自动恢复对应相机。所有预设仍可自由组合粒子类型、显示模式和视觉风格。

| 预设 | 显示 / 类型 / 风格 | 主要参数 | 效果 |
| --- | --- | --- | --- |
| Energy Trail | Combined / Billboard / Energy | 原抛物线，3.2 秒循环；Ribbon 宽 0.28、寿命 2.1 秒；粒子 115/s；UV 流速 0.28 | [最终实机](images/trail_showcase_final/final_energy.png) |
| Fire Trail | Combined / Billboard / Fire | 较陡抛物线，3.3 秒循环；Ribbon 宽 0.35；暖色火星 78/s、寿命 1.45 秒；UV 流速 0.42 | [最终实机](images/trail_showcase_final/final_fire.png) |
| Smoke Trail | Particle Only / Billboard / Natural | 400/s、寿命 2 秒、初始尺寸 0.17、末端扩大 1.55 倍；多尺度噪声、普通 Alpha 混合 | [最终实机](images/trail_material_final/smoke_enhanced_same_view.png) |
| Star & Glow | Particle Only / Star & Glow | 斜向抛物线，3.1 秒循环；星 12/s、圆点 24/s；近/远光晕 0.22 / 0.055；金色发射球 | [最终实机](images/trail_showcase_final/final_star.png) |
| 3D Cube | Particle Only / 3D Cube | 纵深抛物线，2.8 秒循环；立方体 55/s、寿命 1.7 秒、尺寸 0.12–0.32、淡出起点 0.6；银蓝高光 | [最终实机](images/trail_material_final/cube_enhanced_same_view.png) |
| Hybrid Trail | Combined / Star & Glow / Energy | 匀速直线，3.4 秒循环；蓝青 Ribbon 宽 0.17；星 8/s、圆点 18/s；降低近远光晕 | [最终实机](images/trail_showcase_final/final_hybrid_long.png) |

Smoke 复用成员 B 的 ParticleTrail，只在现有 Billboard Shader 中加入连续噪声、UV 翻滚和年龄明暗变化；它不是流体模拟。Star 复用 B2 的双纹理与形状相关近远光晕，倍率仍为 1.8 / 2.6，模糊半径 0.09，光晕采用加法混合。Cube 复用 B3 的实例化立方体和方向光，在 C 侧 Shader 中加入银蓝镜面高光及适度边缘提亮。B2 的圆周运动不属于公共 MotionEmitter，本阶段沿用已有抛物线。[Smoke / Cube 同帧材质对照与暂停验收](TRAIL_MATERIAL_FINISH.md)。

## 视觉优化对照

Energy 的对照使用同一轨迹、相机与约 1.2 秒的模拟时刻：[原 Ribbon](images/trail_visual_final/before_energy_ribbon.png) → [新版 Ribbon](images/trail_visual_final/after_energy_ribbon.png)；[原 Combined](images/trail_visual_final/before_energy_combined.png) → [新版 Combined](images/trail_visual_final/after_energy_combined.png)。新版减少纹理和 Shader 的周期亮度条纹，保留蓝青中心、软边与流动。

Fire 的对照使用同一相机与约 1.2 秒的模拟时刻；新版按演示需求改为更陡的轨迹：[原 Fire](images/trail_visual_final/before_fire_combined.png) → [新版 Fire](images/trail_visual_final/after_fire_combined.png)。新版使用连续噪声扰动外缘和亮度，降低火星密度并增强暖色辨识度。[Cube 旋转视角](images/trail_visual_final/after_cube_rotated_final.png) 可检查三维面光照。

本轮粒子视觉对照：[Star 原版](images/trail_visual_final/after_star.png) → [Star 最终版](images/trail_showcase_final/final_star.png)；[Cube 原版](images/trail_visual_final/after_cube_final.png) → [Cube 最终版](images/trail_showcase_final/final_cube.png)。两组新图还应用了深蓝灰演示背景，因此明暗对比也随之变化。[Cube 暂停旋转后](images/trail_showcase_final/final_cube_rotated.png) 仍能看到各面的方向光照差异。

同一帧 Hybrid 可实时切换 [Ribbon Only](images/trail_showcase_final/hybrid_ribbon_only.png)、[Particle Only](images/trail_showcase_final/hybrid_particle_only.png)、[Combined](images/trail_showcase_final/hybrid_combined_restored.png)。关闭 Emit New Trail 与 Auto Replay、继续播放后，[旧拖尾自然消散](images/trail_showcase_final/hybrid_dispersed.png)；重新播放预设可恢复自动循环。

[完整 GUI 画面](images/trail_showcase/gui_overview.png)。Module Defaults 保留 A/B 模块原始配置，Custom 允许自行调整参数。

## 建议录屏顺序

先展示 Energy 和 Fire 的动态 Shader，再播放 Smoke 的扩张淡出、Star & Glow 的双纹理与光晕。接着在 Cube 预设中 Stop、转动相机看面法线和方向光，最后用 Hybrid 切换 Ribbon Only / Particle Only / Combined。录屏时把鼠标移开特效区域，尽量在每轮约 1–2 秒时比较；需要看尾部自然消散时关闭 **Emit New Trail** 和 **Auto Replay**，恢复演示可重新点击预设播放按钮。
