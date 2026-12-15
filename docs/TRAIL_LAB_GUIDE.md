# Dandelion Trail Lab 使用与算法联调指南

> - 适用分支：`feature/render`
> - 最后更新：2026-12-15
> - 适用功能版本：`feature/render` 自 C 功能提交 `ccc2772` 起，包含 Trail Lab 与 Render/Simulate 页面分工。

本指南面向 RibbonTrail 和 ParticleTrail 的算法开发者。界面中的英文名称照程序原样书写。文中的“模块默认值”来自各模块的 `Config` 默认构造，“整合预设”则是 C 的演示配置，两者不要混用。

**版本边界：**本指南以 C 的上述功能提交及分支中已提交的 A/B 代码为准。B 另有未纳入本次发布的粒子输出修正（见第 6 节）；不要把该本地改动视为拉取 `feature/render` 后已有的行为。技术接口约定另见 [INTERFACE.md](INTERFACE.md)。

## 快速开始

1. **取得正确版本。**新克隆可用 `git clone --branch feature/render <仓库地址> dandelion`；已有仓库先妥善保存本地修改，再更新 `feature/render`。确认所用版本包含功能提交 `ccc2772`；界面中应出现 **Simulate → Trail Lab** 和 **Render → Trail Effects**。若仍见旧布局，应先更新到该提交或其后续版本。
2. **构建并启动。**在项目根目录按 [BUILDING.md](BUILDING.md) 准备依赖并配置 CMake，然后执行 `cmake --build build --config Release --parallel 8`；从 `build` 目录运行 `.\Release\dandelion.exe`，使资源路径正确。
3. **选择观察对象。**在 **Render → Trail Effects** 中选 **Ribbon Only**、**Particle Only** 或 **Combined**，并勾选对应的 Show 复选框；回 **Simulate** 观察画面。
4. **选择配置并运行。**在 **Simulate → Trail Lab** 中选 **Module Defaults** 看模块原始默认配置，或选 **Integrated Showcase** 看 C 的整合展示；点面板底部 **Apply & Restart**，再点 **Start**。
5. **比较参数。**展开 Trajectory/Ribbon/Particle Settings，一次改一项，每次点 **Apply & Restart** 清空旧拖尾并用新配置重跑。**Stop** 冻结，**Start** 继续；**Restart Trajectory** 用上次已应用的参数重播，**Reset** 还会复位原有 Scene 并停止运行。
6. **循环观察。**在 Trajectory Settings 勾选 **Auto Replay**，设置 **Cycle Duration (s)**；每轮到期自动清空上一轮 Ribbon 和 Particle。再次 Stop 会暂停循环。

## 1. 模块关系与首次运行

MotionEmitter 根据运动配置产生发射点位置；C 在每个 Trail 固定子步只向它取一次 `TrailUpdateContext`，再将同一份上下文交给 ParticleTrail 和 RibbonTrail。ParticleTrail 输出粒子实例，RibbonTrail 输出条带网格；PreviewRenderer 将两者交给 TrailRenderer 显示。A 负责 RibbonTrail，B 负责 MotionEmitter / ParticleTrail，C 负责调度、渲染和 GUI。这里的运动是预设参数驱动，**没有实现鼠标拖动发射轨迹**。

已构建的 Windows 版本可在项目根目录执行：

```powershell
cd build
.\Release\dandelion.exe
```

请从 `build` 目录启动，以便程序按预期找到资源；首次构建和依赖准备见 [BUILDING.md](BUILDING.md)。打开程序后，进入 **Simulate**，展开 **Trail Lab**，选择预设，点击 **Apply & Restart**，再点击 **Start**。若画面暂时没有条带，先确认发射已开启，并让运动源运行足够久以形成至少两个采样点。

## 2. GUI 的实际位置

### 2.1 Layout

显示场景层级；选中对象后可编辑材质及位移、缩放、旋转。它不是 Trail 参数入口。

### 2.2 Model

用于半边网格的局部操作与 Loop Subdivide、Simplify、Isotropic Remesh 等整体操作。没有可用半边网格时会提示无法操作。

### 2.3 Render

本页先是原有的 **Renderer** 选择（Rasterizer / Whitted-Style Ray-Tracer）、相应选项、背景色和 **Render to Image**；其后是可折叠的 **Trail Effects**，再往下是 Lights、Camera 等原有设置。当前 Render 页**没有独立的 Wireframe 开关**，不要把场景中的相机线框显示误当作 Trail 设置。

展开 **Trail Effects** 后，顺序为：

| 区域                         | 控件                                                                    | 用途                   |
| -------------------------- | --------------------------------------------------------------------- | -------------------- |
| Trail Display              | Display Mode：Ribbon Only / Particle Only / Combined                   | 决定画哪一种；隐藏的一种仍继续更新    |
| Trail Display              | Show Ribbon / Show Particles                                          | 分别控制最终是否绘制对应效果       |
| Trail Rendering Parameters | Ribbon Opacity、Ribbon Flow Speed、Particle Size Scale、Particle Opacity | 四项仅作用于绘制，拖动后无需 Apply |
| Trail Rendering Parameters | Reset Parameters                                                      | 只将上述四项恢复渲染默认值        |

最终绘制条件是 **Display Mode 允许该效果**且**对应 Show 复选框已勾选**；两者缺一不可。组合示例：

| Display Mode | Show Ribbon | Show Particles | 实际绘制 |
|---|---|---|---|
| Ribbon Only | 开 | 开 | 仅 Ribbon |
| Ribbon Only | 关 | 开 | 两者都不绘制 |
| Particle Only | 开 | 开 | 仅 Particle |
| Particle Only | 开 | 关 | 两者都不绘制 |
| Combined | 开 | 关 | 仅 Ribbon |
| Combined | 开 | 开 | 两者都绘制 |

隐藏只影响绘制，不停止算法更新。即使上述条件满足，数据还可能为空：Ribbon 少于两个中心线点时无网格，粒子在未发射或寿命结束后也可能为空；透明度设为 0 同样会看不到效果。

**Render 页不绘制也不推进 Trail**。它是控制入口，不是 Trail 的实时预览页。改完这些控件后回到 Simulate 看效果；切页不会重置 Trail 时间，也不会补算停留在 Render 页的时间。`Render to Image` 是原有图像渲染功能，不是 Trail 截图按钮。

### 2.4 Simulate

本页从上到下依次为原有 **Kinetic Solver**、**Simulation FPS**、碰撞 BVH 选项，**Simulation Control** 中的 **Start / Stop / Reset**，可折叠的 **Trail Lab**，最后是场景层级及适用时的物理属性。Simulation FPS 属于原有场景模拟设置，**不是 Trail 的 60 Hz 步长滑块**。

Trail Lab 展开后的实际顺序如下：

1. **Preset**：Module Defaults、Integrated Showcase、Custom。
2. **Emit New Trail**：立即控制是否继续生成新拖尾。
3. **Trajectory Settings**：Motion Mode、Start Position、Initial Velocity、Gravity、Auto Replay；启用 Auto Replay 后出现 Cycle Duration；最后是 Restart Trajectory。
4. **Ribbon Settings**：A 的 RibbonConfig 参数。
5. **Particle Settings**：B 的 ParticleConfig 参数。
6. **Apply & Restart**：在三个配置折叠区之外；即使 Particle Settings 折叠也能点击。

## 3. Preset 与应用规则

| Preset              | GUI 中载入的待应用配置                                                  | 适合什么情况                          |
| ------------------- | -------------------------------------------------------------- | ------------------------------- |
| Module Defaults     | 重新默认构造 `MotionConfig`、`RibbonConfig`、`ParticleConfig`；没有复制一套常量 | 看 A/B 模块自身的默认行为；模块默认构造值变更后会自然反映 |
| Integrated Showcase | 先取上述模块默认值，再覆盖下表中的演示参数                                          | 看已调好的整合展示；**不是** A/B 算法标准值或最优值  |
| Custom              | 保留当前 GUI 草稿，不自动恢复任何数值                                          | 手动组合参数                          |

Integrated Showcase 当前覆盖的值：

| 模块       | 覆盖项                                                                                                                                                                                                                                                                                                                                                       |
| -------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Motion   | Projectile；起点 `(0, 0, 0)`；初速度 `(2, 2.4, 0)`；重力 `(0, -3.2, 0)`                                                                                                                                                                                                                                                                                             |
| Ribbon   | Lifetime `1.5`、Max Samples `256`、Sample Distance `0.02`、Sample Angle `0.12`、Adaptive Sampling 开、Width Start/End `0.11/0`、Width Curve Sine、Width Power `1`、Camera Facing 开、Smoothing Subdivisions `3`、Arc Length UV 开、UV Repeat Length `0.4`、Fade In/Time `0.05/0.45`、Head Color `(0.35, 0.80, 1)`、Tail Color `(0.15, 0.25, 0.95)`、Algorithm Opacity `0.9` |
| Particle | Emit Rate `180`、Lifetime `1.3`、Initial Size `0.035`、End Scale `0.35`、Start Alpha `0.9`、Base Color `(0.35, 0.80, 1)`、Initial Speed `0`、Gravity `(0, -0.35, 0)`、Speed Spread `0.08`、Max Particles `1500`                                                                                                                                                    |

调整 Motion、Ribbon 或 Particle 的配置控件后，Preset 显示会变成 **Custom**，表示草稿不再等同于所选预设；这**不代表已应用**。重新选择 Module Defaults 或 Integrated Showcase 会覆盖三个模块的 GUI 草稿，再点击 **Apply & Restart** 才生效。直接选择 Custom 只保留当前草稿。`Emit New Trail`、`Auto Replay`、`Cycle Duration` 是即时控制，修改它们不会将 Preset 标为 Custom。四个 Render 滑块也即时生效，不走预设应用流程。

**Apply & Restart** 将三份草稿分别传给 MotionEmitter、RibbonTrail、ParticleTrail 的 `set_config()`，再重置运动源，清空旧条带和粒子，清零 Trail 固定步进时钟及循环进度。它不会重置整个 Scene，也不会改变原先的运行/暂停状态：运行中应用后从新配置继续运行，暂停中应用后保持暂停，需 Start 才能生成新轨迹。**Restart Trajectory** 只用“上次已应用”的配置执行相同的 Trail 清理和重启；尚未 Apply 的草稿不会被它采纳。由于 A/B 的 `set_config()` 本身不负责统一清理旧历史，这一步避免新旧配置数据混杂。

## 4. Trajectory Settings：运动源

MotionEmitter 默认是 Projectile，起点 `(0, 0, 0)`、初速度 `(1.5, 3, 0)`、重力 `(0, -9.8, 0)`。下表是 GUI 控件范围；它不是物理世界坐标的硬边界。以下配置修改后均需 **Apply & Restart**。

| GUI 控件           | 控件范围                        | 实际作用与调试方向                                      |
| ---------------- | --------------------------- | ---------------------------------------------- |
| Motion Mode      | Uniform Linear / Projectile | 前者加速度为零，保持匀速；后者每个固定子步按 Gravity 更新速度，再以新速度更新位置  |
| Start Position   | 各分量 `-20～20`                | 每轮运动起点；改变后重启可比较不同位置的轨迹                         |
| Initial Velocity | 各分量 `-20～20`                | 决定最初运动方向与速度；增大 X 可延长相同时间内的水平距离，增大 Y 可提高抛物线的上升段 |
| Gravity          | 各分量 `-30～30`                | 仅 Projectile 模式生效；负 Y 使轨迹向下弯，绝对值越大下坠越快         |

这里用的是逐步积分：`v ← v + a·dt`，`p ← p + v·dt`，并非直接按解析抛物线公式取点。想测试水平直线，可选 Uniform Linear，设置 `(2, 0, 0)` 等初速度；该模式忽略 Gravity。想比较抛物线高度，可固定 X 速度和重力，只改变 Y 初速度；想比较水平距离，可固定其他参数，只改变 X 初速度。MotionEmitter 的 Gravity 与 Particle Settings 的 Gravity 是两个不同量，前者改变**发射源轨迹**，后者改变**出生后粒子**的运动。

**Auto Replay** 立即开关，默认关闭；开启后 **Cycle Duration (s)** 可在 `0.1～30` 秒之间调节，初始值 `3` 秒。循环时长由 Trail 的固定子步累计，达到阈值后重置 MotionEmitter，清空 Ribbon/Particle 历史，不重置 Dandelion Scene；循环边界按 `1/60` 秒量化。Stop 会停止循环计时，Resume 从暂停处继续。每轮不会保留上一轮粒子。若只是想立刻重走已应用轨迹，点击 **Restart Trajectory**；若已改了待应用配置，点击 **Apply & Restart**。

## 5. Ribbon Settings：A 的条带算法

下表默认值来自 `RibbonConfig{}`，范围来自当前 GUI。**本节所有控件都先修改草稿，必须点击 Apply & Restart 才会用于算法。**宽度与距离使用场景坐标单位，颜色为归一化 RGB `0～1`。为便于比较，建议一次只改一个参数。

| GUI 参数                  | 模块默认值；GUI 范围                                         | 实际作用与调试建议                                                 |
| ----------------------- | ---------------------------------------------------- | --------------------------------------------------------- |
| Width Start             | `0.12`；`0～1`                                         | 新端（头部）的基础宽度；增大通常使头部更宽                                     |
| Width End               | `0`；`0～1`                                            | 旧端（尾部）的基础宽度；最终还会乘宽度曲线，非 Linear 曲线可把尾端进一步压到 0              |
| Lifetime (s)            | `1.5`；`0.1～10`                                       | 样本年龄达到此值后剔除；增大可延长可见历史                                     |
| Sample Distance         | `0.02`；`0.0001～0.5`                                  | 距离上一样本达到阈值时采样；过大容易显得折，过小会增密                               |
| Sample Angle (rad)      | `0.12`；`0.01～3.14`                                   | 仅 Adaptive Sampling 开启且尚未达到距离阈值时，若已有至少两个样本且新位移有效，转角达到此阈值才额外采样；减小可更早捕捉转弯 |
| Max Samples             | `256`；`2～1024`                                       | 限制保存的原始历史样本数，超限从最旧样本删起；不等于平滑后的顶点数                         |
| Smoothing Subdivisions  | `0`；`0～8`                                            | 大于 0 时对中心线做 Catmull–Rom 分段插值；增大可改善折角，也会增加网格点，**不会补加原始样本** |
| Adaptive Sampling       | 开；开/关                                                | 开启后同时考虑距离和转角；关闭后主要按距离判断                                   |
| Width Curve             | Linear；Linear / Sine / Ease In / Ease Out / Triangle | 在头尾基础宽度上再乘形状因子；Linear 不额外收缩，其他曲线使旧端不同程度收窄，可逐一对比           |
| Width Power             | `1`；`0.1～5`                                          | 对非负宽度曲线因子取幂，再乘头尾基础宽度；Linear 因子恒为 1，改此值不会改变宽度 |
| Camera Facing           | 开；开/关                                                | 开时用当前相机位置计算条带横向，适合检查镜头旋转；关时使用配置中的固定 `up` 方向               |
| Arc Length UV           | 关；开/关                                                | 关时沿整条中心线归一化分配 V；开时按累计弧长分配 V，便于纹理按实际距离重复                   |
| UV Repeat Length        | `0.4`；`0.05～5`                                       | 仅 Arc Length UV 开时参与 `累计弧长 / 该值`；减小会提高沿轨迹的纹理重复密度          |
| Fade In Time (s)        | `0`；`0～Lifetime`                                     | 新样本的 alpha 在这段时间由低渐入；0 表示不做渐入                             |
| Fade Time (s)           | `0.6`；`0～Lifetime`                                   | 样本临近寿命末段时的渐隐时间；增大使消失更缓                                    |
| Head Color / Tail Color | `(0.35, 0.80, 1)` / `(0.15, 0.25, 0.95)`；ColorEdit3  | 沿当前条带由尾到头插值 RGB；可用明显不同的颜色检查头尾方向                           |
| Algorithm Opacity       | `1`；`0～1`                                            | 在 A 输出网格的 alpha 中乘整体透明度；与 Render 页的 Ribbon Opacity 还会再相乘  |

条带必须积累至少两个中心线点才会形成可绘制网格。`Sample Angle` 是**弧度**，不是角度。A 输出的 UV 中，横向坐标跨条带宽度，纵向坐标沿轨迹；C 的渲染适配已调整与 Shader 的对应关系，因此不要为了修正纹理方向直接改 A 的几何数据。Stop 后转动相机时，dt=0 的刷新只重建朝向网格，不增加样本、不推进年龄。

宽度实际按 `基础宽度 × max(曲线因子, 0)^Width Power` 计算，基础宽度在 Width End（旧端）与 Width Start（新端）之间线性插值。Linear 因子恒为 1；Sine、Ease In、Ease Out、Triangle 的尾端因子为 0，因此这些模式下即使 Width End 非零，最旧端也会收至 0。Smoothing Subdivisions 是网格重建前对**原始历史样本的副本**做 Catmull–Rom 插值，插值点不进入原始样本队列。Arc Length UV 开启时沿轨迹坐标为 `累计中心线弧长 / UV Repeat Length`；关闭时为尾端 0 到头端 1 的归一化位置。

## 6. Particle Settings：B 的粒子算法

下表默认值来自 `ParticleConfig{}`，范围来自 GUI。**本节所有配置也必须 Apply & Restart**；应用时清空旧粒子和发射余量，避免出生配置与新配置混用。颜色为归一化 RGB `0～1`。

| GUI 参数            | 模块默认值；GUI 范围                | 实际作用与调试建议                                               |
| ----------------- | --------------------------- | ------------------------------------------------------- |
| Emit Rate (/s)    | `200`；`0～1000`              | 每秒目标出生数；算法按 `rate × 固定 dt` 累积小数并取整数发射，增大通常提高密度，0 停止新生   |
| Lifetime (s)      | `1.5`；`0.1～10`              | 每粒子出生时锁定的寿命；达到寿命后删除，增大可延长残留轨迹                           |
| Initial Size      | `0.05`；`0.001～0.5`          | 粒子出生尺寸；增大后新粒子更大，与 Render 页 Size Scale 不同                |
| End Scale         | `1`；`0～3`                   | 尺寸随归一化年龄从 `1` 线性走向该比例；小于 1 逐渐缩小，大于 1 逐渐放大               |
| Start Alpha       | `1`；`0～1`                   | 出生 alpha，之后随年龄按 `1 − age/lifetime` 淡出                   |
| Base Color        | `(1, 1, 1)`；ColorEdit3      | 粒子出生时的 RGB；改成与 Ribbon 明显不同的颜色便于区分两种输出                   |
| Initial Speed     | `0`；`0～20`                  | 粒子自身出生速度的模，不是 MotionEmitter 的初速度；0 时仍可被 Speed Spread 扰动 |
| Initial Direction | `(0, 1, 0)`；各分量 `-1～1`      | 出生速度的方向，配置时算法会归一化；配合 Initial Speed 测试粒子向上/侧向散射          |
| Gravity           | `(0, -9.8, 0)`；各分量 `-30～30` | 每个子步改变已有粒子的速度，随后改变位置；负 Y 使粒子下坠，与发射源 Gravity 独立          |
| Speed Spread      | `0`；`0～5`                   | 在出生速度各分量加入随机扰动；增大使粒子更分散，便于检验随机扩散                        |
| Max Particles     | `2000`；`1～10000`            | 同时存活数量上限；达到上限时新粒子受限，别仅凭设定 Emit Rate 推断画面密度              |

**粒子出生点**使用当前发射点位置，但**粒子出生速度不会继承发射源速度**：它由 `Initial Direction × Initial Speed` 加上随机 Speed Spread 得到。出生后按自身 Gravity 更新。发射还有模块内部的单次出生上限；当 Emit Rate 很高或 Max Particles 已满时，实际出生量可能低于目标值。出生时保存寿命、初始尺寸及颜色/初始 alpha；粒子重力仍读取当前配置。**本次发布的 `feature/render`** 在输出重建时仍从当前配置读取 `size0` 和 `start_alpha`，所以不能把“已出生粒子的尺寸与透明度不受配置变更影响”当作本次发布版本的保证。B 的**本地未提交修正**改为在输出尺寸和 alpha 中使用出生值；End Scale 仍读取当前配置。Trail Lab 的 Apply & Restart 本来就会清空旧粒子，因此常规 GUI 调试不会混合两代参数；上述差异主要影响直接调用 B 的 `set_config()` 而不清空旧粒子的情形。

关闭 **Emit New Trail** 后不再产生新粒子，也不再新增 Ribbon 样本；MotionEmitter 仍沿轨迹移动，已有粒子继续运动、淡出并到期删除，已有条带样本也继续老化并消失。这与 **Stop** 的冻结行为不同。

## 7. Rendering Parameters：C 的绘制控制

在 **Render → Trail Effects → Trail Rendering Parameters** 中拖动下列控件可即时生效，**不需要 Apply & Restart**，也不会修改 A 的 RibbonMeshData 或 B 的 ParticleInstanceData。

| GUI 参数              | 默认值；GUI 范围   | 绘制效果                                                            |
| ------------------- | ------------ | --------------------------------------------------------------- |
| Ribbon Opacity      | `1`；`0～1`    | 再乘到条带顶点 alpha；为 0 时条带不可见，且会与 Algorithm Opacity、渐隐、纹理 alpha 共同作用 |
| Ribbon Flow Speed   | `0.15`；`0～1` | 用 `Trail 模拟时间 × Flow Speed` 计算纹理滚动偏移；为 0 时纹理静止                  |
| Particle Size Scale | `1`；`0.1～3`  | 生成 Billboard 时乘实例尺寸；例如 2 倍只改变画出来的大小                             |
| Particle Opacity    | `1`；`0～1`    | 再乘粒子 alpha；为 0 时粒子不可见，不改变 B 的寿命或出生率                             |

**Reset Parameters** 只将这四个渲染值恢复默认，不改 Preset、算法配置、显示模式、运行状态或 Trail 时间。若要比较几何算法，先把四项恢复默认，避免把渲染透明度/缩放误诊为 A/B 算法问题。RibbonConfig 的 **Algorithm Opacity** 属于待应用的 A 配置，Render 页的 **Ribbon Opacity** 属于即时绘制乘数。

## 8. 推荐调试流程

### 8.1 A：RibbonTrail 独立调试

1. 打开程序，在 **Simulate → Trail Lab** 选择 **Module Defaults**，确保 **Emit New Trail** 已勾选。
2. 到 **Render → Trail Effects** 选 **Ribbon Only**，勾选 Show Ribbon；可先点 Reset Parameters 排除渲染滑块影响。
3. 回 **Simulate** 点 **Apply & Restart**，再点 **Start**。观察成形、转弯、宽度、消失与相机转动时的朝向。
4. 先只改 Width Start/End，点击 Apply & Restart 对比；再分别改 Sample Distance、Adaptive Sampling/Sample Angle、Smoothing Subdivisions。每次记录数值和截图。
5. 最后比较 Width Curve / Width Power、Arc Length UV / UV Repeat Length、Fade、颜色。相机朝向测试可先 Stop，再旋转相机，看已有 Ribbon 是否重新朝向镜头且没有新增样本。

| 观察到的现象     | 优先检查                                                                                     |
| ---------- | ---------------------------------------------------------------------------------------- |
| 明显折角       | 降低 Sample Distance；转弯处开启 Adaptive Sampling 并适当降低 Sample Angle；再比较 Smoothing Subdivisions |
| 宽度或末端收缩异常  | 先核对 Width Start/End，再比较 Width Curve 和 Width Power；非 Linear 曲线本身会压窄旧端                     |
| 纹理疏密不均     | 比较 Arc Length UV 开/关；开启时调整 UV Repeat Length，不要把 Flow Speed 当成几何修正                        |
| 转相机后朝向异常   | 核对 Camera Facing 是否开启；在 Stop 状态观察 dt=0 网格刷新                                              |
| 看不到 Ribbon | 检查 Ribbon Only、Show Ribbon、Emit New Trail、Opacity，以及是否已有两个以上样本                           |

### 8.2 B：ParticleTrail 独立调试

1. 选 **Module Defaults**；在 Render 页选 **Particle Only** 并勾选 Show Particles，恢复渲染默认值。
2. 回 Simulate 点 **Apply & Restart**、**Start**。先观察默认粒子的出生、运动、淡出与消亡。
3. 每次只改一个变量并重新 Apply：先比 Emit Rate，再比 Lifetime、Initial Size、End Scale/Start Alpha。
4. 固定运动源参数，分别比较粒子 Initial Speed / Initial Direction、Speed Spread、Particle Gravity；不要把粒子下坠误认为发射源轨迹变化。
5. 运行时关闭 Emit New Trail，确认不再出生新粒子，而旧粒子仍继续运动、淡出、消亡；再打开以恢复发射。

Emit Rate 是目标出生频率，Max Particles 与单次出生上限会限制实际数量；看密度时请同时记下两者。若需比较纯算法尺寸，保持 Render 页 Particle Size Scale 为 1。

### 8.3 A/B Combined 联调

先分别完成上面两种独立检查，再在 Render 页选 **Combined** 且勾选 Show Ribbon / Show Particles。回 Simulate 选合适的 Motion Mode，点击 Apply & Restart、Start，观察两者是否从同一发射点出发。固定轨迹后逐项调整粒子 Gravity / Initial Speed / Speed Spread，判断粒子偏离 Ribbon 是配置所致还是输出异常；再对比 Ribbon Lifetime 与 Particle Lifetime，检查消失节奏。可选 Integrated Showcase 作为视觉参考，但做算法结论时应记录完整配置和预设名称。

### 8.4 可复现案例一：直线拖尾测试

这是检查 Ribbon 连续性、宽度变化及粒子发射密度的**测试配置**，不是最佳视觉参数。步骤如下：

1. 在 Simulate → Trail Lab 选 **Module Defaults**，然后设 Motion Mode 为 **Uniform Linear**、Start Position 为 `(0, 0, 0)`、Initial Velocity 为 `(2, 0, 0)`。Motion Gravity 可保持模块默认 `(0, -9.8, 0)`，因为直线模式不使用它。
2. Ribbon 保持模块默认：Sample Distance `0.02`、Smoothing Subdivisions `0`、Width Start/End `0.12/0`、Lifetime `1.5`。Particle 设 Emit Rate `200`、Lifetime `1.5`、Initial Size `0.05`、Initial Speed `0`、Speed Spread `0`、Gravity `(0, 0, 0)`。其余 Particle 参数保持 Module Defaults。
3. 关闭 Auto Replay，勾选 Emit New Trail。到 Render → Trail Effects 选 **Combined**，勾选 Show Ribbon/Show Particles，点 **Reset Parameters**；回 Simulate 点 **Apply & Restart**、**Start**。
4. 理论预期：发射点沿 X 匀速前进，Ribbon 在积累至少两个样本后形成直线条带；粒子出生后没有自身速度和重力，停留在各自出生位置，沿该路径形成点列。视觉结果尚未经本次 GUI 实测。
5. 对比实验：将 Ribbon Width Start 改为 `0.24`，Apply 后看条带变宽；恢复 `0.12`，改 Smoothing Subdivisions 为 `3`，比较网格细分但不要预期原始采样数改变；再将 Emit Rate 从 `200` 改为 `100`，Apply 后比较粒子密度。每次只改一项并记录结果。

### 8.5 可复现案例二：抛物线整合测试

此案例直接使用 **Integrated Showcase**，也是推荐测试案例而非算法最优配置。

1. Simulate → Trail Lab 选 **Integrated Showcase**，保持 Motion Mode 为 Projectile、Auto Replay 关闭、Emit New Trail 开启；Render → Trail Effects 选 **Combined** 并勾选两个 Show 复选框，四个渲染参数恢复默认。
2. 回 Simulate 点 **Apply & Restart**、**Start**。观察发射点由 `(0, 0, 0)` 以初速度 `(2, 2.4, 0)`、加速度 `(0, -3.2, 0)` 形成的离散积分轨迹；同时比较 Ribbon 与 Particle 的头尾、颜色、消失时间。预期会看到弯曲的条带及围绕其出生路径的粒子，但视觉效果尚未经本次 GUI 实测。
3. 粒子可能偏离 Ribbon：它们虽然在发射点出生，但不继承 MotionEmitter 速度；Showcase 的 Particle Gravity 为 `(0, -0.35, 0)`、Initial Speed 为 `0`、Speed Spread 为 `0.08`，所以出生后会各自下落并随机扩散。先把 Particle Gravity 改为 `(0, 0, 0)` 并 Apply，比对下坠变化；再单独将 Speed Spread 改为 `0` 并 Apply，比对扩散变化；最后只改变 Initial Speed（例如 `1`）并 Apply，观察 Initial Direction 对偏离方向的影响。

## 9. Start、Stop、Reset 与 Trail 时间

| 操作                                   | 实际行为                                                                                            |
| ------------------------------------ | ----------------------------------------------------------------------------------------------- |
| Start                                | 原有 Scene 进入运行状态；Trail 固定步进随之推进，运动源、Ribbon、Particle 和纹理滚动开始/继续                                   |
| Stop                                 | Scene 停止运行；Trail 不做新子步，不累计暂停时长，运动/寿命/纹理流动冻结；画面仍可显示                                              |
| Resume（再次 Start）                     | 从上次 Trail 状态继续，保留固定步进的不足一步余量，不补算暂停期间的墙上时间                                                       |
| Reset                                | 原有 Scene 复位；Trail 同时重置 MotionEmitter、清空 A/B 历史、清零固定步进余量与模拟时间；原有 Scene 的 Reset 会停止运行，因此要再次 Start |
| Apply & Restart / Restart Trajectory | 只重新开始 Trail，不重置 Scene，也不改变当前 Start/Stop 状态；前者应用 GUI 草稿，后者沿用上次已应用配置                              |

Trail 使用 C 自己的 `TrailFixedStepClock`，由渲染帧的 DeltaTime 提供输入，**每个实际 Trail 子步固定为 `1/60` 秒**；同一个子步的上下文同时驱动 A/B，Shader 的纹理滚动用该时钟累计的 Trail 模拟时间。它**不是 Dandelion 原生物理模拟时间**，也不随 Simulate 页的 Simulation FPS 滑块变化。单帧输入最多取 `0.25` 秒、最多执行 8 个 Trail 子步，多余完整积压会丢弃，因此长卡顿后 Trail 时间可能少于实际墙上时间。只有在 Simulate 页才更新、绘制 Trail；切换到其他页不会推进 Trail，也不会在返回时补算离开期间的完整时间。暂停时仍可通过 dt=0 重建 camera-facing Ribbon 网格，转动相机不推进 A/B 生命周期或 Shader 时间。Auto Replay 也由这些固定子步计时，不另设墙上时钟。

### 当前版本的已知限制

- MotionEmitter 有拖动相关接口，但当前 GUI 没有接入鼠标拖动发射源；只能通过 Trajectory Settings 设置轨迹。
- Render 页只提供 Trail 显示与绘制参数，不能实时预览 Trail；需回 Simulate 观察。
- Motion/Ribbon/Particle 算法配置先改 GUI 草稿，必须点击 Apply & Restart 才生效；四个渲染滑块例外。
- Auto Replay 到期清空上一轮 Ribbon 和 Particle，不能同时保留多轮历史；它重置运动源及循环进度，**不重置全局 Trail 模拟时间**。
- Module Defaults 取 A/B/Motion 各自 Config 默认值；Integrated Showcase 是 C 的演示组合，不能代替模块默认值。功能版本要求见文首。

## 10. 常见问题

| 问题                                            | 排查与解释                                                                                |
| --------------------------------------------- | ------------------------------------------------------------------------------------ |
| 改了数字，Preset 为何变 Custom？                       | Motion/Ribbon/Particle 草稿已经不同于预设；显示 Custom 不表示已应用。重新选择预设会重载三份草稿。                     |
| 改参数后为什么看不到变化？                                 | 算法配置需要 Apply & Restart；Restart Trajectory 只用上次已应用的配置。渲染四项则即时生效，但要回 Simulate 看 Trail。 |
| 为什么要 Apply & Restart？                         | 它把草稿传入三个算法模块并清除旧样本/粒子及步进时间，避免不同配置的历史混在一起。                                            |
| Ribbon Only 看不到粒子 / Particle Only 看不到 Ribbon？ | Display Mode 只选择绘制对象；隐藏的一侧仍照常更新。也检查 Show Ribbon / Show Particles 复选框。                |
| 关闭 Emit New Trail 后没有新粒子？                     | 这是预期行为；旧粒子仍继续老化并消亡。Stop 才会冻结。                                                        |
| 粒子为何偏离 Ribbon？                                | Ribbon 沿发射源历史生成，粒子出生后按自己的初速度、随机扰动和重力运动，且不继承发射源速度；优先比较这三项。                            |
| Stop 后效果为何冻结？                                 | 固定时钟停止子步，粒子寿命、Ribbon 年龄、纹理滚动都不推进；相机朝向网格仍可刷新。                                         |
| Reset 后为何要再 Start？                            | 原有 Scene 的 Reset 会停止运行，Trail 也清空；重新开始需点击 Start。                                      |
| 在 Render 调整后为何要回 Simulate 看预览？                | 当前 Trail 只在 Simulate 页更新和绘制；Render 页提供控件和原有图像渲染，不提供实时 Trail 预览。                      |
| Auto Replay 为何似乎没有重置纹理？                       | 每轮只重置运动源和 A/B 历史；全局 Trail 模拟时间没有在每个循环边界归零，纹理流动时间连续。                                  |

## 11. 实验记录与问题反馈

在改算法前先记录预设、具体参数、运行状态和现象；复现问题时从同一预设、同一起点、同一显示模式开始。可直接复制下面的模板给协作者：

| 项目           | 记录内容                                                                                  |
| ------------ | ------------------------------------------------------------------------------------- |
| 测试模块与代码版本    | Ribbon / Particle / Combined；当前分支、提交或构建日期                                             |
| Preset 与应用状态 | Module Defaults / Integrated Showcase / Custom；是否已点 Apply & Restart                   |
| 轨迹与循环        | Motion Mode、Start Position、Initial Velocity、Motion Gravity、Auto Replay、Cycle Duration |
| 算法改动参数       | Ribbon/Particle 参数名、修改前后数值；Emit New Trail 状态                                          |
| 显示与渲染        | Display Mode、Show 复选框、四个 Render 滑块值                                                   |
| 操作步骤         | Start / Stop / Reset、切页、相机移动及重现顺序                                                     |
| 预期表现         | 希望看到的几何或运动变化                                                                          |
| 实际表现         | 何时出现、是否稳定重现、持续多久                                                                      |
| 图像证据         | 同视角截图或短视频及时间点                                                                         |
| 初步判断         | 算法 / 参数 / 渲染 / 尚不确定；给出判断依据                                                            |

当前 `docs` 中没有可复用的 Trail Lab GUI 截图。正式共享时建议将**实际运行程序**截取的图片统一放到 `docs/images/trail_lab/`，建议文件名依次为 `overview.png`、`simulate.png`、`render.png`、`trajectory_settings.png`、`ribbon_settings.png`、`particle_settings.png`、`ribbon_only.png`、`particle_only.png`、`combined.png`。后三张尽量使用同视角、同配置；截图尚不存在，本文暂不插入图片链接。
