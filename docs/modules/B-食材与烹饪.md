# B 模块 · 食材与烹饪

食材和餐盘由 ItemManager 管理，工位由 StationManager 管理。实现位于 Classes，公共声明位于 Interface。

## 1. 调用边界



|数据|唯一写入方|调用方式|
|---|---|---|
|玩家位置、目标、手持|A 的 PlayerManager|先检查玩家、距离和交互资格。用 GetHeldItem 取局部副本，B 成功后仅在值变化时调用 SetHeldItem 并检查返回值。|
|物品、盘内引用|B 的 ItemManager|同一局共享一个实例。通过 ID 查询，只读指针不能用于修改。|
|工位占用、供应配置、加工计时|B 的 StationManager|使用同一张地图的 StationId。每帧统一更新一次。|
|菜谱定义和菜品判定|B 的 Recipe.h 自由函数|排单时查询 GetRecipe，交付前调用 CheckServingDish。|
|订单、分数、时钟、快照|C 的对局层（接口约定）|B 只检查菜品，C 决定是否接受并请求清盘。|

ItemId、StationId、RecipeId 是整数别名，不能靠编译器区分。kNoItem、kNoStation、kNoRecipe 均为 0。物品同一时刻只能在手中、工位上或盘中一处。调度者须串行完成一次交互，期间禁止重置。A 不允许用另一个非空 ID 覆盖手持。写回失败时停止后续交互并核查归属，B 没有自动回滚。

ActionResult 默认 success=false。先判断 success，再读取 playerReason（A 的 PlayerDenialReason）和 actionReason（ActionDenialReason），无拒绝为 kNone。
## 2. 食材和工位

ItemManager 根据 ItemId 查询物品。删除食材前要检查盘内引用。ClearPlate 清空食材并保留餐盘，成功交付整盘使用 ConsumeServedDish。

StationManager 初始化时从地图读取工位和供应食材。取料箱共用 kCrate，具体食材由 providesIngredient 区分。切菜台处理生菜和番茄，炉灶煎肉饼，烤箱烤面包胚。芝士可以直接装盘。

手持餐盘时，PlateFromStation 从工位装入合格食材，PlateFromCrate 从供应点直接取料装盘。检查失败时应保留原有手持和工位状态。加工时间与七种配方见[项目功能说明](../项目功能说明.md)。

- [物品接口](../../Interface/ItemManager.h)
- [工位接口](../../Interface/StationManager.h)
- [菜谱与交付](../../Interface/Recipe.h)
- [显示接口](../../Interface/FoodPresentation.h)

## 3. 出餐成功后空手

Recipe.h 声明 bool ConsumeServedDish(ItemManager& manager, ItemId& heldItem)。参数必须是手持编号的可写局部副本。调用前由场景校验玩家、目标及距离，由 CheckServingDish 核验出餐口和菜品。仅在订单同步确认匹配后调用。再次核验成菜，删除盘内食材和餐盘，再把局部编号置为 kNoItem。空手、非餐盘、空盘、未完成菜品和重复消费返回 false，不改变传入编号。

[Kitchen.cpp](../../Classes/Required/Kitchen.cpp) 在订单匹配回调中消费餐盘，再由玩家管理器写回手持编号。回调同步执行，不能再次清盘或重复计分。验证时连续交两单，确认旧盘和食材从快照消失，第二单需要重新取盘。

## 4. 文字和图标

图片目录为 Resources/food，返回路径相对于 Resources。分值取自具体订单。界面接入时可按下表查询。

|位置|调用|
|---|---|
|KitchenScene 食材箱|GetFoodVisual(station.providesIngredient).iconPath|
|GameUi::ItemText 盘内循环|用 GetFoodVisual(*ingredient).label 显示加工状态|
|单个手持食材|GetFoodVisual(*item).label 和 .iconPath|
|盘子|GetFoodVisual(*item) 返回餐盘名称 与盘图。空盘和盘中内容由 PlateContents 判定|
|订单标题|recipe 非空时用 FormatBurgerOrder(*recipe, order.points)，保留倒计时和未知菜谱回退|
|菜谱图|GetBurgerIcon(order.recipeId)|
|订单配料|GetFoodVisual(part.ingredient, part.cutState, part.heatState)|


## 5. 验证

在仓库根目录的 VS 2022 x64 开发者命令提示符中执行以下独立测试。

~~~cmd
set "R=%CD%"
set "W=%TEMP%\FoodDelivery-%RANDOM%-%RANDOM%"
mkdir "%W%" && pushd "%W%"
cl /nologo /EHsc /std:c++17 /utf-8 /I"%R%\Interface" /I"%R%\tests\stub" "%R%\tests\FoodDeliveryTest.cpp" "%R%\Classes\FoodPresentation.cpp" "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" /FeFoodDeliveryTest.exe
popd
if exist "%W%\FoodDeliveryTest.exe" "%W%\FoodDeliveryTest.exe"
~~~

此命令不启用 WITH_ORDER_SYSTEM。正式订单交付还需运行[对局和厨房流程测试](../../tests/README.md)。
