# trail/textures

存放拖尾专用纹理。`white circle.png` 与 `yellow star.png` 由成员 B 的粒子演示提交纳入集成（Git 历史：`75718c9` 与 `55fbfd5`；`docs/logB/.README.md` 记载 `yellow star.png` 为“由他人提供”）。已检查两份 PNG 元数据：仅包含 HP sRGB ICC 配置、350 DPI 与 `Software=Celsys Studio Tool`，没有作者、来源或授权/许可字段；其原始作者与许可条款尚未确认。本仓库不推定或声明其许可，公开再分发前必须由提供者补充确认来源与授权。

- 该目录随 `resources/` 在 CMake 配置时整目录拷贝到构建输出目录，
  因此新增文件**不需要修改 CMakeLists**，但需要重新 configure 才会刷新拷贝。
