# gui — 拖尾控制面板（C 负责）

## C 负责什么
- Trail Effects 控制面板：参数调节（寿命、顶点上限、条带宽度、发射开关等）。
- 把面板参数传递给拖尾系统（共享参数结构，后续阶段在 common 或 effects 中定义）。

## 接入位置
- 在 `Controller::render()` 中，`toolbar->render(*scene)` 之后、
  `ImGui::Render()`（`src/ui/controller.cpp:243-244`）之前插入独立面板，
  遵循 `ImGui::Begin(...) / 控件 / ImGui::End()` 模式。

## 说明
- GUI 不直接修改 A / B 的内部实现，只读写共享参数。
- 复杂面板与美化属于后续阶段。

## 由 C 创建的文件（计划，待 C 补充）
- `trail_panel.hpp` / `trail_panel.cpp`
