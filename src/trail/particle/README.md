# particle — 粒子拖尾（B 负责）

## B 负责什么
- Particle Trail 粒子拖尾的生成与更新。
- 粒子生命周期：出生、更新、消亡。
- 粒子行为：位置演化、大小、颜色、归一化年龄。

## 类接口（由 B 实现，签名以此为约定）

```cpp
// src/trail/particle/particle_trail.hpp
#pragma once
#include <vector>
#include "../common/trail_update_context.hpp"
#include "../common/particle_instance_data.hpp"

class ParticleTrail
{
public:
    ParticleTrail();                              // 粒子配置（发射速率、寿命、数量上限等）由 B 内部定义
    void update(const TrailUpdateContext& context);                       // 每帧推进
    const std::vector<ParticleInstanceData>& get_particles() const;      // 返回当前存活粒子
    void clear();                                                          // 清空所有粒子
};
```

### 每个函数的分工

| 函数 | 职责 | 输入 | 输出 |
|---|---|---|---|
| `update` | 生成新粒子、更新存活粒子、移除死亡粒子 | `TrailUpdateContext`（`dt` 秒、`emitter_position` 世界坐标、`camera_position`、`emitting`） | 更新内部存活粒子数组 |
| `get_particles` | 暴露当前存活粒子 | — | `const std::vector<ParticleInstanceData>&`（下次 `update`/`clear` 前有效） |
| `clear` | 清空所有粒子 | — | 粒子数组变为空 |

### 粒子生成、更新、运动、生命周期
- **生成**：`emitting == true` 时按 B 内部发射速率从 `emitter_position` 生成新粒子。
- **更新**：每个存活粒子按 B 内部物理（速度/受力/自定义运动）推进位置；`dt` 累加内部年龄。
- **生命周期**：`normalized_age` 由 B 维护（0 = 刚生成 → 1 = 寿命结束），并可用它驱动颜色/大小变化。
- **死亡粒子删除**：`normalized_age >= 1`（或内部寿命耗尽）的粒子在 `update` 结束时从数组移除。

### emitting = false 时的行为
- **停止生成新粒子**，但已有存活粒子**继续更新与衰老**，直到全部消亡。

### 如何向 C 提供当前存活粒子
- 每帧 `update` 后调用 `get_particles()`，把得到的 `const std::vector<ParticleInstanceData>&` 交给 C。
- **B 内部粒子容器（位置/速度/内部年龄/寿命等）为私有状态，不允许 C 直接访问。**

### 空数据支持
- 当没有存活粒子时，`get_particles()` 返回空数组即可。**C 的 `render_particles` 必须能处理空数据。**

## 数据约定（详见 `docs/INTERFACE.md`）
- `color` 各通道取值 [0, 1]，A 通道用于透明度渐隐。
- `normalized_age`：0 = 刚生成，1 = 寿命结束（B 移除）。
- `size` 为粒子在世界空间中的边长（Billboard 四边形边长）。
- 坐标一律世界坐标系。

## 由 B 创建的文件
- `src/trail/particle/particle_trail.hpp`
- `src/trail/particle/particle_trail.cpp`
- 其他粒子行为算法文件（由 B 自定）

> 最小可运行示例见 `docs/INTERFACE.md` §"最小使用示例（B）"。
