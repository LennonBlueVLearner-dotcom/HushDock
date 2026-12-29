# PortEcho · 双房间听觉实验

在已启用 PortEcho 的工程中打开 `PE_Open`，按 Play。小柱是发声点，另一端是监听器。青色箭头显示实际传播方向，橙色点是声音到达的门，线框球是守卫该调查的地点。

![两间房与中间的门](Frames/PE_Open.png)

从仓库运行时，在 UE 5.9 空白工程中编译并启用 PortEcho，按下表从 `Examples/Content` 复制蓝图和地图。移植到现有项目时关闭编辑器，确认没有同名资产。若已在本地生成 `Ready` 工程，也可以直接打开 `TryPortEcho.uproject`。

| 需要的东西 | 复制到项目的路径 |
| --- | --- |
| 运行时插件 | `Plugins/PortEcho/`。已有同版本插件可跳过 |
| 可编辑蓝图 | `Content/HushExamples/BP_PortEchoDoor.uasset` |
| 可选实验地图 | `Content/HushExamples/Maps/PE_*.umap` 与同级的 `PE/` 文件夹 |

无须复制宿主的 Config、Saved、Intermediate 或项目描述文件到自己的游戏。若使用预编译插件，请保留 **插件目录内** 的 Binaries 和 Intermediate。原始蓝图只用引擎立方体和本插件，不依赖实验地图及其材质。

**打包到 Windows**　工程的 `Plugins` 数组已显式启用 PortEcho。复制到已有项目后，请在插件面板启用并保存，保留 `.uplugin` 内的 `EnabledByDefault: false` 设置。纯蓝图宿主打包时，UE 自动创建临时 C++ 目标，开发机需有 UE 5.9 可用的 MSVC 和 Windows SDK。使用 Development 配置验证消息和调试线。打包完成后实际打开一个关卡，确认日志中有 `LogBlueprintUserMessages` 输出。

## 哪个结果是对的

在内容浏览器打开 `HushExamples/Maps` 下的任一关卡，按 Play。屏幕消息和 Output Log 会显示测试值。每次开局只发一个逻辑脚步。声音混音不在这个小实验中，发声仅通过 `Emit Noise` 进入游戏逻辑。

| 地图 | 门 | 监听阈值 | 游戏开始时应出现的结果 |
| --- | --- | --- | --- |
| PE_Open | 全开 | 28 | 收到 34 dB，1 次事件，门内有调查球 |
| PE_Closed | 普通关闭 | 28 | 0 次事件，仍能显示一条很弱的理论路径 |
| PE_Leak | 普通关闭 | 0 | 收到 4 dB，1 次事件，调查球仍在门内 |
| PE_Sealed | 气密关闭 | 0 | 0 次事件，无路径，无调查球 |

![完全密封后没有传播路径](Frames/PE_Sealed.png)

在本实验的局部坐标里，声源在 (−400, 0, 120)，耳朵在 (400, 0, 120)，调查球在 (85, 0, 120)。全开时，8 米距离消耗 12 dB，穿门消耗 2 dB，从设定的 48 中扣除后为 34。关门则损耗 32 dB，计算后只剩 4。数值均为设计参数。[UE 运行读数](Reports/PortEcho.csv)中的空接收值表示没有事件。图上画出的分段箭头来自完整路径，守卫不会收到这组路径点。

## 在项目里接线

1. 双击蓝图，查看 Event Graph。上半部分将 `Emitter` 的位置传给当前世界的 `Emit Noise`，并额外查询一次 `Trace Sound` 供开发时画线。下半部分由 `Listener → On Heard` 触发，用 `Clue.Investigate` 绘制调查球。
2. 移到实际游戏时，把两个房间和门留在关卡，监听器放到守卫身上，发声改由角色动画通知或物品落地触发。将 `Ignore Actor` 设为实际发声者。小实验将发声点与监听器放在同一个 Actor 内，所以该引脚留空。
3. 在守卫事件里将调查点投射到导航网格并设置移动目标。放入真实的门框时，让开门动画更新 `Open Fraction`，使 `Gate Id` 在当前世界唯一。两个蓝图实例原样并排放置会导致演示门 ID 重复。
4. 若要玩家也能听见，按实际监听器位置查询 `Trace Sound` 并把结果与自己的单声道音效传给 `Play Path`。正式 AI 不需要画线这条支路。

单独把这个蓝图拖入空场景时，保留比例 1，局部 X 轴连接两侧。门框、标记和绘制线均用于测试。改门参数后重新 Play。打包为 Shipping 时不依赖 Print String 和调试绘制。
