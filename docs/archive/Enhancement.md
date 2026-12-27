> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 最终优化说明 · 联机、新玩法、图标与文档

> 分支：`feature/enhance`（基于 `develop`，已合并 `feature/order-game` 和 `feature/cooking`）
> 负责人：A（汪舒琪）
> 内容：在三个人原来的功能（A 的移动/地图/场景、B 的食材/工位/菜谱、C 的订单/流程/界面）之上做的一次整体加强
>
> **注意**：之后还有一轮「界面美化、全中文化、规则修正」，逐项记录在 [`Polish-Log.md`](../archive/Polish-Log.md)（含改前 / 改后对照、验证记录）。本文档里写的英文按钮 / 工位名、旧规则和 `docs/screenshots/` 的截图，都是那一轮之前的界面；那一轮改了什么见本文档第 13 节。

## 0. 一句话总结

原来能玩的只有：两张地图、4 种食材、4 道菜、单人、纯键盘 + 色块画面。
这次加了 8 样东西：

1. **局域网联机**：两台电脑在同一个局域网里，一台当主机、一台加入，一起做菜。
2. **同屏双人**：一台电脑两个人玩，1P 用 `WASD + 空格`，2P 用 `方向键 + 回车`。
3. **两张新地图、两个新关卡**：一共 4 张图 4 关，一关比一关难。
4. **新工位「烤箱」+ 新食材「芝士」+ 3 道新菜**。
5. **会动的工位「小餐车」**：每 4 秒钟在相邻两格之间换一次位置，会挡路。
6. **连续出餐奖励（连击）**：30 秒内连续交单，从第 2 单起额外加分。
7. **图标**：29 个 Twemoji 图标 + 6 张脚本合成的食物图，菜单、工位、角色、菜品都有图了。
8. **文档和测试**：新增 2 套自动测试（一共 12 套）、本文档、几张运行截图和 3 个 `tools/` 小脚本。

下面每一节都讲清楚「是什么、怎么玩、改了哪些文件」。代码里的注释都是中文大白话，配合本文档看最省劲。

---

## 1. 新功能总表

| # | 功能 | 玩家看到的样子 | 主要代码 |
|---:|---|---|---|
| 1 | 局域网联机 | 主菜单多出 `Windows LAN`，能「开房间」或「加入」 | `Interface/Net*.h`、`Classes/Net*.cpp`、`Classes/Required/GameUi.cpp` |
| 2 | 同屏双人 | 选关界面顶部能切换 `1 Player` / `2 Players (Co-op)` | `Classes/Required/GameUi.cpp`、`Classes/KitchenScene.cpp`、`Classes/Required/GameSession.cpp` |
| 3 | 新地图 / 新关卡 | 选关界面从 2 张卡片变成 4 张 | `Classes/MapDefinition.cpp`、`Classes/Required/LevelConfig.cpp` |
| 4 | 烤箱 + 芝士 + 3 道新菜 | 工位里有 `Oven`，取料箱里有 `Cheese`，订单里出现 3 种新汉堡 | `Interface/Station.h`、`Interface/ItemTypes.h`、`Classes/StationManager.cpp`、`Classes/ItemManager.cpp`、`Classes/Recipe.cpp` |
| 5 | 动态小餐车 | 地图里一辆写着 `Cart` 的米色台面，在左右两格之间来回跳 | `Interface/MapDefinition.h`、`Classes/MapDefinition.cpp`、`Classes/PlayerManager.cpp`、`Classes/KitchenScene.cpp` |
| 6 | 连击奖励 | 右侧栏显示 `COMBO x2` 之类字样，交单时提示 `Order delivered! +20 points  (COMBO x2, +5 bonus)` | `Interface/OrderTypes.h`、`Interface/GameSnapshot.h`、`Classes/Required/GameSession.cpp`、`Classes/Required/GameUi.cpp` |
| 7 | 图标与界面 | 菜单、工位、食材、菜品、角色都有图了 | `Resources/icons/`、`Resources/food/`、`Classes/KitchenScene.cpp`、`Classes/FoodPresentation.cpp`、`Classes/Required/GameUi.cpp` |

---

## 2. 局域网联机（Windows LAN）

### 2.1 怎么玩（照着做就行）

1. **两台电脑连同一个局域网**（同一个 Wi-Fi、同一个路由器、网线直连都行）。
2. 两台电脑都打开游戏，从主菜单点 `Windows LAN`：
   - **主机**（当 1 号玩家）：点 `Host a game (you are Player 1)`。
     屏幕会列出本机 IP（可能有好几个，挑跟另一台电脑同一个网段的那个，比如都是 `192.168.x.x` 或 `100.81.x.x`），端口是 `27420`。
   - **客户端**（当 2 号玩家）：点 `Join a game (you are Player 2)`。
     屏幕默认填着 `127.0.0.1`，用键盘把 IP 改成主机的 IP，然后按回车或点 `Connect`。
     - 数字键 `0`~`9`：输入数字
     - `.` 键：输入点
     - `Backspace`：删掉最后一个字符
     - `Enter` 或点 `Connect`：连接
3. 客户端连上后显示 `Connected! Waiting for the host to choose a kitchen...`。
   主机会自动跳到选关界面，主机点一张关卡卡片，两边就同时进入同一局（联机固定 2 人）。
4. 联机时谁控谁：
   - 主机控 **1 号**：`W A S D` 移动，`空格` 交互。
   - 客户端控 **2 号**：`方向键` 移动，`回车` 交互。
   - 两台电脑上看到的是同一份对局快照：倒计时、订单、两个角色的位置完全一样。
5. **一台电脑自己试**：开两个游戏窗口，一个当主机，另一个点 `Join a game` 后直接点 `Connect`（默认的 `127.0.0.1` 就是本机），一样能玩。

### 2.2 常见问题

| 现象 | 原因 / 解决办法 |
|---|---|
| 主机显示 `Could not listen on port 27420` | 端口被别的程序占了，或者你已经开着一个主机窗口。关掉多余的程序（或那个窗口）再试。 |
| 客户端显示 `Could not connect to x.x.x.x : 27420` | ① IP 写错了：把主机界面上的 IP 原样抄过来，不要用 `127.0.0.1`（那只能连自己）；② 两台电脑不在同一个网段；③ Windows 防火墙第一次运行时会弹窗，要点「允许访问」；④ 主机的游戏没开着 / 已经退出了。 |
| 客户端一直停在 `Connected!` | 主机还没选关卡。主机那边点一张关卡卡片就行。 |
| 玩着玩着客户端突然回到主菜单 | 主机退出了或掉了，或者客户端掉线了。联机目前没有断线重连，重新走一遍加入流程即可。 |
| 为什么端口是 27420，不是常见的 27015 | 开发机上 27015 被苹果手机助手类服务（AppleMobileDeviceService / i4Tools）占用；而且 Windows 的 `SO_REUSEADDR` 允许「抢绑」别人占着的端口，程序看起来绑定成功、其实收不到连接。所以换成了不常用的 27420，并且 Windows 下用独占方式绑定（`SO_EXCLUSIVEADDRUSE`），端口被占就直接报错，不假装成功。 |

### 2.3 联机是怎么实现的（大白话）

- **主机说了算（主机权威）**：主机自己跑一份普通的本地对局（就是普通 2 人局），只是把 2 号玩家的按键换成从网络收来的。客户端**不跑游戏规则**，它只做两件事：
  1. 把本机按键（2 号玩家）发给主机；
  2. 把主机发回来的「对局快照」画出来。
- 这样做的好处：两边看到的永远是同一份数据，不会出现「你这边菜熟了、我这边还没熟」。
- 代码上：`NetHostSession` 和 `NetClientSession` 都继承 `GameSession` 接口，所以界面（`GameUi`）和厨房场景（`KitchenScene`）不用关心自己接的是本地对局还是联机对局，照样调用 `advance` / `submit` / `setMovement` / `snapshot` —— 这就是多态。

**消息类型**（`Interface/NetProtocol.h`）：

| 编号 | 名字 | 方向 | 内容 |
|---:|---|---|---|
| 1 | `kHello` | 客户端 → 主机 | 报到（协议版本号） |
| 2 | `kStartLevel` | 主机 → 客户端 | 开局：关卡号、地图号、玩家数 |
| 3 | `kInput` | 客户端 → 主机 | 2 号玩家这一帧的操作（移动方向 + 有没有按交互） |
| 4 | `kSnapshot` | 主机 → 客户端 | 这一帧的对局快照（时间、分数、连击、玩家、工位、物品、订单） |
| 5 | `kOutcome` | 主机 → 客户端 | 一次操作的结果（成功/失败原因/加了多少分/连击） |
| 6 | `kPauseRequest` | 客户端 → 主机 | 请求暂停 |
| 7 | `kResumeRequest` | 客户端 → 主机 | 请求继续（同上） |
| 8 | `kRestartRequest` | 客户端 → 主机 | 请求重开（同上） |
| 9 | `kLeave` | 客户端 → 主机 | 我退出了 |
| 10 | `kBye` | 主机 → 客户端 | 对局结束 / 主机离开 |

**网络上的格式**：每条消息 = `4 字节长度` + `1 字节类型` + `内容`。内容里的整数和浮点数统一按**大端序**（高位在前）写，浮点数用 IEEE-754 原始位模式。解码时会核对长度和范围，收到截断或乱码数据直接拒绝，不会崩（`tests/NetTest.cpp` 里有专门的坏数据测试）。

**文件分工**：

| 文件 | 干什么 |
|---|---|
| `Interface/NetSocket.h`、`Classes/NetSocket.cpp` | 把 Windows 的 Winsock 包一层：`Listen / Accept / Connect / Send / Flush / Poll`，非阻塞，带接收缓冲和消息分帧；`LocalIPv4Addresses()` 列出本机 IP |
| `Interface/NetProtocol.h`、`Classes/NetProtocol.cpp` | 消息的编码 / 解码（快照、指令、操作结果、开局消息） |
| `Interface/NetSession.h`、`Classes/NetSession.cpp` | `NetHostSession`（主机）和 `NetClientSession`（客户端），都实现 `GameSession` |

### 2.4 联机时的暂停、重开与继续

本地联调版使用联机协议 2，操作消息带局号。两端使用同一构建版本。分支和源码对照见 [C 组选做联调说明](../archive/C-Optional-Integration.md)。

- 任意一边点右侧栏底部的 `Pause` 都会让主机把对局暂停并广播出去，两边同时弹出暂停页，可继续或重开。
- 任意一边点 `Resume`，两边一起继续；点 `Restart round`，主机重开同一关，两边一起回到新的一局；客机点 Leave game 回主菜单并通知主机，主机点 Level select 返回选关。
- 实现：`GameUi::onFrame` 里按快照的对局阶段（`Paused` / `Running` / `Finished`）自动开 / 关弹窗；`KitchenScene::update` 在弹窗挡住时也会每帧把最新快照交给界面（轮询网络 + `observe_`），所以主机那边一恢复，客户端这边的暂停页会自动收起。

### 2.5 联机目前的限制

- 只支持 1 个主机 + 1 个客户端（2 人）；没有大厅、匹配、观战、多房间。
- 没有断线重连：客户端掉线或主机关掉，客户端会回到主菜单。
- 没有加密和账号校验：只适合在信任的局域网里玩。

---

## 3. 同屏双人（本地 2P）

- 选关界面顶部有两个按钮：`1 Player` 和 `2 Players (Co-op)`，点一下切换，黄色小字会显示当前模式；双人时会提示键位。
- 选好模式后点关卡卡片开局。
- 键位：

| 玩家 | 移动 | 交互 |
|---|---|---|
| 1 号（蓝色） | `W` `A` `S` `D` | `空格` |
| 2 号（橙色） | `↑` `↓` `←` `→` | `回车` |

- 右侧栏分别显示 `P1`、`P2` 手里拿的东西（带图标和名字）。
- 4 张地图都有两个出生点（一号图这次补上了第二个出生点）。
- 实现：
  - `LevelConfig` 新增 `playerCount`（1 = 单人，2 = 同屏双人或联机）。
  - `GameSession::startLevel` 按 `playerCount` 调用 `PlayerManager::ResetPlayers(map, playerCount)`，并给每个玩家准备一个独立的移动指令槽（`movement` 从 1 格变成 N 格）。
  - `KitchenScene::createForSession` 新增 `localPlayerMask` 参数：`0x1` = 只控 1 号（联机主机），`0x2` = 只控 2 号（联机客户端），`0x3` = 两个都控（单人或同屏双人）。

---

## 4. 新地图与新关卡

### 4.1 关卡一览（`Classes/Required/LevelConfig.cpp`）

| 关卡 | 地图 | 名字 | 时长 | 目标分 | 订单数 | 有什么新鲜事 |
|---:|---:|---|---:|---:|---:|---|
| 1 | 1 | Training Kitchen | 150 秒 | 40 | 5 | 基础汉堡 / 生菜汉堡 / 番茄汉堡，入门 |
| 2 | 2 | Dinner Rush | 240 秒 | 70 | 6 | 加了豪华汉堡，路线更长（原来就有） |
| 3 | 3 | Oven Special | 210 秒 | 80 | 6 | 烤箱 + 芝士 + 3 道新菜 + 小餐车 |
| 4 | 4 | Grand Feast | 300 秒 | 120 | 7 | 大厨房：两条加工线、一台烤箱、一辆餐车 |

> 全中文化以后，选关界面和结算里显示的名字依次是：新手厨房、晚餐高峰、烤箱特辑、豪华盛宴（对应表里的 1~4 关，`LevelConfig.cpp` 里的 `displayName`）。

- 每关的订单表就是一行行「第几秒出单、能等几秒、交对得几分」。
- `IsValidLevel` 会检查：订单时间合法、每道菜要的食材在地图上都有取料箱、所有订单加起来的分能达到目标分、`playerCount` 在 1~4 之间、地图上的出生点够用而且站得住人。
- 选关卡片会显示：关卡名、时长 | 目标分 | 地图号、这关会出现的头 3 道菜的图标和名字。

### 4.2 地图（`Classes/MapDefinition.cpp`）

| 编号 | 名字 | 大小 | 说明 |
|---:|---|---|---|
| 1 | TestKitchen01 | 16×9 | 工位排成一条直线，最好调试；这次补上了 2 号出生点（原来只有 1 号） |
| 2 | TestKitchen02 | 16×9 | 工位分散摆放（原来就有） |
| 3 | OvenKitchen | 18×10 | 有烤箱 `O`、芝士箱 `z`、小餐车 `M n` |
| 4 | GrandKitchen | 18×10 | 两个砧板、两个炉灶、一台烤箱、一辆餐车 |

地图字符图例（**粗体**是这次新增的）：

| 字符 | 含义 | 字符 | 含义 |
|---|---|---|---|
| `#` | 墙 | `.` | 地板 |
| `c` | 面包胚取料箱 | `g` | 生菜取料箱 |
| `t` | 番茄取料箱 | `m` | 肉饼取料箱 |
| **`z`** | **芝士取料箱** | `C` | 没配食材的取料点（测试用） |
| `B` | 砧板 | `S` | 炉灶 |
| **`O`** | **烤箱** | `P` | 装盘台 |
| `V` | 出餐口 | `X` | 垃圾桶 |
| `1` `2` | 1 号 / 2 号玩家出生点 | **`M` `n`** | **小餐车的第一格 / 第二格（成对出现）** |

> 后来修规则时又加了字符 `=`：**静止的普通台面**（能放盘子、放食材，端着盘子也能对着它装盘），四张地图最下面一行、垃圾桶两侧都有几块。见 [`Polish-Log.md`](../archive/Polish-Log.md) 第 1 节。

---

## 5. 新工位：烤箱；新食材：芝士；3 道新菜

### 5.1 烤箱（`StationKind::kOven`）

- 烤箱只收**面包胚**（`IngredientKind::Bun`），放别的食材会被拒绝（`kWrongIngredient`）。
- 面包胚放进去自动开始烤：
  - **4 秒**烤香：`heatState` 从 `Unheated` 变成 `Cooked`，显示 `Toasted Bun`，图标是烤面包；
  - 从开始加热算起 **9 秒**烤焦：`Burnt`，显示 `Burnt Bun`，图标是焦黑的面包；
  - 烤好的、烤焦的都能取出来；烤焦的做不了菜，只能丢垃圾桶。
- 实现：
  - `StationManager` 新增 `UpdateOven`，常量 `kOvenTime = 4.0f`、`kOvenBurnTime = 9.0f`；
  - `PlaceItem` / `TakeItem` / `GetProgress` / `Update` 都加了烤箱分支；
  - `ItemManager` 的 `CookIngredient` / `BurnIngredient` 允许面包胚（以前只允许肉饼）。

### 5.2 芝士（`IngredientKind::Cheese`）

- 从芝士箱 `z` 拿出来就是成品，不用切也不用加热，直接可以装盘（`IsIngredientReady` 对芝士直接返回 true）。

### 5.3 三道新菜（`Classes/Recipe.cpp`）

| 编号 | 名字 | 需要的食材 | 图标 |
|---:|---|---|---|
| 5 | 芝士汉堡 `kCheeseBurger` | 面包胚 + 熟肉饼 + 芝士 | `food/cheese_burger.png` |
| 6 | 烤面包汉堡 `kToastedBurger` | 烤香面包胚（`Cooked`）+ 熟肉饼 | `food/toasted_burger.png` |
| 7 | 豪华烤堡 `kToastedDeluxe` | 烤香面包胚 + 熟肉饼 + 切好的生菜 + 切好的番茄 | `food/toasted_deluxe.png` |

> 小提醒：烤香的面包胚和生面包胚是同一种食材 `Bun`，靠 `heatState` 区分（`Cooked` = 烤香）。所以拿生面包胚去做「烤面包汉堡」是不算的。

---

## 6. 动态工位：小餐车

- 地图里用成对的 `M` 和 `n` 来写：`M` 是第一格，它后面遇到的第一个 `n` 就是它的第二格。一对配完才会开始配下一辆。
- 它其实就是一个普通台面（`StationKind::kCounter`），能放东西、取东西；区别是它会动：
  - 一个来回 **8 秒**（`movePeriod = 8.0f`）；
  - 前 4 秒在第一格，后 4 秒在第二格，到点直接换格（画面上一格一格地跳，不是平滑滑过去）。
- 工位编号不变：放在上面的东西、加工进度都跟着编号走，不会因为换格就掉。
- 它占着的那一格人走不进去；换格以后原来那格就能走了。
- 如果人正好站在它要去的格子，餐车照样会换过去（两个人叠在同一格），人往别的格子走就能出来，不会卡死 —— 这次没有做「把玩家推开」的逻辑，属于已知的小瑕疵，不影响游玩。

---

## 7. 连续出餐奖励（连击）

规则（`Classes/Required/GameSession.cpp`）：

- 两次成功交单的间隔 **≤ 30 秒**（按本局已经过的秒数算），就算连击；超过 30 秒没交下一单，连击从 1 重新开始。
- 第 1 单：正常得分，无奖励（`comboCount = 1`）。
- 第 2 单：**+5**；第 3 单：**+10**；第 4 单：**+15**；第 5 单及以后：**+20**（封顶 4 步 × 5 分）。

| 连击 | 额外奖励 |
|---:|---:|
| 1（第 1 单） | +0 |
| 2 | +5 |
| 3 | +10 |
| 4 | +15 |
| 5 及以上 | +20（封顶） |

- 数据在哪：
  - `CommandOutcome`（`Interface/OrderTypes.h`）新增 `comboCount`（这次是第几连）和 `comboBonus`（这次额外多拿了多少分）；`scoreDelta` 已经包含连击奖励。
  - `GameSnapshot`（`Interface/GameSnapshot.h`）新增 `comboCount`：超过 30 秒没续上就显示 0，HUD 就不显示连击。
- 界面上：右侧栏时间/分数下面显示 `COMBO xN`（黄色，N ≥ 2 才显示）；交单成功时提示 `Order delivered! +20 points  (COMBO x2, +5 bonus)` 这样的话；超时没续上就消失。
- 因为连击，`tests/test_kitchen_flow.cpp` 里的预期分数也相应改了（现在把连击奖励算进去了）。

---

## 8. 界面和图标

### 8.1 界面变化

> 下表是这一轮（界面美化之前）的界面。之后的界面重做（背景图、圆角按钮、纸卡订单、全中文文案）见 [`Polish-Log.md`](../archive/Polish-Log.md) 第 6、7 节。

| 位置 | 变化 |
|---|---|
| 主菜单 | 标题两边放了厨师和汉堡图标；按钮改成 `Play (Solo / 2 Players Co-op)`、`Windows LAN`、`Quit`；下面写着键位提示 |
| 选关界面 | 顶部 `1 Player` / `2 Players (Co-op)` 切换；关卡卡片显示时长、目标分、地图号和前 3 道菜的图标 + 名字 |
| 游戏内右侧栏 | 时间、分数、连击（最后 10 秒时间数字变红提醒）；当前订单（每道菜有图标、菜名、剩余秒数、需要的食材）；`P1`/`P2` 手持物（图标 + 名字） |
| 暂停 / 结算弹窗 | 联机时跟着主机快照自动弹出、自动收起：任意一边暂停两边同时出暂停页，恢复 / 重开两边一起继续 |
| 游戏内左下 | 两行操作提示：`WASD Move | SPACE Use` 和 `Co-op P2: Arrows | ENTER` |
| 地图上 | 每个工位一块彩色底板 + 图标 + 英文名（`Bun`、`Lettuce`、`Chop`、`Stove`、`Oven`、`Plate`、`Serve`、`Trash`、`Cart`……）；地板加了浅色格线 |
| 角色 | 圆形色块（1 号蓝、2 号橙）+ 厨师头像（`chef1` / `chef2`）+ 目标工位高亮框（颜色跟着玩家走） |
| 联机界面 | `Windows LAN` 菜单、主机大厅（显示本机 IP 和端口）、加入界面（键盘输 IP）、客户端等待大厅（`Connected!`） |

### 8.2 图标从哪来

- `Resources/icons/` 里的 **29 张** 72×72 图标全部来自 **Twemoji**（Twitter/X 开源的 Emoji 图标集，现在是社区维护的 `jdecked/twemoji`），从它的 jsDelivr CDN 下载的 PNG。
  - 许可：**CC-BY 4.0**（要求署名，署名写在 README 的「图标与素材来源」里）。
  - 清单：`bacon basket bell bento bread burger check cheese chef1 chef2 chef3 cooking cross fire gamepad globe knife lettuce meat onion package pause plate satellite star stopwatch tomato trash trophy`
  - 其中 17 张现在直接画在界面上/地图上；剩下的是给以后换图或者合成食物图用的素材（比如 `bread`、`cheese`、`fire`、`lettuce`、`tomato` 就被 `make_food_icons.py` 拿来合成新菜图）。
- `Resources/food/` 里原来的 **13 张** 192×192 食物图是 B（shiboyu）在 `feature/cooking` 里加的；这次新增 **6 张**：
  - `cheese.png`：直接用 Twemoji 的 cheese；
  - `toasted_bun.png`：面包 + 小火苗角标；
  - `burnt_bun.png`：面包压暗 + 焦斑；
  - `cheese_burger.png`：汉堡 + 芝士角标；
  - `toasted_burger.png`：汉堡 + 火苗角标；
  - `toasted_deluxe.png`：汉堡 + 火苗 + 生菜 + 番茄四个角标。
  - 这 6 张不是手画的，是 `tools/make_food_icons.py`（Python + Pillow）合成的，脚本就在仓库里，想改角标位置、大小改那几个数字重跑一遍就行。
- `Resources/ui/` 里的 **33 张** 界面贴图（主菜单 / 选关背景、九宫格按钮与面板、弹窗、关卡卡片、侧栏底板、9 种工位底座、地板与墙、进度条、光晕 / 高亮 / 光环 / 影子）是后来界面美化时**原创**的，由 `tools/make_ui_assets.py` 用 Python PIL 生成，不含第三方素材；详见 [`Polish-Log.md`](../archive/Polish-Log.md) 第 5 节。

### 8.3 怎么自己改图 / 换图（一步步来）

1. **准备图片**
   - 界面和工位图标：放 `Resources/icons/`，建议 72×72 的 PNG（透明底最好）。
   - 食材和菜品图：放 `Resources/food/`，统一 192×192 的 PNG。
   - 找现成的：Twemoji（CC-BY 4.0）的图可以从 `https://cdn.jsdelivr.net/gh/jdecked/twemoji@latest/assets/72x72/<码位>.png` 下载，比如 `1f9c0.png` 是芝士；或者去 `https://github.com/jdecked/twemoji` 找。
   - 自己画 / 用别的图：注意许可，用了 CC-BY 的要署名。
2. **改代码里引用的路径**（就这几个地方，都是写死文件名的）：
   - 菜和食材的样子：`Classes/FoodPresentation.cpp` 里的 `GetFoodVisual()`（食材各状态的图）和 `GetBurgerIcon()`（每道菜的图）。
   - 工位图标：`Classes/KitchenScene.cpp` 里的 `StationIconPath()`。
   - 玩家头像：`Classes/KitchenScene.cpp` 里的 `PlayerIconPath()`。
   - 菜单/界面上的图：`Classes/Required/GameUi.cpp` 里搜 `AddFoodIcon(*scene, "icons/...`，换成新文件名即可。
3. **重新编译**：`cmake --build win32-build --config Debug --target Overcooked --parallel 8`。CMake 会把 `Resources/` 整个同步到运行目录，不用手动复制。
4. **新菜想合成图**：改 `tools/make_food_icons.py`，在仓库根目录运行：
   ```bash
   pip install pillow
   python tools/make_food_icons.py
   ```
   它会读 `Resources/icons/` 里的 Twemoji 原图，写出 `Resources/food/` 里的 6 张合成图。
5. **界面贴图想改颜色 / 圆角**：改 `tools/make_ui_assets.py`，再在仓库根目录运行 `python tools/make_ui_assets.py`，会重新生成 `Resources/ui/` 下的 33 张图（背景、九宫格按钮 / 面板、弹窗、关卡卡片、工位底座、地板、进度条等）。

---

## 9. 这次改了哪些文件（逐个说清楚）

### 9.1 新增文件

| 文件 | 干什么的 |
|---|---|
| `Interface/NetProtocol.h`、`Classes/NetProtocol.cpp` | 联机消息格式 + 编码/解码 |
| `Interface/NetSocket.h`、`Classes/NetSocket.cpp` | TCP 套接字封装（Winsock、非阻塞、分帧） |
| `Interface/NetSession.h`、`Classes/NetSession.cpp` | `NetHostSession`（主机）/ `NetClientSession`（客户端） |
| `tests/EnhancementTest.cpp` | 新功能测试：新地图、动态工位、烤箱、新菜谱、连击、双人、关卡校验（58 项） |
| `tests/NetTest.cpp` | 联机测试：序列化往返、坏数据、本机回环真连一次全流程（29 项） |
| `Resources/icons/*.png` | 29 个 Twemoji 图标 |
| `Resources/food/cheese.png` 等 6 张 | 新食材 / 新菜品图 |
| `tools/run_tests.sh` | 一键跑全部 12 套单元测试 |
| `tools/make_food_icons.py` | 合成 6 张新食物图的脚本（也演示了怎么改图） |
| `tools/lan_smoke_test.ps1` | 开两个窗口自动点菜单 + 按键，验证联机（截图存到 `%TEMP%\overcooked_lan_smoke`） |
| `docs/Enhancement.md` | 本文档 |
| `docs/A-Work.md` | A 的个人部分说明（角色、输入、地图、场景、联机） |

### 9.2 修改的文件

| 文件 | 改了什么 |
|---|---|
| `CMakeLists.txt` | Windows 下链接 `ws2_32`（联机用的 Winsock 库） |
| `Classes/AppDelegate.cpp` | 固定 `setContentScaleFactor(1.0f)`，修掉窗口最大化后画面被放大裁掉的问题 |
| `Interface/ItemTypes.h` | `IngredientKind` 加 `Cheese` |
| `Interface/Station.h` | `StationKind` 加 `kOven`，`kStationKindCount` 8 → 9，`StationKindName` 加 Oven |
| `Classes/ItemManager.cpp` | 允许创建芝士；`IsIngredientReady` 芝士直接可装盘；面包胚可以加热/烤焦 |
| `Interface/StationManager.h`、`Classes/StationManager.cpp` | 烤箱：`UpdateOven`、`kOvenTime`、`kOvenBurnTime`，放/取/进度/每帧更新都支持烤箱 |
| `Interface/Recipe.h`、`Classes/Recipe.cpp` | 3 个新菜谱编号；`toastedBun`、`cheese` 两种食材要求；新增 3 道菜 |
| `Classes/FoodPresentation.cpp` | 面包胚 烤香/烤焦 两种外观；芝士外观；3 个新菜的图标 |
| `Interface/MapDefinition.h` | 动态工位字段（`moves`、`patrolCell`、`movePeriod`）、`CellAt()`、`FindStationAt(cell, elapsed)`、`IsWalkable(col,row,elapsed)` |
| `Classes/MapDefinition.cpp` | 图例加 `O`、`z`、`M`/`n`；一号图补上 2 号出生点；新增三号图、四号图 |
| `Interface/PlayerManager.h`、`Classes/PlayerManager.cpp` | `SetElapsedSeconds` / `GetElapsedSeconds`；移动碰撞、交互目标、距离判断都按当前时间算动态工位 |
| `Interface/OrderTypes.h` | `CommandOutcome` 加 `comboCount`、`comboBonus` |
| `Interface/GameSnapshot.h` | `StationView` 加 `cell`（工位此刻所在的格）；`GameSnapshot` 加 `comboCount` |
| `Interface/LevelConfig.h`、`Classes/Required/LevelConfig.cpp` | `playerCount` 字段（构造参数默认 1）；新增关卡 3（Oven Special）和 4（Grand Feast）；`IsValidLevel` 校验玩家数和出生点 |
| `Interface/GameSession.h` | 加虚函数 `takePendingOutcome()`（联机客户端取主机回传的操作结果；本地对局没有） |
| `Classes/Required/GameSession.cpp` | 连击窗口与奖励；按玩家号分移动槽；每帧把 elapsed 写给 PlayerManager；快照填 `comboCount` 和工位 `cell`；暂停/结束按玩家数清指令 |
| `Interface/KitchenScene.h`、`Classes/KitchenScene.cpp` | `localPlayerMask` 参数；按快照画工位（含动态餐车，用签名判断避免每帧重画）；工位图标 + 名字；双人配色 + 厨师头像；每帧给本机控制的每个玩家收集命令；联机时取主机回传的结果；暂停弹窗挡住时也每帧把最新快照交给界面（联机暂停同步） |
| `Classes/Required/GameUi.cpp` | 新主菜单；选关 1P/2P 切换 + 关卡卡片带菜图；HUD 加连击、P1/P2 手持、最后 10 秒变红；`Windows LAN` 菜单、主机大厅、加入界面、客户端大厅；暂停/结算弹窗跟着快照自动开关（联机暂停同步）；`stopKitchen` / `resetNetworkSessions` 拆开，避免联机时误销毁对局 |
| `tests/RecipeTest.cpp` | 菜谱数 4 → 7 |
| `tests/FoodDeliveryTest.cpp` | 烤面包名字判断、新菜图标、食物图数量 13 → 18 |
| `tests/test_kitchen_flow.cpp` | 连击分数、烤箱、按时间算动态工位（寻路时被餐车挡住会绕路） |

### 9.3 新增资源

| 文件 | 来源 |
|---|---|
| `Resources/icons/` 29 张 PNG | Twemoji（CC-BY 4.0） |
| `Resources/food/cheese.png` | Twemoji `cheese` |
| `Resources/food/toasted_bun.png`、`burnt_bun.png`、`cheese_burger.png`、`toasted_burger.png`、`toasted_deluxe.png` | `tools/make_food_icons.py` 用 Twemoji 原图合成 |
| `docs/screenshots/*.png` | 本机实际运行截图（主菜单、选关、联机主机大厅、厨房、联机客户端） |

---

## 10. 测试与验证

### 10.1 自动测试（不用引擎、不用开窗口）

在仓库根目录执行：

```bash
bash tools/run_tests.sh
```

会依次编译并运行 12 套测试（用 g++，需要 MinGW 或系统里的 g++）：

| 套件 | 文件 | 这次的结果 |
|---|---|---|
| player_manager | `tests/test_player_manager.cpp` | 80 项全过 |
| item_manager | `tests/ItemManagerTest.cpp` | 39 项全过 |
| recipe | `tests/RecipeTest.cpp` | 31 项全过（菜谱变 7 道） |
| station | `tests/StationManagerTest.cpp` | 206 项全过 |
| gameplay | `tests/test_gameplay.cpp` | 通过 |
| kitchen_flow | `tests/test_kitchen_flow.cpp` | 4 关全流程跑通（含连击、烤箱、动态工位绕路） |
| single_cook | `tests/SinglePlayerCookingTest.cpp` | 通过（17.509 秒做完一个基础汉堡，得分 100，清盘 1 次） |
| food_delivery | `tests/FoodDeliveryTest.cpp` | 7 道菜 + 食物图资源检查通过 |
| recovery | `tests/CookingRecoveryTest.cpp` | 6 项全过 |
| duo | `tests/DuoSessionTest.cpp` | 6 项全过 |
| **enhancement（新）** | `tests/EnhancementTest.cpp` | 58 项全过 |
| **net（新）** | `tests/NetTest.cpp` | 29 项全过 |

> 界面美化 / 全中文化 / 规则修正之后又跑了一遍：逻辑测试（除 `net` 外 11 套）全部通过；`net` 套件在 Linux 沙盒里因缺 Windows 的 `ws2_32` 编译不过（在 Windows 上照常）。逐次记录见 [`Polish-Log.md`](../archive/Polish-Log.md) 第 8 节。

`tests/EnhancementTest.cpp` 测了这些：

- 地图 3、4 存在，各有两个出生点，取料箱都配了食材，有烤箱、芝士箱、动态餐车；
- 动态工位：第 0 秒在起点、半周期在第二格、一周期回到起点，`FindStationAt` / `IsWalkable` 按时间算得对；
- 餐车停着时人走不进它占的格；餐车离开后能走过去；
- 烤箱：不收肉饼；面包胚 2 秒还没熟、4 秒烤香、进度在 0~1、烤过头会焦、焦了也能取出来；
- 新菜谱：芝士汉堡、烤面包汉堡（必须是烤香的面包胚）判定正确，生面包胚仍然算基础汉堡；
- 连击：第 1 单原价 15 分不算连击；30 秒内第 2 单连击变 2、多 +5、总分对得上；超时清零；封顶 +20；
- 双人：第一关也能开双人局；不存在的玩家号不会干扰别人；三人配置被拒绝。

`tests/NetTest.cpp` 测了这些：

- 快照、指令、操作结果、开局消息编码再解码，内容完全一样；
- 截断的、太短的、乱码的消息被拒绝（不会崩）；
- 同一个进程里开一个主机和一个客户端，通过 `127.0.0.1` 真连一次：主机监听 → 客户端连上 → 主机开第三关 → 客户端收到开局 → 客户端让 2 号玩家往右走（主机收到并执行、两边位置一致）→ 客户端交互后拿到主机回传的结果 → 暂停 / 继续 → 重开 → 客户端退出、主机断开。

### 10.2 真机运行验证（开了两个窗口）

除了单元测试，还在 Windows 上真的把游戏开了两个窗口跑过（用的是 `tools/lan_smoke_test.ps1` 自动点菜单 + 按键 + 截图）：

1. 左边窗口当主机：`Windows LAN` → `Host a game`，大厅显示本机 IP 和端口 27420（`docs/screenshots/lan-host.png`）；
2. 右边窗口当客户端：`Windows LAN` → `Join a game` → 直接 `Connect`（127.0.0.1）；
3. 主机进入选关界面（`docs/screenshots/level-select.png`），点第一关 `Training Kitchen`；
4. 两边同时进入厨房（`docs/screenshots/kitchen.png` 主机视角，`docs/screenshots/lan-client.png` 客户端视角）；
5. 客户端按住方向键右：2 号玩家往右走了一小段（右边紧挨着垃圾桶那一格，走到格子边界就被挡住了），主机和客户端画面里 2 号的新位置一模一样 —— 说明按键发到了主机、主机又把新位置同步回来了；
6. 客户端按回车：客户端显示 `Your hands are empty`（主机回传的操作结果）；
7. 联机暂停：主机点 `Pause` → 主机和客户端同时弹出 `Paused` 暂停页；主机点 `Resume` → 两边同时回到游戏；客户端点 `Pause` → 主机也弹出暂停页；客户端点 `Resume` → 两边一起继续。

截图都在 `docs/screenshots/` 里（下面都是界面美化之前的旧界面，英文提示；新界面需要在本机重新编译后运行查看）：

| 文件 | 内容 |
|---|---|
| `main-menu.png` | 主菜单（带图标） |
| `level-select.png` | 选关界面（4 关 + 1P/2P 模式） |
| `kitchen.png` | 厨房画面（第一关，双人模式） |
| `lan-host.png` | 联机主机大厅（显示本机 IP、端口 27420） |
| `lan-client.png` | 联机客户端画面（2 号玩家按回车后的提示） |

### 10.3 编译

- Visual Studio 2026 + CMake（`-G "Visual Studio 18 2026" -A Win32`）：Debug 版编译通过，产物 `win32-build/bin/Overcooked/Debug/Overcooked.exe`。
- 构建命令和原来一样，没变（见 README「构建与运行」）。

---

## 11. 已知限制与以后可以做的事

| 限制 | 说明 | 以后怎么做 |
|---|---|---|
| 联机只有 2 人 | 1 主机 + 1 客户端 | `NetHostSession` 里把 `client_` 改成数组、`playerCount` 改成 3 或 4 即可扩 |
| 联机没有断线重连 | 掉线回主菜单 | 客户端重连后由主机重新发 `kStartLevel` + 快照 |
| 小餐车跳格 | 换格是一帧内跳过去，不是滑动 | 在 `CellAt` 里把位置算成连续值（配合像素坐标插值） |
| 如果人站在餐车要去的格子 | 会叠在一起，不会卡死 | 换格前检查那一格有没有人，有人就晚半拍再换 |
| 没有音效 | —— | 用 `SimpleAudioEngine` 放 `Resources/` 里的音效，操作成功/失败/出餐/倒计时各一个 |
| 不支持手柄 | —— | `InputMapper` 的 `KeyBindings` 是读键盘，可以再加一套手柄映射 |

---

## 12. AI 辅助说明

这次最终优化（联机、同屏双人、新地图/关卡、烤箱与芝士、动态餐车、连击、图标、测试和文档）是在 AI 编程助手（Claude）的协助下完成的。涉及的新增和修改文件就是上面第 9 节列的那些；使用的对话记录按要求随作业单独提交。

之后的界面美化、全中文化与规则修正（记录见 [`Polish-Log.md`](../archive/Polish-Log.md)）同样由 AI 编程助手（Claude）协助完成：`Resources/ui/` 贴图与 `tools/make_ui_assets.py`、`Classes/Required/GameUi.cpp` 重写、`Classes/KitchenScene.cpp` 重做，以及 `StationManager` / `Kitchen` / `OrderSystem` / `GameSession` 里的规则修正。

其余模块（B 的食材/工位/菜谱、C 的订单/流程/界面）的说明见 `docs/B-Cooking.md`、`docs/B-Serving-Update.md`、`docs/Integration-5.10.4.md`、`Interface/overcooked-C-interface-delivery.md`。

---

## 13. 后续一轮：界面美化、全中文化、规则修正

这一轮不在本文档里展开，逐项记录（改前 / 改后对照、涉及文件、验证记录、本机还要做的事）都在 [`Polish-Log.md`](../archive/Polish-Log.md)。这里只列要点：

| 事项 | 要点 |
|---|---|
| 规则修正：盘子与装盘 | 装盘台是不限量的盘子堆；普通台面（新地图字符 `=`）能放盘、装盘；端着盘子可以直接从切菜台 / 炉灶 / 烤箱 / 普通台面 / 食材箱装盘；小餐车的操作目标跟着车走 |
| 规则修正：没有订单就结算 | 订单全部交完或全部过期后立刻结束本局（`OrderSystem::allOrdersFinished()`），不再空等倒计时 |
| 全中文化 | 主菜单、选关、信息栏、暂停 / 结算弹窗、联机界面、工位名牌、拒绝原因、食物名、菜名、关卡名、窗口标题全部改成中文 |
| 界面美化 | `Resources/ui/` 33 张原创贴图（`tools/make_ui_assets.py` 生成）；`KitchenScene.cpp` 换成贴图地板 / 墙 / 工位底座 + 中文名牌 + 厨师图 + 手持物 + 高亮 + 进度条 + 得分飘字；`GameUi.cpp` 整文件重写为背景图 + 圆角按钮 + 卡片 + 弹窗 |
| 素材来源 | `Resources/ui/*.png` 为原创（PIL 生成）；`Resources/icons/*.png` 仍是 Twemoji（CC-BY 4.0，署名见 README 第十一节）；没有使用正版《胡闹厨房》的任何资源 |
| 文档 | 新增 `docs/Polish-Log.md`；`README.md` 已同步成新的中文界面文案与新规则 |
