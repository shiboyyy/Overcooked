# Overcooked · 胡闹厨房

Cocos2d-x 4.0 + C++ 实现的俯视角限时厨房游戏，程序设计范式期末小组项目（选题二「限时餐厅」）。

本文分两部分：

- **[第一部分 · 给队友](#第一部分--给队友协作说明)**：现在做到哪、每个文件干什么、接下来接哪里。大白话，只陈述事实。
- **[第二部分 · 项目说明](#第二部分--项目说明)**：面向验收与外部读者的技术说明。

---

# 第一部分 · 给队友（协作说明）

## 1. 现在到哪一步了

| 模块 | 状态 |
|---|---|
| 公共接口层（编号、玩家、地图、工位类型） | 已完成，在 `develop` 上 |
| 角色移动、墙体与工位碰撞、交互判定、厨房场景 | 已完成 |
| 单元测试（无需引擎窗口） | 见[测试说明](tests/README.md) |
| 食材、加工工位、菜谱 | [B 模块](docs/modules/B-食材与烹饪.md)已实现，场景尚未接入 |
| 订单、计分、关卡流程、界面 | 只有头文件声明，实现还没有 |

现在启动程序，能看到的画面是：厨房地图画出来了，蓝色圆是人，WASD 能走，撞墙和撞工位走不过去，站在工位旁边会出黄色方框（表示这个工位现在能操作）。左上角一行小字显示当前格子、目标工位、手里拿的东西，是调试用的。

当前场景尚未调度烹饪和订单流程，取料、加工、装盘与整盘消费可通过独立测试验证。

## 2. 每个文件是干什么的

### `Interface/` —— 放"类型和声明"，不写实现

| 文件 | 大白话 |
|---|---|
| `Ids.h` | 给各种东西发身份证号：玩家几号、地图几号、工位几号、物品几号。所有号都是整数，**0 一律表示"没有"**，空手就是 0。 |
| `Station.h` | 定义工位类型、占用情况和加工阶段。 |
| `MapDefinition.h` | 一张地图长什么样：多大、哪格是墙、哪格有工位、人从哪出生；还有"第几格"和"屏幕坐标"怎么换算。 |
| `PlayerTypes.h` | 玩家相关的三个东西：想干什么（按键）、现在什么样（位置/朝向/手上拿的）、以及操作不了时的原因（太远、空手、手上有东西……）。 |
| `PlayerManager.h` | 管理所有玩家：出生点复位、每帧移动、手上的东西读写、判断能不能操作某个工位。 |
| `InputMapper.h` | 把键盘按键翻译成"玩家想干什么"。移动是按住一直有效，交互是按一下只算一次。 |
| `KitchenScene.h` | 厨房这个画面本身。给外面留了四个入口：建场景、挂界面、暂停、读玩家状态。 |
| `GameSession.h` `OrderSystem.h` `GameUi.h` `GameSnapshot.h` `OrderTypes.h` `LevelConfig.h` | 订单、对局流程、界面的接口声明。 |
| `OvercookedInterfaces.h` | 总入口，把上面这些汇总 include 一遍，方便一次引入。 |

### `Classes/` —— 真正干活的代码

| 文件 | 大白话 |
|---|---|
| `MapDefinition.cpp` | 两张地图的原始数据，用字符画写的（`#` 墙、`B` 砧板、`1` 出生点……），改布局就改字符。 |
| `PlayerManager.cpp` | 移动、撞墙、朝向、算"旁边是哪个工位"、手上东西的存取。 |
| `InputMapper.cpp` | 键位表和按键状态。 |
| `KitchenScene.cpp` | 画地图、画人、画高亮框，每帧驱动一次更新。 |
| `AppDelegate.cpp` `HelloWorldScene.cpp` | 程序入口和启动场景。**注意 `HelloWorldScene.cpp` 里的 `createScene()` 目前被临时改成直接进厨房**，是为了调试，做菜单时替换掉即可，不影响别的文件。 |

### `tests/` —— 单元测试

`test_player_manager.cpp` 测的是移动、碰撞、交互判定、手上只能拿一件这几条规则。
`stub/cocos2d.h` 是个只有 `Vec2` 的假引擎，所以跑测试**不需要装引擎、不需要开窗口**。
怎么跑写在 `tests/README.md` 里，几十毫秒跑完。

## 3. 在自己电脑上跑起来

需要：Visual Studio（2022 或 2026，装 C++ 桌面开发）、CMake、Python 3、Cocos2d-x 4.0 完整包。

**引擎要自己放**，仓库里不带。把 cocos2d-x 4.0 完整包里含 `cocos`、`external`、`cmake` 的那一层整个复制到项目根目录，改名 `cocos2d`。

然后三条命令：

```cmd
git clone -b develop https://github.com/shiboyyy/Overcooked.git
cd Overcooked

cmake -S . -B win32-build -G "Visual Studio 18 2026" -A Win32 ^
      -DPYTHON_COMMAND="<你电脑上 python.exe 的完整路径>"

cmake --build win32-build --config Debug --target Overcooked --parallel 8
```

运行：

```cmd
cd win32-build\bin\Overcooked\Debug
Overcooked.exe
```

几处容易卡住的地方：

- `-G` 后面的名字要和本机 VS 版本对上。VS2022 是 `"Visual Studio 17 2022"`，VS2026 是 `"Visual Studio 18 2026"`。不确定就跑 `cmake --help`，看最下面 Generators 列表。
- `-DPYTHON_COMMAND` 不能省，省了会在同步资源那一步报 `'PYTHON_COMMAND-NOTFOUND'`。路径用 `where python` 查。
- 引擎文件夹别多套一层（`cocos2d\cocos2d-x-4.0\cocos\` 是错的）。
- 新增或删了 `.cpp`、`.h`，要把 cmake 配置那条命令重跑一遍，否则新文件不参与编译。

## 4. 已经定下来的几条约定

这些是全组共用的，写代码时按这个来就不会对不上。

1. **命名空间统一 `overcooked`。**
2. **编号从 1 开始，0 表示"没有"。** 空手 `kNoItem`，没有目标 `kNoStation`。
3. **`StationKind` 只有一份**，在 `Interface/Station.h`。地图里引用它，不要再定义第二份——两份枚举比较永远不会相等。
4. **格子坐标** `(col, row)`，左上角 `(0,0)`，col 往右、row 往下。换成屏幕坐标要翻转行号：`pixelX = (col+0.5)*64`，`pixelY = (rows-row-0.5)*64`。不翻转地图会上下颠倒。
5. **时间单位是秒**，浮点。加工、订单、关卡用同一份时间推进，暂停时一起停。
6. **同一个物品只有一个编号**，手上和工位上引用的是同一个 `ItemId`，不各存一份副本。
7. **源文件统一 UTF-8（带 BOM）**，MSVC 已经加了 `/utf-8`。注释写中文，界面上暂时是英文，等文案统一放资源文件再换。

## 5. 接下来可以从哪儿接

下面这些是还没接的部分，写在这里只是说明位置和入口，具体怎么做按各自模块设计。

**交互动作目前只到"交出去"这一步。** 现在按空格，`KitchenScene::SubmitInteract()` 会算出"哪个玩家、哪个工位、手上是什么"，然后打印一行日志。真正的拿放和加工判断要在这里接上工位的行为，也就是 `Interface/Station.h` 里那个类型的操作入口。

**工位交互。** 使用 `StationManager` 管理工位和加工计时，使用 `ItemManager` 管理物品。交付前先检查菜品，匹配订单后再消费整盘。

**厨房场景给外面留了四个入口**，都在 `KitchenScene.h`：`createWithMap(地图编号)` 建场景、`attachHud(节点)` 把订单栏之类挂进来、`SetPaused(真假)` 暂停、`GetPlayers()` 读玩家状态。界面和流程按这几个入口接。

**玩家的状态是只读的。** `PlayerManager` 里能改的只有手持槽和复位，其他都是只读查询。要加新的修改入口，加在 `PlayerManager` 上，不要在别处直接改 `PlayerState`，否则手上和台面会出现两份同一个物品。

**地图目前两张**，都在 `MapDefinition.cpp`，加图就照现有格式在后面补一段，字符含义在文件开头注释里。

## 6. 分支和提交

当前远程分支：

| 分支 | 状态 |
|---|---|
| `develop` | 公共分支，接口和已有实现都在这里 |
| `main` | 稳定版，落后于 `develop`，验收前再合 |
| `feature/player-map` | 角色与地图，已合入 `develop` |
| `feature/cooking` | 食材与烹饪 |
| `feature/order-game` | 订单与流程，接口已合入 `develop` |

新增工作从 `develop` 拉，做完在 GitHub 上建 Pull Request，**目标分支选 `develop`**（默认是 `main`，注意别点错）。

```cmd
git switch develop
git pull
git switch -c feature/你的模块
```

GitHub 在国内经常连不上，git 又默认不走代理，可以临时指定：

```cmd
git -c http.proxy=http://127.0.0.1:7897 -c https.proxy=http://127.0.0.1:7897 pull
```

端口号看自己代理软件里的设置。

---

# 第二部分 · 项目说明

## 1. 概述

本项目是一款实时协作烹饪游戏：玩家在俯视角厨房中移动，从取料口获取食材，经切配、加热等工序加工后装盘，按顾客订单在限时内交付得分。目标是在关卡倒计时结束前达到目标分数。

**技术栈**：C++（B 模块测试使用 C++17）、Cocos2d-x 4.0、CMake、Visual Studio 2022/2026。

## 2. 架构

代码按「接口层 / 实现层 / 测试」三层组织，接口层只包含类型定义与函数声明，实现层不含对外类型声明，两者通过 CMake 的 include 路径关联。

```
Interface/   公共接口：编号、数据结构、类声明，供各模块共同引用
Classes/     实现：地图数据、玩家逻辑、输入映射、场景渲染、食材和烹饪
tests/       单元测试：可在无图形环境、无引擎的情况下运行
```

模块之间遵循读写分离：每个模块维护自身状态，对外只提供「请求操作」的入口和「读取状态」的只读接口，避免同一份数据在多处被直接修改。

## 3. 模块职责

| 模块 | 职责 | 主要类型 |
|---|---|---|
| 编号与基础类型 | 统一编号体系与空值语义 | `Ids.h`：`PlayerId`、`StationId`、`ItemId` 等 |
| 地图 | 地形、工位布置、出生点、坐标换算 | `MapDefinition`、`GridPos`、`Facing`、`TileKind` |
| 玩家 | 移动、碰撞、朝向、交互目标、手持槽 | `PlayerManager`、`PlayerState`、`PlayerCommand` |
| 输入 | 设备输入到玩家命令的映射与单次动作边沿检测 | `InputMapper`、`KeyBindings` |
| 场景 | 地图与角色渲染、逐帧驱动、界面挂载点 | `KitchenScene` |
| 工位 | 工位类型、占用与加工状态、操作入口 | `StationKind`、`StationState`、`StationManager` |
| 订单与流程 | 关卡配置、订单生成与计时、交付匹配、对局阶段 | `GameSession`、`OrderSystem`、`LevelConfig`、`GameSnapshot` |

## 4. 关键设计

**坐标系统。** 逻辑层面使用格子坐标 `(col, row)`，原点在左上，`col` 向右递增、`row` 向下递增；渲染层使用 Cocos2d-x 的像素坐标，原点在左下、Y 轴向上。两者通过 `MapDefinition::CellCenterPixelX/Y` 与 `CellFromPixel` 互相换算，行号在换算时翻转。

**碰撞。** 角色以连续像素坐标移动，每帧的位移按 X、Y 两个轴分别校验目标格是否可行走（`MapDefinition::IsWalkable`：在地图内、地形为地板、格子上无工位）。分轴校验使角色贴墙斜向移动时仍能沿墙滑动，不会整体卡死。

**交互判定。** 交互目标由「角色脚下格子 + 朝向偏移」得出的正面格优先确定，若该格无工位则回退到上下左右四邻搜索。判定结果以 `InteractionTarget` 表示，包含工位编号、所在格与是否在可操作范围内。

**手持槽。** 每名玩家的手持槽只有一个 `ItemId` 字段，该字段同时承载「持有什么」与「是否为空」两种语义，0 表示空手。结构上即排除了同时持有两件物品的可能，不需要额外的运行时校验。

**输入模型。** 移动为持续输入，每帧按当前按键状态合成方向；交互为单次动作，由按键状态机的上升沿产生，读取后立即清除，避免长按触发连续操作。斜向移动对速度分量施加 `1/√2` 归一化，保证斜向速率与轴向一致。

**时间模型。** 全局时间单位为秒，由对局层统一推进并下发有效经过时间；加工进度与订单计时使用同一来源，暂停时同步冻结。

## 5. 构建与运行

环境依赖：Visual Studio（含 C++ 桌面工作负载）、CMake ≥ 3.31、Python 3、Cocos2d-x 4.0 完整发行包。

将 Cocos2d-x 4.0 发行包中包含 `cocos`、`external`、`cmake` 与 `CMakeLists.txt` 的目录整体置于项目根目录并命名为 `cocos2d`（引擎体积较大，不纳入版本控制）。

```cmd
cmake -S . -B win32-build -G "Visual Studio 18 2026" -A Win32 ^
      -DPYTHON_COMMAND="<python.exe 路径>"
cmake --build win32-build --config Debug --target Overcooked --parallel 8
win32-build\bin\Overcooked\Debug\Overcooked.exe
```

`-DPYTHON_COMMAND` 用于资源同步脚本，缺失时构建在资源同步阶段中断。生成器名称需与本地 Visual Studio 版本对应。

## 6. 操作

| 输入 | 行为 |
|---|---|
| `W` `A` `S` `D` | 移动，支持斜向 |
| `空格` | 与相邻工位交互，单次触发 |
| 方向键 · `回车` | 预留：第二玩家 |

## 7. 地图数据格式

地图以等宽字符网格描述，逐行存放在 `Classes/MapDefinition.cpp`，加载时解析为 `MapDefinition`，工位编号按出现顺序在本图内递增分配，工位朝向由相邻可行走位置推断。

| 字符 | 语义 | 字符 | 语义 |
|---|---|---|---|
| `#` | 墙体 | `.` | 地面 |
| `C` | 取料口 | `B` | 砧板 |
| `S` | 灶台 | `P` | 装盘台 |
| `V` | 出餐口 | `X` | 弃置桶 |
| `1` `2` | 玩家出生点 | | |

## 8. 测试

`tests/` 提供脱离引擎的单元测试。`tests/stub/cocos2d.h` 仅实现渲染层坐标类型 `Vec2`，使被测逻辑可在无图形环境下编译运行。

覆盖内容包括：出生点初始化与多地图切换、四方向移动与朝向更新、墙体与地图边界碰撞、交互范围判定、手持槽单件约束、无效输入与空地图等边界情况。

```bash
g++ -std=c++11 -Wall -Wextra -I tests/stub -I Interface \
    tests/test_player_manager.cpp Classes/PlayerManager.cpp Classes/MapDefinition.cpp \
    -o tests/test_player_manager.exe
./tests/test_player_manager.exe
```

## 9. 开发状态与后续

已实现角色移动、碰撞、交互判定、地图加载与场景渲染，以及上述模块的公共接口定义。食材加工、菜谱判定与出餐消费已独立实现。完整场景调度、订单计分及菜单结算仍需联调。

## 10. 参考

- 玩法参考：Cooked Over — https://redfeng.itch.io/cooked-over
- 引擎：Cocos2d-x 4.0 — https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0
