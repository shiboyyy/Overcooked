# Overcooked · 胡闹厨房

Cocos2d-x 4.0 + C++ 实现的俯视角限时厨房游戏，程序设计范式期末小组项目（选题二「限时餐厅」）。
两位厨师在一间小厨房里分工：拿菜、切菜、煎肉、烤面包、装盘、出餐，在倒计时结束前攒够目标分。支持**单人**、**同屏双人**和**局域网联机**。

![厨房画面](docs/screenshots/kitchen.png)

> 上面这张是新版界面（全中文 + 贴图）的截图。界面美化、全中文化这一轮的改动明细见 [`docs/Polish-Log.md`](docs/Polish-Log.md)。

## 目录

- [一、玩法速览](#一玩法速览)
- [二、操作方式](#二操作方式)
- [三、构建与运行](#三构建与运行)
- [四、关卡与地图](#四关卡与地图)
- [五、工位、食材与菜谱](#五工位食材与菜谱)
- [六、规则与关键设计](#六规则与关键设计)
- [七、局域网联机](#七局域网联机)
- [八、目录结构](#八目录结构)
- [九、模块分工与文档](#九模块分工与文档)
  - [C 组的实现](#91-c-组的实现)
- [十、测试](#十测试)
- [十一、图标与素材来源](#十一图标与素材来源)
- [十二、本次优化改动一览](#十二本次优化改动一览)
- [十三、AI 辅助说明](#十三ai-辅助说明)
- [参考](#参考)

---

## 一、玩法速览

1. 在**取料箱**拿食材：面包胚、生菜、番茄、肉饼、芝士。
2. 加工：
   - **砧板**：生菜、番茄放上去自动切，3 秒切好（切好的才能装盘）；切的过程中拿不走，要等它切完。
   - **炉灶**：肉饼放上去自动煎，5 秒煎熟；一直不管它，从下锅算起 10 秒会烧焦（烧焦的只能扔）。
   - **烤箱**：面包胚放上去自动烤，4 秒烤香；从放进去算起 9 秒烤焦。
   - **芝士**不用加工，拿出来就能直接装盘。
3. **装盘**：空手对着**装盘台**按交互就能领一个空盘（装盘台是不限量的盘子堆，台上有盘子也能再领）。手里拿着做好的食材，对着装盘台或者放着盘子的普通台面按交互，就把食材装进盘里；装齐一道菜要的所有配料就成菜了。
4. 也可以**端着盘子直接装**：手里端着盘子，对着切菜台、炉灶、烤箱、普通台面上做好的食材按交互，食材直接装进手里的盘子；对着取料箱按交互，直接把这种食材取进盘子（芝士这类不用加工的一下就装进去）。还在切 / 煎 / 烤的东西装不了，会提示「还在加工」。
5. 装好的菜拿到**出餐口**按交互交付：和当前某张订单对得上就得分，盘子和食材一起被收走（手变空）；对不上、没做完或者订单超时都不收。
6. 订单在右侧栏：每单写着菜名、几分、还剩多少秒（从出单开始倒计时），下面列着要哪些食材。时间到了没交就作废。
7. **连续出餐奖励**：30 秒内连着交单，从第 2 单起额外加分（第 2 连 +5、第 3 连 +10、第 4 连 +15、第 5 连起 +20）。
8. 倒计时最后 10 秒数字会变红提醒；倒计时归零、**或者订单已经全部交完 / 全部过期**，本局立刻结束并弹出结算：达到目标分是「达成目标！」，可以点「再来一局」或「选择关卡」。如果稍后还有一张计划订单，暂时空栏时会继续计时。
9. 按右侧栏底部的「暂停」按钮可以暂停（「继续游戏」/「重新开始本局」/「选择关卡」）。

想扔东西：拿着东西对着**垃圾桶**按交互。

---

## 二、操作方式

### 2.1 键位

| 玩家 | 移动 | 交互（拿 / 放 / 切 / 装盘 / 出餐） |
|---|---|---|
| 1 号（蓝色） | `W` `A` `S` `D` | `空格` |
| 2 号（橙色） | `↑` `↓` `←` `→` | `回车` |

- 交互是「按一下算一次」，按住不会连发。
- 移动是按住一直走；斜着走速度不会变快。
- 单人和同屏双人都是这两个键位；同屏双人在选关界面点「双人同屏」切换。
- 屏幕左下角还有一行状态提示（键位、所在格子、目标工位、手里拿着什么）；右侧栏分别用「1P」「2P」两行显示手里拿着什么。

### 2.2 主菜单

| 按钮 | 作用 |
|---|---|
| `开始游戏`（橙色大按钮） | 进选关界面（再选单人 / 同屏双人） |
| `局域网联机`（青色按钮） | 进局域网联机菜单（创建房间 / 加入房间） |
| `关卡编辑器` | 选择内置地图并编辑出单规则，可保存、读档与试玩 |
| `退出游戏`（灰色按钮） | 退出游戏 |

### 2.3 选关界面

- 标题「选择厨房」；上面的「单人游戏」/「双人同屏」两个按钮切换模式（选中的那个亮、另一个变暗），中间的金色小标签同步显示该模式的按键。
- 4 张关卡卡片：关卡名、「时长 ｜ 目标 N 分 ｜ 地图号」、本关会出现的菜的图标和名字（一行排不下就不显示后面的了）。
- 鼠标移到卡片上卡片会高亮；点卡片开局；底部「返回」回主菜单。

### 2.4 局域网联机（两个人两台电脑）

1. 两台 Windows 电脑连接**同一个局域网**，运行同一构建版本（联机协议 2）。
2. 两台都打开游戏，主菜单点「局域网联机」：
   - **主机**点「创建房间（你是 1 号玩家）」，屏幕会显示本机 IP 和端口 `27420`；
   - **客户端**点「加入房间（你是 2 号玩家）」，用键盘把默认的 `127.0.0.1` 改成主机的 IP（数字键输入数字、`.` 输入点、`Backspace` 删除、`Enter` 或点「连接」连接）。
3. 客户端显示「已连接！等待房主选择厨房…」；主机会自动进入选关界面，主机点一张关卡卡片，两边同时进厨房（固定 2 人）。
4. 主机控 1 号（`WASD` + `空格`），客户端控 2 号（`方向键` + `回车`）。
5. **一台电脑自己试**：开两个游戏窗口，一个当主机（创建房间），另一个点「加入房间」后直接点「连接」（`127.0.0.1` 就是本机）。

联机的原理、消息格式和限制见 [第七节](#七局域网联机) 和 `docs/Enhancement.md`。

---

## 三、构建与运行

**环境**：Visual Studio（2022 或 2026，安装「使用 C++ 的桌面开发」）、CMake（开发机用 VS 2026 自带的 CMake 4.3）、Python 3、Cocos2d-x 4.0 完整包。

**引擎要自己放**，仓库里不带：把 Cocos2d-x 4.0 完整包中同时包含 `cocos`、`external`、`cmake` 与 `CMakeLists.txt` 的那一层目录整个复制到项目根目录，改名 `cocos2d`（体积约 660 MB，已经在 `.gitignore` 里，不提交）。

**配置 + 编译**（两条命令，在项目根目录执行）：

```cmd
cmake -S . -B win32-build -G "Visual Studio 18 2026" -A Win32 ^
      -DPYTHON_COMMAND="<你电脑上 python.exe 的完整路径>"

cmake --build win32-build --config Debug --target Overcooked --parallel 8
```

- 用的是 VS 2022 的话，生成器改成 `"Visual Studio 17 2022"`。
- `-DPYTHON_COMMAND` 是给引擎的资源同步脚本用的，不填会在资源同步那一步中断。
- 编译产物：`win32-build\bin\Overcooked\Debug\Overcooked.exe`。

**运行**：双击 `win32-build\bin\Overcooked\Debug\Overcooked.exe`，或在命令行里：

```cmd
win32-build\bin\Overcooked\Debug\Overcooked.exe
```

> 改了 `Resources/` 里的图或新增了 `.cpp`：重新执行一次 `cmake --build ...` 就行（CMake 用 `GLOB_RECURSE CONFIGURE_DEPENDS` 自动收 `Classes/`、`Interface/` 下的源文件，资源每次构建都会同步到运行目录）。

---

## 四、关卡与地图

### 4.1 四个关卡（`Classes/Required/LevelConfig.cpp`）

| 关卡 | 地图 | 名字 | 时长 | 目标分 | 订单数 | 内容 |
|---:|---:|---|---:|---:|---:|---|
| 1 | 1 | 新手厨房 | 150 秒 | 40 | 5 | 基础汉堡 / 生菜汉堡 / 番茄汉堡，入门 |
| 2 | 2 | 晚餐高峰 | 240 秒 | 70 | 6 | 加了豪华汉堡，厨房路线更长 |
| 3 | 3 | 烤箱特辑 | 210 秒 | 80 | 6 | 烤箱 + 芝士 + 3 道新菜 + 小餐车 |
| 4 | 4 | 豪华盛宴 | 300 秒 | 120 | 7 | 大厨房：两条加工线、一台烤箱、一辆餐车 |

订单表的意思：`第几秒出单、能等几秒、交对得几分`。同一时刻可以出多单；分数够不够目标分、地图上有没有这道菜要的取料箱，`IsValidLevel` 都会检查。

一局在倒计时归零**或者**订单全部结束（计划里的订单都出过、且没有一张还在进行中）时立刻结束并结算 —— 详见第六节。

### 4.2 四张地图（`Classes/MapDefinition.cpp`）

| 编号 | 名字 | 大小 | 说明 |
|---:|---|---|---|
| 1 | TestKitchen01 | 16×9 | 工位排成一条直线，最好调试；有两个出生点 |
| 2 | TestKitchen02 | 16×9 | 工位分散摆放 |
| 3 | OvenKitchen | 18×10 | 有烤箱 `O`、芝士箱 `z`、一辆小餐车 `M n` |
| 4 | GrandKitchen | 18×10 | 两个砧板、两个炉灶、一台烤箱、一辆小餐车 |

地图就是一段字符画，改布局就改字符：

| 字符 | 含义 | 字符 | 含义 |
|---|---|---|---|
| `#` | 墙 | `.` | 地板 |
| `c` | 面包胚取料箱 | `g` | 生菜取料箱 |
| `t` | 番茄取料箱 | `m` | 肉饼取料箱 |
| `z` | 芝士取料箱 | `C` | 没配食材的取料点（测试用） |
| `B` | 砧板 | `S` | 炉灶 |
| `O` | 烤箱 | `P` | 装盘台 |
| `V` | 出餐口 | `X` | 垃圾桶 |
| `1` `2` | 1 号 / 2 号玩家出生点 | `M` `n` | 小餐车的第一格 / 第二格（成对出现） |

> `=` 是静止的普通台面：能放盘子、放食材，端着盘子也能对着它装盘（四张地图最下面一行、垃圾桶两侧都有几块）。`M` `n` 是同样的台面，只是会动。
>
> 小餐车：一个普通台面，每 8 秒一个来回（前 4 秒在第一格，后 4 秒在第二格），会挡路；放在上面的东西跟着它走。

---

## 五、工位、食材与菜谱

### 5.1 工位

| 工位 | 名牌上的字（厨房画面里工位下方） | 空手按交互 | 拿着东西按交互 |
|---|---|---|---|
| 取料箱 | `面包胚` `生菜` `番茄` `肉饼` `芝士`（箱子上直接写食材名） | 拿出这种食材 | 拿着食材不放；端着盘子就直接把这种食材装进盘里 |
| 切菜台（砧板） | `切菜台` | 把台上的东西拿回来 | 放上去；如果是生蔬菜自动开始切（3 秒）；端着盘子就把切好的蔬菜直接装盘 |
| 炉灶 | `炉灶` | 把锅里的东西拿回来 | 放上去（肉饼自动煎：5 秒熟，10 秒焦）；端着盘子就把煎好的肉饼直接装盘 |
| 烤箱 | `烤箱` | 把烤箱里的东西拿回来 | 放面包胚（自动烤：4 秒香，9 秒焦），别的食材不收；端着盘子就把烤好的面包胚直接装盘 |
| 装盘台 | `装盘台` | 台上空着就领一个新盘子（装盘台是不限量的盘子堆）；台上有东西就拿走 | 拿着食材就装进台上的盘里；拿着盘子就放到台上 |
| 出餐口 | `出餐口` | 手空不能交 | 把整盘菜交出去，匹配订单得分 |
| 垃圾桶 | `垃圾桶` | 手空不能扔 | 把手里的东西扔掉 |
| 普通台面 / 小餐车 | `台面` / `餐车` | 把台上的东西拿回来 | 放到台上；台上有盘子、手里是食材 → 装盘；手里端着盘子、台上有做好的食材 → 直接装盘 |

> 加工中的东西（切菜、煎、烤）空手按交互会被拒绝，提示「还在加工」——要等它切好 / 煎熟 / 烤香（或者烧焦）才能拿；端着盘子也不能把还在加工的东西装进去。
>
> 装盘台的小技巧：装盘台就是盘子堆，空手对着它随时能领一个新盘子，不用先腾地方。领到盘子后，可以放到装盘台 / 普通台面上再往里装食材，也可以直接端着盘子对着做好的食材按交互装盘。

### 5.2 食材与加工时间

| 食材 | 图标 | 加工方式 | 时间 |
|---|---|---|---|
| 面包胚 Bun | 面包 | 烤箱烤香（烤香后才算「烤面包」） | 4 秒烤香，9 秒烤焦 |
| 肉饼 Patty | 肉 | 炉灶煎熟 | 5 秒熟，10 秒烧焦 |
| 生菜 Lettuce | 生菜 | 砧板切 | 3 秒 |
| 番茄 Tomato | 番茄 | 砧板切 | 3 秒 |
| 芝士 Cheese | 芝士 | 不用加工，直接装盘 | — |

### 5.3 菜谱（`Classes/Recipe.cpp`）

| 编号 | 菜名 | 需要的东西 |
|---:|---|---|
| 1 | 基础汉堡 | 面包胚 + 熟肉饼 |
| 2 | 生菜汉堡 | 面包胚 + 熟肉饼 + 切好的生菜 |
| 3 | 番茄汉堡 | 面包胚 + 熟肉饼 + 切好的番茄 |
| 4 | 豪华汉堡 | 面包胚 + 熟肉饼 + 切好的生菜 + 切好的番茄 |
| 5 | 芝士汉堡 | 面包胚 + 熟肉饼 + 芝士 |
| 6 | 烤面包汉堡 | **烤香的面包胚** + 熟肉饼 |
| 7 | 豪华烤堡 | **烤香的面包胚** + 熟肉饼 + 切好的生菜 + 切好的番茄 |

> 烤香的面包胚和生面包胚都是 `Bun`，靠 `heatState`（`Cooked`）区分：拿生面包胚去做烤面包汉堡不算数。

---

## 六、规则与关键设计

**坐标。** 逻辑层用格子坐标 `(col, row)`，左上角 `(0,0)`，`col` 向右、`row` 向下；画面层用 Cocos2d-x 像素坐标，原点左下、Y 轴向上，换算时翻转行号：

```
pixelX = (col + 0.5) * kTileSize
pixelY = (rows - row - 0.5) * kTileSize
```

**编号。** 所有编号是 32 位整数，**0 一律表示「没有」**（空手 `kNoItem`、没有目标 `kNoStation`）。工位编号在一张图内唯一且固定，物品编号在一局内唯一。

**碰撞。** 角色按连续像素坐标移动，每帧把位移按 X、Y 两个轴分别校验目标格能不能走（地图内 + 地板 + 当前没有工位）。分轴校验让角色贴墙斜走时能沿墙滑动，不会卡死。会移动的小餐车按当前时刻占的格子算。

**交互判定。** 先看朝向指着的正面格，没有工位再回退到上下左右四邻。不要求必须正对，玩家不用为了对准方向绕来绕去。

**手持槽。** 每名玩家只有一个 `ItemId` 字段，0 就是空手 —— 结构上就不可能出现「同时拿两件」。

**输入模型。** 移动是持续输入，每帧按按住的键合成方向；交互取按键的上升沿，读一次就清，长按不会连发；斜向速度乘 `1/√2` 归一化。

**时间模型。** 全局单位是秒，由对局层（`GameSession`）统一推进：每帧先算已过的秒数 `elapsed`，写给 `PlayerManager`，再推进移动（每步最多 0.1 秒，防止卡顿时穿墙）、加工（`StationManager::Update`）和订单（`OrderSystem::advanceTo`）。暂停时一起停，所以动态工位、连击、订单用的是同一个时钟。

**动态工位。** 位置完全由 `elapsed` 算（`CellAt(elapsed)`：一个来回 8 秒，前半个周期在第一格，后半个周期在第二格），不存额外状态；工位编号不变，上面的物品和加工进度跟着编号走。因为只跟时间有关，主机、客户端、本地算出来的位置一定一致。

**盘子与装盘（规则修正）。** 装盘台是一个不限量的盘子堆：不管台面上有没有放着盘子，空手对着装盘台按交互都能再领一个新盘子；放着盘子的台面（装盘台、普通台面、小餐车）都能把食材装进盘里。另外，手里端着盘子就能直接装盘：对着切菜台 / 炉灶 / 烤箱 / 普通台面上已经加工好的食材按交互，食材直接进手里的盘子，工位上随即清空；对着食材箱按交互，直接把这种食材取进盘子（芝士这种不用加工的一下就进去，生菜、番茄、没熟的肉饼装不进去，会被撤掉并提示原因）。正在加工中的食材不能直接装盘（提示「还在加工」）。地图上静止的普通台面用字符 `=` 表示，就是给「放盘子 / 装盘」留的地方。实现见 `StationManager::SupplyPlate`、`AssembleDish`、`PlateFromStation`、`PlateFromCrate` 和 `Kitchen::interact` / `transfer`。

**结束条件（规则修正）。** 一局在两种情况下结束：倒计时归零，或者所有订单都已经结束（`OrderSystem::allOrdersFinished()`：计划里的订单都出过，而且没有一张还在进行中）。后一种情况下不会让玩家对着空厨房干等剩下的几秒 —— 最后一单交完的那一下就直接进结算。

**连续出餐奖励。** 两次成功交单的间隔 ≤ 30 秒就算连击：第 2 连 +5、第 3 连 +10、第 4 连 +15、第 5 连起封顶 +20；`CommandOutcome.scoreDelta` 已经包含这笔奖励，`comboCount` / `comboBonus` 另外给界面显示用。超过 30 秒没续上，连击清零。

**主机权威联机。** 主机跑真的游戏规则，客户端只发 2 号玩家的按键、把主机发回来的快照画出来（详见下一节）。

**模块边界。** 接口在 `Interface/`，实现在 `Classes/`（C 的实现在 `Classes/Required/`）；A 管玩家/输入/地图/场景/联机，B 管食材/工位/菜谱，C 管订单/流程/界面。界面只通过 `GameSession` 接口跟对局打交道，所以本地对局和联机对局可以互换 —— 同一接口、不同实现。

**用到的 C++ 特性**（作业要求全组 ≥ 3 项，这里列出来方便对照代码）：

| 特性 | 使用位置 |
|---|---|
| 类与继承、多态 | `KitchenScene : cocos2d::Scene`；`NetHostSession` / `NetClientSession : GameSession` |
| 纯虚接口与 `override` | `GameSession`（本地 / 主机 / 客户端三种实现）；`GameUi` 接口 |
| 模板 | `Ids.h` 的 `IsValidId<IdType>()`；STL 容器 |
| STL 容器 | `std::vector`、`std::set`、`std::unordered_map`、`std::string`、`std::function` |
| 智能指针 | `std::unique_ptr`（对局、联机会话）、`std::shared_ptr`（界面回调保活） |
| lambda | 按钮回调、帧回调、`scene->schedule` 联机轮询 |
| `enum class` | `StationKind`、`IngredientKind`、`MoveDir`、`Facing`、`TileKind`、`MessageType`、`RoundPhase` |
| `constexpr` | 编号与范围常量、`kDefaultPort`、`kProtocolVersion` |
| 运算符重载 | `GridPos` 的 `==` / `!=` |
| 匿名命名空间 | 各 `.cpp` 的内部常量与辅助函数 |
| 位掩码 | `localPlayerMask`（0x1 / 0x2 / 0x3） |
| 字节序与位运算 | `NetProtocol.cpp` 的大端序编解码 |

---

## 七、局域网联机

**是什么**：两台电脑在同一个局域网里，一台当主机（1 号玩家），一台当客户端（2 号玩家），进同一关一起做菜。操作步骤见 [2.4](#24-局域网联机两个人两台电脑)。

**怎么实现的（大白话）**：

- **主机权威**：主机自己跑一份正常的本地 2 人局，只是把 2 号玩家的按键换成从网络收来的。客户端不跑游戏规则，只做两件事：把本机按键发给主机；把主机发回来的「对局快照」画出来。所以两边看到的永远是同一份数据。
- **消息格式**：`4 字节长度` + `1 字节类型` + `内容`；内容里的整数、浮点数统一按大端序写（浮点用 IEEE-754 原始位模式）；解码核对长度，截断/乱码直接拒绝。
- **消息类型**（`Interface/NetProtocol.h`）：`kHello`、`kStartLevel`、`kInput`、`kSnapshot`、`kOutcome`、`kPauseRequest`、`kResumeRequest`、`kRestartRequest`、`kLeave`、`kBye`。
- **代码**：`Interface/NetProtocol.h` + `Classes/NetProtocol.cpp`（编解码）、`Interface/NetSocket.h` + `Classes/NetSocket.cpp`（Winsock 封装，非阻塞、分帧、列出本机 IP）、`Interface/NetSession.h` + `Classes/NetSession.cpp`（`NetHostSession` / `NetClientSession`，都继承 `GameSession`）。
- **端口**：默认 `27420`。Windows 下用 `SO_EXCLUSIVEADDRUSE` 独占绑定 —— 端口被占就直接报错，不会「假装绑定成功却收不到连接」。选 27420 是因为 27015 常被苹果手机助手类软件占用。
- **防火墙**：第一次运行时 Windows 会弹窗问是否允许访问网络，要点「允许」。

任意一边都可请求暂停、继续或重开，两端收到主机的新状态后同步。客机点「离开房间」回主菜单，主机点「选择关卡」回选关。联调和编辑器用法见 [C 组选做联调说明](docs/C-Optional-Integration.md)。

**目前的限制**：只支持 1 主机 + 1 客户端（2 人）；没有断线重连（掉线回主菜单）；没有加密，只适合在信任的局域网里玩。完整清单和后续做法见 `docs/Enhancement.md` 第 11 节。

---

## 八、目录结构

```
Overcooked/
├── Interface/            公共接口：编号、数据结构、各类声明（A/B/C 共用）
│   ├── Net*.h            A：联机协议、套接字、主机会话/客户端会话
│   └── overcooked-C-interface-delivery.md   C 的接口交付说明
├── Classes/              实现
│   ├── MapDefinition.cpp      四张地图的字符画与解析（A）
│   ├── PlayerManager.cpp      移动、碰撞、交互目标、手持槽（A）
│   ├── InputMapper.cpp        键位与按键状态（A）
│   ├── KitchenScene.cpp       厨房画面、图标、输入收集（A）
│   ├── Net*.cpp               联机（A）
│   ├── ItemManager.cpp        物品与餐盘（B）
│   ├── Recipe.cpp             菜谱与成菜判定（B）
│   ├── StationManager.cpp     工位、加工、供应（B）
│   ├── FoodPresentation.cpp   食材/菜品的显示名和图标路径（B）
│   ├── Required/              C：对局、订单、厨房交互、关卡、界面与规则编辑器
│   └── AppDelegate.cpp        程序入口
├── tests/                单元测试（不依赖引擎，g++ 直接编译运行）
│   ├── stub/cocos2d.h         只有 Vec2 的假引擎
│   ├── README.md              测试说明
│   └── *.cpp                  13 套测试
├── Resources/            图片、字体（CMake 构建时同步到运行目录）
│   ├── icons/                 29 个 Twemoji 图标（界面 / 工位图标，CC-BY 4.0）
│   ├── food/                  19 张食材 / 菜品图
│   └── ui/                    33 张原创界面贴图（背景、九宫格按钮 / 面板、弹窗、关卡卡片、工位底座、地板、进度条）
├── tools/                小工具：run_tests.sh、make_food_icons.py、make_ui_assets.py、lan_smoke_test.ps1
├── docs/                 文档与截图（Enhancement.md、Polish-Log.md、A-Work.md、B/C 的文档、screenshots/）
├── cocos2d/              引擎（自己放，不提交）
├── win32-build/          构建目录（不提交）
└── CMakeLists.txt
```

---

## 九、模块分工与文档

| 成员 | 负责 | 对应文档 |
|---|---|---|
| **A 汪舒琪** | 角色移动 / 碰撞 / 交互判定、输入、地图与厨房场景；最终优化：联机、同屏双人、新地图/关卡、动态工位、连击、图标、测试 | `docs/A-Work.md`、`docs/Enhancement.md` |
| **B shiboyu** | 食材、加工工位、菜谱、餐盘与出餐消耗、食物图标 | `docs/B-Cooking.md`、`docs/B-Serving-Update.md`、`docs/Batch1.md`~`Batch3.md`、`docs/Integration-5.10.4.md` |
| **C YangNing** | 订单与计分、关卡流程、游戏界面、关卡规则编辑、Windows 联机联调 | [C 组的实现](#91-c-组的实现)、[选做联调说明](docs/C-Optional-Integration.md) |

文档怎么找：

| 想看什么 | 去哪 |
|---|---|
| 怎么玩、怎么编译、测试怎么跑 | 本 README |
| 这次最终优化都改了什么（功能、文件清单、联机原理、改图方法） | `docs/Enhancement.md` |
| 界面美化、全中文化、规则修正的逐项记录（改前 / 改后对照、验证记录、本机还要做的事） | `docs/Polish-Log.md` |
| A 的模块说明与用到的 C++ 特性 | `docs/A-Work.md` |
| C 的继承、结构体与 C++ 设计，A/B/C 源码来源核查 | [C 组设计与来源核查](docs/C-Design-and-Source-Review.md) |
| B 的模块说明 | `docs/B-*.md`、`docs/Integration-5.10.4.md` |
| C 的模块说明与用到的 C++ 特性 | [C 组的实现](#91-c-组的实现) |
| 单元测试说明 | `tests/README.md` |
| 实际运行截图 | `docs/screenshots/` |

### 9.1 C 组的实现

#### 负责范围

- **基础功能**覆盖题目第 4 条的订单与计分，以及第 5 条的关卡流程。包括出单、订单超时、交付匹配、单局计时、暂停、重开和结算。
- **界面**包括主菜单、选关、订单栏、手持物品、操作反馈和结算。C 从 A 提供的场景接收玩家操作，从 B 读取工位、餐盘、菜谱和图标数据。
- **选做联调**增加关卡规则编辑器，并接上 Windows 联机的暂停、继续、重开和旧局指令过滤。联机沿用 A 的套接字和会话，外带订单已能在订单层匹配，实际打包工位和打包状态仍待接入。

#### 文件清单

| 路径 | 内容 |
|---|---|
| `Interface/LevelConfig.h`、`Classes/Required/LevelConfig.cpp` | 管理内置关卡和 `OC2` 存读档，校验出单时间、分数、地图供应和烤箱条件。 |
| `Interface/OrderTypes.h`、`Interface/OrderSystem.h`、`Classes/Required/OrderSystem.cpp` | 定义订单状态和操作回执，依次出单、处理超时、匹配有效订单并返回本次得分。 |
| `Interface/GameSession.h`、`Interface/GameSnapshot.h`、`Classes/Required/GameSession.cpp` | 管理一局从开局到结算的状态，统一推进玩家、工位和订单。快照供场景、界面与联机读取。 |
| `Classes/Required/Kitchen.cpp` / `.h` | 把 A 的交互目标和手持物交给 B 处理，协调取放、加工、装盘和出餐后的手持槽更新。 |
| `Interface/GameUi.h`、`Classes/Required/GameUi.cpp` | 实现菜单、选关、订单栏、暂停和结算，接入关卡编辑器与 Windows 联机界面。 |
| `Interface/GameUi.h`、`Classes/Required/LevelEditorScene.cpp` | 编辑关名、人数、局时、目标分和订单配置，提供保存、加载与试玩。 |
| `Interface/NetProtocol.h`、`Classes/NetProtocol.cpp`、`Interface/NetSession.h`、`Classes/NetSession.cpp` | 与 A 共用。检查协议版本、局号和输入字段，主机将移动和交互交给同一份对局处理。 |

#### 关键接口与 C++ 用法

| 设计 | 代码中的用法 |
|---|---|
| 对局接口与多态 | `GameSession` 提供统一入口，`LocalSession` 执行本地规则，联机会话通过同一接口接入界面。 |
| STL 容器与智能指针 | `std::vector` 保存有序出单表和快照数据。`std::unique_ptr<Round>` 持有当前对局，重开时整体替换旧状态。 |
| lambda、`std::function` 与 RAII | 订单匹配成功后才调用 B 的餐盘消费回调。`DeliveryGuard` 在离开作用域时自动恢复交付标记，防止回调重复完成同一订单。 |

#### 怎么验证

- `test_gameplay.cpp` 覆盖暂停、重开、超时和消费回调失败。`test_kitchen_flow.cpp` 模拟玩家移动、取料、加工和出餐，跑通四关。
- `LevelEditorTest.cpp` 验证关卡存读、无效文件、试玩，以及普通单和外带单的匹配。`NetTest.cpp` 验证本机 TCP 回环、暂停恢复、重开和旧局指令过滤。
- 游戏里从 **关卡编辑器** 进入关卡规则编辑器，依次修改、保存、加载、试玩。**局域网联机** 可在同一台电脑双开核对暂停和重开，两端使用同一构建版本。两台物理机联机待验证。

[查看 C 的基础接口交付清单](Interface/overcooked-C-interface-delivery.md) · [查看选做文件与 A、B 待接接口](docs/C-Optional-Integration.md)

---

## 十、测试

### 10.1 一键跑全部（13 套）

测试**不需要引擎、不需要开窗口**（`tests/stub/cocos2d.h` 提供了一个只有 `Vec2` 的替身），在仓库根目录执行：

```bash
bash tools/run_tests.sh
```

| 套件 | 文件 | 覆盖内容 | 本次结果 |
|---|---|---|---|
| player_manager | `tests/test_player_manager.cpp` | 移动、碰撞、交互判定、手持槽、双人开局、异常输入 | 80 项全过 |
| item_manager | `tests/ItemManagerTest.cpp` | 物品创建/删除、切/煎/烤、装盘、餐盘 | 39 项全过 |
| recipe | `tests/RecipeTest.cpp` | 7 道菜的成菜判定 | 31 项全过 |
| station | `tests/StationManagerTest.cpp` | 工位占用、供应、切/煎/烤、烧焦、丢弃、装盘 | 212 项全过 |
| gameplay | `tests/test_gameplay.cpp` | 对局层的规则 | 通过 |
| kitchen_flow | `tests/test_kitchen_flow.cpp` | 4 关全流程模拟（连击计分、烤箱、动态工位绕路） | 通过 |
| single_cook | `tests/SinglePlayerCookingTest.cpp` | 单人做基础汉堡并交付 | 通过（17.509 秒，100 分） |
| food_delivery | `tests/FoodDeliveryTest.cpp` | 7 道菜 + 食物图资源检查 | 通过 |
| recovery | `tests/CookingRecoveryTest.cpp` | 异常交付、超时、中断、烧焦恢复 | 6 项全过 |
| duo | `tests/DuoSessionTest.cpp` | 双人争抢、双人计时、连续交付、暂停恢复、重开、结算 | 6 项全过 |
| **enhancement** | `tests/EnhancementTest.cpp` | 新地图、动态工位、烤箱、新菜谱、连击、双人、关卡校验 | 58 项全过 |
| **level_editor** | `tests/LevelEditorTest.cpp` | 关卡存读档、无效文件、试玩与外带订单匹配 | 通过 |
| **net** | `tests/NetTest.cpp` | 序列化往返、异常输入、TCP 回环、回执和重开后丢弃旧指令 | 43 项全过 |

说明：

- `tools/run_tests.sh` 用 g++（默认找 `D:/MinGW/mingw64/bin/g++.exe`，找不到就用 PATH 里的 `g++`），编译选项 `-std=c++17`，链接 `-lws2_32` 给联机测试用。
- 单独跑某一套可以照 `tools/run_tests.sh` 里对应的那一行抄命令。
- 测试文件、`stub/` 的说明见 `tests/README.md`。

### 10.2 联机界面冒烟（真开两个窗口）

```powershell
powershell -ExecutionPolicy Bypass -File tools\lan_smoke_test.ps1
```

脚本会开两个 `Overcooked.exe`（左边主机、右边客户端），自动点菜单、输入 IP、选关、按方向键和回车，每一步截图存到 `%TEMP%\overcooked_lan_smoke\`。这次跑通的截图放在 `docs/screenshots/`。

---

## 十一、图标与素材来源

- **`Resources/icons/` 的 29 个界面 / 工位图标**：来自 **Twemoji**（Twitter/X 开源、现由社区维护的 Emoji 图标集，<https://github.com/jdecked/twemoji>），许可 **CC-BY 4.0**（<https://creativecommons.org/licenses/by/4.0/>）。我们下载了 72×72 的 PNG 并原样使用（图形版权归 Twemoji 项目与 Twitter/X 所有，署名见下）。
- **`Resources/food/` 的 19 张食材 / 菜品图**：
  - 其中 13 张（`basic_burger`、`bun`、`burnt_patty`、`chopped_lettuce`、`chopped_tomato`、`cooked_patty`、`deluxe_burger`、`lettuce`、`lettuce_burger`、`patty`、`plate`、`tomato`、`tomato_burger`）是 B（shiboyu）在 `feature/cooking` 里加的；
  - 另外 6 张（`cheese`、`toasted_bun`、`burnt_bun`、`cheese_burger`、`toasted_burger`、`toasted_deluxe`）是用 `tools/make_food_icons.py` 把 Twemoji 原图合成出来的 192×192 PNG。
- **`Resources/ui/` 的 33 张界面贴图**（主菜单 / 选关背景、九宫格按钮与面板、弹窗、关卡卡片、侧栏底板、9 种工位底座、地板与墙、进度条、光晕 / 高亮 / 光环 / 影子）：本项目**原创**，由 `tools/make_ui_assets.py` 用 Python PIL 现画（圆角矩形、渐变、高光都是脚本里的几何图形），不来自任何第三方素材；`python tools/make_ui_assets.py` 可以整套重新生成。正版《胡闹厨房》的图片、图标、字体一概没有使用。
- **怎么换图、怎么改图标、新菜怎么配图**：见 `docs/Enhancement.md` 8.3（找图 → 放哪个目录 → 改哪几处代码 → 重新编译 / 重跑脚本）；这一轮的新界面、新贴图和规则修正见 [`docs/Polish-Log.md`](docs/Polish-Log.md)。

**署名**：

> Graphics from Twemoji (<https://github.com/jdecked/twemoji>), licensed under CC-BY 4.0 (<https://creativecommons.org/licenses/by/4.0/>). Twemoji graphics are copyright Twitter, Inc and other contributors.

---

## 十二、本次优化改动一览

最终优化（分支 `feature/enhance`）新增了：

1. 局域网联机（主机 / 加入、端口 27420、主机权威快照同步）
2. 同屏双人（1P `WASD`+`空格`，2P `方向键`+`回车`）
3. 两张新地图（OvenKitchen、GrandKitchen）+ 两个新关卡（烤箱特辑、豪华盛宴），一共 4 关
4. 新工位「烤箱」、新食材「芝士」、3 道新菜（芝士汉堡、烤面包汉堡、豪华烤堡）
5. 会移动的小餐车（动态工位）
6. 连续出餐奖励（30 秒窗口，+5/+10/+15/+20）
7. 29 个 Twemoji 图标 + 6 张合成食物图，菜单 / 选关 / HUD / 地图 / 角色全面换图
8. 两套新测试（`EnhancementTest`、`NetTest`）+ `tools/` 三个小脚本 + 文档与截图

之后界面与规则这一轮（界面美化、全中文化、规则修正）又改了：

9. **规则修正**：装盘台是不限量的盘子堆；普通台面（地图字符 `=`）能放盘、装盘；端着盘子可以直接从工位 / 食材箱装盘；会动的小餐车按此刻的格子算操作目标
10. **规则修正**：订单全部交完或全部过期后立刻结算，不再空等倒计时
11. **全中文化**：主菜单、选关、信息栏、暂停 / 结算、联机界面、工位名牌、拒绝原因、食物名、菜名、关卡名、窗口标题全部改成中文
12. **界面美化**：33 张原创界面贴图（`Resources/ui/`，`tools/make_ui_assets.py` 生成）；厨房场景换成贴图地板 / 墙 / 工位底座 + 中文名牌 + 厨师图 + 手持物 + 呼吸高亮 + 进度条 + 得分飘字；菜单 / 选关 / 弹窗换成圆角按钮、卡片和图标
13. 新增 `docs/Polish-Log.md`（这一轮的逐项改动记录）和 `tools/make_ui_assets.py`

**逐个文件的修改清单、联机协议细节、图标来源和改图步骤**都在 [`docs/Enhancement.md`](docs/Enhancement.md)；这一轮（界面美化、全中文化、规则修正）的改前 / 改后对照和验证记录在 [`docs/Polish-Log.md`](docs/Polish-Log.md)。

---

## 十三、AI 辅助说明

本项目在开发中使用了 AI 编程助手（Claude）辅助编写和修改代码。

- 最终优化阶段（联机、同屏双人、新地图/关卡、烤箱与芝士、动态餐车、连击奖励、图标、测试、文档）由 AI 辅助完成，涉及的文件就是 `docs/Enhancement.md` 第 9 节列出的新增与修改文件。
- 界面美化、全中文化与规则修正（记录见 `docs/Polish-Log.md`）同样由 AI 辅助完成：`Resources/ui/` 贴图与 `tools/make_ui_assets.py`、`Classes/Required/GameUi.cpp` 重写、`Classes/KitchenScene.cpp` 重做，以及 `StationManager` / `Kitchen` / `OrderSystem` / `GameSession` 里的规则修正。
- AI 对话记录按要求随作业单独提交。

---

## 参考

- 玩法参考：Cooked Over — <https://redfeng.itch.io/cooked-over>
- 引擎：Cocos2d-x 4.0 — <https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0>
- 图标：Twemoji — <https://github.com/jdecked/twemoji>（CC-BY 4.0）
