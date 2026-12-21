# B 模块 · 出餐消耗与图标接入

2026-12-20。验证基线为 feature/cooking 14e681f 工作树及 origin/develop cbbff75。本文补充 B-Cooking.md，原先保留空盘的测试描述记录的是旧流程。新接口采用显式调用，不改变原有 ClearPlate、CheckServingDish 或其他组员接口。

## 出餐成功后空手

Recipe.h 新增 bool ConsumeServedDish(ItemManager& manager, ItemId& heldItem)。参数必须是手持编号的可写局部副本。调用前由场景校验玩家、目标及距离，由 CheckServingDish 核验出餐口和菜品。仅在订单同步确认匹配后调用。再次核验成菜，删除盘内食材和餐盘，再把局部编号置为 kNoItem。空手、非餐盘、空盘、未完成菜品和重复消费返回 false，不改变传入编号。

C 的 Classes/Required/Kitchen.h 与 Kitchen.cpp 中，建议将私有 deliver 的 ItemId plate 改为 ItemId& plate。在 deliver 内保留已有验菜逻辑，将最后的回调替换为下段。

~~~cpp
return orders.tryDeliver(dish, [this, &plate] {
    return ConsumeServedDish(items_, plate);
});
~~~

引用捕获仅适用于现有同步回调。Kitchen::interact 内部应使用局部 ItemId held = player.heldItem，出餐成功后复用 transfer 已有的写回路径。不要直接 return deliver，否则玩家仍持有已删除的盘号。

~~~cpp
CommandOutcome result;
if (station->kind == StationKind::kServingBin) {
    result = deliver(station->id, held, orders);
} else {
    result.action = transfer(*station, held);
}
if (result.action.success && held != player.heldItem) {
    // 有效玩家清空手持应始终成功。若写回失败，停止当前交互并报告状态异常。
    const bool written = players.SetHeldItem(player.player, held);
    assert(written);
    (void)written;
}
return result;
~~~

示例使用 <cassert>。不要在回调之外再次清盘或计分。原 ClearPlate 继续用于需要保留盘子的场景。正式切换时同步更新 GameSession.h 注释与 test_kitchen_flow.cpp 的旧盘复用断言。每单从空手开始，装盘台取盘、放盘各按一次。订单成功后玩家空手，旧盘及食材在快照中消失。

## 标题、文字和资源

包含 FoodPresentation.h。所有 PNG 位于 Resources/food，图标尺寸为 192 × 192，透明背景。返回路径相对于 Resources，空字符串表示没有对应图标。建议食材箱使用 36–44 像素，订单使用 28–36 像素。保留文字，图标加载失败时仍能操作。

|位置|调用|
|---|---|
|KitchenScene 食材箱|GetFoodVisual(station.providesIngredient).iconPath|
|GameUi::ItemText 盘内循环|用 GetFoodVisual(*ingredient).label 替代只按种类查询的名称|
|单个手持食材|GetFoodVisual(*item).label 和 .iconPath|
|盘子|GetFoodVisual(*item) 返回 Plate 与盘图。空盘和盘中内容由 PlateContents 判定|
|订单标题|recipe 非空时用 FormatBurgerOrder(*recipe, order.points)，保留倒计时和未知菜谱回退|
|菜谱图|GetBurgerIcon(order.recipeId)|
|订单配料|GetFoodVisual(part.ingredient, part.cutState, part.heatState)|

例如“基础汉堡 +15”。分值读取订单配置，同菜不同分也能正确显示。豪华汉堡的盘内配料为 Bun、Cooked Patty、Chopped Lettuce、Chopped Tomato，实际次序取决于装盘顺序。

## 验证范围

tests/FoodDeliveryTest.cpp 在仓库根目录运行，使用 VS x64 开发者命令提示符。生成的可执行文件位于临时目录。

~~~cmd
set "R=%CD%"
set "W=%TEMP%\FoodDelivery-%RANDOM%-%RANDOM%"
mkdir "%W%" && pushd "%W%"
cl /nologo /EHsc /std:c++17 /utf-8 /I"%R%\Interface" /I"%R%\tests\stub" "%R%\tests\FoodDeliveryTest.cpp" "%R%\Classes\FoodPresentation.cpp" "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" /FeFoodDeliveryTest.exe
popd
if exist "%W%\FoodDeliveryTest.exe" "%W%\FoodDeliveryTest.exe"
~~~

在 develop 增加 /DWITH_ORDER_SYSTEM 并链接正式 LevelConfig、OrderSystem 和关联实现，可额外验证错单、过期、消费失败、42 分自定义订单和重复提交。本次两种模式均通过。原版两关的回归使用旧清盘路径，得分 115 和 165。未替换正式场景的调用点，尚需 C 接入后验收空手、HUD 排版和按键流程。

## 新版 B 联调回归

本次同步更新 B 的 SinglePlayerCookingTest、CookingRecoveryTest 和 DuoSessionTest。三批分别验证交付后 hand=0、失败后同盘重试，以及连续两单使用不同餐盘且重放首单不再次计分。三批共 13 个场景通过，调度和订单仍为测试替身。Batch1–3 文档记录旧版本，留空盘的描述以本页为准。FoodDeliveryTest 的 WITH_ORDER_SYSTEM 模式另行使用正式订单实现。

将本包交给 develop 分支时请逐项审查，尤其不要覆盖其他成员的工作。资源目录为 Resources/food。当前游戏可执行文件尚未接入新增接口。
