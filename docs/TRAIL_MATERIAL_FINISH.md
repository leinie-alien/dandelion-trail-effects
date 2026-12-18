# Smoke 与 Cube 最终材质验收

在 `feature/trail-final` 的 **Simulate → Trail → Effect Presets** 中选择 `Smoke` 或 `Digital Dissolve`，点击 **Play Preset**。展开 **Advanced Parameters → Rendering**，用 **Smoke Detail** 或 **Cube Material** 实时比较：`0` 为原始 Basic，`1` 为最终 Enhanced。两套预设默认选用 Enhanced；修改滑块不重置粒子算法和轨迹（早期截图使用旧界面布局，参数与效果相同）。

| 效果 | Basic，同一暂停时刻 | Enhanced，同一暂停时刻 |
| --- | --- | --- |
| Smoke Trail | [柔边圆片](images/trail_material_final/smoke_basic_same_view.png) | [不规则烟雾纹理](images/trail_material_final/smoke_enhanced_same_view.png) |
| Digital Dissolve (3D Cube) | [原始 Lambert / 银灰立方体](images/trail_stardust_digital/cube_basic_same_view.png) | [深蓝–银蓝–青蓝数字碎片、Blinn–Phong 高光与 Fresnel](images/trail_stardust_digital/cube_enhanced_same_view.png) |

[Cube 暂停并旋转相机](images/trail_stardust_digital/cube_rotated.png)。同一相机的 Cube 优化前后对照见 [优化前](images/trail_stardust_digital/cube_before_same_camera.png) → [优化后](images/trail_stardust_digital/cube_after_same_camera.png)，天然消散见 [cube_dispersed](images/trail_stardust_digital/cube_dispersed.png)。Smoke 的 [暂停画面](images/trail_material_final/smoke_paused_after_wait.png) 与暂停前粒子区域逐像素相同；[恢复播放](images/trail_material_final/smoke_resumed.png) 后轨迹继续变化。关闭 **Auto Replay** 和 **Emit New Trail** 后可见 [自然消散](images/trail_material_final/smoke_dispersed.png)。

Smoke 仅在 Natural (Smoke) 的普通 Billboard 路径中启用多尺度连续噪声、低速 UV 翻滚、年龄明暗变化和背向前排序；时间仍来自固定步进模拟时钟，使用普通 Alpha 混合。Cube 沿用 B 的实例化立方体网格、随机旋转与生命周期，在 Blinn–Phong 镜面高光、适度 Fresnel 与克制的青色边缘提亮之外，以深蓝/银蓝/青蓝调色板区分新老碎片：新生粒子偏银青且明亮，较老粒子逐渐转为深蓝、变暗并随原有 Alpha 淡出。发射球在 Enhanced 下同步为青蓝色；`Cube Material = 0` 时 Shader 的 `lit` 公式与发射球颜色保持原始 Basic 外观。Cube 的展示名更新为 `Digital Dissolve (3D Cube)`，Particle Type 仍为 `3D Cube`；只实现数字碎片材质，不包含网格分解算法。Energy、Fire、Star & Glow、Hybrid 的预设渲染参数不受影响。
