# Trail Effects 最终演示

适用分支：`feature/trail-final`。在源码根目录运行 `run_dandelion.bat`，脚本会从 `build/Release` 启动程序，并将工作目录设为 `build`。CMake 配置时会把 `resources/` 复制到 `build/resources/`；新增资源后请重新配置。

## 最短操作

1. 打开 Dandelion，进入 **Simulate → Trail Lab → Showcase Presets**。
2. 选择下表中的预设，点击 **Play Selected Preset**。它会应用算法和视觉参数、复位演示相机并开始播放。
3. 在 **Display & Style** 切换 Ribbon Only / Particle Only / Combined，观察同一条轨迹；这里的显示切换实时生效。
4. 在 **Rendering Settings** 调透明度、纹理流动速度、光晕和光照，可实时观察；修改 Motion / Ribbon / Particle 算法参数后点击 **Playback Controls → Apply & Restart**。
5. **Stop** 冻结，按住鼠标中键拖动旋转相机；**Start** 继续。**Restart Trajectory** 用已应用参数重播，**Reset** 清空并停止。预设默认开启 Auto Replay，周期为 3.2 秒。

Render 页的 Trail Effects 与 Simulate 页使用同一份显示和渲染状态。演示时留在 Simulate 页即可。

## 五套预设

共同运动：抛物线，起点 `(0,0,0)`，初速 `(1.55,2.0,0)`，重力 `(0,-2.5,0)`。相机位置 `(0,1.35,7.8)`，观察 `(0,0.5,0)`；默认隐藏网格和坐标轴。粒子与 Ribbon 共用 MotionEmitter 和固定步进时钟。

| 预设 | 显示 / 类型 / 风格 | 主要参数 | 效果 |
| --- | --- | --- | --- |
| Energy Trail | Combined / Billboard / Energy | Ribbon 宽 0.28、寿命 2.1 秒；粒子 115/s、寿命 1.8 秒；UV 流速 0.28 | [实机截图](images/trail_showcase/energy.png) |
| Fire Trail | Combined / Billboard / Fire | Ribbon 宽 0.32；暖色粒子 105/s、寿命 1.35 秒；UV 流速 0.35 | [实机截图](images/trail_showcase/fire.png) |
| Star & Glow | Particle Only / Star & Glow | 星 12/s、圆点 24/s；星形近/远光晕强度 0.10 / 0.025 | [实机截图](images/trail_showcase/star_glow.png) |
| 3D Cube | Particle Only / 3D Cube | 立方体 64/s、尺寸 0.10–0.27；方向光强度 1.0 | [实机截图](images/trail_showcase/cube.png) |
| Hybrid Trail | Combined / Billboard / Energy | Ribbon 宽 0.24；粒子 95/s、尺寸 0.055、扩散 0.22 | [实机截图](images/trail_showcase/hybrid.png) |

[完整 GUI 画面](images/trail_showcase/gui_overview.png)。Module Defaults 保留 A/B 模块原始配置，Custom 允许自行调整参数。

## 建议录屏顺序

先展示 Energy 和 Fire 的动态 Shader，再切 Star & Glow 的双纹理与光晕，接着在 Cube 预设中 Stop、转动相机看面法线和方向光，最后用 Hybrid 展示 Ribbon 与粒子的联合轨迹。录屏时把鼠标移开特效区域，尽量在同一相机和每轮约 1–2 秒时比较。需要看尾部自然消散时关闭 **Emit New Trail**；恢复演示可重新点击预设播放按钮。
