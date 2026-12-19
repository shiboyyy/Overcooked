/**
 * 文件名称：StationManagerTest.cpp
 * 文件功能：测试工位管理模块的基础功能，
 * 包括工位初始化、查询、食材箱配置、
 * 非法操作处理及工位状态重置。
 */

#include <iostream>
#include "StationManager.h"
#include <cmath>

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

    // ===== 物品放置与取回测试 =====

    // 重新初始化工位和物品管理系统
    manager.Initialize(map);
    itemManager.Reset();
    heldItem = kNoItem;

    // 创建测试食材
    ItemId lettuceId =
        itemManager.CreateIngredient(IngredientKind::Lettuce);

    ItemId tomatoId =
        itemManager.CreateIngredient(IngredientKind::Tomato);

    ItemId pattyId =
        itemManager.CreateIngredient(IngredientKind::Patty);

    ItemId bunId =
        itemManager.CreateIngredient(IngredientKind::Bun);

    ItemId plateId = itemManager.CreatePlate();

    // T39 普通台面放置食材
    heldItem = bunId;

    ActionResult transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == kNoItem &&
          manager.GetStation(10)->itemId == bunId,
          "T39 Place ingredient on counter");

    // T40 放置后物品仍然存在
    Check(itemManager.HasItem(bunId),
          "T40 Item remains in ItemManager");

    // T41 拒绝向已占用工位放置物品
    heldItem = tomatoId;

    transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kStationOccupied &&
          heldItem == tomatoId &&
          manager.GetStation(10)->itemId == bunId,
          "T41 Reject occupied station");

    // T42 玩家持有物品时拒绝取回
    transferResult =
        manager.TakeItem(10, itemManager, heldItem);

    Check(!transferResult.success &&
          heldItem == tomatoId &&
          manager.GetStation(10)->itemId == bunId,
          "T42 Reject take when holding item");

    // T43 从普通台面取回食材
    heldItem = kNoItem;

    transferResult =
        manager.TakeItem(10, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == bunId &&
          manager.GetStation(10)->IsEmpty(),
          "T43 Take ingredient from counter");

    // T44 拒绝从空工位取回物品
    heldItem = kNoItem;

    transferResult =
        manager.TakeItem(10, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kStationEmpty,
          "T44 Reject empty station");

    // T45 普通台面放置餐盘
    heldItem = plateId;

    transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(transferResult.success &&
          manager.GetStation(10)->itemId == plateId &&
          heldItem == kNoItem,
          "T45 Place plate on counter");

    // T46 从普通台面取回餐盘
    transferResult =
        manager.TakeItem(10, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == plateId &&
          manager.GetStation(10)->IsEmpty(),
          "T46 Take plate from counter");

    // T47 切菜台放置生菜
    heldItem = lettuceId;

    transferResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(transferResult.success &&
          manager.GetStation(5)->itemId == lettuceId,
          "T47 Place lettuce on cutting board");

    // T48 从切菜台取回生菜
    transferResult =
        manager.TakeItem(5, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == lettuceId &&
          manager.GetStation(5)->IsEmpty(),
          "T48 Take lettuce from cutting board");

    // T49 切菜台放置番茄
    heldItem = tomatoId;

    transferResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(transferResult.success &&
          manager.GetStation(5)->itemId == tomatoId,
          "T49 Place tomato on cutting board");

    manager.TakeItem(5, itemManager, heldItem);

    // T50 切菜台拒绝肉饼
    heldItem = pattyId;

    transferResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kWrongIngredient &&
          heldItem == pattyId,
          "T50 Reject patty on cutting board");

    // T51 切菜台拒绝餐盘
    heldItem = plateId;

    transferResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(!transferResult.success &&
          heldItem == plateId,
          "T51 Reject plate on cutting board");

    // T52 炉灶放置肉饼
    heldItem = pattyId;

    transferResult =
        manager.PlaceItem(6, itemManager, heldItem);

    Check(transferResult.success &&
          manager.GetStation(6)->itemId == pattyId,
          "T52 Place patty on stove");

    // T53 从炉灶取回肉饼
    transferResult =
        manager.TakeItem(6, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == pattyId &&
          manager.GetStation(6)->IsEmpty(),
          "T53 Take patty from stove");

    // T54 炉灶拒绝生菜
    heldItem = lettuceId;

    transferResult =
        manager.PlaceItem(6, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kWrongIngredient,
          "T54 Reject lettuce on stove");

    // T55 装盘台放置餐盘
    heldItem = plateId;

    transferResult =
        manager.PlaceItem(7, itemManager, heldItem);

    Check(transferResult.success &&
          manager.GetStation(7)->itemId == plateId,
          "T55 Place plate on plate station");

    // T56 装盘台被占用时拒绝供应新餐盘
    heldItem = kNoItem;

    transferResult =
        manager.SupplyPlate(7, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kStationOccupied &&
          heldItem == kNoItem,
          "T56 Reject plate supply when occupied");

    // T57 从装盘台取回餐盘
    transferResult =
        manager.TakeItem(7, itemManager, heldItem);

    Check(transferResult.success &&
          heldItem == plateId &&
          manager.GetStation(7)->IsEmpty(),
          "T57 Take plate from plate station");

    // T58 装盘台拒绝直接放置食材
    heldItem = bunId;

    transferResult =
        manager.PlaceItem(7, itemManager, heldItem);

    Check(!transferResult.success &&
          heldItem == bunId,
          "T58 Reject ingredient on empty plate station");

    // T59 食材箱拒绝放置物品
    transferResult =
        manager.PlaceItem(1, itemManager, heldItem);

    Check(!transferResult.success &&
          heldItem == bunId,
          "T59 Reject placement on crate");

    // T60 无效工位编号
    transferResult =
        manager.PlaceItem(999, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kInvalidStation,
          "T60 Invalid station ID");

    // T61 无效物品编号
    heldItem = kMaxItemId;

    transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(!transferResult.success &&
          transferResult.actionReason ==
              ActionDenialReason::kInvalidItem,
          "T61 Invalid item ID");

    // T62 空手时不能放置物品
    heldItem = kNoItem;

    transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(!transferResult.success &&
          heldItem == kNoItem,
          "T62 Reject placement with empty hand");

    // T63 防止同一物品同时存在于多个工位
    heldItem = lettuceId;

    bool firstPlacement =
        manager.PlaceItem(10, itemManager, heldItem).success;

    // 模拟错误的重复持有编号
    heldItem = lettuceId;

    transferResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(firstPlacement &&
          !transferResult.success &&
          manager.GetStation(10)->itemId == lettuceId &&
          manager.GetStation(5)->IsEmpty(),
          "T63 Reject duplicate item placement");

    heldItem = kNoItem;
    manager.TakeItem(10, itemManager, heldItem);

    // T64 已经装盘的食材不能单独放置
    ActionResult assemblyResult =
        itemManager.AddIngredientToPlate(plateId, bunId);

    heldItem = bunId;

    transferResult =
        manager.PlaceItem(10, itemManager, heldItem);

    Check(assemblyResult.success &&
          !transferResult.success &&
          manager.GetStation(10)->IsEmpty(),
          "T64 Reject placement of plated ingredient");

    // T65 物品取回后工位状态重置
    heldItem = pattyId;

    bool placed =
        manager.PlaceItem(6, itemManager, heldItem).success;

    bool taken =
        manager.TakeItem(6, itemManager, heldItem).success;

    const StationState* resetStove =
        manager.GetStation(6);

    Check(placed && taken &&
          resetStove->IsEmpty() &&
          resetStove->elapsedTime == 0.0f &&
          resetStove->processState ==
              StationProcessState::Idle,
          "T65 Reset station state after taking item");

    // ===== 切菜台加工计时测试 =====

    manager.Initialize(map);
    itemManager.Reset();
    heldItem = kNoItem;

    ItemId chopLettuceId =
        itemManager.CreateIngredient(IngredientKind::Lettuce);

    ItemId chopTomatoId =
        itemManager.CreateIngredient(IngredientKind::Tomato);

    // T66 空切菜台不能开始加工
    ActionResult chopResult =
        manager.StartChopping(5, itemManager);

    Check(!chopResult.success &&
          chopResult.actionReason ==
              ActionDenialReason::kStationEmpty,
          "T66 Reject chopping on empty board");

    // T67 放置生菜
    heldItem = chopLettuceId;

    chopResult =
        manager.PlaceItem(5, itemManager, heldItem);

    Check(chopResult.success,
          "T67 Place lettuce for chopping");

    // T68 启动切菜
    chopResult =
        manager.StartChopping(5, itemManager);

    Check(chopResult.success &&
          manager.GetStation(5)->processState ==
              StationProcessState::Processing,
          "T68 Start chopping");

    // T69 启动加工后食材仍然未切配
    Check(itemManager.GetItem(chopLettuceId)->cutState ==
              CutState::Raw,
          "T69 Ingredient remains raw initially");

    // T70 加工1秒
    manager.Update(1.0f, itemManager);

    Check(manager.GetStation(5)->elapsedTime == 1.0f &&
          itemManager.GetItem(chopLettuceId)->cutState ==
              CutState::Raw,
          "T70 Update chopping for one second");

    // T71 检查加工进度
    Check(std::abs(manager.GetProgress(5) - 1.0f / 3.0f)
              < 0.0001f,
          "T71 Chopping progress");

    // T72 重复启动不能重置加工进度
    chopResult =
        manager.StartChopping(5, itemManager);

    Check(!chopResult.success &&
          chopResult.actionReason ==
              ActionDenialReason::kProcessing &&
          manager.GetStation(5)->elapsedTime == 1.0f,
          "T72 Reject repeated chopping");

    // T73 加工时间尚未达到3秒
    manager.Update(1.0f, itemManager);

    Check(itemManager.GetItem(chopLettuceId)->cutState ==
              CutState::Raw,
          "T73 Chopping not finished after two seconds");

    // T74 加工完成
    manager.Update(1.0f, itemManager);

    Check(itemManager.GetItem(chopLettuceId)->cutState ==
              CutState::Chopped,
          "T74 Lettuce chopped after three seconds");

    // T75 检查工位完成状态
    Check(manager.GetStation(5)->processState ==
              StationProcessState::Finished,
          "T75 Station finished state");

    // T76 加工进度达到100%
    Check(manager.GetProgress(5) == 1.0f,
          "T76 Full chopping progress");

    // T77 完成后不再继续计时
    manager.Update(5.0f, itemManager);

    Check(manager.GetStation(5)->elapsedTime == 3.0f,
          "T77 Stop timer after chopping");

    // T78 已切好的食材不能重复加工
    chopResult =
        manager.StartChopping(5, itemManager);

    Check(!chopResult.success &&
          chopResult.actionReason ==
              ActionDenialReason::kAlreadyChopped,
          "T78 Reject already chopped ingredient");

    // T79 取回加工完成的生菜
    chopResult =
        manager.TakeItem(5, itemManager, heldItem);

    Check(chopResult.success &&
          heldItem == chopLettuceId &&
          itemManager.GetItem(heldItem)->cutState ==
              CutState::Chopped,
          "T79 Take chopped lettuce");

    // T80 取回后进度清零
    Check(manager.GetProgress(5) == 0.0f &&
          manager.GetStation(5)->IsEmpty(),
          "T80 Reset progress after taking item");

    // T81 开始加工番茄
    heldItem = chopTomatoId;

    bool tomatoPlaced =
        manager.PlaceItem(5, itemManager, heldItem).success;

    bool tomatoStarted =
        manager.StartChopping(5, itemManager).success;

    Check(tomatoPlaced && tomatoStarted,
          "T81 Start chopping tomato");

    // T82 加工中途取回食材
    manager.Update(1.5f, itemManager);

    chopResult =
        manager.TakeItem(5, itemManager, heldItem);

    Check(chopResult.success &&
          heldItem == chopTomatoId &&
          itemManager.GetItem(heldItem)->cutState ==
              CutState::Raw,
          "T82 Interrupt chopping");

    // T83 中断后加工状态重置
    Check(manager.GetStation(5)->elapsedTime == 0.0f &&
          manager.GetStation(5)->processState ==
              StationProcessState::Idle,
          "T83 Reset interrupted chopping");

    // T84 重新放置番茄并开始加工
    bool tomatoReplaced =
        manager.PlaceItem(5, itemManager, heldItem).success;

    bool tomatoRestarted =
        manager.StartChopping(5, itemManager).success;

    Check(tomatoReplaced &&
          tomatoRestarted &&
          manager.GetProgress(5) == 0.0f,
          "T84 Restart chopping from zero");

    // T85 无效时间参数不改变加工进度
    manager.Update(-1.0f, itemManager);
    manager.Update(0.0f, itemManager);

    Check(manager.GetStation(5)->elapsedTime == 0.0f,
          "T85 Ignore invalid delta time");

    // T86 单次更新时间超过加工时长
    manager.Update(4.0f, itemManager);

    Check(itemManager.GetItem(chopTomatoId)->cutState ==
              CutState::Chopped &&
          manager.GetStation(5)->elapsedTime == 3.0f &&
          manager.GetProgress(5) == 1.0f,
          "T86 Handle large delta time");

    // T87 炉灶不能执行切菜操作
    chopResult =
        manager.StartChopping(6, itemManager);

    Check(!chopResult.success,
          "T87 Reject chopping on stove");

    // T88 无效工位不能启动加工
    chopResult =
        manager.StartChopping(999, itemManager);

    Check(!chopResult.success &&
          chopResult.actionReason ==
              ActionDenialReason::kInvalidStation,
          "T88 Reject invalid chopping station");

    // T89 无效工位的加工进度为0
    Check(manager.GetProgress(999) == 0.0f,
          "T89 Invalid station progress");

    // 输出测试结果
    cout << endl;
    cout << "===== Test Summary =====" << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "Total: " << passed + failed << endl;

    return failed == 0 ? 0 : 1;
}