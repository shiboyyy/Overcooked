# Overcooked · C 组设计与来源核查

C 组 YangNing 负责关卡、订单、计分、对局、界面及选做联调。A 汪舒琪提供玩家和地图，B shiboyu 提供食材、工位及菜谱。本说明以本次合入 `develop` 的代码为准。联机与界面是协作模块。

## 基类和派生类

| 基类 | 派生类及位置 | 继承解决的问题 |
|---|---|---|
| `GameSession`，见 [GameSession.h](../Interface/GameSession.h) | `LocalSession` 在 [GameSession.cpp](../Classes/Required/GameSession.cpp)。`NetHostSession` 和 `NetClientSession` 在 [NetSession.h](../Interface/NetSession.h) 声明，在 [NetSession.cpp](../Classes/NetSession.cpp) 实现。 | 厨房场景统一用 `setMovement`、`submit`、`snapshot`、`pause` 等入口。单机由 `LocalSession` 执行规则。主机持有一份本地双人对局。客机发送输入，读取主机快照。 |
| `OrderSystem`，见 [OrderSystem.h](../Interface/OrderSystem.h) | `ScheduledOrders` 在 [OrderSystem.cpp](../Classes/Required/OrderSystem.cpp)。 | 对局用相同接口推进出单和交付。具体实现内部保存出单表和订单状态，能辨认尚未生成的订单。 |
| `GameUi`，见 [GameUi.h](../Interface/GameUi.h) | `CocosGameUi` 在 [GameUi.cpp](../Classes/Required/GameUi.cpp)，也继承 `std::enable_shared_from_this<CocosGameUi>`。 | 第一项继承提供菜单和 HUD 的接口。第二项让场景回调可以持有指向同一个控制器的共享指针，直到该场景不再需要它。 |
| 引擎的 `cocos2d::Scene` | `LevelEditorScene` 在 [LevelEditorScene.cpp](../Classes/Required/LevelEditorScene.cpp)。 | 引擎调用 `init()` 建立界面。编辑器把草稿通过回调交给菜单，试玩仍经过正式开局流程。 |
| 引擎的 `cocos2d::Application` | [AppDelegate.h](../Classes/AppDelegate.h) 和 [AppDelegate.cpp](../Classes/AppDelegate.cpp) 的 `AppDelegate` 私有继承它。 | 由 Cocos2d-x 模板提供应用生命周期。C 先前在这里接入游戏菜单并调整 Windows 窗口设置。 |

三个项目基类都提供虚析构。当 `unique_ptr<GameSession>` 离开作用域时，即使变量声明的是基类指针，析构也会执行到实际的派生类。`override` 让编译器检查函数签名是否与基类一致。`final` 用在 `LocalSession`、`ScheduledOrders` 和两个具体界面类上。

## 主要结构体

| 结构体及位置 | 保存的数据 | 谁在何时使用 |
|---|---|---|
| `OrderSpawn`、`LevelConfig` · [LevelConfig.h](../Interface/LevelConfig.h) | 一行出单配置包括菜谱、出单时刻、有效期和分值。一关包含地图、关名、人数、总时长、目标分和按时间排好的出单表。 | 选关或读档产生配置。开局验证 A 的地图和 B 的菜谱后，订单系统才使用表中的时刻出单。 |
| `OrderInfo`、`CommandOutcome` · [OrderTypes.h](../Interface/OrderTypes.h) | 前者是已生成订单的状态、编号、剩余时间和分值。后者是一次操作的结果，含 B 的错误原因、实际完成的订单及连击奖励。 | HUD 根据订单判断显示内容。对局只在交付成功时用回执累加分数，联机会把回执交给客机。零分订单也能成功交付。 |
| `StationView`、`PlateView`、`GameSnapshot`、`RoundResult` · [GameSnapshot.h](../Interface/GameSnapshot.h) | 工位快照含坐标与加工进度，餐盘快照记录所属物品和内容。对局快照打包玩家、订单、工位与局号，结算结果保留最终分数与达标状态。 | 本地对局先复制玩家，再由厨房补齐工位和物品。界面与客机读快照，重新开始时用局号区分两局。`findItem` 返回的地址随这份快照失效。 |
| `Round` · [GameSession.cpp](../Classes/Required/GameSession.cpp) | 一局自己的玩家、厨房、订单、计时、分数、移动槽、交互序号和连击。 | `LocalSession` 创建下一局并验证后整体替换。重开时旧关的物品、移动和操作序号一起释放。 |
| `HandDisplay`、`Hud`、`Hud::OrderRow` · [GameUi.cpp](../Classes/Required/GameUi.cpp) | 手持图标和文字按玩家绑定。订单行存订单编号、计时标签及提醒颜色状态，HUD 归拢面板节点和反馈。 | 画面通常只改标签。同一关的订单编号顺序变化时才重排。Cocos2d-x 场景树持有节点，HUD 里的指针借用节点。 |
| `StartLevelInfo` · [NetProtocol.h](../Interface/NetProtocol.h) | 主机选的关卡号、地图号和玩家人数。 | 客机进厨房前用它加载相同的内置地图。输入消息另带局号，主机据此丢弃上局的输入。 |

## C++ 特性在哪里用

| 特性 | 代码和作用 |
|---|---|
| 智能指针和工厂函数 | `CreateGameSession()`、`CreateOrderSystem()` 返回 `std::unique_ptr`。`make_unique<Round>` 创建候选对局，初始化通过后由当前会话接管。 |
| `std::optional` | `DeliveryCombo` 的上次交付时间在本局第一单之前为空。联机会话的开局通知与待显示回执也用可选值，读取后 `reset()`。 |
| `std::array`、`std::vector`、`enum class` | 固定大小的交互序号和手持视图使用 `array`，长度变化的出单表和快照集合使用 `vector`。`RoundPhase`、`OrderStatus` 和 `MessageType` 分别表示三种状态空间。 |
| 模板与 C++17 折叠表达式 | `LevelConfig.cpp` 的 `ReadRow(Fields&...)` 把一行文本依次读入多个不同类型的字段，随后检查有没有多余列。`LevelEditorScene.cpp` 的 `CycleChoice` 给地图与菜谱使用同一个首尾循环逻辑。 |
| `constexpr` 与标准算法 | `DeliveryComboBonus` 统一奖励阶梯，实际计分和关卡溢出估算共用它。`std::none_of` 判断订单有没有仍然有效的条目。`std::clamp` 限定界面里的时间数值。 |
| Lambda、`std::function` 与 RAII | 菜谱查询、试玩和消费餐盘可以通过回调传入。订单匹配成功才调用消费回调。`DeliveryGuard` 在回调期间禁止重复交付，离开作用域时恢复标志。 |
| 常量引用和值语义 | 关卡校验用 `const LevelConfig&` 读取现有配置。存档解析写入临时草稿，全部成功才移动到输出对象。界面读的是 `GameSnapshot` 的值副本。 |

## 面向对象的分工

- **封装**。`ScheduledOrders` 自己保护内部订单表，`advanceTo()` 是它推进时间的入口。`DeliveryCombo` 自己保存连击时间与次数。调用者按结果计分。
- **组合**。`Round` 包含 `Kitchen`、`PlayerManager` 和订单对象。`Kitchen` 包含 B 的 `StationManager`、`ItemManager`，并通过参数写回 A 的手持编号。`NetHostSession` 通过组合本地对局复用整套规则。
- **运行时多态**。厨房场景调用同一个 `GameSession::snapshot()`。本地实现组装最新状态，客机实现返回主机发来的最新状态。在同一个场景里可以切换对局模式。
- **从输入到画面**。A 的角色先选定可交互的工位。`LocalSession::submit()` 过滤重复操作并交给 `Kitchen::interact()`。B 做成菜校验，C 核对有效订单，消耗餐盘成功才记录分数并更新快照。C 的 HUD 读快照并显示确认结果。

## 合并与废弃文件

| 位置 | 合并结果 |
|---|---|
| `GameSession.cpp`、`OrderSystem.cpp`、`OrderSystem.h` | 采用 A 的提前结算规则，保留 C 的订单匹配、连击、分开编号和外带标志。还没到点的计划订单不会让对局误判为结束。 |
| `GameUi.cpp`、`README.md` | 保留 A 的中文布局与玩法说明，接入 C 的关卡编辑器和联机状态处理。订单卡的图标、样式和提示颜色继续使用。 |
| `Kitchen.cpp` | B 的取料、台面装盘接口与 A 的端盘交互照常工作。C 在一次地图遍历中补齐工位和物品快照。 |
| `LevelFile.cpp`、`LevelFile.h`、`LevelEditorScene.h` | 原存读档逻辑合入 `LevelConfig.cpp` 和 `LevelConfig.h`。原编辑器入口改由 `GameUi.h` 声明。 |
| `HelloWorldScene.cpp`、`HelloWorldScene.h`、示例 PNG 与字体 | 清理无入口的引擎示例。初始仓库中的两个示例源码、三张 PNG 和两份字体与 Cocos2d-x 4.0 本地模板逐字节一致。保留 `AppDelegate`、平台入口及其中的版权许可。 |

## 源码与素材来源核查

**结论**　确认了项目使用 Cocos2d-x 模板代码与已署名的第三方图标。在本次可比对的业务代码中，未发现可指向某个外部仓库的整段照搬证据。核查覆盖提交历史、仓库源码、安装的公开模板和下列公开资料，无法证明代码与所有公开或未公开项目都无重合。

| 范围 | 核对方法、证据与结果 |
|---|---|
| A 的移动、碰撞、地图和厨房场景 | 查了 `51e5a1e`、`9a7ba48`、`a90bd1a` 的改动。输入到玩家更新、地图到工位、画面读取快照都和本项目数据定义联动。在引擎模板比对中没有业务段落命中。 |
| B 的物品、工位、菜谱、出餐 | 查了 `83788c1`、`142dabc`、`f512ebf`、`ea52684`，沿提交查看食材状态、处理时间、装盘和交付如何逐步加入。没有找到可归到外部模板的业务段落。团队 Git 历史只用于追溯，不单独作为原创的证明。 |
| C 的订单、对局、编辑器与 A/C 联机 | 查了 `e171b9b`、`e4e0287`、`ffa309e`、`92d9b6e`、`20466cb` 和本次改动。对照 Windows 官方 Winsock 示例，发现启动、查地址和非阻塞设置共用了同一套系统 API。项目的主客会话、消息类型、订单快照与局号是仓库里的实现。 [Winsock 客户端示例](https://learn.microsoft.com/en-us/windows/win32/winsock/complete-client-code) |
| 跨模块及平台模板 | 对合并后已有的 76 份源码和构建脚本做了本地比对，用至少 60 个连续词法单元查找和引擎 C++ 模板的相同片段。命中的是保留的 `AppDelegate` 与 Android、iOS、Linux、Windows 的启动或者构建模板。保留原文件许可，游戏目标继续使用引擎。 [Cocos2d-x 4.0](https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0) |
| 玩法参考 | README 已注明 `Cooked Over`。公开页面确认它是另一款烹饪游戏。此次未取得其源码，未把页面上的玩法相似当成源码相同的证据。 [Cooked Over 项目页](https://redfeng.itch.io/cooked-over) |
| Twemoji、UI 图、食物图 | `Resources/icons/` 来自 Twemoji，6 张食物图是用 Twemoji 原图合成。保留 README 的 CC BY 4.0 署名与合成说明。`Resources/ui/` 可追溯到 `tools/make_ui_assets.py` 的绘制逻辑。B 提交的 13 张食物图能找到提交人和文件，但仓库缺少原始素材或生成记录，具体来源仍待核对。 [Twemoji 图形许可](https://github.com/jdecked/twemoji/blob/main/LICENSE-GRAPHICS) |
| 字体 | 移除没有游戏调用的 `arial.ttf` 和示例场景专用的 `Marker Felt.ttf`。游戏界面使用系统字体名称，仓库无需打包这两份字体文件。 [微软关于 Windows 字体的使用与再分发](https://learn.microsoft.com/en-us/typography/fonts/font-faq) |

## 验证记录

- Windows Debug 构建成功。链接仍有引擎库的 PDB 和运行库配置警告。
- 13 组自动化测试通过，包括四关完整出餐、工位测试 212 项、Windows 本机 TCP 和协议检查 43 项。
- 用合并后的游戏窗口修改局时并存档，读档恢复设置，试玩、暂停并返回编辑器，继续编辑后再次成功保存。另用两个本机游戏窗口完成创建房间、加入、同步进入厨房、客机移动和交互回执。两台物理电脑联网未验证。
- 正式关卡编辑器保存的是内置地图编号和出单规则。外带标志的匹配已有测试，实际打包玩法仍等待工位和物品状态接入。
