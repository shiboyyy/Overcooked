/**
 * 文件名称：ItemManagerTest.cpp
 * 文件功能：测试物品管理模块的各项功能，
 * 包括物品创建、编号分配、查询与删除、食材加工、
 * 餐盘管理、系统重置及非法参数处理。
 */

#include <iostream>
#include <string>
#include "ItemManager.h"

using namespace std;
using namespace overcooked;

// 记录测试结果
int passed = 0;
int failed = 0;

// 检查测试结果
void Check(bool condition, const string& name)
{
    if (condition)
    {
        cout << "[PASS] " << name << endl;
        passed++;
    }
    else
    {
        cout << "[FAIL] " << name << endl;
        failed++;
    }
}

int main()
{
    ItemManager manager;

    cout << "===== ItemManager Test =====" << endl;

    // ===== 第一部分：物品基础管理 =====

    ItemId bun = manager.CreateIngredient(
        IngredientKind::Bun);

    ItemId lettuce = manager.CreateIngredient(
        IngredientKind::Lettuce);

    ItemId tomato = manager.CreateIngredient(
        IngredientKind::Tomato);

    ItemId patty = manager.CreateIngredient(
        IngredientKind::Patty);

    Check(bun == 1 && lettuce == 2 &&
        tomato == 3 && patty == 4,
        "T01 Create ingredients");

    ItemId plate = manager.CreatePlate();

    const ItemState* plateState = manager.GetItem(plate);

    Check(plate == 5 && plateState != nullptr &&
        plateState->kind == ItemKind::Plate,
        "T02 Create plate");

    Check(manager.CreateIngredient(
        IngredientKind::None) == kNoItem,
        "T03 Reject invalid ingredient");

    const ItemState* item = manager.GetItem(tomato);

    Check(item != nullptr &&
        item->id == tomato &&
        item->kind == ItemKind::Ingredient &&
        item->ingredient == IngredientKind::Tomato &&
        item->cutState == CutState::Raw &&
        item->heatState == HeatState::Unheated,
        "T04 Query item");

    Check(manager.GetItem(kNoItem) == nullptr,
        "T05 Query invalid item");

    ItemId temp = manager.CreateIngredient(
        IngredientKind::Bun);

    bool removed = manager.RemoveItem(temp);

    Check(removed && !manager.HasItem(temp),
        "T06 Remove item");

    ItemId newItem = manager.CreateIngredient(
        IngredientKind::Bun);

    Check(newItem == temp + 1,
        "T07 Unique item ID");

    // ===== 第二部分：食材切配 =====

    Check(manager.IsIngredientReady(bun),
        "T08 Bun is ready");

    bool lettuceBefore = manager.IsIngredientReady(lettuce);

    ActionResult result = manager.ChopIngredient(lettuce);

    Check(!lettuceBefore && result.success &&
        manager.IsIngredientReady(lettuce),
        "T09 Chop lettuce");

    bool tomatoBefore = manager.IsIngredientReady(tomato);

    result = manager.ChopIngredient(tomato);

    item = manager.GetItem(tomato);

    Check(!tomatoBefore && result.success &&
        item != nullptr &&
        item->cutState == CutState::Chopped &&
        manager.IsIngredientReady(tomato),
        "T10 Chop tomato");

    result = manager.ChopIngredient(tomato);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kAlreadyChopped,
        "T11 Reject repeated chopping");

    result = manager.ChopIngredient(bun);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kWrongIngredient,
        "T12 Reject chopping bun");

    // ===== 第三部分：食材加热 =====

    bool pattyBefore = manager.IsIngredientReady(patty);

    result = manager.CookIngredient(patty);

    item = manager.GetItem(patty);

    Check(!pattyBefore && result.success &&
        item != nullptr &&
        item->heatState == HeatState::Cooked &&
        manager.IsIngredientReady(patty),
        "T13 Cook patty");

    result = manager.CookIngredient(patty);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kAlreadyCooked,
        "T14 Reject repeated cooking");

    result = manager.CookIngredient(lettuce);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kWrongIngredient,
        "T15 Reject cooking lettuce");

    ItemId rawPatty = manager.CreateIngredient(
        IngredientKind::Patty);

    result = manager.BurnIngredient(rawPatty);

    item = manager.GetItem(rawPatty);

    Check(!result.success &&
        item != nullptr &&
        item->heatState == HeatState::Unheated,
        "T16 Reject burning raw patty");

    result = manager.BurnIngredient(patty);

    item = manager.GetItem(patty);

    Check(result.success &&
        item != nullptr &&
        item->heatState == HeatState::Burnt &&
        !manager.IsIngredientReady(patty),
        "T17 Burn cooked patty");

    result = manager.CookIngredient(patty);

    item = manager.GetItem(patty);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kBurnt &&
        item != nullptr &&
        item->heatState == HeatState::Burnt,
        "T18 Reject cooking burnt patty");

    result = manager.ChopIngredient(kNoItem);

    Check(!result.success &&
        result.actionReason ==
        ActionDenialReason::kInvalidItem,
        "T19 Reject invalid item");

    // ===== 第四部分：系统重置 =====

    manager.Reset();

    bool empty = !manager.HasItem(bun) &&
        !manager.HasItem(lettuce) &&
        !manager.HasItem(tomato) &&
        !manager.HasItem(patty) &&
        !manager.HasItem(plate) &&
        !manager.HasItem(newItem) &&
        !manager.HasItem(rawPatty);

    ItemId resetItem = manager.CreateIngredient(
        IngredientKind::Bun);

    Check(empty && resetItem == kMinItemId,
      "T20 Reset manager");

    // ===== 第五部分：餐盘管理测试 =====

    // 清空之前测试产生的数据
    manager.Reset();

    // 创建两个餐盘
    ItemId plateA = manager.CreatePlate();
    ItemId plateB = manager.CreatePlate();

    // 创建测试所需的食材
    ItemId bunA = manager.CreateIngredient(
        IngredientKind::Bun);

    ItemId bunB = manager.CreateIngredient(
        IngredientKind::Bun);

    ItemId lettuceA = manager.CreateIngredient(
        IngredientKind::Lettuce);

    ItemId tomatoA = manager.CreateIngredient(
        IngredientKind::Tomato);

    ItemId pattyA = manager.CreateIngredient(
        IngredientKind::Patty);

    ItemId burntPatty = manager.CreateIngredient(
        IngredientKind::Patty);

    // T21 创建空餐盘
    const PlateContents* contents =
        manager.GetPlateContents(plateA);

    Check(contents != nullptr &&
          contents->plateId == plateA &&
          contents->ingredients.empty(),
          "T21 Create empty plate");

    // T22 正常装入面包胚
    result = manager.AddIngredientToPlate(plateA, bunA);

    contents = manager.GetPlateContents(plateA);

    Check(result.success &&
          contents != nullptr &&
          contents->ingredients.size() == 1 &&
          contents->ingredients[0] == bunA &&
          manager.HasItem(bunA) &&
          manager.IsIngredientInPlate(bunA),
          "T22 Add bun to plate");

    // T23 拒绝未切配的生菜
    result = manager.AddIngredientToPlate(
        plateA, lettuceA);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kDishIncomplete &&
          !manager.IsIngredientInPlate(lettuceA),
          "T23 Reject raw lettuce");

    // T24 装入已切配的生菜
    manager.ChopIngredient(lettuceA);

    result = manager.AddIngredientToPlate(
        plateA, lettuceA);

    Check(result.success &&
          manager.IsIngredientInPlate(lettuceA),
          "T24 Add chopped lettuce");

    // T25 拒绝未煎熟的肉饼
    result = manager.AddIngredientToPlate(
        plateA, pattyA);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kDishIncomplete &&
          !manager.IsIngredientInPlate(pattyA),
          "T25 Reject raw patty");

    // T26 拒绝烧焦的肉饼
    manager.CookIngredient(burntPatty);
    manager.BurnIngredient(burntPatty);

    result = manager.AddIngredientToPlate(
        plateA, burntPatty);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kBurnt &&
          !manager.IsIngredientInPlate(burntPatty),
          "T26 Reject burnt patty");

    // T27 拒绝重复装入同一个食材
    result = manager.AddIngredientToPlate(
        plateA, bunA);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kDuplicateIngredient,
          "T27 Reject repeated item");

    // T28 拒绝同类食材重复装盘
    result = manager.AddIngredientToPlate(
        plateA, bunB);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kDuplicateIngredient &&
          !manager.IsIngredientInPlate(bunB),
          "T28 Reject duplicate ingredient type");

    // T29 拒绝同一食材装入不同餐盘
    result = manager.AddIngredientToPlate(
        plateB, bunA);

    contents = manager.GetPlateContents(plateB);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kDuplicateIngredient &&
          contents != nullptr &&
          contents->ingredients.empty(),
          "T29 Reject item in another plate");

    // T30 成功组装四种食材
    manager.ChopIngredient(tomatoA);
    manager.CookIngredient(pattyA);

    ActionResult tomatoResult =
        manager.AddIngredientToPlate(plateA, tomatoA);

    ActionResult pattyResult =
        manager.AddIngredientToPlate(plateA, pattyA);

    contents = manager.GetPlateContents(plateA);

    Check(tomatoResult.success &&
          pattyResult.success &&
          contents != nullptr &&
          contents->ingredients.size() == 4 &&
          contents->ingredients[0] == bunA &&
          contents->ingredients[1] == lettuceA &&
          contents->ingredients[2] == tomatoA &&
          contents->ingredients[3] == pattyA,
          "T30 Assemble four ingredients");

    // T31 拒绝超过餐盘容量
    result = manager.AddIngredientToPlate(
        plateA, bunB);

    contents = manager.GetPlateContents(plateA);

    Check(!result.success &&
          result.actionReason ==
          ActionDenialReason::kPlateFull &&
          contents != nullptr &&
          contents->ingredients.size() == 4 &&
          !manager.IsIngredientInPlate(bunB),
          "T31 Reject full plate");

    // T32 拒绝加工已经装盘的食材
    ActionResult chopResult =
        manager.ChopIngredient(lettuceA);

    ActionResult cookResult =
        manager.CookIngredient(pattyA);

    ActionResult burnResult =
        manager.BurnIngredient(pattyA);

    item = manager.GetItem(pattyA);

    Check(!chopResult.success &&
          !cookResult.success &&
          !burnResult.success &&
          item != nullptr &&
          item->heatState == HeatState::Cooked,
          "T32 Reject processing plated ingredients");

    // T33 删除食材后同步更新餐盘
    bool removedIngredient =
        manager.RemoveItem(tomatoA);

    contents = manager.GetPlateContents(plateA);

    Check(removedIngredient &&
          !manager.HasItem(tomatoA) &&
          !manager.IsIngredientInPlate(tomatoA) &&
          contents != nullptr &&
          contents->ingredients.size() == 3 &&
          contents->ingredients[0] == bunA &&
          contents->ingredients[1] == lettuceA &&
          contents->ingredients[2] == pattyA,
          "T33 Remove ingredient from plate");

    // T34 清空餐盘但保留餐盘
    bool cleared = manager.ClearPlate(plateA);

    contents = manager.GetPlateContents(plateA);

    Check(cleared &&
          manager.HasItem(plateA) &&
          contents != nullptr &&
          contents->ingredients.empty() &&
          !manager.HasItem(bunA) &&
          !manager.HasItem(lettuceA) &&
          !manager.HasItem(pattyA) &&
          manager.HasItem(bunB),
          "T34 Clear plate and keep plate");

    // T35 删除餐盘及其中的食材
    ItemId plateC = manager.CreatePlate();

    ItemId bunC = manager.CreateIngredient(
        IngredientKind::Bun);

    result = manager.AddIngredientToPlate(
        plateC, bunC);

    bool removedPlate = manager.RemoveItem(plateC);

    Check(result.success &&
          removedPlate &&
          !manager.HasItem(plateC) &&
          !manager.HasItem(bunC) &&
          manager.GetPlateContents(plateC) == nullptr &&
          !manager.IsIngredientInPlate(bunC),
          "T35 Remove plate and ingredients");

    // T36 拒绝清空无效餐盘
    Check(!manager.ClearPlate(kNoItem) &&
          !manager.ClearPlate(bunB) &&
          manager.HasItem(bunB),
          "T36 Reject invalid plate");

    // T37 重置系统后清空餐盘数据
    result = manager.AddIngredientToPlate(
        plateB, bunB);

    manager.Reset();

    bool platesEmpty =
        manager.GetPlateContents(plateA) == nullptr &&
        manager.GetPlateContents(plateB) == nullptr;

    bool itemsEmpty =
        !manager.HasItem(plateA) &&
        !manager.HasItem(plateB) &&
        !manager.HasItem(bunB) &&
        !manager.HasItem(burntPatty);

    bool relationsEmpty =
        !manager.IsIngredientInPlate(bunB);

    ItemId newPlate = manager.CreatePlate();

    contents = manager.GetPlateContents(newPlate);

    Check(result.success &&
          platesEmpty &&
          itemsEmpty &&
          relationsEmpty &&
          newPlate == kMinItemId &&
          contents != nullptr &&
          contents->ingredients.empty(),
          "T37 Reset items and plates");

    // ===== 第六部分：非法食材边界测试 =====
    {
        ItemManager invalidItemManager;

        // T38 拒绝创建非法枚举值对应的食材
        ItemId invalidId = invalidItemManager.CreateIngredient(
            static_cast<IngredientKind>(999));

        Check(invalidId == kNoItem,
              "T38 Reject invalid ingredient enum");

        // T39 非法操作不应消耗物品编号
        ItemId validId = invalidItemManager.CreateIngredient(
            IngredientKind::Bun);

        Check(validId == kMinItemId,
              "T39 Invalid ingredient does not consume ID");
    }

    // 输出测试结果

    cout << endl;
    cout << "===== Test Summary =====" << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "Total:  " << passed + failed << endl;

    if (failed == 0)
    {
        cout << "All tests passed!" << endl;
        return 0;
    }

    cout << "Some tests failed!" << endl;

    return 1;
}
