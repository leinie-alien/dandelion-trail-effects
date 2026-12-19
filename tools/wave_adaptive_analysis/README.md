# Wave 曲率自适应采样离线辅助分析

本目录保存 `docs/images/ribbon_showcase/wave_adaptive_off.png` / `wave_adaptive_on.png`
对照实验使用的离线辅助程序，用于复现实验中的几何统计、高低曲率区采样密度与解析误差。
它直接使用仓库内的 `src/trail/ribbon/ribbon_trail.cpp`（`RibbonTrail`）和 `RibbonConfig`，
只进行 CPU 几何采样，不依赖 OpenGL 或 GUI，不修改任何主程序代码。

## 实验参数

与 GUI 对照实验一致：

| 项目 | 值 |
| --- | --- |
| 轨迹 | Wave：`p(t) = start + (span·sin(ωt), amplitude·sin(2ωt), depth·(cos(ωt) − 1))` |
| Wave 参数 | `start = (0, 0.25, 0)`，`span = 1.25`，`amplitude = 0.55`，`depth = 0.35`，`ω = 1.5 rad/s` |
| 固定步长 | `dt = 1/60 s`（与 `TrailFixedStepClock::fixed_dt` 一致） |
| 模拟步数 | 230、231、232 步（终止时刻约 `3.833 / 3.850 / 3.867 s`；三者的实际样本集合与网格相同） |
| 唯一变量 | `adaptive_sampling = false`（OFF）与 `true`（ON） |
| 相同设置 | `lifetime = 3.9 s`，`max_samples = 512`，`sample_distance = 0.10`，`sample_angle = 0.05`，`smoothing_subdivisions = 0`，`camera_facing = false`，`up = (0, 1, 0)`；其余宽度/颜色/UV/淡出字段沿用 Silk Ribbon 最终预设，仅用于满足 `RibbonConfig` 且不影响采样 |
| 发射设置 | 从第 1 步开始每步 `emitting = true`，`camera_position = (0, 4, 6)` |

GUI 对照条件为 Silk Ribbon + Wave 轨迹、Sample Distance = 0.10、Sample Angle = 0.05、
Smoothing = 0、Lifetime = 3.9 s、Auto Replay 关闭并暂停、开启 Show Sample Points，
仅切换 Adaptive Sampling。230–232 步对应 GUI 截图中的真实面板统计
（OFF：Raw Samples 58 / Centerline Points 58 / Vertices 116 / Triangles 114；
ON：Raw Samples 150 / Centerline Points 150 / Vertices 300 / Triangles 298）。

## 构建与运行

从仓库根目录执行（构建目录位于已被 `.gitignore` 忽略的 `build/` 下，不提交编译产物）。
Windows + Visual Studio 2022 x64 示例：

```powershell
cmake -S tools/wave_adaptive_analysis -B build/wave_adaptive_analysis -G "Visual Studio 17 2022" -A x64
cmake --build build/wave_adaptive_analysis --config Release --parallel
.\build\wave_adaptive_analysis\Release\wave_analysis.exe
```

在 Git Bash 中：

```bash
cmake -S tools/wave_adaptive_analysis -B build/wave_adaptive_analysis -G "Visual Studio 17 2022" -A x64
cmake --build build/wave_adaptive_analysis --config Release --parallel
./build/wave_adaptive_analysis/Release/wave_analysis.exe
```

程序仅使用 C++20 标准库与仓库内的 Eigen / `RibbonTrail`，输出是确定性的；
`expected_output.txt` 保存了上述命令的完整实际输出，可用以下命令逐行核对：

```powershell
Compare-Object (Get-Content tools\wave_adaptive_analysis\expected_output.txt) `
               (& .\build\wave_adaptive_analysis\Release\wave_analysis.exe)
```

Git Bash / WSL 下可忽略 Windows 输出的 CRLF 与仓库 LF 的换行差异：

```bash
diff <(tr -d '\r' < tools/wave_adaptive_analysis/expected_output.txt) \
     <(./build/wave_adaptive_analysis/Release/wave_analysis.exe | tr -d '\r')
```

## 误差与密度计算方法

1. **原始样本时间定位**：`RibbonTrail::debug_raw_samples()` 返回真实历史样本位置；
   程序将每个样本与解析 Wave 在 `k·dt`（`k = 1..steps`）的发射点位置比较，取最近者作为该样本的采样步 `k`。
2. **采样密度 / 平均间距**：对相邻样本对计算世界空间弦长 `‖p[i+1] − p[i]‖`；
   以相邻样本步数中点时刻 `t_mid = 0.5·(k[i] + k[i+1])·dt` 处的解析曲率
   `κ(t) = |p'(t) × p''(t)| / |p'(t)|³` 分区：
   - 低曲率区：`κ < 0.5`
   - 高曲率区：`κ > 2.0`

   分别统计分区内的平均弦长 `mean chord` 与密度 `density = 1 / mean chord`（样本/世界单位）。
3. **采样折线相对解析 Wave 的误差**：
   - 以 `dt / 20` 为步长，对采样覆盖的时间区间 `[首样本时间, 末样本时间]` 上的解析 Wave 曲线取参考点
     （每个固定步 20 个参考点）；
   - 对每个参考点，计算其到采样折线（`debug_raw_samples()` 顺序连接，Smoothing = 0）
     所有线段的最近欧氏距离（点到线段投影，参数夹到 `[0, 1]`）；
   - 输出全部参考点及低/高曲率区的平均误差（mean）与最大误差（max）。
4. 该分析只衡量高曲率处的几何拟合误差与样本开销，不是运行时性能基准，也不能由样本数增加推断性能提升。

## 实际输出结果（摘要）

完整逐行输出见 `expected_output.txt`（230、231、232 步结果相同）：

| 状态 | Raw Samples | Centerline Points | Vertices | Triangles |
| --- | ---: | ---: | ---: | ---: |
| Adaptive OFF | 58 | 58 | 116 | 114 |
| Adaptive ON | 150 | 150 | 300 | 298 |

- 低曲率区（`κ < 0.5`）：OFF 与 ON 平均间距均为 `0.1189`（密度约 `8.41` 样本/单位），14 个采样段。
- 高曲率区（`κ > 2.0`）：OFF 平均间距 `0.1135`（密度约 `8.81` 样本/单位，16 段）；
  ON 平均间距 `0.0232`（密度约 `43.17` 样本/单位，72 段），密度约为 OFF 的 4.9 倍。
- 对解析 Wave 的采样折线误差：
  - 总体：OFF mean `0.001650` / max `0.004584`；ON mean `0.000249` / max `0.001086`。
  - 低曲率区：OFF 与 ON 均为 mean `0.000297` / max `0.000724`（不变）。
  - 高曲率区：OFF mean `0.002862` / max `0.004584`；ON mean `0.000134` / max `0.000639`
    （平均误差约为 OFF 的 4.7%）。
- 代价：ON 的样本数、顶点数、三角形数约为 OFF 的 2.6 倍。
