# trail/textures

存放拖尾专用的纹理（如条带渐隐梯度、粒子贴图），由 C 在 effects 阶段添加。

- 该目录随 `resources/` 在 CMake 配置时整目录拷贝到构建输出目录（`CMakeLists.txt:134`），
  因此新增文件**不需要修改 CMakeLists**，但需要重新 configure 才会刷新拷贝。
