# trail/shaders

存放拖尾专用的 GLSL Shader（条带 / 粒子的顶点与片元着色器），由 C 在 effects 阶段添加。

- 加载路径为相对当前工作目录的 `resources/trail/shaders/xxx.vert`。
- 该目录随 `resources/` 在 CMake 配置时整目录拷贝到构建输出目录（`CMakeLists.txt:134`），
  因此新增文件**不需要修改 CMakeLists**，但需要重新 configure 才会刷新拷贝。
