# B 模块 · 食材与烹饪

负责人：石帛雨

B 模块管理物品、餐盘和工位，判断菜品是否完成，并提供食材名称与图标。玩家位置和手持槽由 A 管理，订单匹配、计分和时钟由 C 负责。本分支通过独立测试验证烹饪逻辑，尚未接入完整对局。

## 核心组件

| 组件 | 职责 |
|---|---|
| [ItemManager](../../Interface/ItemManager.h) | 分配物品编号，管理食材状态、餐盘及盘内引用 |
| [StationManager](../../Interface/StationManager.h) | 读取地图工位，处理供应、转移、加工、装盘和出餐检查 |
| [Recipe](../../Interface/Recipe.h) | 通过自由函数查询配方、匹配餐盘、判定成菜和消费整盘 |
| [FoodPresentation](../../Interface/FoodPresentation.h) | 按食材状态返回中文名称和相对图片路径，按订单分数生成标题 |

## 食材与餐盘

同一局共享一份 `ItemManager`。手持槽、工位和盘内列表都引用 `ItemId`，交互成功后同一物品只能归属一处。删除食材时管理器会移除盘内引用，删除餐盘时会一并清除盘内食材。

每盘最多四份食材，同种食材不能重复装盘。面包胚和芝士可直接装盘，蔬菜必须切好，肉饼必须煎熟。普通面包胚与烤面包胚共用 `Bun`，配方通过 `HeatState` 区分。烧焦的食材不能装盘。

## 工位与计时

初始化按地图中的 `StationId` 建立工位表，从 `providesIngredient` 读取供应种类。校验通过后才替换旧表。重置工位不会删除物品，重开时需要一并处理物品和手持状态。

对局层每帧调用一次 `StationManager::Update`，传入本帧有效秒数，双人共享同一计时。暂停期间停止推进。切菜台放入生蔬菜后由调用方启动 `StartChopping`，炉灶和烤箱在放入对应食材后自动加热。

| 工位 | 食材 | 完成 | 烧焦（从开始加热算起） |
|---|---|---|---|
| 切菜台 | 生菜、番茄 | 3 秒 | 不适用 |
| 炉灶 | 肉饼 | 5 秒 | 10 秒 |
| 烤箱 | 面包胚 | 4 秒 | 9 秒 |

`SupplyPlate` 发放新盘，`TakeItem` 取回台面原物，调用方根据目标选择操作。持食材时用 `AssembleDish` 装入台面上的盘子。持盘时用 `PlateFromStation` 或 `PlateFromCrate` 直接装盘。失败时保留工位原物，取料箱临时创建的食材会被撤销。

## 菜谱与交付

七种汉堡的配方集中在 [Recipe.cpp](../../Classes/Recipe.cpp)。`MatchesRecipe` 比较食材种类、数量和加工状态，不依赖装盘顺序。`EvaluateDish` 返回菜谱编号、完成状态和烧焦标志。

1. A 校验玩家及交互目标，调度层读取手持编号的可写副本。
2. B 的 `CheckServingDish` 检查出餐口和菜品，只判定，不删除物品。
3. C 匹配有效订单后，在同步回调中调用 `ConsumeServedDish`。成功时删除餐盘及食材，将手持副本置为 `kNoItem`。
4. 成功后通过 `SetHeldItem` 写回手持状态，由对局层计分一次。错单、超时或消费失败时不加分，不丢失原盘。

`ClearPlate` 只清除食材并保留餐盘，适用于复用空盘。交付整盘时不要额外调用它。

## 显示约定

`GetFoodVisual` 根据切配和加热状态选择文字与图片，`GetBurgerIcon` 根据菜谱编号选择成品图。路径相对于 [Resources](../../Resources/)，图片位于 [food](../../Resources/food/)。`FormatBurgerOrder` 使用当前订单传入的分数。

测试范围和运行方法见[测试说明](../../tests/README.md)。
