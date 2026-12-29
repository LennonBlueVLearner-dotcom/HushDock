# 静港 HushDock

在一座夜间货运码头里，试两条潜行规则。门关上后，声音可以绕过北侧连廊，守卫去调查它听见的入口。躲在货箱后面时，守卫能否发现你，取决于还有哪些部位露在灯下。

仓库提供一个 UE 5.9 单人游戏示例和两个可单独移植的 C++ 运行时插件。每个插件只依赖 Core、CoreUObject、Engine，提供蓝图接口。示例关卡的绘制、移动、AI 行走和 HUD 位于游戏模块，移植组件时无需复制这些内容。

[实机演示与交互对照](Docs/index.html)　·　[20 秒无声录像](Docs/HushDock.mp4)　·　[研究与取舍](Docs/研究取舍.md)　·　[实测与边界](Docs/测试记录.md)　·　[蓝图工程与接线](Examples/README.md)

![静港货运码头关卡全景，潜入者从左侧出发，巡逻机在右侧值守。](Docs/Frames/mission.png)

## 先试玩

- **看效果**　下载仓库后打开 `Docs/index.html`，可跳看录像、切换截图，勾选左右对照后拖动分界线。混音实验附五组测量结果，可按[复现步骤](Docs/测试与复现.md)生成本地录音。
- **玩完整关卡**　使用 UE 5.9 编译 HushDockEditor，打开 [HushDock.uproject](HushDock.uproject) 后按 Play。也可以运行下方的 `Build` 和 `Play` 命令。
- **试蓝图**　按[蓝图示例](Examples/README.md)在空白工程中安装一个插件，复制对应的蓝图与地图。两组示例共有十张小地图。
- **移植插件**　选择 [PortEcho 接入指南](Plugins/PortEcho/README.md) 或 [ShadeWatch 接入指南](Plugins/ShadeWatch/README.md)。把整个插件放进项目的 `Plugins` 目录，编译并启用。纯蓝图工程打包也需要可用的 MSVC 和 Windows SDK。同名插件只保留一个版本。

### 1　潜入任务

WASD 或方向键移动，Shift 跑，C 或左 Ctrl 切换蹲姿。鼠标左键朝指针所在位置投掷诱饵，最远 9.8 米，冷却 2.25 秒。空格主动发声，E 遥控中央门，F 切换东侧工作灯。拿到东侧青绿色数据匣后，走到右下方升降台撤离。巡逻机的警觉条满格即被捕获。

角色的脚步事件和步行动画共用同一段步态。脚落地的位置按实际移动距离内插。走、跑、蹲行的单步长度分别为 114、160、66 厘米。切换速度能改变脚步频率和强度，顶着墙站定时不会继续制造脚步。

> 建议先按 2 和 3 熟悉两个实验。回到 1，试着先把守卫引向中央门，再穿过它背后的区域。地面扇形显示守卫的大致朝向和视野，实际发现使用三维视线和逐部位受光。

<details>
<summary>一条通过 30、60、120 Hz 模拟的安静路线</summary>

在初始俯视方向，按 C 全程蹲走。从出生点沿左侧向上，走到左上橙色箱子与上方隔墙之间。向右对准第一处斜条通道，再向上穿进北侧连廊。沿连廊向右，经第二处斜条通道下行，随后沿上方墙内侧向右。到最右侧竖向走廊后向下取匣，继续向下撤离。三个更新频率的轨迹都用连续的移动输入，不向终点瞬移。坐标与检查见 [DockReplay.cpp](Source/HushDock/DockReplay.cpp) 和 [extraction.csv](Docs/Measured/extraction.csv)。

</details>

### 2　听觉实验

![关闭中央门后，声音经过北侧两扇门到达守卫。](Docs/Frames/door_detour.png)

| 在按 2 重置后操作 | 应当看到的结果 |
| --- | --- |
| 保持开门 | 走 07 号门，守卫收到约 45.3 dB，调查门内侧 |
| 按 E 并等门关闭 | 声音经北侧两扇门到达，收到约 32.8 dB，调查连廊东口 |
| 按 V | 关闭旁路，模拟一扇会漏声的门，约 32.1 dB，低通 530 Hz |
| 按 X | 密封中央门，断开旁路，不再产生新线索 |
| 按 X 后等门关闭，再按 B | 使用直线距离对照，隔墙也能得到声源位置 |

实验自动重复发声，也可按空格。绿色折线是声音走的路。调查目标由线索给出。演示声源为 82 dB，守卫阈值为 27 dB，均是项目自定的游戏数值。V 与 X 是互斥的声学测试条件，激活时会主动关闭中央门。再次按同一键恢复普通门和旁路。单独按 E 会退出这两种条件，并切换中央门。X 和 V 同一帧按下时以 X 为准。

### 3　视觉实验

![巡逻机到头肩的三条视线畅通，胸腿对应的两条被货箱拦下。](Docs/Frames/cover_lit.png)

站在货箱背面，中心点被挡，头和两肩合计 52% 权重仍可见。开灯时持续露出约 2.9 秒会被识别。按 C 蹲下，五条视线都被遮住。按 3 恢复站姿后按 F 关灯，头肩仍然露出，证据却降到 3.4%，低于本关的 11.5% 阈值。按 B 体验单点对照。用 WASD 走出掩体，Q 可切换俯视。

警觉与几何可见度分别显示。红线止于遮挡物，黄色表示部位受光可见，蓝色表示可见但亮度低。B 键的两种对照由本项目实现，用来隔离一个变量。没有对 Epic AI Perception 或第三方中间件做性能排名。

**通用控制**　数字 1、2、3 进入并重置对应场景，R 重置当前场景，Q 切换相机，Tab 切换任务诊断线，H 隐藏或恢复界面，Esc 退出。数字键使用主键盘。

## 项目结构

| 路径 | 用途 |
| --- | --- |
| [Plugins/PortEcho](Plugins/PortEcho) | 声学房间、门洞采样、批量寻路、事件、调查点、音频代理 |
| [Plugins/ShadeWatch](Plugins/ShadeWatch) | 身体采样、光照代理、遮挡、同帧复用、警觉和记忆 |
| [Examples](Examples/README.md) | 可编辑的听觉与视觉蓝图、10 张小地图、接线和预期值 |
| [DockLevel.cpp](Source/HushDock/DockLevel.cpp) | 关卡如何注册房间、门、玩家、守卫和灯，如何同步状态 |
| [DockPlay.cpp](Source/HushDock/DockPlay.cpp) | EmitNoise、OnHeard、PlayPath、Scan、Advance 的实际调用 |
| [DockChecks.cpp](Source/HushDock/DockChecks.cpp) | 引擎内功能测试、独立穷举对照和压力测试 |
| [DockReplay.cpp](Source/HushDock/DockReplay.cpp) | 通关验证、主混音录制、截图与实机录像输入 |
| [DockInputCheck.cpp](Source/HushDock/DockInputCheck.cpp) | 通过本地 PlayerController 注入测试按键 |
| [Tools](Tools) | 复制构建、打包、材质生成、统计和交付检查 |
| [Docs/Measured](Docs/Measured) | CSV 读数、测试结果和五组主混音测量值 |

## 从源码启动

在 Windows 上使用 UE 5.9、对应的 MSVC 与 Windows SDK。C++ 项目可直接生成工程文件后构建 HushDockEditor Win64 Development。第一次从编辑器打开时使用引擎 Entry 空地图，**按 Play 后才生成关卡**。请用单人 PIE 或 Standalone。场景由 C++ 构建，三个项目材质已经随源码提供。

也可以在项目根目录用 PowerShell 7 运行下列命令。辅助脚本在指定的独立目录中构建项目副本，不需要给原目录写入引擎缓存。把这里的工作目录换成有足够空间的路径。引擎不在默认位置时，设置 `$env:UE59_ENGINE` 指向实际的 `UE_5.9\Engine` 目录。使用 AutoSDK 时可另传 `-SDK`。

```powershell
$env:HUSHDOCK_WORK = 'D:\HushDockWork'
pwsh -File .\Tools\Dock.ps1 -Mode Build
pwsh -File .\Tools\Dock.ps1 -Mode Play
```

关闭试玩窗口后，运行以下命令可重新生成 Windows 包及两个独立插件包。请勿在同一个工作副本正在运行时重编其 DLL。

```powershell
pwsh -File .\Tools\Dock.ps1 -Mode Cook
pwsh -File .\Tools\Dock.ps1 -Mode Run
pwsh -File .\Tools\Plugin.ps1
```

打包目录为 `Pack\Windows`。单独的插件在 `PluginBuilds` 下各有独立构建目录。脚本按文件增量复制，不会清除原目录或用户自建文件。若删除或改名过 C++ 源文件，请选用新的空工作目录，以免旧副本继续参与编译。修改着色器源 [Alloy.hlsl](Tools/Alloy.hlsl) 后可在 Build 成功后运行 `-Mode MakeAssets`，该模式会更新带有生成标记的示例材质。

## 数据与移植

- [游戏检查](Docs/测试记录.md)包括两组插件的独立测试、主游戏 129 项检查、400 组随机路径对照、三个时间步的连续通关及实际混音。
- [七次启动复测](Docs/性能复测.md)列出单次查询、32 名听者、112 扇门及 64 盏灯下多名守卫的游戏线程开销。用于估算感知预算。
- [打包与复现](Docs/测试与复现.md)给出从独立插件一直到实际运行地图的命令、环境与已知限制。

## 使用边界

- 房间和门由设计者标注，声音按拓扑、距离与门损耗选择一条主路径。房间内部视为直通。回声、衍射波形、混响和动态拆墙的自动分析不在当前模型中。
- 明暗是一套可复现的玩法参数。只有注册的光代理参与，渲染端的间接光和曝光不会自动改变 AI 判定。游戏里要校准灯、角色插槽和碰撞通道。
- 示例使用 UE 内置短提示音和白噪声测试信号，移植插件时把自己的单声道声音交给 PlayPath 即可。示例的门、灯和脚步值用于展示规则。
- 示例为单人本地玩法。联网项目需要自行接入权威状态、同步、阵营、导航和行为树。实测平台与复现方法见 [测试记录](Docs/测试记录.md)。

## 许可

本项目的原创代码、文档和示例采用 [MIT + NO CLAUDE 1.0](LICENSE)（`LicenseRef-MITNC-1.0`）。再分发时请保留版权声明和许可全文，遵守第 2 条对 Anthropic 等主体的限制。Unreal Engine、引擎资源和第三方内容仍受各自的许可条款约束。
