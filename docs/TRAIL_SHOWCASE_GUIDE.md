# Trail Effects 最终演示

适用分支：`feature/trail-final`。在源码根目录运行 `run_dandelion.bat`，脚本会从 `build/Release` 启动程序，并将工作目录设为 `build`。CMake 配置时会把 `resources/` 复制到 `build/resources/`；新增资源后请重新配置。

## 最短操作

1. 打开 Dandelion，进入 **Simulate → Trail Lab → Showcase Presets**。
2. 选择下表中的预设，点击 **Play Selected Preset**。它会应用算法和视觉参数、复位演示相机并开始播放。
3. 在 **Display & Style** 切换 Ribbon Only / Particle Only / Combined，观察同一条轨迹；这里的显示切换实时生效。
4. 在 **Rendering Settings** 调透明度、纹理流动速度、光晕和光照，可实时观察；修改 Motion / Ribbon / Particle 算法参数后点击 **Playback Controls → Apply & Restart**。
5. **Stop** 冻结，按住鼠标中键拖动旋转相机；**Start** 继续。**Restart Trajectory** 用已应用参数重播，**Reset** 清空并停止。预设默认开启 Auto Replay，周期随预设变化。

Render 页的 Trail Effects 与 Simulate 页使用同一份显示和渲染状态。演示时留在 Simulate 页即可。

## 五套预设

五套预设共用 MotionEmitter 和固定步进时钟；默认隐藏网格与坐标轴。Energy 保留原抛物线，Fire 改为较陡的上升弧线，Star 与 Cube 使用不同方向的抛物线，Hybrid 使用匀速直线。播放预设时自动恢复对应相机。所有预设仍可自由组合粒子类型、显示模式和视觉风格。

| 预设 | 显示 / 类型 / 风格 | 主要参数 | 效果 |
| --- | --- | --- | --- |
| Energy Trail | Combined / Billboard / Energy | 原抛物线，3.2 秒循环；Ribbon 宽 0.28、寿命 2.1 秒；粒子 115/s；UV 流速 0.28 | [优化后](images/trail_visual_final/after_energy_combined.png) |
| Fire Trail | Combined / Billboard / Fire | 较陡抛物线，3.3 秒循环；Ribbon 宽 0.35；暖色火星 78/s、寿命 1.45 秒；UV 流速 0.42 | [优化后](images/trail_visual_final/after_fire_combined.png) |
| Star & Glow | Particle Only / Star & Glow | 斜向抛物线，3.1 秒循环；星 12/s、圆点 24/s；近/远光晕 0.10 / 0.025；金色发射球 | [优化后](images/trail_visual_final/after_star.png) |
| 3D Cube | Particle Only / 3D Cube | 具有纵深速度的抛物线，2.8 秒循环；立方体 64/s、尺寸 0.10–0.27；斜向相机与银灰发射球 | [优化后](images/trail_visual_final/after_cube_final.png) |
| Hybrid Trail | Combined / Star & Glow / Energy | 匀速直线，3.4 秒循环；蓝青 Ribbon 宽 0.17；星 8/s、圆点 18/s；降低近远光晕 | [优化后](images/trail_visual_final/after_hybrid.png) |

## 视觉优化对照

Energy 的对照使用同一轨迹、相机与约 1.2 秒的模拟时刻：[原 Ribbon](images/trail_visual_final/before_energy_ribbon.png) → [新版 Ribbon](images/trail_visual_final/after_energy_ribbon.png)；[原 Combined](images/trail_visual_final/before_energy_combined.png) → [新版 Combined](images/trail_visual_final/after_energy_combined.png)。新版减少纹理和 Shader 的周期亮度条纹，保留蓝青中心、软边与流动。

Fire 的对照使用同一相机与约 1.2 秒的模拟时刻；新版按演示需求改为更陡的轨迹：[原 Fire](images/trail_visual_final/before_fire_combined.png) → [新版 Fire](images/trail_visual_final/after_fire_combined.png)。新版使用连续噪声扰动外缘和亮度，降低火星密度并增强暖色辨识度。[Cube 旋转视角](images/trail_visual_final/after_cube_rotated_final.png) 可检查三维面光照。

[完整 GUI 画面](images/trail_showcase/gui_overview.png)。Module Defaults 保留 A/B 模块原始配置，Custom 允许自行调整参数。

## 建议录屏顺序

先展示 Energy 和 Fire 的动态 Shader，再切 Star & Glow 的双纹理与光晕，接着在 Cube 预设中 Stop、转动相机看面法线和方向光，最后用 Hybrid 展示 Ribbon 与粒子的联合轨迹。录屏时把鼠标移开特效区域，尽量在同一相机和每轮约 1–2 秒时比较。需要看尾部自然消散时关闭 **Emit New Trail**；恢复演示可重新点击预设播放按钮。
