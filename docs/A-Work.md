# 成员 A 的工作说明 · 角色、输入、地图、场景与联机

> 对应 README「模块分工」里的 A（汪舒琪）。基础部分负责作业第 1 条「角色交互」和第 5 条的地图部分；最终优化阶段（`feature/enhance`）负责联机、同屏双人、新地图/关卡、动态工位、连击、图标和文档测试。B、C 的部分见 `docs/B-Cooking.md`、`docs/B-Serving-Update.md`、`docs/Integration-5.10.4.md`、`Interface/overcooked-C-interface-delivery.md`。

## 1. 负责范围

基础功能：

- 角色移动与朝向
- 墙体、工位、地图边界的碰撞
- 面向工位的交互判定与目标高亮
- 拾取与放置的接口（手持槽）
- 原创厨房地图的数据与加载（现在一共 4 张）
- 厨房场景渲染与键盘输入接入

最终优化（本次）：

- 局域网联机（协议、套接字、主机会话、客户端会话）
- 同屏双人（玩家数配置、场景按本机控制哪些玩家收集命令）
- 新地图 3/4、关卡 3/4、烤箱/芝士/新菜谱的地图与画面接入
- 动态工位（小餐车）的时间推算、碰撞与画面
- 连续出餐奖励（连击，加在 C 的 `GameSession` 里）
- 图标与界面美化（配合 C 的 `GameUi.cpp`）
- 新增两套测试、`tools/` 脚本、`docs/Enhancement.md`

## 2. 文件清单

### `Interface/` —— 类型与声明

| 文件 | 内容 |
|---|---|
| `Ids.h` | 编号体系：玩家、地图、关卡、工位、物品、菜谱、订单、对局；空值统一为 0；合法范围常量；`IsValidId` 模板 |
| `Station.h` | 工位类型枚举 `StationKind`（取料口、砧板、灶台、烤箱、装盘台、出餐口、弃置桶、普通台面）及名称查询 |
| `MapDefinition.h` | 地图数据结构、`GridPos` 格子坐标、`Facing` 朝向、`TileKind` 地形、格子与像素换算；动态工位（`moves`、`patrolCell`、`movePeriod`、`CellAt()`、`FindStationAt(cell, elapsed)`、`IsWalkable(col, row, elapsed)`） |
| `PlayerTypes.h` | `MoveDir` 方向、`PlayerCommand` 输入命令、`PlayerState` 角色状态、`InteractionTarget` 交互目标、`PlayerDenialReason` 拒绝原因 |
| `PlayerManager.h` | 玩家管理类声明；`SetElapsedSeconds` / `GetElapsedSeconds` |
| `InputMapper.h` | 输入映射类声明、键位表 |
| `KitchenScene.h` | 厨房场景类声明与对外入口；`createForSession(..., localPlayerMask)` |
| `NetProtocol.h` | 联机消息类型、消息结构、编码/解码函数声明（端口 27420） |
| `NetSocket.h` | TCP 套接字封装（Winsock）声明 |
| `NetSession.h` | `NetHostSession`（主机）/ `NetClientSession`（客户端）声明 |

### `Classes/` —— 实现

| 文件 | 内容 |
|---|---|
| `MapDefinition.cpp` | 四张地图的字符网格数据与解析；地形、出生点、工位编号分配、工位朝向推断、小餐车 `M`/`n` 配对 |
| `PlayerManager.cpp` | 移动与分轴碰撞（按时间算动态工位）、朝向更新、交互目标搜索、手持槽存取、交互资格判断 |
| `InputMapper.cpp` | 按键状态维护、方向合成、交互键上升沿检测 |
| `KitchenScene.cpp` | 地形与工位绘制（彩色底板 + 图标 + 名字）、物品与角色绘制（双人配色 + 厨师头像）、逐帧驱动、按 `localPlayerMask` 收集命令、联机结果读取、自适应缩放、键盘事件绑定 |
| `NetProtocol.cpp` | 大端序字节流读写；快照 / 指令 / 操作结果 / 开局消息四类消息的编码与解码（带长度检查） |
| `NetSocket.cpp` | Winsock 封装：监听、接受、连接、收发、非阻塞轮询、4 字节长度 + 1 字节类型的分帧、本机 IPv4 列表 |
| `NetSession.cpp` | 主机权威联机：`NetHostSession` 内部包一份本地 `GameSession`；`NetClientSession` 只发输入、收快照 |

### `tests/` —— 单元测试（A 写的）

| 文件 | 测什么 | 结果 |
|---|---|---|
| `test_player_manager.cpp` | 移动、碰撞、交互判定、手持槽单件约束、多地图与双人开局、异常输入 | 80 项全过 |
| `EnhancementTest.cpp` | 新地图、动态工位、烤箱、新菜谱、连击、双人、关卡校验 | 58 项全过 |
| `NetTest.cpp` | 序列化往返、坏数据、本机回环联机全流程 | 29 项全过 |

另外 9 套（`ItemManagerTest`、`RecipeTest`、`StationManagerTest`、`test_gameplay`、`test_kitchen_flow`、`SinglePlayerCookingTest`、`FoodDeliveryTest`、`CookingRecoveryTest`、`DuoSessionTest`）是 B、C 两部分的测试，`test_kitchen_flow.cpp` 这次跟着改了连击分数、烤箱和动态工位。

### `tools/` —— 小工具

| 文件 | 干什么 |
|---|---|
| `run_tests.sh` | 一键用 g++ 编译并运行 12 套测试 |
| `make_food_icons.py` | 用 Twemoji 原图合成 6 张新食物图（改图方法也写在 `docs/Enhancement.md` 8.3） |
| `lan_smoke_test.ps1` | 开两个窗口自动点菜单 + 按键，验证联机，截图存 `%TEMP%\overcooked_lan_smoke` |

## 3. 已实现的行为

- 四张地图都能加载；角色从自己的出生点出发，`WASD` 四方向与斜向移动
- 撞墙、撞工位、撞地图边界都过不去；贴墙斜走时沿墙滑动，不会卡死
- 走到工位相邻格时该工位高亮（1 号黄框、2 号绿框）；离开后消失
- 按空格（2 号按回车）发起一次交互；长按不会连发
- 同一时间只能拿一件物品：手里有东西时再次拾取被拒绝
- 无法操作时返回明确原因：没有目标、太远、空手、手上有物品、暂停中
- 工位、食材、菜品都有图标和名字；角色是色块 + 厨师头像
- 同屏双人：选关界面切到 `2 Players (Co-op)` 即可
- 局域网联机：`LAN Multiplayer` → 主机 / 客户端（见 README 操作）
- 小餐车按本局秒数在两格之间换位，占着的格子走不进去
- 连续出餐有连击奖励和提示

## 4. 定下来的规则（改动要通知全组）

**编号与空值。** 全部 32 位整数，0 表示「没有」。工位编号在一张图内唯一且固定，物品编号在一局内唯一。

**坐标。** 逻辑层用格子坐标 `(col, row)`，左上角 `(0,0)`，`col` 向右、`row` 向下。渲染层是 Cocos2d-x 像素坐标，原点左下、Y 轴向上，换算时翻转行号：

```
pixelX = (col + 0.5) * kTileSize
pixelY = (rows - row - 0.5) * kTileSize
```

**交互距离。** 优先取朝向所指的正面格，该格无工位时回退到上下左右四邻。不做严格朝向限制，避免玩家为对准方向反复移动。动态工位按「此刻所在的那一格」算。

**手持槽。** 每名玩家只有一个 `ItemId` 字段，0 表示空手；结构上就排除了同时拿两件。

**输入模型。** 移动是持续输入，每帧按按键状态合成方向；交互取上升沿、读一次就清。斜向速度乘 `1/√2` 归一化。

**时间模型。** 全局时间单位是秒，由对局层（`GameSession`）统一推进：每帧先算 `elapsed`，把它写给 `PlayerManager::SetElapsedSeconds`，再推进移动、加工（`StationManager::Update`）和订单（`OrderSystem::advanceTo`）。暂停时一起冻结，所以动态工位、连击、订单用的是同一个时钟。

**动态工位。** `moves = true` 的工位在两个格子之间来回：一个来回 `movePeriod = 8` 秒，前半个周期在 `cell`，后半个周期在 `patrolCell`。位置只由 `elapsed` 算（`CellAt(elapsed)`），不做额外状态，所以主机、客户端、本地算出来的位置一定一样；工位编号不变，上面的物品和进度跟着编号走。

**联机。** 主机权威：主机跑真规则，客户端只发输入、画主机快照。协议版本 1，默认端口 27420，消息格式 `4 字节长度 + 1 字节类型 + 内容`，内容大端序；长度超过上限或数据不完整直接拒绝。

**连击。** 两次成功交单间隔 ≤ 30 秒算连击：第 2 连 +5、第 3 连 +10、第 4 连 +15、第 5 连起封顶 +20；`scoreDelta` 已含奖励，`comboCount` / `comboBonus` 单独给界面用。

## 5. 我这部分用到的 C++ 特性（作业要求 ≥ 3 项）

| 特性 | 使用位置 |
|---|---|
| 类与继承、多态 | `KitchenScene` 继承 `cocos2d::Scene` 并重写 `init` / `update` / `onExit`；`NetHostSession`、`NetClientSession` 继承 `GameSession` 并重写全部接口 |
| 纯虚接口与 `override` | `GameSession` 是纯虚接口；`Interface/NetSession.h` 里 25 处 `override` |
| 模板 | `Ids.h` 的 `IsValidId<IdType>()`，同一函数服务多种编号类型；STL 容器模板 |
| STL 容器 | `std::vector`（地图格、工位、玩家、移动槽）、`std::set`（按住的键、刚按下的键）、`std::string`（工位布局签名、IP 文本） |
| 智能指针 | `std::unique_ptr<GameSession> inner_`（主机内部那份对局）、`std::shared_ptr`（界面控制器回调保活） |
| lambda 与 `std::function` | `KitchenScene::FrameObserver` 帧回调、按钮回调、`scene->schedule` 里的联机轮询回调 |
| `enum class` | `StationKind`、`IngredientKind`、`MoveDir`、`Facing`、`TileKind`、`MessageType`、`RoundPhase` |
| `constexpr` | 编号常量、`kStationKindCount`、`kDefaultPort`、`kProtocolVersion` |
| 运算符重载 | `GridPos` 的 `==` 和 `!=` |
| 匿名命名空间 | `MapDefinition.cpp`、`KitchenScene.cpp`、`NetSession.cpp` 里的内部函数与常量，限制链接范围 |
| 位掩码 | `localPlayerMask`（`0x1` 主机只控 1 号、`0x2` 客户端只控 2 号、`0x3` 两个都控） |
| 字节序与位运算 | `NetProtocol.cpp` 的大端序读写（移位 + 按位或）；`NetSocket.cpp` 的地址与端口转换 |

## 6. 编译与验证

环境与构建步骤见 README「构建与运行」。单独验证 A 的部分：

```bash
bash tools/run_tests.sh
```

最后一行能看到 12 套测试全部 `✅`（`player_manager` 80 项、`enhancement` 58 项、`net` 29 项在输出里）。

双窗口联机冒烟（需要先编译好 Debug 版）：

```powershell
powershell -ExecutionPolicy Bypass -File tools\lan_smoke_test.ps1
```

它会把每一步的截图存到 `%TEMP%\overcooked_lan_smoke\`，人工看一眼就知道联机通没通。`docs/screenshots/` 里是这次实际运行的截图。

## 7. 边界与后续

- 联机只支持 2 人、没有断线重连、联机暂停/重开按钮未接（协议与测试已有）。
- 小餐车换格是「跳」不是「滑」；人正好站在它要去的格子时会叠在一起（不会卡死）。
- 更完整的限制清单和以后的做法见 `docs/Enhancement.md` 第 11 节。
