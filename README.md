# Falcon View · 游隼

这是独立的 UE 5.8 游隼实验。双击 [Play.cmd](Play.cmd) 进入可操控的航线。打开 FalconView.uproject 后也可以在 Valley 关卡点击 Play。编辑状态显示天空、光源和高度雾，开始运行时由 AFalconMode 创建山谷、森林、水面、鸟群和镜头。首次生成会停留数秒。

## 启动

在 Windows 上准备 UE 5.8、对应的 C++ 构建工具和 DreamSFX、EightBitMetaSound 插件。默认渲染使用 D3D12、SM6 和 DXR 1.1。需要关闭硬件光追时可运行 `Play.cmd -noraytracing`。

1. 启动脚本依次查找环境变量 `UE_ROOT`、项目内的 `Saved/UE_ROOT.txt`、已注册的 Epic Games Launcher 5.8 安装目录及默认安装位置。使用源码引擎时，可创建该文本文件，第一行填写包含 `Engine` 文件夹的根目录，不加引号。该文件由 Git 忽略。
2. 双击 [Play.cmd](Play.cmd)。缺少项目模块时脚本会先调用 [Build.cmd](Build.cmd)。修改 C++ 后，关闭游戏和编辑器并重新运行 `Build.cmd`。
3. 也可以在编辑器里打开 `/Game/Falcon/Valley` 并点击 Play。山谷在运行时生成，首次启动可能需要等待着色器编译。

## 来源与授权

本项目移植自 [Zambrini/falcon-view · 4b148d7](https://github.com/Zambrini/falcon-view/tree/4b148d7e84b364f89bac1afcabc2f4a4beb9e998)。飞行、地形、植被和鸟群算法来自上游，部分着色器由 Metal 移植。电影配乐使用上游飞行数据与 `soundscape.py` 生成。

引用版本的根目录未附 LICENSE。上游代码与素材的再分发授权尚未确认。
