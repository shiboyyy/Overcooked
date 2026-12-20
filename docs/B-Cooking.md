# B 模块交付文档 · 烹饪与工位

供 A 场景、玩家和地图开发者及 C 对局、订单和 UI 开发者审核。基线为 feature/cooking 14e681f 加本地 StationManager 整理版，2026-12-20。接口位于 Interface/，实现位于 Classes/，均使用 overcooked 命名空间。下列声明按头文件摘录，省略类外壳。

## 1. 调用边界

|数据|唯一写入方|调用方式|
|---|---|---|
|玩家位置、目标、手持|A 的 PlayerManager|先检查玩家、距离和交互资格。用 GetHeldItem 取局部副本，B 成功后仅在值变化时调用 SetHeldItem 并检查返回值。|
|物品、盘内引用|B 的 ItemManager|同一局共享一个实例。通过 ID 查询，只读指针不能用于修改。|
|工位占用、供应配置、加工计时|B 的 StationManager|使用同一张地图的 StationId。每帧统一更新一次。|
|菜谱定义和菜品判定|B 的 Recipe.h 自由函数|排单时查询 GetRecipe，交付前调用 CheckServingDish。|
|订单、分数、时钟、快照|C 的对局层（接口约定）|B 只检查菜品，C 决定是否接受并请求清盘。|

ItemId、StationId、RecipeId 是整数别名，不能靠编译器区分。kNoItem、kNoStation、kNoRecipe 均为 0。物品同一时刻只能在手中、工位上或盘中一处。调度者须串行完成一次交互，期间禁止重置。A 不允许用另一个非空 ID 覆盖手持。写回失败时停止后续交互并核查归属，B 没有自动回滚。

ActionResult 默认 success=false。先判断 success，再读取 playerReason（A 的 PlayerDenialReason）和 actionReason（ActionDenialReason），无拒绝为 kNone。下表列出 B 可返回的拒绝原因，kWrongOrder、kOrderExpired、kGameNotRunning 由上层处理。

## 2. ItemManager · 物品和餐盘

~~~cpp
ItemId CreateIngredient(IngredientKind ingredient);
ItemId CreatePlate();
bool HasItem(ItemId id) const;
const ItemState* GetItem(ItemId id) const;
bool RemoveItem(ItemId id);
void Reset();
ActionResult ChopIngredient(ItemId id);
ActionResult CookIngredient(ItemId id);
ActionResult BurnIngredient(ItemId id);
bool IsIngredientReady(ItemId id) const;
ActionResult AddIngredientToPlate(ItemId plateId, ItemId ingredientId);
const PlateContents* GetPlateContents(ItemId plateId) const;
bool IsIngredientInPlate(ItemId ingredientId) const;
bool ClearPlate(ItemId plateId);
~~~

ItemState 包含 id、kind（Ingredient 或 Plate）、ingredient、cutState（Raw / Chopped）、heatState（Unheated / Cooked / Burnt）。PlateContents 由 plateId 和食材 ID 列表 ingredients 组成。装盘不复制食材。

|入口|参数、返回和状态变化|
|---|---|
|CreateIngredient / CreatePlate|创建指定种类食材或空盘，返回 1–9999 的递增编号。None、非法枚举或耗尽返回 kNoItem。非法创建不占号，删除不回收编号。|
|HasItem / GetItem|按 id 检查存在性或返回只读状态，缺失为 false 或 nullptr。|
|GetPlateContents / IsIngredientInPlate|按盘号查内容，无对应盘返回 nullptr。按食材号检查是否已装入任意盘。|
|IsIngredientReady|面包胚直接可用，生菜和番茄需已切，肉饼需已熟且未焦。无效或非食材返回 false。|
|ChopIngredient|将 Lettuce 或 Tomato 切至 Chopped。重复为 kAlreadyChopped。|
|CookIngredient|将 Patty 煎至 Cooked。重复为 kAlreadyCooked，已焦为 kBurnt。|
|BurnIngredient|仅熟肉饼可进入 Burnt。已焦为 kBurnt。|
|AddIngredientToPlate|先传盘号再传食材号。成功追加 ID。最多四份，不允许同种或跨盘复用。可能返回 kInvalidItem、kWrongItem、kBurnt、kDishIncomplete、kDuplicateIngredient、kPlateFull。|
|ClearPlate|先验证盘和全部食材，再删除盘内食材并清空列表，保留盘号。校验失败返回 false 并保持原盘。|
|RemoveItem|删除盘会连带删除内容，删除食材会移除盘中的相应引用。不存在或清盘失败返回 false。调用方负责外部引用。|
|Reset|删除全部物品及盘内容，编号从 1 重新分配。|

三种加工操作直接改变物品状态，正常游戏通过工位计时触发。共用错误包括 kInvalidItem（编号无效）、kWrongItem（类型或归属不允许）、kWrongIngredient（食材不适用）。

## 3. Recipe · 菜谱与判定

~~~cpp
const std::vector<RecipeDef>& GetAllRecipes();
const RecipeDef* GetRecipe(RecipeId recipeId);
bool MatchesRecipe(const ItemManager& manager, ItemId plateId, const RecipeDef& recipe);
DishInfo EvaluateDish(const ItemManager& manager, ItemId plateId);
~~~

|RecipeId|常量|每种一份|
|---|---|---|
|1|kBasicBurger|Bun、Patty|
|2|kLettuceBurger|Bun、Patty、Lettuce|
|3|kTomatoBurger|Bun、Patty、Tomato|
|4|kDeluxeBurger|Bun、Patty、Lettuce、Tomato|

RecipeDef 包含 recipeId、name、ingredients、requiresPlate。当前四款均需餐盘。IngredientRequirement 指定 ingredient、quantity、cutState、heatState。面包胚为 Raw + Unheated，肉饼为 Raw + Cooked，蔬菜为 Chopped + Unheated。Raw 在此只描述切配状态。

- GetAllRecipes 返回只读列表，GetRecipe 按编号查找，未知返回 nullptr。
- MatchesRecipe 按指定盘和配方核对总数、种类、数量与加工状态，顺序不限。无效盘或不符返回 false。
- EvaluateDish 只读判定。DishInfo 默认 recipeId=kNoRecipe、completed=false、burnt=false。匹配后写入编号并置 completed，检测到焦食材时置 burnt，不能作为成菜交付。

## 4. StationManager · 工位交互

~~~cpp
bool Initialize(const MapDefinition& map);
bool HasStation(StationId id) const;
const StationState* GetStation(StationId id) const;
const std::unordered_map<StationId, StationState>& GetAllStations() const;
int GetStationCount() const;
void Reset();
ActionResult SetCrateIngredient(StationId id, IngredientKind ingredient);
ActionResult SupplyIngredient(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult SupplyPlate(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult PlaceItem(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult TakeItem(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult StartChopping(StationId id, ItemManager& itemManager);
void Update(float deltaTime, ItemManager& itemManager);
float GetProgress(StationId id) const;
ActionResult DiscardItem(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult AssembleDish(StationId id, ItemManager& itemManager, ItemId& heldItem);
ActionResult CheckServingDish(StationId id, const ItemManager& itemManager, ItemId heldItem, DishInfo& dish) const;
~~~

StationState 保存 id、kind、supplyIngredient、itemId、processState、elapsedTime。bool IsEmpty() const 判断 itemId 是否为 kNoItem。const char* StationKindName(StationKind kind) 提供显示名。StationProcessState 取 Idle、Processing、Finished、Burnt。

Initialize 读取 map.stations。编号为 0、重复或工位类型越界时返回 false，保留原表。成功替换工位表，旧指针失效。当前分支只读取编号和种类，供应默认 None。每个 kCrate 需显式配置。HasStation 检查存在，GetStation 缺失返回 nullptr，GetAllStations 返回只读无序表，GetStationCount 返回数量。Reset 清空占用及加工状态，保留工位与供应配置，不删除物品。

id 是目标工位，itemManager 是本局共享实例，heldItem 引用是玩家手持的局部副本。下列动作若找不到工位返回 kInvalidStation。工位不支持该操作或手持条件不符可能返回 kWrongItem。

|入口|成功行为|其他拒绝原因|
|---|---|---|
|SetCrateIngredient|为 kCrate 设置四种有效食材之一|kWrongIngredient|
|SupplyIngredient|空手从已配置箱取一份新食材，写入手持|kWrongIngredient、kItemLimitReached|
|SupplyPlate|空手从空 kPlateStation 取得新盘|kStationOccupied、kItemLimitReached|
|PlaceItem|放入空工位并清手。kCounter 接受物品，kCuttingBoard 接受蔬菜，kStove 接受肉饼，kPlateStation 接受盘|kInvalidItem、kStationOccupied、kWrongIngredient|
|TakeItem|空手从上述四类工位取回物品，清除工位占用和计时|kStationEmpty、kInvalidItem|
|StartChopping|启动切菜台计时，不接收手持参数|kStationEmpty、kInvalidItem、kWrongIngredient、kAlreadyChopped、kProcessing|
|AssembleDish|把手持食材加入装盘台上的盘，成功才清手|kStationEmpty、kInvalidItem，以及 AddIngredientToPlate 的拒绝原因|
|DiscardItem|在 kTrash 删除手持物品并清手，盘内食材随盘删除|kInvalidItem、kConsumeFailed|
|CheckServingDish|在 kServingBin 检查手持盘。heldItem 按值传入，入口重置输出 dish，成功才写入成菜信息。不清盘、不计分|kInvalidItem、kDishIncomplete、kBurnt|

Update 接收本帧秒数，忽略非有限值和非正值。有效更新会清除已失效的工位物品引用。GetProgress 返回 0–1，无效或空工位返回 0。

- 切菜需显式启动，3 秒完成，中断取回丢失进度。
- 肉饼放上炉灶自动加热。5 秒熟，累计 10 秒焦。熟肉饼重新放回从 5 秒开始。大步长可一次跨过两个阶段。熟时进度归零，随后显示烧焦进度，UI 应同时检查 processState。

## 5. 可运行示例 · 基础汉堡

用局部 hand 模拟手持。测试地图仅提供工位，省略移动与订单。最后一次 ClearPlate 模拟订单已匹配后的回调，正式场景不可直接跳过匹配。

~~~cpp
// B 模块示例：取料、煎制、装盘、验菜和清盘。
#include "StationManager.h"
#include "Recipe.h"
using namespace overcooked;

int main() {
    MapDefinition map;
    map.stations = {{1, StationKind::kCrate}, {2, StationKind::kCrate},
                    {3, StationKind::kStove}, {4, StationKind::kPlateStation},
                    {5, StationKind::kServingBin}};
    StationManager s;
    ItemManager items;
    ItemId hand = kNoItem;
    if (!s.Initialize(map) ||
        !s.SetCrateIngredient(1, IngredientKind::Bun).success ||
        !s.SetCrateIngredient(2, IngredientKind::Patty).success) return 1;
    if (!s.SupplyPlate(4, items, hand).success ||
        !s.PlaceItem(4, items, hand).success ||
        !s.SupplyIngredient(1, items, hand).success ||
        !s.AssembleDish(4, items, hand).success) return 2;
    if (!s.SupplyIngredient(2, items, hand).success ||
        !s.PlaceItem(3, items, hand).success) return 3;
    s.Update(5.0f, items);
    if (!s.TakeItem(3, items, hand).success ||
        !s.AssembleDish(4, items, hand).success ||
        !s.TakeItem(4, items, hand).success) return 4;
    DishInfo dish;
    if (!s.CheckServingDish(5, items, hand, dish).success ||
        !dish.completed || dish.recipeId != kBasicBurger || dish.burnt) return 5;
    if (!items.ClearPlate(hand)) return 6;
    const auto* plate = items.GetPlateContents(hand);
    return plate && plate->ingredients.empty() ? 0 : 7;
}
~~~

在仓库根目录使用 VS 2022 x64 开发者命令提示符，将上段另存为临时目录下的 CookingExample.cpp。以下命令在临时目录编译，退出码 0 表示通过。

~~~cmd
set "R=%CD%"
pushd "%TEMP%"
cl /nologo /EHsc /utf-8 /std:c++17 /I"%R%\Interface" /I"%R%\tests\stub" CookingExample.cpp "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" "%R%\Classes\StationManager.cpp" && CookingExample.exe
echo %ERRORLEVEL%
popd
~~~

## 6. 联调约定与审核清单

- A 核对地图食材箱来源。当前工作树没有 providesIngredient 字段。若采用食材箱分支，加载后按箱调用 SetCrateIngredient，任一失败应中止开局。确认单个 interactPressed 如何区分切菜和取回。
- C 核对交付。仅当 CheckServingDish 成功时调用 OrderSystem::tryDeliver。捕获原盘 ID，传入 [&items, plateId]() { return items.ClearPlate(plateId); }。匹配最早有效同菜单后同步调用一次，不重入。错单或超时不清盘，清盘失败不完成订单、不加分，成功保留手中空盘。
- C 核对快照。从玩家和工位收集物品 ID，沿 PlateContents.ingredients 补齐食材并去重，复制到 GameSnapshot.items 和 plates。不要缓存跨局指针。删除对象后其指针失效，重置物品后全部旧引用失效。
- A/C 确认唯一更新入口。暂停或结束停止推进，订单 advanceTo 接收累计秒数。新局先停输入、清玩家手持和工位引用，再重置物品、订单、分数和时钟，换图需重新初始化工位并配置箱子。

## 7. 验证范围

2026-12-20 使用 VS 2022 x64、C++17、/utf-8 和 tests/stub 重新编译运行。ItemManagerTest 39/39、RecipeTest 31/31、StationManagerTest 206/206，含 T201–T206。test_player_manager 34 项通过。公共汇总头 OvercookedInterfaces.h 通过 /Zs 检查。上方示例独立编译运行退出码 0。未覆盖真实 C 订单实现、场景输入和完整引擎启动。
