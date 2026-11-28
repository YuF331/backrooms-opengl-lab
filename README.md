# Backrooms Level 0 — 第一视角低恐后室场景（OpenGL 3.3 Core）

《计算机图形图像处理》课程上机实验项目。采用纯 **C++17 + OpenGL 3.3 Core + GLAD + GLFW + GLM** 实现，遵循全部硬性技术约束：**零外部模型、零外部图片/贴图、零音频文件、零游戏引擎或场景加载库**，所有几何网格与表面纹理均在运行时由代码与外部 GLSL 着色器程序化生成。

![主厅与主走廊视角](docs/screenshots/01_spawn_lobby.png)

---

## 核心特性与实验约束对照

| 约束类别 | 实验要求 | 本项目实现 |
| :--- | :--- | :--- |
| **图形库与架构** | C++ OpenGL + GLAD + GLFW + GLM，禁止游戏引擎与 assimp | 纯 C++17 + OpenGL 3.3 Core，直接集成课程提供的 `Shader.h`、`Camera.h`、`glad`、`glfw-3.4`、`glm` |
| **外部着色器** | 独立 `.vert`/`.frag` 文件运行时读取编译，禁止内联 GLSL | 全部 10 个着色器独立存放于 [`shaders/`](shaders/) 目录，运行时从磁盘读取编译 |
| **程序化几何与纹理** | 全部几何由代码生成顶点，纹理运行时算法生成，无外部资源 | `MeshBuilder` 纯代码生成走廊、斜坡、房间、过门隔断门楣、踢脚线、吊顶灯箱、结构柱、封闭检修门、通风栅格、墙面电源插座/开关、EXIT 标志、废弃桌椅、体积光晕锥与漂浮微尘；`scene.frag` 使用值噪声、fBM、周期函数、哈希与 2D SDF 实时合成 13 类材质（含经典 Oshkosh 箭头菱形点线墙纸与 Berber 圈绒地毯） |
| **随机连通布局** | 每次启动随机生成，含上/下坡、平地、≥6 条走廊、多转角、≥1 分支，空间连通且无穿模掉出 | `BackroomsMap` 每次启动按硬件随机种子生成三层连通迷宫（下沉层 `-1` / 主层 `0` / 抬升夹层 `+1`），自动校验 **走廊 ≥ 8（实测 24~27）**、**转角 ≥ 4（实测 12~16）**、**分支 ≥ 2（实测 7~21）**、**上下坡各 ≥ 1** 及 **100% BFS 连通性** |
| **第一人称与碰撞** | 第一人称相机、WASD 移动、碰撞与边界约束 | `Camera` 类实现第一人称视角；四轮迭代圆-线段与圆-AABB 滑动碰撞 + 斜坡连续高度插值与天花板高度钳位，杜绝穿墙、穿柱、掉出地面或穿出天花板 |
| **雾效与多光源** | 线性/指数雾；≥2 个与荧光灯对应的衰减点/面光源 | 指数平方距离雾（随高度在下沉层自适应加深）；最多同时动态选取最近 24 盏与天花板灯箱 1:1 对应的荧光灯光源（含距离平方衰减与向下照明方向性）+ 可开关手持手电聚光灯 |
| **HUD 与小地图** | 标题栏周期刷新 FPS 与 `(x,y,z)`；右上角俯视小地图 | 每 0.25s 刷新窗口标题栏显示 FPS、相机坐标 `(x,y,z)`、当前区域名与手电状态；右上角独立正交投影小地图实时绘制多层色阶、斜坡、灯具状态与玩家视野锥 |
| **低恐与合规** | 增添低恐氛围，严禁突然全屏强闪、血腥或肢体 | 全程采用阈限空间（Liminal Space）心理压迫美学，仅保留局部低频微弱镇流器呼吸变暗与无灯暗区，绝无全屏强闪、JumpScare 或血腥内容 |

---

## 场景预览（8 个不同区域与光照条件）

| 出生主厅与长走廊 | 工业防滑下坡通道（0 → -1） |
| :---: | :---: |
| ![出生主厅](docs/screenshots/01_spawn_lobby.png) | ![下坡通道](docs/screenshots/02_downward_ramp.png) |
| **下沉潮湿柱厅与积水反射（-1 层）** | **抬升上坡通道（0 → +1）** |
| ![下沉柱厅](docs/screenshots/03_sunken_damp_hall.png) | ![上坡通道](docs/screenshots/04_upward_ramp.png) |
| **岔路口与矛盾导向 EXIT 标志** | **坏灯暗区与手持手电光束** |
| ![岔路EXIT标志](docs/screenshots/05_branch_exit_sign.png) | ![暗区手电探索](docs/screenshots/06_dark_zone_flashlight.png) |
| **封闭警示检修门与孤立旧办公桌** | **上层夹层大厅与墙面通风栅格（+1 层）** |
| ![封闭检修门](docs/screenshots/07_sealed_door_anomaly.png) | ![上层夹层](docs/screenshots/08_upper_mezzanine.png) |

更详细的场景架构、程序化纹理算法与每一项低恐氛围设计意图说明，请阅读完整报告：[**`docs/项目说明文档.md`**](docs/项目说明文档.md)。

---

## 目录结构

```text
backrooms-opengl/
├── CMakeLists.txt               # 自包含 CMake 构建脚本（内置 GLFW/GLAD/GLM）
├── README.md                    # 项目总览与快速启动指南
├── docs/
│   ├── 项目说明文档.md           # 课程上机实验完整说明文档
│   └── screenshots/             # 8 张 1280×720 实机运行截图
├── include/
│   ├── Camera.h                 # 课程提供的第一人称相机头文件
│   ├── Shader.h                 # 课程提供的外部着色器加载器头文件
│   ├── BackroomsMap.h           # 多层随机迷宫生成、斜坡高度与滑动碰撞系统
│   ├── MeshBuilder.h            # 纯代码程序化 3D 场景与微尘几何构建器
│   ├── MinimapRenderer.h        # 右上角俯视正交小地图渲染器
│   └── ScreenshotUtil.h         # 零依赖纯 C++ PNG 帧缓冲截屏工具
├── src/
│   ├── main.cpp                 # 主循环、离屏 HDR FBO 后处理、交互控制与自检
│   ├── BackroomsMap.cpp
│   ├── MeshBuilder.cpp
│   └── MinimapRenderer.cpp
├── shaders/                     # 全部独立外部 GLSL 着色器文件（运行时磁盘加载）
│   ├── scene.vert / scene.frag          # 13 类程序化材质 + 24 荧光灯 + 手电 + 指数平方雾
│   ├── volumetric.vert / volumetric.frag # 荧光灯箱下柔边体积光晕与潮湿光雾锥
│   ├── particle.vert / particle.frag    # 荧光灯光束下漂浮的空气微尘粒子
│   ├── postprocess.vert / postprocess.frag # HDR 泛光 + YIQ VHS 色度涂抹 + ACES + 暗角 + SDF 录像 OSD
│   └── minimap.vert / minimap.frag      # 右上角俯视小地图着色器
└── third_party/                 # 课程环境包（glad / glfw-3.4 / glm）
```

---

## 构建与运行

项目已内置课程提供的 `glad`、`glfw-3.4` 与 `glm`，只需 CMake 与 C++17 编译器即可一键编译：

### Windows（Visual Studio 2022）

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\BackroomsOpenGL.exe
```

### Windows（MSVC + Ninja 命令行）

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\BackroomsOpenGL.exe
```

### 交互操作说明

- **`W / A / S / D`**：第一人称水平移动（自动沿斜坡平滑升降与防穿墙滑动；Windows 下启动自动禁用输入法避免误触中文候选框）
- **`Space`**：跳跃（含重力抛物线与天花板防穿模碰撞约束）
- **鼠标移动**：旋转第一人称视角（滚轮可微调 FOV）
- **`Left Shift`**：按住加快步行速度
- **`F`**：开关手持手电筒（适合探索荧光灯损坏的下沉暗区）
- **`V`**：开关 1990s 复古 VHS 伪纪录片滤镜与 `● REC` / 时间码 OSD
- **`R`**：立即以新随机种子重新生成一套全新的多层后室布局
- **`F2`**：保存当前画面为无损 PNG 截图至 `screenshots/`
- **`Tab`**：切换鼠标锁定/释放状态
- **`Esc`**：退出程序

### 可选命令行参数

- `--seed <整数>`：使用指定随机种子复现特定布局
- `--capture-demo [输出目录]`：自动巡航不同区域拍摄演示截图并执行全图碰撞边界自检
