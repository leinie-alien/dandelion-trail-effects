# Smoke 与 Cube 最终材质验收

在 `feature/trail-final` 的 **Simulate → Trail Lab → Showcase Presets** 中选择 Smoke Trail 或 3D Cube，点击 **Play Selected Preset**。展开 **Rendering Settings**，用 **Smoke Detail** 或 **Cube Material** 实时比较：`0` 为原始 Basic，`1` 为最终 Enhanced。两套预设默认选用 Enhanced；修改滑块不重置粒子算法和轨迹。

| 效果 | Basic，同一暂停时刻 | Enhanced，同一暂停时刻 |
| --- | --- | --- |
| Smoke Trail | [柔边圆片](images/trail_material_final/smoke_basic_same_view.png) | [不规则烟雾纹理](images/trail_material_final/smoke_enhanced_same_view.png) |
| 3D Cube | [原始漫反射](images/trail_material_final/cube_basic_same_view.png) | [银蓝高光与边缘提亮](images/trail_material_final/cube_enhanced_same_view.png) |

[Cube 暂停并旋转相机](images/trail_material_final/cube_enhanced_rotated.png)。Smoke 的 [暂停画面](images/trail_material_final/smoke_paused_after_wait.png) 与暂停前粒子区域逐像素相同；[恢复播放](images/trail_material_final/smoke_resumed.png) 后轨迹继续变化。关闭 **Auto Replay** 和 **Emit New Trail** 后可见 [自然消散](images/trail_material_final/smoke_dispersed.png)。

Smoke 仅在 Natural (Smoke) 的普通 Billboard 路径中启用多尺度连续噪声、低速 UV 翻滚、年龄明暗变化和背向前排序；时间仍来自固定步进模拟时钟，使用普通 Alpha 混合。Cube 沿用 B 的实例化网格和生命周期，在原有环境光、Lambert 漫反射之上加入 Blinn–Phong 镜面高光和适度 Fresnel；年龄只调节 RGB 亮度，原始 Alpha 淡出保留。`0` 强度保留此前 Basic 外观，Energy、Fire、Star & Glow、Hybrid 的预设渲染参数不变。
