# 静默层 The Quiet Level

使用 C++17、OpenGL 3.3 Core、GLAD、GLFW 和 GLM 完成的第一人称低恐后室。场景和材质均由程序生成，不读取外部图片、模型、贴图或音频。

![暖色走廊与分支](docs/screenshots/02_turns.png)

## 开始运行

Windows 用户可解压 `output/QuietLevel-Windows.zip`，双击其中的 `run.bat`。可执行文件和 `shaders` 文件夹必须保持相邻。需要显卡驱动支持 OpenGL 3.3；无需安装游戏引擎或额外资源包。

源码目录下的 `run.bat` 会优先运行已编译版本；没有可执行文件时尝试调用 MinGW 构建。最终交付的可执行文件也位于 `build/QuietLevel.exe`。

## 从源码构建

第三方源码已随项目提供，无需联网下载。已在本机使用 MinGW-w64 GCC 8.1.0 成功构建。

```powershell
# g++ 在 PATH 中时
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
# 本机编译器的显式路径
powershell -ExecutionPolicy Bypass -File scripts/build.ps1 -Compiler D:/mingw64/bin/g++.exe
./build/QuietLevel.exe
```

也提供 CMake 工程，便于在 Visual Studio 中打开项目目录。CMake 路线未在本次环境中实际构建；本次验证使用上述 MinGW 脚本。

```powershell
cmake -S . -B build-cmake -G "Visual Studio 17 2022" -A x64
cmake --build build-cmake --config Release
./build-cmake/Release/QuietLevel.exe
```

## 操作

| 操作 | 按键 |
| --- | --- |
| 前后左右移动 | WASD |
| 环顾 | 鼠标 |
| 加快行走 | 左 Shift |
| 调整视野角 | 滚轮 |
| 释放或重新捕获鼠标 | Tab |
| 显示或隐藏帮助 | F1 |
| 重新生成随机布局 | R |
| 保存截图 | F12 |
| 退出 | Esc |

相机始终保持距地面 1.62 米。无跳跃或飞行，不会穿过天花板。小地图固定在窗口右上角，北向上，琥珀色带为坡道，三角形为玩家朝向。左下角与标题栏显示 FPS 和坐标。探索计数表示访问过的网格单元数。

## 功能与要求

| 要求 | 实现 |
| --- | --- |
| 随机、连通、多走廊、多转角和分支 | 9×9 网格，随机 DFS 生成树，额外开口形成环路，强制保留至少一个三岔口 |
| 平地与坡道 | z 小于 14.4 米为低平地；14.4 至 19.2 米线性抬升 0.95 米；之后为高平地 |
| 第一人称与碰撞 | 圆形角色对墙体线段的胶囊边界检测，分步移动和沿墙滑动 |
| 外部着色器 | 4 个独立 `.vert/.frag` 文件，运行时读取并编译，失败则输出错误 |
| 程序化纹理 | GLSL 哈希、值噪声、条纹、菱形墙纸、地毯颗粒、天花板网格、灯管条纹 |
| 多光源与衰减 | 81 盏可见灯具；选择距离相机最近的 32 个点光源；距离平方衰减与漫反射 |
| 墙体遮光 | 片元着色器用 DDA 遍历迷宫墙边界，阻止隔墙灯光 |
| 雾 | 按观察距离增加的指数型雾，弱化远端轮廓 |
| FPS 坐标和地图 | GLFW 标题栏周期刷新，OpenGL 几何叠加绘制 HUD 与地图 |
| 低恐 | 重复空间、旧墙纸、服务暗门、暖冷分区、弱灯区、缓慢且微弱的亮度变化 |

## 截图与项目说明

- [完整项目说明](docs/项目说明.md)：场景结构、每项氛围设计的意图及 6 张真实截图。
- [排版版项目说明](docs/项目说明.pdf)：便于提交和阅读。
- [验证记录](docs/验证记录.md)：实际运行与自动检查结果。
- [截图元数据](docs/screenshots/capture_metadata.csv)：可复现种子、坐标和朝向。

截图来自程序本身的 OpenGL 帧缓冲读取，没有使用生成式图片。文档中的 PNG 仅是输出结果，不是程序运行资源。F12 原始截图为 PPM，可通过文档脚本转换为 PNG。

```powershell
./build/QuietLevel.exe --self-test
./build/QuietLevel.exe --seed 20261204 --smoke-test
./build/QuietLevel.exe --seed 20261204 --gallery --capture-dir docs/screenshots
# 用包含 Pillow 和 ReportLab 的 Python 转换截图并重建说明 PDF
python scripts/make_report.py
```

`--self-test` 不创建窗口；`--smoke-test` 使用隐藏窗口渲染 30 帧；`--gallery` 使用隐藏窗口拍摄 6 个区域后退出。正常启动或按 R 使用新的随机种子；`--seed` 专供复现。自动截图按实时生成的路径选择视角，因此不同种子的画面不同。

## 文件结构

```text
src/main.cpp              布局、碰撞、场景网格、相机、灯光、地图和运行入口
src/Files.h               支持中文路径的文件读写
shaders/scene.vert        场景顶点着色器
shaders/scene.frag        程序化材质、光照、遮挡和雾
shaders/overlay.vert      HUD 顶点着色器
shaders/overlay.frag      HUD 片元着色器
scripts/build.ps1         离线 MinGW 构建
scripts/make_report.py    截图转换和 PDF 生成，仅用于文档
docs/                     项目说明、截图、验证记录
third_party/              教师环境包提供的 GLAD、GLFW、GLM
CMakeLists.txt            CMake 工程入口
```

当前实现采用点光源近似荧光灯照明，没有声效、物理引擎、复杂阴影贴图或实体敌人。墙体遮光使用二维迷宫结构，适用于本项目的单层连续坡道，不适用于上下叠放的多层建筑。提交前请按课程要求将源码、文档和截图发布到公开仓库，并将真实仓库地址填写到本人所在的表格行。
