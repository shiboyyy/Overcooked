> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 改动记录 · 界面美化、全中文化与规则修正

> 这份记录跟着改动同步写：每完成一块就补一条，写清「改了什么、为什么、改了哪些文件、怎么验证的」。
> 之前那一轮的联机/新玩法/图标说明在 [`Enhancement.md`](../archive/Enhancement.md)；这一轮的重点是：
> 修掉不符合《胡闹厨房》规则的玩法问题、把界面文字全部换成中文、把画面从色块换成有贴图和动效的界面。
>
> 记录时间：2026-12-22

---

## 进度一览

| # | 事项 | 状态 | 涉及文件 |
|---:|---|---|---|
| 1 | 规则修正：盘子不限量、台面可放盘可装盘、端着盘子直接装盘 | ✅ 完成 | `Classes/StationManager.cpp`、`Classes/Required/Kitchen.cpp`、`Interface/StationManager.h`、`Classes/MapDefinition.cpp` |
| 2 | 规则修正：订单全部结束后立即结算，不再空等倒计时 | ✅ 完成 | `Interface/OrderSystem.h`、`Classes/Required/OrderSystem.cpp`、`Classes/Required/GameSession.cpp` |
| 3 | 规则修正：动态餐车的操作目标格子跟着车走 | ✅ 完成 | `Classes/PlayerManager.cpp` |
| 4 | 玩法文字中文化（工位名、拒绝原因、食物名、菜名、关卡名、窗口标题、`+N分`） | ✅ 完成 | `Interface/Station.h`、`Interface/PlayerTypes.h`、`Classes/FoodPresentation.cpp`、`Classes/Required/LevelConfig.cpp`、`Classes/AppDelegate.cpp` |
| 5 | 新的原创界面贴图 `Resources/ui/`（33 张）和生成脚本 | ✅ 完成 | `Resources/ui/*.png`、`tools/make_ui_assets.py` |
| 6 | 厨房场景重做：贴图地面、工位底座与中文名牌、厨师小人、手持物、呼吸高亮、进度条、交互动作、得分飘字 | ✅ 完成 | `Interface/KitchenScene.h`、`Classes/KitchenScene.cpp` |
| 7 | 界面重做：主菜单、选关、游戏内信息栏、暂停/结算弹窗、联机界面 —— 全部中文 + 新贴图按钮/面板 | ✅ 完成 | `Classes/Required/GameUi.cpp` |
| 8 | 同步更新 `README.md`、`Enhancement.md` 的说明与素材来源 | ✅ 完成 | `README.md`、`docs/Enhancement.md` |
| 9 | 跑全部自动测试、语法检查、清理临时文件 | ✅ 完成 | `tests/`、`tools/run_tests.sh` |

---

## 1. 规则修正（一）：盘子与台面

**现象**：玩的时候会遇到「没有空位放盘子」。具体是：装盘台上已经放着一个盘子时，空手再去装盘台就拿不到新盘子（被当成「工位被占用」拒绝）；普通台面上放着盘子也不能往里装食材；手里端着盘子走到放着食材的工位前，也没法把食材直接装进盘子。这几条和《胡闹厨房》的规则都不一样。

**改法**（都在 `StationManager` / `Kitchen` 两个类里）：

| 原来 | 现在 | 位置 |
|---|---|---|
| 装盘台上已有物品时拒绝发新盘子 | 装盘台就是一个**不限量的盘子堆**：台面上放着盘子，空手照样能再领一个 | `StationManager::SupplyPlate` |
| 只有装盘台能执行「食材装进餐盘」 | **装盘台**和**放着餐盘的普通台面**都可以装盘 | `StationManager::AssembleDish` |
| 端着餐盘只能把盘子放到台面上 | 新增 `PlateFromStation`：端着餐盘走到放着食材的**台面 / 切菜台 / 炉灶 / 烤箱**前，把加工好的食材直接装进手里的盘子，工位随即清空；正在加工中的食材拒绝（提示「还在加工」） | `StationManager::PlateFromStation`（新函数） |
| 端着餐盘到食材箱前被当成「手满」 | 新增 `PlateFromCrate`：端着餐盘可以直接从食材箱取一份食材装进盘子；装不进去（没切、没熟、重复、盘满）就把这份食材撤掉，盘子保持原样并给出原因 | `StationManager::PlateFromCrate`（新函数）、`Kitchen::interact` |
| 除了装盘台以外，手拿食材只能「放下」 | 手拿食材时，往**放着餐盘的普通台面**上放也是装盘 | `Kitchen::transfer` |
| 端着餐盘取料被判定「手满」 | 端着餐盘不算手满，只有手里拿着食材才算 | `Kitchen::interact`（`holdingPlate` 判断） |

**配套的地图改动**（`Classes/MapDefinition.cpp`）：

- 地图文本新增一个字符 `=`：**静止的普通台面**（`StationKind::kCounter`）。之前只有会动的 `M` 才是台面，静止的一块都没有，所以「台面上放盘子 / 端着盘子直接装盘」根本没有地方用。
- 四张地图（`map1` ~ `map4`）最下面一行都加了几块 `=`，位置在垃圾桶左右两侧，不挡路。
- 文件头的地图字符说明补上了 `=` 这一行。

**测试**（`tests/StationManagerTest.cpp`、`tests/test_kitchen_flow.cpp`）：补了这些用例 —— 装盘台有盘子时还能再领盘子；台面上放盘子能装盘；端着盘子从工位 / 食材箱装盘；端着盘子取料不被拒绝；正在加工的工位拒绝直接装盘。

---

## 2. 规则修正（二）：没有订单就立刻结算

**现象**：时间还剩几秒，但订单已经全部交完或全部过期，这时就没有任何事可以做了，游戏却还要玩家对着空厨房等倒计时走完。

**改法**：

- `Interface/OrderSystem.h` 新增虚函数 `bool allOrdersFinished() const`（默认返回 `false`，不影响其他实现）。
- `Classes/Required/OrderSystem.cpp` 实现它：**计划里的订单都出过了**（`orders_.size() >= schedule_.size()`）**并且没有一张处于「进行中」**，才算全部结束。还有没到出单时间的订单时返回 `false`，所以不会提前结束。
- `Classes/Required/GameSession.cpp` 两处检查：
  1. 每帧推进时：`elapsed >= durationSeconds || orders->allOrdersFinished()` → 进入 `RoundPhase::Finished`，并清掉移动指令；
  2. 刚交完一单时：如果这张是最后一张单，**这一下就结束**，不用等下一帧。
- 结算流程、分数统计、界面上的结算弹窗都沿用原来的（`Finished` 之后走同一套结果页）。

**测试**（`tests/StationManagerTest.cpp` / `tests/` 下的会话测试）：验证最后一单交付后 `phase == Finished`；订单全部过期后推进一帧也会结束；还有未出单的订单时不会提前结束。

---

## 3. 规则修正（三）：会动的小餐车

`Classes/PlayerManager.cpp` 的 `RefreshTarget` 里，玩家的「操作目标格子」原来取的是工位的固定格子。会动的餐车（`M`）每隔几秒换一格，于是高亮和「面前有没有工位」的判断会留在原地。现在改成取 `station->CellAt(elapsedSeconds_)`，跟着车此刻的位置走。

---

## 4. 玩法文字中文化

| 内容 | 文件 | 例子 |
|---|---|---|
| 工位类型名 | `Interface/Station.h` | `Crate` → `食材箱`、`CuttingBoard` → `切菜台`、`Oven` → `烤箱`…… |
| 玩家被拒绝的原因 | `Interface/PlayerTypes.h` | `Your hands are empty` → `手里是空的，需要先拿东西`、`Too far away` → `离得太远了`…… |
| 食物显示名 | `Classes/FoodPresentation.cpp` | `Patty` → `肉饼`、`Chopped Lettuce` → `切好的生菜`、`Burnt Patty` → `焦肉饼`…… |
| 订单格式 | `Classes/FoodPresentation.cpp` | `FormatBurgerOrder` 末尾加 `分`：`基础汉堡 +15分` |
| 关卡名 | `Classes/Required/LevelConfig.cpp` | `Training Kitchen` → `新手厨房`、`Dinner Rush` → `晚餐高峰`、`Oven Special` → `烤箱特辑`、`Grand Feast` → `豪华盛宴` |
| 窗口标题 | `Classes/AppDelegate.cpp` | `Overcooked` → `胡闹厨房` |
| 菜谱名 | `Classes/Recipe.cpp`（上一轮已改） | 基础汉堡、生菜汉堡、番茄汉堡、豪华汉堡、芝士汉堡、烤面包汉堡 |

对应地改了断言英文文本的测试（`tests/FoodDeliveryTest.cpp` 等）。

---

## 5. 新的原创界面贴图 `Resources/ui/`

正版《胡闹厨房》的美术素材受版权保护，不能照搬。这一轮的界面贴图全部是**用 Python（PIL）脚本现画的原创图**，生成脚本是 `tools/make_ui_assets.py`，重跑 `python3 tools/make_ui_assets.py` 就能整套重新生成。

| 文件 | 尺寸 | 用途 |
|---|---|---|
| `bg_menu.png` / `bg_select.png` | 960×640 | 主菜单、选关界面的背景 |
| `sidebar.png` | 238×640 | 游戏内右侧信息栏底板 |
| `tile_floor_a.png` / `tile_floor_b.png` / `tile_wall.png` | 64×64 | 厨房地板（深浅棋盘格）和墙 |
| `station_*.png`（crate、cutting、stove、oven、plate、serving、trash、counter、cart） | 60×60 | 9 种工位的底座 |
| `card.png` / `card_paper.png` / `dialog.png` / `pill.png` | 九宫格 | 面板、订单纸卡、弹窗、小标签 |
| `btn_orange.png` / `btn_teal.png` / `btn_slate.png`（各带 `_pressed`） | 64×64，九宫格 | 主按钮、次按钮、普通按钮的常态 / 按下态 |
| `card_level.png` / `card_level_hl.png` | 400×112 | 选关界面的关卡卡片（常态 / 高亮） |
| `glow.png` / `highlight.png` / `actor_ring.png` / `shadow.png` | —— | 光晕、格子高亮框、玩家脚下光环、影子 |
| `bar_bg.png` / `bar_fill.png` | 52×10 / 44×6 | 加工进度条底和填充 |

九宫格参数（`Scale9Sprite` 的 `capInsets`）：`card` / `card_paper` 边距 16，`dialog` 边距 30，按钮边距 18，`pill` 为 `Rect(16,15,32,2)`。

**素材来源与许可**：

- `Resources/ui/*.png`：本项目原创，由 `tools/make_ui_assets.py` 用 PIL 生成，无第三方版权。
- `Resources/food/*.png`：13 张是 B（shiboyu）在 `feature/cooking` 里做的；另外 6 张（`cheese`、`toasted_bun`、`burnt_bun`、`cheese_burger`、`toasted_burger`、`toasted_deluxe`）是 `tools/make_food_icons.py` 用 Twemoji 图标合成的，所以跟随 Twemoji 的 CC-BY 4.0 署名（见 `README.md`）。
- `Resources/icons/*.png`：来自开源项目 **Twemoji**（Twitter / X，CC-BY 4.0）的 72×72 PNG 原图，是上一轮加的，这一轮没有改动；许可与署名见 `README.md` 和 `Enhancement.md` 第 8 节。
- 没有使用正版《胡闹厨房》的任何图片、图标或字体文件。

---

## 6. 厨房场景重做（`KitchenScene`）

**目标**：原来整个厨房是 `DrawNode` 画的色块，分不清哪是墙哪是地、工位是干什么的、人在干什么。现在改成有贴图、有动画的场景，并且操作有没有成功一眼能看出来。

| 部分 | 改前 | 改后 |
|---|---|---|
| 地面 / 墙 | 纯色色块 + 格线 | `tile_floor_a/b` 棋盘格地板，`tile_wall` 墙（贴图缺失时仍退回色块） |
| 工位 | 色块 + 英文缩写 | 每种工位一张 60×60 底座贴图 + 上方的**中文名牌**（食材箱箱上直接写食材名）+ 工位图标（食材类工位用食材图） |
| 工位上的物品 | 彩色小方块 | 真正的食物图（`Resources/food/` 或图标），完成菜品的盘子显示对应汉堡图 |
| 进度条 | 细线 | `bar_bg.png` + `bar_fill.png` 圆角进度条，按状态变色：加工中黄色、切完绿色、熟了橙色、焦了深色 |
| 玩家 | 带编号的圆 | 影子 + 脚下光环 + 厨师图（1 号 `chef1`、2 号 `chef2`，朝左会镜像）+ 中文名牌「1号 / 2号」 |
| 手持物 | 无 | 厨师头顶显示手里拿着的东西（同样用食物图） |
| 操作目标 | 单色方块 | `highlight.png` 白色高亮框，按玩家上色（1 号黄绿、2 号绿），上下轻微呼吸（缩放 + 透明度脉动） |
| 交互反馈 | 看不出来 | **成功**：厨师弹一下（放大再回弹，`EaseBackOut`）；**失败**：厨师左右晃一下。出餐成功时在出餐口飘出 `+N 分`，有连击再加一行 `连击 xN  +B 分`，上飘后淡出 |
| 字体 | Arial | Windows 下用 `Microsoft YaHei`（微软雅黑），中文显示正常 |

**文件**：

- `Interface/KitchenScene.h`：公有接口没动，私有成员换成 `contentRoot_` 下的 7 个分层节点（地面、工位、工位图标、工位物品、高亮、玩家、飘字），新增 `AnimateAction(player, success)`、`SpawnScorePop(outcome, state)`，`RefreshPlayers` 多了一个可选的快照参数（用来画手持物）。
- `Classes/KitchenScene.cpp`：整文件重写（约 910 行），`update` 里在本地提交指令后按 `outcome.action.success` 决定弹还是晃；联机时结算飘字归给发起交互的玩家。

**验证**：`g++ -std=c++17 -fsyntax-only`（带 cocos2d-x 头文件和存的 GL 头）编译 `Classes/KitchenScene.cpp` 无错误、无警告。

---

## 7. 界面重做（`GameUi.cpp`）

**目标**：把菜单、选关、游戏内信息栏、暂停/结算弹窗和联机界面从「深蓝色底 + 青色文字按钮」换成有背景图、圆角按钮、卡片和图标的中文界面；所有回调、`schedule` 名字（`lan_host_poll`、`lan_client_poll`、`lan_host_levelselect_poll`）和联机流程保持原样，只换外观和文案。

**新增的小工具**（都在 `GameUi.cpp` 的匿名命名空间里）：

| 函数 | 作用 |
|---|---|
| `AddTitle(...)` | 大标题：`setColor` + `enableShadow`，让文字从背景上浮起来 |
| `AddGlow(...)` | 标题 / 结算图标背后的 `ui/glow.png` 柔光 |
| `MakePanel(path, insets, w, h)` | 用 `cocos2d::ui::Scale9Sprite::create(insets, path)` + `setPreferredSize` 做九宫格面板；贴图缺失返回 `nullptr`，调用方画纯色兜底 |
| `AddButton(..., style, w, h, fontSize)` | 圆角贴图按钮：`MenuItemSprite`（常态图 / 按下图）+ 居中的白色文字（带阴影）；`Orange` 主按钮、`Teal` 次按钮、`Slate` 普通按钮 |
| `SetButtonDim(menu, bool)` | 把整个按钮的透明度降到 110，用来标出「当前没选这个」（选人模式开关用） |
| `MakeScreen(backdrop)` | 场景 + 纯色底（z=-3）+ 可选背景图（z=-2） |
| `CompactIngredientName` | 手持栏 / 订单卡上的短食材名（面包、烤面包、焦面包、熟肉饼……） |

**各界面改了什么**：

| 界面 | 改前 | 改后 |
|---|---|---|
| 主菜单 | 纯色底 + 英文文字按钮 | `bg_menu.png` 背景；`glow` + 两位厨师图标夹着 78 号金色大标题「胡闹厨房」；副标题「双人合作烹饪大乱斗」；三个圆角按钮「开始游戏」（橙）/「局域网联机」（青）/「退出游戏」（灰）；底部两行按键说明和一条「装盘台空盘拿不完」的小提示 |
| 选关 | 纯色卡片 + 英文 | `bg_select.png` 背景（顶部有深色标题带）；标题「选择厨房」；两个模式按钮「单人游戏 / 双人同屏」，选中一个另一个变暗，下面的金色小标签同步显示该模式的按键；`pill.png` 做标签底。关卡卡片换成 `card_level.png`（鼠标移上去换 `card_level_hl.png`）：关卡名（24 号白字带阴影）、「时长 ｜ 目标分数 ｜ 地图」、底部按文字宽度排一行本关会出现的菜（汉堡图标 + 菜名，最多排到 384px）；底部「返回」按钮 |
| 游戏内信息栏 | 纯色侧栏 + 英文（No active orders、COMBO xN、WASD Move…） | `sidebar.png` 底图；顶部秒表图标 + 「N 秒  分数 / 目标」（最后 10 秒变红）+ 金色「连击 xN」；小饭盒图标 + 金色「当前订单」；每张订单一律是 `card_paper.png` 浅色纸卡：汉堡图标、菜名 + 分数、右上角倒计时（≤5 秒变红）、两列「食材图标 + 中文要求」；没有订单时显示「暂无订单 / 等待新订单…」；手持两行「1P  空手 / 某食材 / 盘: 生菜·番茄」；反馈行按成功 / 失败两种颜色、显示 3 秒；底部按键说明 + 「暂停」按钮 |
| 暂停弹窗 | 半透明遮罩 + 英文 Paused + 文字按钮 | 更深的遮罩 + `dialog.png` 底板 + `pause.png` 图标 + 标题「已暂停」 + 「继续游戏 / 重新开始本局 / 选择关卡」三个圆角按钮 |
| 结算弹窗 | 奖杯 / 叉 + 英文 Target reached! | `dialog.png` 底板；奖杯或叉子图标压在 `glow` 上；标题「达成目标！」（金）或「未达成目标」（暖红）；「最终得分  N / M」；「再来一局 / 选择关卡」 |
| 联机界面 | LAN Multiplayer、Hosting a LAN game、Join a LAN game 等英文 | 全部中文：主菜单按钮「局域网联机」；「局域网联机」页（地球 + 手柄图标夹着标题、两个大按钮「创建房间（你是 1 号玩家）」「加入房间（你是 2 号玩家）」、两行说明、返回）；创建房间页（「正在创建局域网房间」、你的 IP 地址、端口、「等待 2 号玩家加入…」、取消）；加入页（「加入局域网游戏」、输入提示、大号金色 IP、「用数字和 . 输入 ｜ 退格删除 ｜ 回车连接」、状态行、连接 / 返回）；已连接页（「已连接！」、「等待房主选择厨房…」、离开）；以及「无法监听端口 N」「无法连接到 ip : port」「请先输入 IP 地址。」等错误提示 |

**为了 Windows 显示正确做的几个取舍**（都对照过 cocos2d-x 源码）：

- **描边改阴影**：Win32 系统字体下 `Label::enableOutline` 不生效还会打一条 `CCLOGERROR`，所以新代码只用 `enableShadow`。顺手把 `Classes/KitchenScene.cpp` 里补丁前残留的 5 处 `enableOutline`（1号/2号名牌、提示文字、工位编号、工位名、飘分文字）也换成了 `enableShadow`（飘分文字原本已有阴影，删掉描边那行即可）。
- **不用 `setWidth` + `Overflow::CLAMP`**：对系统字体 `CLAMP` 无效，`setWidth` 反而会触发自动换行。手持栏和反馈行改为控制文案长度（食材名用短名，最长一行约 160px，侧栏可用宽度 188px）。选关卡的菜谱行则反过来用 `getContentSize().width` 量文字宽度再排图标，放不下就停止。
- **每帧变色用 `setColor` 而不是 `setTextColor`**：`setTextColor` 会重建文字纹理，`setColor` 只改顶点颜色；并且用 `statsUrgent` / `orderTimerUrgent` 记住上一帧状态，只在「正常 ↔ 紧急」切换时才调一次。
- **同层节点顺序**：`Scale9Sprite` 的 `capInsets` 是 `Rect(左上角x, 左上角y, 中间宽, 中间高)`（不是常见的 `(left, top, right, bottom)`），`Rect::ZERO` 会被换成四等分，所以四个面板的边距都写成常量：`card_paper (16,16,32,32)`、按钮 `(18,18,28,28)`、dialog `(30,30,36,36)`、pill `(16,15,32,2)`。
- **按钮内的文字**：`MenuItem` 的子节点以内容盒左下角为原点，所以贴图按钮的文字放在 `(width/2, height/2)`；关卡卡片用 `MenuItemSprite` 直接放 `card_level.png`，文字和图标放的是卡片左下角坐标。

**文件**：`Classes/Required/GameUi.cpp`（整文件重写，约 1085 行，所有接口和回调逻辑与原来一致）；`Classes/KitchenScene.cpp`（5 处 `enableOutline` → `enableShadow`）。

**验证**：语法检查 `Classes/Required/GameUi.cpp`、`Classes/KitchenScene.cpp` 均通过、无警告；`bash tools/run_tests.sh` 逻辑测试全部通过（`net` 套件在 Linux 沙盒里缺 `ws2_32`，属预期）。

---

## 8. 验证记录

| 时间点 | 做了什么 | 结果 |
|---|---|---|
| 规则修正后 | `bash tools/run_tests.sh` | 逻辑测试全部通过（`net` 套件在 Linux 沙盒里因为缺 Windows 的 `ws2_32` 库编译不过，属预期；Windows 上照常） |
| 中文化后 | 同上 | 通过（断言已同步改成中文文本） |
| KitchenScene 重写后 | 语法检查 `Classes/KitchenScene.cpp` | 通过，无警告 |
| GameUi 重写 + KitchenScene 改阴影后 | 语法检查 `Classes/Required/GameUi.cpp`、`Classes/KitchenScene.cpp` | 都通过，无警告 |
| 同上 | `bash tools/run_tests.sh` | `player_manager`、`item_manager`、`recipe`、`station`、`gameplay`、`kitchen_flow`、`single_cook`、`food_delivery`、`recovery`、`duo`、`enhancement` 全部 ✅；只有 `net` 套件在 Linux 下缺 `ws2_32` 失败（预期） |
| 说明 | 这个沙盒里没有 CMake / MSVC，**无法构建 Win32 版 exe**，界面效果需要在本机用 Visual Studio 重新编译后运行确认 | —— |

---

## 9. 还没做完 / 本机需要做的事

1. 本机用原来的 CMake + Visual Studio 工程重新编译（`win32-build`），确认新界面实际显示效果。
2. 若文字被截断或位置不好看，改 `GameUi.cpp` 里的坐标 / 字号即可（都有中文注释）。
3. `docs/screenshots/` 里的 5 张截图已在本机用新版界面重新截好（中文主菜单、选关、双人厨房、联机创建房间、联机客户端画面）。
