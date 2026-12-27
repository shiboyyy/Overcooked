> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 《overcooked》C 组员必做接口交付清单

本次交付供 A、B、C 对接单人模式的必做功能，包含关卡、订单、计分、对局和界面的 C++ 头文件。接口已给出，具体功能将在 `.cpp` 中实现。联机等选做功能另行交付。

## 1. 随本次提交的文件

| 文件 | 组员拿来做什么 |
|---|---|
| [OvercookedInterfaces.h](../../Interface/OvercookedInterfaces.h) | 联调代码的统一引用入口，按 A、B、C 分组列出依赖及用途。 |
| [LevelConfig.h](../../Interface/LevelConfig.h) | 配置一局使用的地图、时长、目标分和出单安排。 |
| [OrderTypes.h](../../Interface/OrderTypes.h) | 读取订单状态和操作回执，查看是否完成订单以及本次分数变化。 |
| [OrderSystem.h](../../Interface/OrderSystem.h) | 接入出单、订单计时和交付匹配。 |
| [GameSession.h](../../Interface/GameSession.h) | 接入开局、每帧更新、提交动作、暂停、重开和退出。 |
| [GameSnapshot.h](../../Interface/GameSnapshot.h) | 读取角色、工位、物品和订单等对局状态，以及最终结算结果。 |
| [GameUi.h](../../Interface/GameUi.h) | 接入菜单、选关、订单栏、操作提示、暂停及结算界面。 |
| `overcooked-C-interface-delivery.md` | 对照本次交付范围、A/B 依赖和联调验收项。 |

## 2. C 的三项对接约定

| 确认事项 | 当前状态 | 接入后怎么验收 |
|---|---|---|
| 加工时间统一用秒 | **接口已约定。** `GameSession::advance(elapsedSeconds)` 接收本帧经过的秒数。对局用有效帧时长推进 B 的加工；`OrderSystem::advanceTo(roundElapsedSeconds)` 接收从开局起的累计秒数。 | 暂停时加工、关卡计时和订单一起冻结，继续后从原进度更新。待 C 接入 B 的加工更新后验证。 |
| 成功出餐后交走整盘 | 匹配有效订单后，C 在同步回调中调用 B 的 ConsumeServedDish。成功时消耗菜品和餐盘，清空手持槽。失败时保留盘子、订单和分数。 | 连续交两道菜，每次交付成功后玩家空手，下一单从装盘台取新盘。错单或超时后查看手中的盘和原料是否保留。 |
| 新增 `.cpp` 由 C 登记 | **已明确负责人和登记位置。** A、B 把新增源文件的仓库相对路径交给 C，C 加入根目录 `CMakeLists.txt` 的 `GAME_SOURCE`。此次交付是头文件和说明，当前没有新增 `.cpp` 需要登记。 | 第一批实现文件加入后，重新配置并构建项目，确认对应源文件参与编译。 |

## 3. A、B 需要提供的依赖

- [ ] **A** 提供 `Ids.h` 和 `PlayerTypes.h`。C 使用共同的编号类型、`PlayerCommand` 和 `PlayerState`。联调出餐时，A 提供交互距离判断及玩家手里的餐盘编号。
- [ ] **B** 提供 `ActionResult.h`、`ItemTypes.h`、`Recipe.h` 和 `Station.h`。C 使用操作结果、物品与餐盘状态、成菜判定、菜谱和工位状态。B 给 C 一个按盘号判菜的调用样例、一个消费已交付餐盘的样例，以及接收秒数的加工更新入口。
- [ ] **C** 接上真实的 A、B 文件，编译项目并完成出餐、暂停和重开联调。

## 4. 提交验收

- [x] 使用临时 A、B 类型，7 份头文件分别通过 MSVC 的 C++14 语法检查。

- [ ] GitHub 的 **Files changed** 中能看到以上 7 份头文件及本清单。
- [ ] PR 的来源分支为 `feature/order-game`，目标分支为 `develop`。
- [ ] A、B 对照总头文件确认各自提供的类型，再按上表验证实际行为。
