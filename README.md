# Falcon View · 游隼

在 Unreal Engine 5.8 中从游隼的视角探索程序化山谷。沿河俯冲、绕过瀑布，再爬升到云层之上。风声、振翅、鸥群和流水会随飞行动作及位置变化。

## 启动

在 Windows 上准备 UE 5.8、对应的 C++ 构建工具和 DreamSFX、EightBitMetaSound 插件。默认渲染使用 D3D12、SM6 和 DXR 1.1。需要关闭硬件光追时可运行 `Play.cmd -noraytracing`。

1. 启动脚本依次查找环境变量 `UE_ROOT`、项目内的 `Saved/UE_ROOT.txt`、已注册的 Epic Games Launcher 5.8 安装目录及默认安装位置。使用源码引擎时，可创建该文本文件，第一行填写包含 `Engine` 文件夹的根目录，不加引号。该文件由 Git 忽略。
2. 双击 [Play.cmd](Play.cmd)。缺少项目模块时脚本会先调用 [Build.cmd](Build.cmd)。修改 C++ 后，关闭游戏和编辑器并重新运行 `Build.cmd`。
3. 也可以在编辑器里打开 `/Game/Falcon/Valley` 并点击 Play。山谷在运行时生成，首次启动可能需要等待着色器编译。

山谷生成后，游隼会停在河谷上空等你操控。先移动鼠标看向想去的地方，按住鼠标左键起飞。松开后减速悬停，视线保持在你选择的方向。

## 自由飞行

| 操作 | 功能 |
|---|---|
| 移动鼠标 | 控制镜头朝向。飞行中抬头爬升，低头俯冲 |
| 按住鼠标左键或 W | 沿当前镜头朝向前进 |
| 单击鼠标右键 | 开启持续向前飞行，移动鼠标即可转向。再次单击关闭 |
| S | 取消巡航，向后移动 |
| A / D | 左右平移 |
| Q / E | 垂直下降 / 上升 |
| Shift / Ctrl | 按住加速 / 慢飞。默认 46 米每秒，加速 112，慢飞 9 |
| 方向键 | 作为鼠标的备用操作，控制水平转向和俯仰 |
| F | 振翅一次，按住连续振翅 |
| 空格 | 暂停或继续 |
| R | 回到河谷上空并停止 |
| Z / X / C | 分别移到云海、贴水、瀑布附近，停下后自由操控 |
| B | 显示或隐藏地图外框，碰到外墙时显示橙色 |
| 1 / 2 / 3 / 4 | 单听风、双翼、鸟群、河流与瀑布 |
| 0 | 恢复完整混音 |

## 独立演示

| 入口 | 体验 |
|---|---|
| [Play.cmd](Play.cmd) | 默认自由飞行，实时驱动四个立体声 MetaSound |
| [PlayPilot.cmd](PlayPilot.cmd) | 原航线的 DreamSFX 对照演示，自动飞完退出 |
| [PlayTurn.cmd](PlayTurn.cmd) | 从北侧外墙附近起飞，触界掉头，六秒后退出 |
| [PlayCinema.cmd](PlayCinema.cmd) | 保留高采样画面和电影原声，按原片时间轴循环 |

### 声音如何跟随动作

[声音控制器](Source/FalconView/FalconSound.cpp) 在游戏线程提交每组最多八个参数，四个音频组件通过 DreamSFX 的持续状态播放。音频图内做平滑、滤波、左右定位和电平控制。所有游戏声音从噪声和振荡器合成，固定音轨仅供原片模式与旧导出使用。

- [气流](DSFX/Slipstream.dsfx) 根据相对风速、折翼、侧倾和升力改变低频压力、湍流与翼尖啸声。穿云用云层高度与局部云团近似，长焦时减弱环境底声。
- [双翼](DSFX/Primaries.dsfx) 和可见羽翼共用拍翼相位。下压、上抬、收展和左右翼暴露量分别影响风扑、羽毛摩擦与声像。
- [鸥群](DSFX/Flock.dsfx) 自由飞行中鸟群沿河谷巡飞，逐只测量七只鸟的相对位置、接近速度及扑翼。主体和回应各占一个鸣叫声部，同时混合近处的掠过声。远处没有相遇时这一层会安静。
- [白水](DSFX/Whitewater.dsfx) 由飞行高度、河道横向距离、速度和瀑布落点控制。水沫强度采用局部噪声估计。声音使用双声道声像与距离衰减，未实现山壁声学遮挡或真实声波传播。

## 开发与验证

- [飞行控制](Source/FalconView/Flight/Pilot.h) 使用世界坐标计算运动。山谷边界为 2,000 × 2,560 米，触及侧壁后自动掉头。地面高度由侵蚀网格确定，树枝、独立岩石和鸟群没有逐个碰撞检测。
- [渲染](Source/FalconView/FalconRT.cpp) 使用硬件光追计算水面反射和折射。`Play.cmd -LegacyWater` 可切换到高度场水面。`Play.cmd -FlightMeasure` 在 55 帧后退出，可在 `Saved/Logs/FalconView.log` 中搜索 `FalconPixels` 检查渲染分辨率。
- [材质](Scripts/Assets.py) 和纹理已随工程提供。修改材质着色器后，可在项目根目录的 PowerShell 中运行下面的命令。重建会覆盖材质图，请先保存手工修改并关闭编辑器。

```powershell
$ue = & ./Scripts/ResolveEditor.ps1
& $ue "$PWD/FalconView.uproject" "-ExecutePythonScript=$PWD/Scripts/Assets.py" -unattended -nosplash -NoSound
```

修改 [声音图](DSFX) 后运行 `./Scripts/BuildSound.ps1`。以下测试和导出使用 Python 3、FFmpeg 和 FFprobe，输出位于 Git 忽略的 `Saved/` 下，重复执行会覆盖同名结果。

| PowerShell 命令 | 用途 |
|---|---|
| `./Scripts/CheckSound.ps1 -Controls -Device -Film` | 检查飞行输入、混音录音和同步演示视频 |
| `./Scripts/Study.ps1` | 从 12 个固定机位采集画面，生成总览图 |
| `./Scripts/Export.ps1 -Width 1280 -FPS 30` | 导出 37 秒电影预览 |
| `./Scripts/Export.ps1` | 以 1440p 采集并缩至 1080p、60 fps，需约 34 GB 临时空间 |

## 来源与授权

本项目移植自 [Zambrini/falcon-view · 4b148d7](https://github.com/Zambrini/falcon-view/tree/4b148d7e84b364f89bac1afcabc2f4a4beb9e998)。飞行、地形、植被和鸟群算法来自上游，部分着色器由 Metal 移植。电影配乐使用上游飞行数据与 `soundscape.py` 生成。

引用版本的根目录未附 LICENSE。上游代码与素材的再分发授权尚未确认。
