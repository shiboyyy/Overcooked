/**
 * 文件名称：ItemManagerTest.cpp
 * 文件功能：对物品管理模块进行独立功能测试。
 * 主要验证物品创建、编号分配、查询、删除、
 * 食材加工、状态转换及系统重置等功能的正确性。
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

    // 第一部分：物品基础管理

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

    // 第二部分：食材切配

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

    // 第三部分：食材加热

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

    // 第四部分：系统重置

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