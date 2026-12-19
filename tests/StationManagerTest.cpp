/**
 * 文件名称：StationManagerTest.cpp
 * 文件功能：测试工位管理模块的基础功能，
 * 包括工位初始化、查询、食材箱配置、
 * 非法操作处理及工位状态重置。
 */

#include <iostream>
#include "StationManager.h"

using namespace std;
using namespace overcooked;

int passed = 0;
int failed = 0;

// 检查测试结果
void Check(bool condition, const char* name)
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

// 创建测试地图
MapDefinition CreateTestMap()
{
    MapDefinition map;

    map.cols = 8;
    map.rows = 5;

    map.tiles.resize(
        map.cols * map.rows,
        TileKind::kFloor);

    StationKind kinds[] = {
        StationKind::kCrate,
        StationKind::kCrate,
        StationKind::kCrate,
        StationKind::kCrate,
        StationKind::kCuttingBoard,
        StationKind::kStove,
        StationKind::kPlateStation,
        StationKind::kServingBin,
        StationKind::kTrash,
        StationKind::kCounter
    };

    for (int i = 0; i < 10; i++)
    {
        StationPlacement placement;

        placement.id = i + 1;
        placement.kind = kinds[i];
        placement.cell = GridPos(i % 8, i / 8);

        map.stations.push_back(placement);
    }

    return map;
}

int main()
{
    StationManager manager;

    MapDefinition map = CreateTestMap();

    // T01 初始化
    Check(manager.Initialize(map),
          "T01 Initialize stations");

    // T02 工位数量
    Check(manager.GetStationCount() == 10,
          "T02 Station count");

    // T03 工位存在
    Check(manager.HasStation(1),
          "T03 Existing station");

    // T04 工位不存在
    Check(!manager.HasStation(999),
          "T04 Missing station");

    // T05 查询工位类型
    const StationState* stove =
        manager.GetStation(6);

    Check(stove != nullptr &&
          stove->kind == StationKind::kStove,
          "T05 Station kind");

    // T06 查询无效工位
    Check(manager.GetStation(kNoStation) == nullptr,
          "T06 Invalid station query");

    // T07 初始工位为空
    Check(stove != nullptr &&
          stove->IsEmpty(),
          "T07 Initial empty state");

    // T08 初始加工状态
    Check(stove != nullptr &&
          stove->processState ==
              StationProcessState::Idle &&
          stove->elapsedTime == 0.0f,
          "T08 Initial processing state");

    // T09 获取所有工位
    Check(manager.GetAllStations().size() == 10,
          "T09 Get all stations");

    // T10 配置四种食材箱
    bool configured =
        manager.SetCrateIngredient(
            1, IngredientKind::Bun).success &&
        manager.SetCrateIngredient(
            2, IngredientKind::Lettuce).success &&
        manager.SetCrateIngredient(
            3, IngredientKind::Tomato).success &&
        manager.SetCrateIngredient(
            4, IngredientKind::Patty).success;

    Check(configured,
          "T10 Configure ingredient crates");

    // T11 检查食材箱配置
    const StationState* crate =
        manager.GetStation(4);

    Check(crate != nullptr &&
          crate->supplyIngredient ==
              IngredientKind::Patty,
          "T11 Crate ingredient");

    // T12 无效工位配置
    ActionResult invalidStation =
        manager.SetCrateIngredient(
            999, IngredientKind::Bun);

    Check(!invalidStation.success &&
          invalidStation.actionReason ==
              ActionDenialReason::kInvalidStation,
          "T12 Invalid crate ID");

    // T13 非食材箱配置
    ActionResult wrongStation =
        manager.SetCrateIngredient(
            6, IngredientKind::Bun);

    Check(!wrongStation.success &&
          wrongStation.actionReason ==
              ActionDenialReason::kWrongItem,
          "T13 Wrong station kind");

    // T14 无效食材配置
    ActionResult wrongIngredient =
        manager.SetCrateIngredient(
            1, IngredientKind::None);

    Check(!wrongIngredient.success &&
          wrongIngredient.actionReason ==
              ActionDenialReason::kWrongIngredient,
          "T14 Invalid ingredient");

    // T15 重复工位编号
    MapDefinition duplicateMap = map;

    duplicateMap.stations.push_back(
        duplicateMap.stations[0]);

    Check(!manager.Initialize(duplicateMap),
          "T15 Duplicate station ID");

    // T16 初始化失败后保留原数据
    Check(manager.GetStationCount() == 10 &&
          manager.HasStation(6),
          "T16 Preserve previous stations");

    // T17 无效工位编号
    MapDefinition invalidIdMap = map;

    invalidIdMap.stations[0].id = kNoStation;

    Check(!manager.Initialize(invalidIdMap),
          "T17 Invalid station ID");

    // T18 无效工位类型
    MapDefinition invalidKindMap = map;

    invalidKindMap.stations[0].kind =
        StationKind::kNone;

    Check(!manager.Initialize(invalidKindMap),
          "T18 Invalid station kind");

    // T19 重置后保留工位配置
    manager.Reset();

    crate = manager.GetStation(4);

    Check(manager.GetStationCount() == 10 &&
          crate != nullptr &&
          crate->supplyIngredient ==
              IngredientKind::Patty,
          "T19 Reset preserves configuration");

    // T20 重新初始化
    bool initialized = manager.Initialize(map);

    crate = manager.GetStation(4);

    Check(initialized &&
          crate != nullptr &&
          crate->supplyIngredient ==
              IngredientKind::None,
          "T20 Reinitialize stations");
    // ===== 食材与餐盘供应测试 =====

    ItemManager itemManager;

    // T20重新初始化后，需要重新配置食材箱
    manager.SetCrateIngredient(1, IngredientKind::Bun);
    manager.SetCrateIngredient(2, IngredientKind::Lettuce);
    manager.SetCrateIngredient(3, IngredientKind::Tomato);
    manager.SetCrateIngredient(4, IngredientKind::Patty);

    ItemId heldItem = kNoItem;

    // T21 获取面包胚
    ActionResult supplyResult =
        manager.SupplyIngredient(
            1, itemManager, heldItem);

    Check(supplyResult.success &&
          heldItem != kNoItem,
          "T21 Supply bun");

    // T22 检查食材类型
    const ItemState* suppliedItem =
        itemManager.GetItem(heldItem);

    Check(suppliedItem != nullptr &&
          suppliedItem->kind == ItemKind::Ingredient &&
          suppliedItem->ingredient == IngredientKind::Bun,
          "T22 Supplied ingredient kind");

    // T23 检查初始加工状态
    Check(suppliedItem != nullptr &&
          suppliedItem->cutState == CutState::Raw &&
          suppliedItem->heatState == HeatState::Unheated,
          "T23 Initial ingredient state");

    // T24 已持有物品时拒绝取料
    ItemId firstItem = heldItem;

    supplyResult = manager.SupplyIngredient(
        2, itemManager, heldItem);

    Check(!supplyResult.success &&
          heldItem == firstItem,
          "T24 Reject supply when holding item");

    // T25 再次获取食材，编号不同
    heldItem = kNoItem;

    supplyResult = manager.SupplyIngredient(
        1, itemManager, heldItem);

    Check(supplyResult.success &&
          heldItem != firstItem &&
          itemManager.HasItem(firstItem),
          "T25 Unique ingredient ID");

    // T26 获取其他三种食材
    bool allIngredients = true;

    IngredientKind expectedKinds[] = {
        IngredientKind::Lettuce,
        IngredientKind::Tomato,
        IngredientKind::Patty
    };

    for (int i = 0; i < 3; i++)
    {
        heldItem = kNoItem;

        ActionResult r = manager.SupplyIngredient(
            i + 2, itemManager, heldItem);

        const ItemState* item =
            itemManager.GetItem(heldItem);

        if (!r.success ||
            item == nullptr ||
            item->ingredient != expectedKinds[i])
        {
            allIngredients = false;
        }
    }

    Check(allIngredients,
          "T26 Supply other ingredients");

    // T27 不存在的食材箱
    heldItem = kNoItem;

    supplyResult = manager.SupplyIngredient(
        999, itemManager, heldItem);

    Check(!supplyResult.success &&
          supplyResult.actionReason ==
              ActionDenialReason::kInvalidStation &&
          heldItem == kNoItem,
          "T27 Invalid crate ID");

    // T28 从非食材箱获取食材
    supplyResult = manager.SupplyIngredient(
        6, itemManager, heldItem);

    Check(!supplyResult.success &&
          heldItem == kNoItem,
          "T28 Wrong station for ingredient");

    // T29 食材箱始终不存放供应物品
    const StationState* supplyCrate =
        manager.GetStation(1);

    Check(supplyCrate != nullptr &&
          supplyCrate->IsEmpty(),
          "T29 Crate remains empty");

    // T30 获取空餐盘
    ActionResult plateResult =
        manager.SupplyPlate(
            7, itemManager, heldItem);

    Check(plateResult.success &&
          heldItem != kNoItem,
          "T30 Supply plate");

    // T31 检查餐盘类型
    const ItemState* suppliedPlate =
        itemManager.GetItem(heldItem);

    Check(suppliedPlate != nullptr &&
          suppliedPlate->kind == ItemKind::Plate,
          "T31 Supplied plate kind");

    // T32 检查餐盘内容为空
    const PlateContents* contents =
        itemManager.GetPlateContents(heldItem);

    Check(contents != nullptr &&
          contents->ingredients.empty(),
          "T32 Empty plate contents");

    // T33 已持有物品时拒绝供应餐盘
    ItemId firstPlate = heldItem;

    plateResult = manager.SupplyPlate(
        7, itemManager, heldItem);

    Check(!plateResult.success &&
          heldItem == firstPlate,
          "T33 Reject plate when holding item");

    // T34 再次获取餐盘
    heldItem = kNoItem;

    plateResult = manager.SupplyPlate(
        7, itemManager, heldItem);

    Check(plateResult.success &&
          heldItem != firstPlate &&
          itemManager.HasItem(firstPlate),
          "T34 Unique plate ID");

    // T35 从错误工位获取餐盘
    heldItem = kNoItem;

    plateResult = manager.SupplyPlate(
        1, itemManager, heldItem);

    Check(!plateResult.success &&
          heldItem == kNoItem,
          "T35 Wrong station for plate");

    // T36 不存在的餐盘供应工位
    plateResult = manager.SupplyPlate(
        999, itemManager, heldItem);

    Check(!plateResult.success &&
          plateResult.actionReason ==
              ActionDenialReason::kInvalidStation &&
          heldItem == kNoItem,
          "T36 Invalid plate station");

    // T37 未配置的食材箱
    manager.Initialize(map);

    supplyResult = manager.SupplyIngredient(
        1, itemManager, heldItem);

    Check(!supplyResult.success &&
          supplyResult.actionReason ==
              ActionDenialReason::kWrongIngredient &&
          heldItem == kNoItem,
          "T37 Unconfigured crate");

    // T38 物品编号耗尽
    ItemManager fullManager;

    for (ItemId i = kMinItemId; i <= kMaxItemId; i++)
    {
        fullManager.CreateIngredient(IngredientKind::Bun);
    }

    manager.SetCrateIngredient(1, IngredientKind::Bun);

    supplyResult = manager.SupplyIngredient(
        1, fullManager, heldItem);

    plateResult = manager.SupplyPlate(
        7, fullManager, heldItem);

    Check(!supplyResult.success &&
          !plateResult.success &&
          supplyResult.actionReason ==
              ActionDenialReason::kItemLimitReached &&
          plateResult.actionReason ==
              ActionDenialReason::kItemLimitReached &&
          heldItem == kNoItem,
          "T38 Item ID limit");

    // 输出测试结果
    cout << endl;
    cout << "===== Test Summary =====" << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "Total: " << passed + failed << endl;

    return failed == 0 ? 0 : 1;
}