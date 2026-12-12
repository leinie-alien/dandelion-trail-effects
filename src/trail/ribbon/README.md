# ribbon — 条带拖尾（A 负责）

## A 负责什么
- Ribbon Trail 条带拖尾的几何算法。
- 轨迹采样：把发射点的逐帧位置转化为条带样本序列。
- 条带截面与动态网格生成。
- 生命周期管理：样本追加、按年龄剔除、顶点数上限。
- 几何算法优化。

## 类接口（由 A 实现，签名以此为约定）

```cpp
// src/trail/ribbon/ribbon_trail.hpp
#pragma once
#include "../common/trail_update_context.hpp"
#include "../common/ribbon_mesh_data.hpp"

class RibbonTrail
{
public:
    RibbonTrail();                      // 条带配置（寿命、宽度、顶点上限等）由 A 在构造或内部定义
    void update(const TrailUpdateContext& context);   // 每帧推进
    const RibbonMeshData& get_mesh_data() const;      // 返回当前帧网格（供 C 渲染）
    void clear();                                      // 清空全部状态（样本历史 + 网格）
};
```

### 每个函数的分工

| 函数 | 职责 | 输入 | 输出 |
|---|---|---|---|
| `update` | 采样新点、推进样本年龄、剔除过期样本、重建网格 | `TrailUpdateContext`（`dt` 秒、`emitter_position` 世界坐标、`camera_position`、`emitting`） | 更新内部 `RibbonMeshData` |
| `get_mesh_data` | 暴露当前帧网格 | — | `const RibbonMeshData&`（下次 `update`/`clear` 前有效） |
| `clear` | 重置所有状态 | — | 网格变为空 |

### 内部应维护的数据（A 自定实现，不必暴露）
- 样本历史：每个样本的位置 + 出生时间/年龄（用于生命周期与淡出）。
- 当前网格：一个 `RibbonMeshData` 成员，`update` 后填充，`get_mesh_data` 返回它。
- 条带配置：寿命、宽度、顶点上限、采样间隔等。

### 每帧如何调用
```cpp
ribbon.update(ctx);                                   // 先更新
const RibbonMeshData& mesh = ribbon.get_mesh_data();  // 再取网格
trail_renderer.render_ribbon(mesh, view_projection);  // 交给 C 渲染
```

### emitting = false 时的行为
- **停止采样新点**，但已有样本**继续按 `dt` 衰减/淡出**，不清空已有轨迹。
- 当所有样本寿命耗尽后，网格自然变空。

### 生命周期与淡出
- 每个样本的年龄由 A 内部用 `dt` 累加。
- 用年龄控制 `colors` 的 A 通道做透明度渐隐（如 `alpha = 1 - age/lifetime`，可自定义）。
- 寿命到期的样本从历史中剔除，并同步重建 `indices`。

### 空网格处理
- 当历史为空（或不足以形成三角形）时，让 `RibbonMeshData` 各数组为空即可。
- **C 的 `render_ribbon` 必须能处理空数据**（直接跳过绘制）。

### 如何向 C 提供最终网格
- 每帧 `update` 后调用 `get_mesh_data()`，把得到的 `const RibbonMeshData&` 交给 C。
- C 只读取该结构，不访问 A 的内部状态。

## 数据约定（详见 `docs/INTERFACE.md`）
- `positions` / `uvs` / `colors` 三个数组长度必须一致。
- `indices` 每个值 < 顶点数，且 `indices.size()` 是 3 的倍数。
- 坐标一律世界坐标系。

## 由 A 创建的文件
- `src/trail/ribbon/ribbon_trail.hpp`
- `src/trail/ribbon/ribbon_trail.cpp`
- 其他算法与优化文件（由 A 自定）

> 最小可运行示例见 `docs/INTERFACE.md` §"最小使用示例（A）"。
