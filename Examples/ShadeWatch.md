# ShadeWatch · 掩体与警觉实验

在已启用 ShadeWatch 的工程中打开 `SW_Cover`，按 Play。观察者在左侧，右边是测试目标。130 厘米高的箱子挡住了胸腿，头和两肩仍能被看到。

![半身遮挡实验](Frames/SW_Cover.png)

从仓库运行时，在 UE 5.9 空白工程中编译并启用 ShadeWatch，按下表从 `Examples/Content` 复制蓝图和地图。移植到现有项目时关闭编辑器，确认没有同名资产。若已在本地生成 `Ready` 工程，也可以直接打开 `TryShadeWatch.uproject`。

| 需要的东西 | 复制到项目的路径 |
| --- | --- |
| 运行时插件 | `Plugins/ShadeWatch/`。已有同版本插件可跳过 |
| 可编辑蓝图 | `Content/HushExamples/BP_ShadeWatchPost.uasset` |
| 可选实验地图 | `Content/HushExamples/Maps/SW_*.umap` 与同级的 `SW/` 文件夹 |

原始蓝图只用引擎立方体和本插件，不依赖样例地图及其材质。预编译插件目录内的 Binaries、Intermediate 需要一起复制。保留自己游戏原有的配置文件。

**打包到 Windows**　工程的 `Plugins` 数组已显式启用 ShadeWatch。复制到已有项目后，请在插件面板启用并保存，保留 `.uplugin` 内的 `EnabledByDefault: false` 设置。纯蓝图宿主打包时，UE 自动创建临时 C++ 目标，开发机需有 UE 5.9 可用的 MSVC 和 Windows SDK。使用 Development 配置验证消息和调试线。打包完成后实际打开一个关卡，确认日志中有 `LogBlueprintUserMessages` 输出。

## 开局观察

打开 `HushExamples/Maps` 下的一张地图，按 Play。在屏幕消息和 Output Log 中看初次读取的 `visible`、`evidence` 和后续的 `detected`、`lost`。黄线指向可见且明亮的采样点，蓝线表示暗处可见，红线终点落在遮挡面，灰点在观察范围外。

| 地图 | 条件 | 预期 |
| --- | --- | --- |
| SW_Lit | 8 米、全身受光 | 可见权重 100%，证据约 84.7%，触发一次发现 |
| SW_Cover | 加入矮箱 | 可见权重 52%，证据约 44.1%，发现耗时变长 |
| SW_Crouch | 同一个箱子，目标降低到 60% | 可见权重 0，不发现 |
| SW_Wall | 250 厘米高的墙 | 全遮挡，不发现 |
| SW_Dark | 无障碍，关掉玩法灯 | 可见权重 100%，证据约 7.1%，低于 12% 阈值 |
| SW_Turn | 发现后让眼睛转向背面 | 先发现，经过宽限期和衰减后丢失，每种事件各一次 |

![降低身高后整个人被遮住](Frames/SW_Crouch.png)

以 [实际日志读数](Reports/ShadeWatch.csv) 为准。蓝图每 0.1 游戏秒更新一次，测试进程采用 60 Hz 固定时间步。本次无遮挡在第 67 帧触发，矮箱后第 139 帧触发。转身实验在第 67 帧发现，第 157 帧丢失。编辑器的实时帧号随启动时间与帧率变化。小实验与码头游戏使用不同距离、照度和阈值。

## 在项目里接线

1. 打开 `BP_ShadeWatchPost`。Begin Play 的第一次扫描用于打印数值与绘制视线。下方 Tick 在实际间隔内执行 `Scan → Advance → Draw Sight`。读取更新后的 `WatchMemory`，分别处理 `Just Detected` 与 `Just Lost`。只有带 `DemoTurn` Actor 标签的实例才会自动转身。
2. 迁移时保留守卫的 `Eye` 和记忆变量，把 `PracticeTarget` 换成玩家脚底的 Shade Target 组件。Eye 的局部 X 轴朝前。原始示例的目标和观察者共用一个 Actor，遮挡箱必须是 **另一个 Actor**，碰撞响应需阻挡 Visibility。
3. 用角色的骨骼插槽或蹲姿高度更新探针。把 `PracticeLamp` 换成关卡中的玩法光源代理。受光采用组件提供的设计数值。材质自发光和相机曝光不参与判定。
4. 让发现事件启动追击，丢失事件转搜索。只在 `Has Last Seen Point` 为真时使用记忆坐标。每名守卫与每个目标之间应各自保存一份记忆。关闭调试后可移除绘制节点并取消扫描的 Details，减少明细和碰撞信息开销。

单独把蓝图拖入空关卡时，保留比例 1。把外部箱体中心摆在相对坐标 (684, 0, 65) cm，大小为 80 × 250 × 130 cm，即可复现矮掩体。Shipping 中调试线和 Print String 不能作为游戏 UI。
