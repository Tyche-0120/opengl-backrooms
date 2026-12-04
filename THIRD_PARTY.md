# 第三方代码来源

本项目的运行依赖均来自课程提供的本地环境包，未引入游戏引擎、渲染框架或模型加载库。

| 组件 | 版本与来源 | 许可说明 |
| --- | --- | --- |
| GLFW | 3.4，教师提供的 glfw-3.4.zip | 保留 third_party/glfw/LICENSE.md 及源文件版权注释 |
| GLM | 0.9.8.5，教师提供的 glm-0.9.8.5.zip | 保留 third_party/glm/copying.txt |
| GLAD | 教师提供的 glad.zip；生成器 0.1.36，OpenGL 3.3 Core | 保留生成头注释及 KHR 头文件中的版权和许可说明 |

GLFW 仅包含构建本应用所需的源码、头文件、CMake 文件和 MinGW 兼容头；GLM 仅包含头文件和许可。课程原始 main.cpp 作为窗口初始化参考，本项目重新实现了场景和交互代码。

Pillow 与 ReportLab 只用于将截图转换为 PNG 及生成说明文档，不链接到 C++ 程序，也不参与运行时渲染。
