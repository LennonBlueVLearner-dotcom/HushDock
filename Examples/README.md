# 把插件放进自己的蓝图工程

两套示例相互独立。它们共用一个目录结构，任一套都能单独使用。静港游戏本身使用 C++ 调用这两套 API，游戏模块不依赖下列示例。

| 从什么问题开始 | 独立蓝图 | 打开后先看 |
| --- | --- | --- |
| [关门后，守卫去查哪里](PortEcho.md) | [BP_PortEchoDoor](Content/HushExamples/BP_PortEchoDoor.uasset) | [PE_Open](Content/HushExamples/Maps/PE_Open.umap) 与 [PE_Sealed](Content/HushExamples/Maps/PE_Sealed.umap) |
| [露出的头肩会不会被看见](ShadeWatch.md) | [BP_ShadeWatchPost](Content/HushExamples/BP_ShadeWatchPost.uasset) | [SW_Cover](Content/HushExamples/Maps/SW_Cover.umap) 与 [SW_Crouch](Content/HushExamples/Maps/SW_Crouch.umap) |

**从源码运行**　先新建空白工程，按 [PortEcho](../Plugins/PortEcho/README.md) 或 [ShadeWatch](../Plugins/ShadeWatch/README.md) 说明编译、启用其中一个插件。按上表所链接的说明复制对应蓝图、地图和材质目录。打开 PE_Open 或 SW_Cover，等待着色器编译完成后按 Play。小地图演示判定和调试线，没有移动任务。完整单人游戏见 [静港](../README.md)。

**已有工程**　退出编辑器，将对应插件目录放进项目的 Plugins。只需把对应蓝图放到项目的 Content/HushExamples 即可自行摆放。需要现成地图时，再按各自的说明复制相应的地图和材质实例。切勿用示例配置覆盖已有项目的配置。已有同名资产时可用 UE 的迁移功能，先检查冲突。

**注意**　原工程中的 Examples 位于游戏 Content 之外。不要直接在静港的默认 GameMode 中运行小地图，它会同时生成码头。

**打包**　每个 Ready 工程保留自己的 `.uproject`、`Config` 和 `Plugins`。没有项目 C++ 源文件。插件描述文件的 `EnabledByDefault` 为 false，由工程明确启用。UE 5.9 在打包时自动创建临时 Editor 和 Game 目标，开发机需要可用的 MSVC 与 Windows SDK。验收调试线、蓝图日志时请选择 Win64 Development。

## 测试条件

测试时，为每个插件单独新建一个空白工程，装入对应的预编译包。生成地图后关闭生成工具，再以游戏模式逐个打开地图。引擎读取实际蓝图，日志检查来自 Print String 的事件数量、接收值、调查点、证据、发现与丢失帧号。每张地图执行六个游戏秒，固定 60 Hz。资产散列随 [听觉记录](Reports/PortEcho.csv) 和 [视觉记录](Reports/ShadeWatch.csv) 一同保存。

交付压缩包再次分别在编辑器和实际 Win64 游戏中逐图运行。两种模式各有 10 张地图通过。见 [听觉编辑器](Reports/PortEcho-Editor.csv)、[听觉游戏](Reports/PortEcho-Win64.csv)、[视觉编辑器](Reports/ShadeWatch-Editor.csv)、[视觉游戏](Reports/ShadeWatch-Win64.csv)。

所有样例蓝图仅使用本身的运行时插件、引擎节点和标准立方体。地图另外引用相应子目录的材质实例。生成程序只在制作和测试资产时需要。复现命令见 [测试与复现](../Docs/测试与复现.md)。
