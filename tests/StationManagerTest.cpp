/**
 * 文件名称：StationManagerTest.cpp
 * 文件功能：测试工位管理模块的各项功能，
 * 包括工位初始化、食材与餐盘供应、物品放置与取回、
 * 切菜计时、炉灶加热与烧焦、垃圾桶、装盘及出餐检查。
 * 同时覆盖完整烹饪流程、游戏重置和异常状态恢复。
 */

#include <iostream>
#include <cmath>
#include <vector>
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

// 初始化完整烹饪流程的测试环境
bool InitializeCookingTest(
    StationManager& manager,
    ItemManager& itemManager,
    const MapDefinition& map,
    ItemId& heldItem)
{
    if (!manager.Initialize(map))
    {
        return false;
    }

    itemManager.Reset();
    heldItem = kNoItem;

    return manager.SetCrateIngredient(
               1, IngredientKind::Bun).success &&
           manager.SetCrateIngredient(
               2, IngredientKind::Lettuce).success &&
           manager.SetCrateIngredient(
               3, IngredientKind::Tomato).success &&
           manager.SetCrateIngredient(
               4, IngredientKind::Patty).success;
}

// 完成一种食材从获取、加工到装盘的过程
bool PrepareIngredient(
    StationManager& manager,
    ItemManager& itemManager,
    StationId crateId,
    ItemId& heldItem)
{
    // 从食材箱获取食材
    if (!manager.SupplyIngredient(
            crateId, itemManager, heldItem).success)
    {
        return false;
    }

    const ItemState* item =
        itemManager.GetItem(heldItem);

    if (item == nullptr)
    {
        return false;
    }

    IngredientKind ingredient = item->ingredient;

    // 生菜和番茄需要切配
    if (ingredient == IngredientKind::Lettuce ||
        ingredient == IngredientKind::Tomato)
    {
        // 将食材放入切菜台
        if (!manager.PlaceItem(
                5, itemManager, heldItem).success)
        {
            return false;
        }

        // 开始切菜
        if (!manager.StartChopping(
                5, itemManager).success)
        {
            return false;
        }

        // 推进加工时间
        manager.Update(3.0f, itemManager);

        // 取回切好的食材
        if (!manager.TakeItem(
                5, itemManager, heldItem).success)
        {
            return false;
        }
    }

    // 肉饼需要煎熟
    else if (ingredient == IngredientKind::Patty)
    {
        // 放入炉灶，自动开始加热
        if (!manager.PlaceItem(
                6, itemManager, heldItem).success)
        {
            return false;
        }

        // 加热5秒
        manager.Update(5.0f, itemManager);

        // 取回煎熟的肉饼
        if (!manager.TakeItem(
                6, itemManager, heldItem).success)
        {
            return false;
        }
    }

    // 面包胚不需要加工

    // 检查食材是否已经达到装盘条件
    if (!itemManager.IsIngredientReady(heldItem))
    {
        return false;
    }

    // 将食材加入装盘台上的餐盘
    return manager.AssembleDish(
               7, itemManager, heldItem).success &&
           heldItem == kNoItem;
}

// 根据指定食材制作汉堡
// withLettuce：是否添加生菜
// withTomato：是否添加番茄
bool MakeBurger(
    StationManager& manager,
    ItemManager& itemManager,
    ItemId& heldItem,
    bool withLettuce,
    bool withTomato)
{
    // 获取空餐盘
    if (!manager.SupplyPlate(
            7, itemManager, heldItem).success)
    {
        return false;
    }

    // 将餐盘放入装盘台
    if (!manager.PlaceItem(
            7, itemManager, heldItem).success)
    {
        return false;
    }

    // 添加面包胚
    if (!PrepareIngredient(
            manager, itemManager, 1, heldItem))
    {
        return false;
    }

    // 添加肉饼
    if (!PrepareIngredient(
            manager, itemManager, 4, heldItem))
    {
        return false;
    }

    // 根据需要添加生菜
    if (withLettuce)
    {
        if (!PrepareIngredient(
                manager, itemManager, 2, heldItem))
        {
            return false;
        }
    }

    // 根据需要添加番茄
    if (withTomato)
    {
        if (!PrepareIngredient(
                manager, itemManager, 3, heldItem))
        {
            return false;
        }
    }

    // 从装盘台取回完整汉堡
    return manager.TakeItem(
        7, itemManager, heldItem).success;
}

int main()
{
    // 公共测试对象
    StationManager manager;
    ItemManager itemManager;
    MapDefinition map = CreateTestMap();

    ItemId heldItem = kNoItem;

    // ========================================
    // 一、工位基础功能测试（T01～T20）
    // ========================================
    {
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
    }

    // ========================================
    // 二、食材与餐盘供应测试（T21～T38）
    // ========================================
    {
        manager.SetCrateIngredient(
            1, IngredientKind::Bun);

        manager.SetCrateIngredient(
            2, IngredientKind::Lettuce);

        manager.SetCrateIngredient(
            3, IngredientKind::Tomato);

        manager.SetCrateIngredient(
            4, IngredientKind::Patty);

        heldItem = kNoItem;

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
            fullManager.CreateIngredient(
                IngredientKind::Bun);
        }

        manager.SetCrateIngredient(
            1, IngredientKind::Bun);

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
    }

    // ========================================
    // 三、物品放置与取回测试（T39～T65）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        // 创建测试食材
        ItemId lettuceId =
            itemManager.CreateIngredient(
                IngredientKind::Lettuce);

        ItemId tomatoId =
            itemManager.CreateIngredient(
                IngredientKind::Tomato);

        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        ItemId bunId =
            itemManager.CreateIngredient(
                IngredientKind::Bun);

        ItemId plateId = itemManager.CreatePlate();

        // T39 普通台面放置食材
        heldItem = bunId;

        ActionResult transferResult =
            manager.PlaceItem(
                10, itemManager, heldItem);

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
            manager.PlaceItem(
                10, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kStationOccupied &&
              heldItem == tomatoId &&
              manager.GetStation(10)->itemId == bunId,
              "T41 Reject occupied station");

        // T42 玩家持有物品时拒绝取回
        transferResult =
            manager.TakeItem(
                10, itemManager, heldItem);

        Check(!transferResult.success &&
              heldItem == tomatoId &&
              manager.GetStation(10)->itemId == bunId,
              "T42 Reject take when holding item");

        // T43 从普通台面取回食材
        heldItem = kNoItem;

        transferResult =
            manager.TakeItem(
                10, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem == bunId &&
              manager.GetStation(10)->IsEmpty(),
              "T43 Take ingredient from counter");

        // T44 拒绝从空工位取回物品
        heldItem = kNoItem;

        transferResult =
            manager.TakeItem(
                10, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kStationEmpty,
              "T44 Reject empty station");

        // T45 普通台面放置餐盘
        heldItem = plateId;

        transferResult =
            manager.PlaceItem(
                10, itemManager, heldItem);

        Check(transferResult.success &&
              manager.GetStation(10)->itemId == plateId &&
              heldItem == kNoItem,
              "T45 Place plate on counter");

        // T46 从普通台面取回餐盘
        transferResult =
            manager.TakeItem(
                10, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem == plateId &&
              manager.GetStation(10)->IsEmpty(),
              "T46 Take plate from counter");

        // T47 切菜台放置生菜
        heldItem = lettuceId;

        transferResult =
            manager.PlaceItem(
                5, itemManager, heldItem);

        Check(transferResult.success &&
              manager.GetStation(5)->itemId == lettuceId,
              "T47 Place lettuce on cutting board");

        // T48 从切菜台取回生菜
        transferResult =
            manager.TakeItem(
                5, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem == lettuceId &&
              manager.GetStation(5)->IsEmpty(),
              "T48 Take lettuce from cutting board");

        // T49 切菜台放置番茄
        heldItem = tomatoId;

        transferResult =
            manager.PlaceItem(
                5, itemManager, heldItem);

        Check(transferResult.success &&
              manager.GetStation(5)->itemId == tomatoId,
              "T49 Place tomato on cutting board");

        manager.TakeItem(5, itemManager, heldItem);

        // T50 切菜台拒绝肉饼
        heldItem = pattyId;

        transferResult =
            manager.PlaceItem(
                5, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kWrongIngredient &&
              heldItem == pattyId,
              "T50 Reject patty on cutting board");

        // T51 切菜台拒绝餐盘
        heldItem = plateId;

        transferResult =
            manager.PlaceItem(
                5, itemManager, heldItem);

        Check(!transferResult.success &&
              heldItem == plateId,
              "T51 Reject plate on cutting board");

        // T52 炉灶放置肉饼
        heldItem = pattyId;

        transferResult =
            manager.PlaceItem(
                6, itemManager, heldItem);

        Check(transferResult.success &&
              manager.GetStation(6)->itemId == pattyId,
              "T52 Place patty on stove");

        // T53 从炉灶取回肉饼
        transferResult =
            manager.TakeItem(
                6, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem == pattyId &&
              manager.GetStation(6)->IsEmpty(),
              "T53 Take patty from stove");

        // T54 炉灶拒绝生菜
        heldItem = lettuceId;

        transferResult =
            manager.PlaceItem(
                6, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kWrongIngredient,
              "T54 Reject lettuce on stove");

        // T55 装盘台放置餐盘
        heldItem = plateId;

        transferResult =
            manager.PlaceItem(
                7, itemManager, heldItem);

        Check(transferResult.success &&
              manager.GetStation(7)->itemId == plateId,
              "T55 Place plate on plate station");

        // T56 装盘台被占用时照样能领新餐盘（装盘台是不限量的盘子堆）
        heldItem = kNoItem;

        transferResult =
            manager.SupplyPlate(
                7, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem != kNoItem &&
              heldItem != plateId &&
              manager.GetStation(7)->itemId == plateId,
              "T56 Supply new plate when occupied");

        // 清理多领出的餐盘，恢复装盘台上仍是原餐盘的状态
        manager.DiscardItem(9, itemManager, heldItem);
        heldItem = kNoItem;

        // T57 从装盘台取回餐盘
        transferResult =
            manager.TakeItem(
                7, itemManager, heldItem);

        Check(transferResult.success &&
              heldItem == plateId &&
              manager.GetStation(7)->IsEmpty(),
              "T57 Take plate from plate station");

        // T58 装盘台拒绝直接放置食材
        heldItem = bunId;

        transferResult =
            manager.PlaceItem(
                7, itemManager, heldItem);

        Check(!transferResult.success &&
              heldItem == bunId,
              "T58 Reject ingredient on empty plate station");

        // T59 食材箱拒绝放置物品
        transferResult =
            manager.PlaceItem(
                1, itemManager, heldItem);

        Check(!transferResult.success &&
              heldItem == bunId,
              "T59 Reject placement on crate");

        // T60 无效工位编号
        transferResult =
            manager.PlaceItem(
                999, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kInvalidStation,
              "T60 Invalid station ID");

        // T61 无效物品编号
        heldItem = kMaxItemId;

        transferResult =
            manager.PlaceItem(
                10, itemManager, heldItem);

        Check(!transferResult.success &&
              transferResult.actionReason ==
                  ActionDenialReason::kInvalidItem,
              "T61 Invalid item ID");

        // T62 空手时不能放置物品
        heldItem = kNoItem;

        transferResult =
            manager.PlaceItem(
                10, itemManager, heldItem);

        Check(!transferResult.success &&
              heldItem == kNoItem,
              "T62 Reject placement with empty hand");

        // T63 防止同一物品同时存在于多个工位
        heldItem = lettuceId;

        bool firstPlacement =
            manager.PlaceItem(
                10, itemManager, heldItem).success;

        // 模拟错误的重复持有编号
        heldItem = lettuceId;

        transferResult =
            manager.PlaceItem(
                5, itemManager, heldItem);

        Check(firstPlacement &&
              !transferResult.success &&
              manager.GetStation(10)->itemId == lettuceId &&
              manager.GetStation(5)->IsEmpty(),
              "T63 Reject duplicate item placement");

        heldItem = kNoItem;

        manager.TakeItem(
            10, itemManager, heldItem);

        // T64 已经装盘的食材不能单独放置
        ActionResult assemblyResult =
            itemManager.AddIngredientToPlate(
                plateId, bunId);

        heldItem = bunId;

        transferResult =
            manager.PlaceItem(
                10, itemManager, heldItem);

        Check(assemblyResult.success &&
              !transferResult.success &&
              manager.GetStation(10)->IsEmpty(),
              "T64 Reject placement of plated ingredient");

        // T65 物品取回后工位状态重置
        heldItem = pattyId;

        bool placed =
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        bool taken =
            manager.TakeItem(
                6, itemManager, heldItem).success;

        const StationState* resetStove =
            manager.GetStation(6);

        Check(placed && taken &&
              resetStove->IsEmpty() &&
              resetStove->elapsedTime == 0.0f &&
              resetStove->processState ==
                  StationProcessState::Idle,
              "T65 Reset station state after taking item");
    }

    // ========================================
    // 四、切菜台加工计时测试（T66～T89）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        ItemId chopLettuceId =
            itemManager.CreateIngredient(
                IngredientKind::Lettuce);

        ItemId chopTomatoId =
            itemManager.CreateIngredient(
                IngredientKind::Tomato);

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
            manager.PlaceItem(
                5, itemManager, heldItem);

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
        Check(std::abs(
                  manager.GetProgress(5) - 1.0f / 3.0f)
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
            manager.TakeItem(
                5, itemManager, heldItem);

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
            manager.PlaceItem(
                5, itemManager, heldItem).success;

        bool tomatoStarted =
            manager.StartChopping(
                5, itemManager).success;

        Check(tomatoPlaced && tomatoStarted,
              "T81 Start chopping tomato");

        // T82 加工中途取回食材
        manager.Update(1.5f, itemManager);

        chopResult =
            manager.TakeItem(
                5, itemManager, heldItem);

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
            manager.PlaceItem(
                5, itemManager, heldItem).success;

        bool tomatoRestarted =
            manager.StartChopping(
                5, itemManager).success;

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
    }

    // ========================================
    // 五、炉灶加热与烧焦测试（T90～T105）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        ItemId stovePattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        // T90 放入生肉饼
        heldItem = stovePattyId;

        ActionResult stoveResult =
            manager.PlaceItem(
                6, itemManager, heldItem);

        Check(stoveResult.success &&
              heldItem == kNoItem,
              "T90 Place patty on stove");

        // T91 放入后自动开始加热
        Check(manager.GetStation(6)->processState ==
                  StationProcessState::Processing,
              "T91 Start heating automatically");

        // T92 初始加热时间为0
        Check(manager.GetStation(6)->elapsedTime == 0.0f,
              "T92 Initial heating time");

        // T93 加热2秒
        manager.Update(2.0f, itemManager);

        Check(itemManager.GetItem(stovePattyId)->heatState ==
                  HeatState::Unheated,
              "T93 Patty remains unheated before five seconds");

        // T94 检查煎熟进度
        Check(std::abs(
                  manager.GetProgress(6) - 0.4f)
                  < 0.0001f,
              "T94 Cooking progress");

        // T95 累计加热5秒
        manager.Update(3.0f, itemManager);

        Check(itemManager.GetItem(stovePattyId)->heatState ==
                  HeatState::Cooked,
              "T95 Patty cooked after five seconds");

        // T96 检查炉灶完成状态
        Check(manager.GetStation(6)->processState ==
                  StationProcessState::Finished,
              "T96 Stove finished state");

        // T97 煎熟后进入烧焦进度
        Check(manager.GetProgress(6) == 0.0f,
              "T97 Start burning progress");

        // T98 煎熟后继续加热2秒
        manager.Update(2.0f, itemManager);

        Check(manager.GetStation(6)->elapsedTime == 7.0f &&
              itemManager.GetItem(stovePattyId)->heatState ==
                  HeatState::Cooked,
              "T98 Continue heating cooked patty");

        // T99 检查烧焦进度
        Check(std::abs(
                  manager.GetProgress(6) - 0.4f)
                  < 0.0001f,
              "T99 Burning progress");

        // T100 累计加热10秒
        manager.Update(3.0f, itemManager);

        Check(itemManager.GetItem(stovePattyId)->heatState ==
                  HeatState::Burnt,
              "T100 Patty burnt after ten seconds");

        // T101 检查烧焦工位状态
        Check(manager.GetStation(6)->processState ==
                  StationProcessState::Burnt,
              "T101 Stove burnt state");

        // T102 烧焦后停止计时
        manager.Update(5.0f, itemManager);

        Check(manager.GetStation(6)->elapsedTime == 10.0f,
              "T102 Stop heating after burning");

        // T103 烧焦进度为100%
        Check(manager.GetProgress(6) == 1.0f,
              "T103 Full burning progress");

        // T104 取回烧焦的肉饼
        stoveResult =
            manager.TakeItem(
                6, itemManager, heldItem);

        Check(stoveResult.success &&
              heldItem == stovePattyId &&
              itemManager.GetItem(heldItem)->heatState ==
                  HeatState::Burnt,
              "T104 Take burnt patty");

        // T105 取回后炉灶恢复空闲
        Check(manager.GetStation(6)->IsEmpty() &&
              manager.GetStation(6)->elapsedTime == 0.0f &&
              manager.GetStation(6)->processState ==
                  StationProcessState::Idle,
              "T105 Reset stove after taking item");
    }

    // ========================================
    // 六、炉灶中断与重新加热测试（T106～T114）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        heldItem = pattyId;

        // T106 开始加热
        Check(manager.PlaceItem(
                  6, itemManager, heldItem).success,
              "T106 Start heating patty");

        // T107 未煎熟时取回肉饼
        manager.Update(2.0f, itemManager);

        ActionResult result =
            manager.TakeItem(
                6, itemManager, heldItem);

        Check(result.success &&
              heldItem == pattyId &&
              itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Unheated,
              "T107 Interrupt heating");

        // T108 重新放入后从0秒开始
        result =
            manager.PlaceItem(
                6, itemManager, heldItem);

        Check(result.success &&
              manager.GetStation(6)->elapsedTime == 0.0f,
              "T108 Restart heating from zero");

        // T109 煎熟后及时取回
        manager.Update(5.0f, itemManager);

        result =
            manager.TakeItem(
                6, itemManager, heldItem);

        Check(result.success &&
              heldItem == pattyId &&
              itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Cooked,
              "T109 Take cooked patty");

        // T110 已煎熟肉饼可以用于装盘
        Check(itemManager.IsIngredientReady(pattyId),
              "T110 Cooked patty is ready");

        // T111 将煎熟的肉饼重新放入炉灶
        result =
            manager.PlaceItem(
                6, itemManager, heldItem);

        Check(result.success &&
              manager.GetStation(6)->elapsedTime == 5.0f &&
              manager.GetStation(6)->processState ==
                  StationProcessState::Finished,
              "T111 Replace cooked patty on stove");

        // T112 再加热5秒后烧焦
        manager.Update(5.0f, itemManager);

        Check(itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Burnt,
              "T112 Burn previously cooked patty");

        // T113 烧焦肉饼不能用于装盘
        Check(!itemManager.IsIngredientReady(pattyId),
              "T113 Burnt patty is not ready");

        // T114 重新放入烧焦肉饼
        bool taken =
            manager.TakeItem(
                6, itemManager, heldItem).success;

        bool placed =
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        Check(taken && placed &&
              manager.GetStation(6)->processState ==
                  StationProcessState::Burnt &&
              manager.GetStation(6)->elapsedTime == 10.0f,
              "T114 Replace burnt patty");
    }

    // ========================================
    // 七、多工位与异常时间测试（T115～T120）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        ItemId lettuceId =
            itemManager.CreateIngredient(
                IngredientKind::Lettuce);

        // 将肉饼放入炉灶
        heldItem = pattyId;

        bool pattyPlaced =
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        // 将生菜放入切菜台
        heldItem = lettuceId;

        bool lettucePlaced =
            manager.PlaceItem(
                5, itemManager, heldItem).success;

        bool choppingStarted =
            manager.StartChopping(
                5, itemManager).success;

        // T115 两个工位同时加工
        Check(pattyPlaced &&
              lettucePlaced &&
              choppingStarted,
              "T115 Start two stations simultaneously");

        // T116 无效时间不影响加工
        manager.Update(-1.0f, itemManager);
        manager.Update(0.0f, itemManager);

        Check(manager.GetStation(5)->elapsedTime == 0.0f &&
              manager.GetStation(6)->elapsedTime == 0.0f,
              "T116 Ignore invalid time for both stations");

        // T117 统一推进两个工位的时间
        manager.Update(3.0f, itemManager);

        Check(itemManager.GetItem(lettuceId)->cutState ==
                  CutState::Chopped &&
              itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Unheated,
              "T117 Chopping finishes before cooking");

        // T118 肉饼煎熟，切菜台停止计时
        manager.Update(2.0f, itemManager);

        Check(itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Cooked &&
              manager.GetStation(5)->elapsedTime == 3.0f,
              "T118 Independent station timers");

        // T119 肉饼烧焦不影响生菜
        manager.Update(5.0f, itemManager);

        Check(itemManager.GetItem(pattyId)->heatState ==
                  HeatState::Burnt &&
              itemManager.GetItem(lettuceId)->cutState ==
                  CutState::Chopped,
              "T119 Burning does not affect chopping");

        // 重新初始化，测试单次更新时间过大
        manager.Initialize(map);
        itemManager.Reset();

        heldItem =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        ItemId largeDeltaPattyId = heldItem;

        bool largeDeltaPlaced =
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        // T120 单次更新12秒
        manager.Update(12.0f, itemManager);

        Check(largeDeltaPlaced &&
              itemManager.GetItem(
                  largeDeltaPattyId)->heatState ==
                  HeatState::Burnt &&
              manager.GetStation(6)->elapsedTime == 10.0f &&
              manager.GetStation(6)->processState ==
                  StationProcessState::Burnt,
              "T120 Handle large delta time");
    }

    // ========================================
    // 八、垃圾桶功能测试（T121～T130）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        // T121 空手不能丢弃物品
        ActionResult result =
            manager.DiscardItem(
                9, itemManager, heldItem);

        Check(!result.success,
              "T121 Reject discarding with empty hands");

        // 创建普通食材
        ItemId bunId =
            itemManager.CreateIngredient(
                IngredientKind::Bun);

        heldItem = bunId;

        // T122 非垃圾桶不能丢弃物品
        result = manager.DiscardItem(
            10, itemManager, heldItem);

        Check(!result.success &&
              heldItem == bunId &&
              itemManager.HasItem(bunId),
              "T122 Reject discarding on counter");

        // T123 丢弃普通食材
        result = manager.DiscardItem(
            9, itemManager, heldItem);

        Check(result.success,
              "T123 Discard ingredient");

        // T124 食材被删除
        Check(!itemManager.HasItem(bunId),
              "T124 Ingredient removed");

        // T125 玩家手持槽清空
        Check(heldItem == kNoItem,
              "T125 Clear held item");

        // 创建烧焦的肉饼
        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        itemManager.CookIngredient(pattyId);
        itemManager.BurnIngredient(pattyId);

        heldItem = pattyId;

        // T126 丢弃烧焦肉饼
        result = manager.DiscardItem(
            9, itemManager, heldItem);

        Check(result.success &&
              !itemManager.HasItem(pattyId),
              "T126 Discard burnt patty");

        // 创建空餐盘
        ItemId plateId =
            itemManager.CreatePlate();

        heldItem = plateId;

        // T127 丢弃空餐盘
        result = manager.DiscardItem(
            9, itemManager, heldItem);

        Check(result.success &&
              !itemManager.HasItem(plateId),
              "T127 Discard empty plate");

        // 创建装有食材的餐盘
        plateId = itemManager.CreatePlate();

        bunId = itemManager.CreateIngredient(
            IngredientKind::Bun);

        itemManager.AddIngredientToPlate(
            plateId, bunId);

        heldItem = plateId;

        // T128 丢弃装有食材的餐盘
        result = manager.DiscardItem(
            9, itemManager, heldItem);

        Check(result.success &&
              !itemManager.HasItem(plateId),
              "T128 Discard plate with ingredient");

        // T129 盘内食材同时被删除
        Check(!itemManager.HasItem(bunId),
              "T129 Remove ingredients inside plate");

        // T130 无效工位不能执行丢弃操作
        result = manager.DiscardItem(
            999, itemManager, heldItem);

        Check(!result.success &&
              result.actionReason ==
                  ActionDenialReason::kInvalidStation,
              "T130 Reject invalid trash station");
    }

    // ========================================
    // 九、装盘台功能测试（T131～T142）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        ItemId bunId =
            itemManager.CreateIngredient(
                IngredientKind::Bun);

        heldItem = bunId;

        // T131 空装盘台不能装盘
        ActionResult result =
            manager.AssembleDish(
                7, itemManager, heldItem);

        Check(!result.success &&
              heldItem == bunId,
              "T131 Reject assembly without plate");

        // 创建并放置餐盘
        ItemId plateId =
            itemManager.CreatePlate();

        heldItem = plateId;

        // T132 将餐盘放入装盘台
        Check(manager.PlaceItem(
                  7, itemManager, heldItem).success,
              "T132 Place plate on plate station");

        // T133 将面包胚装入餐盘
        heldItem = bunId;

        result = manager.AssembleDish(
            7, itemManager, heldItem);

        Check(result.success,
              "T133 Add bun to plate");

        // T134 装盘后清空手持槽
        Check(heldItem == kNoItem,
              "T134 Clear held ingredient");

        // T135 检查餐盘内食材数量
        Check(itemManager.GetPlateContents(
                  plateId)->ingredients.size() == 1,
              "T135 Check plate contents");

        // 创建生肉饼
        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        heldItem = pattyId;

        // T136 生肉饼不能装盘
        result = manager.AssembleDish(
            7, itemManager, heldItem);

        Check(!result.success &&
              heldItem == pattyId,
              "T136 Reject raw patty");

        // T137 熟肉饼可以装盘
        itemManager.CookIngredient(pattyId);

        result = manager.AssembleDish(
            7, itemManager, heldItem);

        Check(result.success,
              "T137 Add cooked patty");

        // T138 检查餐盘内两份食材
        Check(itemManager.GetPlateContents(
                  plateId)->ingredients.size() == 2,
              "T138 Plate contains two ingredients");

        // 创建重复面包胚
        ItemId duplicateBun =
            itemManager.CreateIngredient(
                IngredientKind::Bun);

        heldItem = duplicateBun;

        // T139 拒绝重复食材
        result = manager.AssembleDish(
            7, itemManager, heldItem);

        Check(!result.success &&
              heldItem == duplicateBun,
              "T139 Reject duplicate ingredient");

        // T140 装盘失败后餐盘内容不变
        Check(itemManager.GetPlateContents(
                  plateId)->ingredients.size() == 2,
              "T140 Preserve plate after failed assembly");

        // 清理手持的重复面包胚
        manager.DiscardItem(
            9, itemManager, heldItem);

        // T141 取回装好的餐盘
        result = manager.TakeItem(
            7, itemManager, heldItem);

        Check(result.success &&
              heldItem == plateId,
              "T141 Take assembled plate");

        // T142 取回后装盘台为空
        Check(manager.GetStation(7)->IsEmpty(),
              "T142 Plate station becomes empty");
    }

    // ========================================
    // 十、出餐口功能测试（T143～T154）
    // ========================================
    {
        manager.Initialize(map);
        itemManager.Reset();
        heldItem = kNoItem;

        DishInfo dish;

        // T143 空手不能出餐
        ActionResult result =
            manager.CheckServingDish(
                8, itemManager, heldItem, dish);

        Check(!result.success,
              "T143 Reject serving with empty hands");

        // 创建面包胚
        ItemId bunId =
            itemManager.CreateIngredient(
                IngredientKind::Bun);

        heldItem = bunId;

        // T144 单独食材不能出餐
        result = manager.CheckServingDish(
            8, itemManager, heldItem, dish);

        Check(!result.success,
              "T144 Reject serving ingredient");

        // 创建餐盘
        ItemId plateId =
            itemManager.CreatePlate();

        heldItem = plateId;

        // T145 空餐盘不能出餐
        result = manager.CheckServingDish(
            8, itemManager, heldItem, dish);

        Check(!result.success,
              "T145 Reject empty plate");

        // 将面包胚加入餐盘
        itemManager.AddIngredientToPlate(
            plateId, bunId);

        // T146 不完整菜品不能出餐
        result = manager.CheckServingDish(
            8, itemManager, heldItem, dish);

        Check(!result.success &&
              result.actionReason ==
                  ActionDenialReason::kDishIncomplete,
              "T146 Reject incomplete dish");

        // 创建并加工肉饼
        ItemId pattyId =
            itemManager.CreateIngredient(
                IngredientKind::Patty);

        itemManager.CookIngredient(pattyId);

        itemManager.AddIngredientToPlate(
            plateId, pattyId);

        // T147 完整汉堡通过出餐检查
        result = manager.CheckServingDish(
            8, itemManager, heldItem, dish);

        Check(result.success,
              "T147 Accept completed burger");

        // T148 检查菜品信息
        Check(dish.completed &&
              !dish.burnt &&
              dish.recipeId != kNoRecipe,
              "T148 Check dish information");

        // T149 检查出餐不会改变手持物品
        Check(heldItem == plateId,
              "T149 Preserve held plate");

        // T150 检查出餐不会提前删除食材
        Check(itemManager.HasItem(bunId) &&
              itemManager.HasItem(pattyId) &&
              itemManager.GetPlateContents(
                  plateId)->ingredients.size() == 2,
              "T150 Preserve dish before order matching");

        // T151 非出餐口不能提交菜品
        result = manager.CheckServingDish(
            10, itemManager, heldItem, dish);

        Check(!result.success,
              "T151 Reject serving on counter");

        // T152 模拟订单匹配成功后的清盘
        Check(itemManager.ClearPlate(plateId),
              "T152 Clear plate after delivery");

        // T153 清盘后保留餐盘
        Check(itemManager.HasItem(plateId) &&
              heldItem == plateId &&
              itemManager.GetPlateContents(
                  plateId)->ingredients.empty(),
              "T153 Preserve empty plate");

        // T154 已交付的食材被删除
        Check(!itemManager.HasItem(bunId) &&
              !itemManager.HasItem(pattyId),
              "T154 Remove delivered ingredients");
    }

    // ========================================
    // 十一、四种汉堡完整制作流程测试
    // T155～T170
    // ========================================
    {
        bool lettuceOptions[] = {
            false, true, false, true
        };

        bool tomatoOptions[] = {
            false, false, true, true
        };

        int expectedCounts[] = {
            2, 3, 3, 4
        };

        const char* makeNames[] = {
            "T155 Make basic burger",
            "T159 Make lettuce burger",
            "T163 Make tomato burger",
            "T167 Make deluxe burger"
        };

        const char* countNames[] = {
            "T156 Basic burger ingredient count",
            "T160 Lettuce burger ingredient count",
            "T164 Tomato burger ingredient count",
            "T168 Deluxe burger ingredient count"
        };

        const char* servingNames[] = {
            "T157 Serve basic burger",
            "T161 Serve lettuce burger",
            "T165 Serve tomato burger",
            "T169 Serve deluxe burger"
        };

        const char* stateNames[] = {
            "T158 Basic burger station states",
            "T162 Lettuce burger station states",
            "T166 Tomato burger station states",
            "T170 Deluxe burger station states"
        };

        // 保存四种菜品的编号，供后续检查
        RecipeId recipeIds[4] = {
            kNoRecipe, kNoRecipe,
            kNoRecipe, kNoRecipe
        };

        for (int i = 0; i < 4; i++)
        {
            // 每次制作前重新初始化
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);

            // 制作对应种类的汉堡
            bool made = initialized &&
                MakeBurger(
                    manager,
                    itemManager,
                    heldItem,
                    lettuceOptions[i],
                    tomatoOptions[i]);

            Check(made, makeNames[i]);

            // 检查餐盘内的食材数量
            const PlateContents* plate =
                itemManager.GetPlateContents(heldItem);

            Check(made &&
                  plate != nullptr &&
                  plate->ingredients.size() ==
                      expectedCounts[i],
                  countNames[i]);

            // 检查菜品是否可以出餐
            DishInfo dish;

            ActionResult result =
                manager.CheckServingDish(
                    8, itemManager, heldItem, dish);

            Check(made &&
                  result.success &&
                  dish.completed &&
                  !dish.burnt &&
                  dish.recipeId != kNoRecipe,
                  servingNames[i]);

            if (result.success)
            {
                recipeIds[i] = dish.recipeId;
            }

            // 检查加工工位是否已经恢复为空闲
            const StationState* board =
                manager.GetStation(5);

            const StationState* stove =
                manager.GetStation(6);

            const StationState* plateStation =
                manager.GetStation(7);

            Check(made &&
                  board != nullptr &&
                  stove != nullptr &&
                  plateStation != nullptr &&
                  board->IsEmpty() &&
                  stove->IsEmpty() &&
                  plateStation->IsEmpty() &&
                  board->processState ==
                      StationProcessState::Idle &&
                  stove->processState ==
                      StationProcessState::Idle &&
                  board->elapsedTime == 0.0f &&
                  stove->elapsedTime == 0.0f,
                  stateNames[i]);
        }

        // T171 四种汉堡应当对应不同的菜谱编号
        bool differentRecipes = true;

        for (int i = 0; i < 4; i++)
        {
            if (recipeIds[i] == kNoRecipe)
            {
                differentRecipes = false;
            }

            for (int j = i + 1; j < 4; j++)
            {
                if (recipeIds[i] == recipeIds[j])
                {
                    differentRecipes = false;
                }
            }
        }

        Check(differentRecipes,
              "T171 Four different burger recipes");
    }

    // ========================================
    // 十二、异常烹饪流程恢复测试
    // T172～T180
    // ========================================
    {
        bool initialized = InitializeCookingTest(
            manager, itemManager, map, heldItem);

        // T172 获取餐盘并放入装盘台
        bool plateReady = initialized &&
            manager.SupplyPlate(
                7, itemManager, heldItem).success &&
            manager.PlaceItem(
                7, itemManager, heldItem).success;

        Check(plateReady,
              "T172 Prepare plate");

        // T173 添加面包胚
        Check(PrepareIngredient(
                  manager, itemManager, 1, heldItem),
              "T173 Add bun");

        // T174 获取肉饼并放入炉灶
        bool pattyPlaced =
            manager.SupplyIngredient(
                4, itemManager, heldItem).success &&
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        Check(pattyPlaced,
              "T174 Place raw patty");

        // T175 肉饼烧焦
        manager.Update(10.0f, itemManager);

        Check(manager.GetStation(6)->processState ==
                  StationProcessState::Burnt,
              "T175 Patty becomes burnt");

        // T176 取回烧焦肉饼
        ActionResult result =
            manager.TakeItem(
                6, itemManager, heldItem);

        ItemId burntPattyId = heldItem;

        const ItemState* burntPatty =
            itemManager.GetItem(burntPattyId);

        Check(result.success &&
              burntPatty != nullptr &&
              burntPatty->heatState == HeatState::Burnt,
              "T176 Take burnt patty");

        // T177 烧焦肉饼不能装盘
        result = manager.AssembleDish(
            7, itemManager, heldItem);

        Check(!result.success &&
              heldItem == burntPattyId,
              "T177 Reject burnt patty");

        // T178 丢弃烧焦肉饼
        result = manager.DiscardItem(
            9, itemManager, heldItem);

        Check(result.success &&
              heldItem == kNoItem &&
              !itemManager.HasItem(burntPattyId),
              "T178 Discard burnt patty");

        // T179 重新获取肉饼、加工并装盘
        Check(PrepareIngredient(
                  manager, itemManager, 4, heldItem),
              "T179 Prepare replacement patty");

        // T180 取回汉堡并进行出餐检查
        DishInfo dish;

        bool served =
            manager.TakeItem(
                7, itemManager, heldItem).success &&
            manager.CheckServingDish(
                8, itemManager, heldItem, dish).success;

        Check(served &&
              dish.completed &&
              !dish.burnt,
              "T180 Recover and serve burger");
    }

    // ========================================
    // 十三、连续出餐与餐盘重复使用测试
    // T181～T190
    // ========================================
    {
        bool initialized = InitializeCookingTest(
            manager, itemManager, map, heldItem);

        // T181 制作第一个汉堡
        bool firstMade = initialized &&
            MakeBurger(
                manager, itemManager,
                heldItem, false, false);

        Check(firstMade,
              "T181 Make first burger");

        ItemId reusablePlateId = heldItem;

        // T182 第一次出餐检查
        DishInfo firstDish;

        ActionResult result =
            manager.CheckServingDish(
                8, itemManager, heldItem, firstDish);

        Check(result.success &&
              firstDish.completed,
              "T182 Serve first burger");

        // 保存第一个汉堡的食材编号
        vector<ItemId> firstIngredients;

        const PlateContents* firstPlate =
            itemManager.GetPlateContents(
                reusablePlateId);

        if (firstPlate != nullptr)
        {
            firstIngredients = firstPlate->ingredients;
        }

        // T183 模拟订单成功后的清盘
        Check(itemManager.ClearPlate(reusablePlateId),
              "T183 Clear first burger");

        // T184 第一个汉堡的食材全部删除
        bool allRemoved =
            firstIngredients.size() == 2;

        for (int i = 0;
             i < static_cast<int>(firstIngredients.size());
             i++)
        {
            if (itemManager.HasItem(firstIngredients[i]))
            {
                allRemoved = false;
            }
        }

        Check(allRemoved,
              "T184 Remove first burger ingredients");

        // T185 餐盘仍然存在且为空
        const PlateContents* emptyPlate =
            itemManager.GetPlateContents(
                reusablePlateId);

        Check(heldItem == reusablePlateId &&
              itemManager.HasItem(reusablePlateId) &&
              emptyPlate != nullptr &&
              emptyPlate->ingredients.empty(),
              "T185 Preserve reusable plate");

        // T186 将原来的餐盘重新放入装盘台
        result = manager.PlaceItem(
            7, itemManager, heldItem);

        Check(result.success &&
              heldItem == kNoItem,
              "T186 Reuse original plate");

        // T187 制作第二个汉堡
        bool secondPrepared =
            PrepareIngredient(
                manager, itemManager, 1, heldItem) &&
            PrepareIngredient(
                manager, itemManager, 4, heldItem) &&
            PrepareIngredient(
                manager, itemManager, 2, heldItem) &&
            PrepareIngredient(
                manager, itemManager, 3, heldItem);

        Check(secondPrepared,
              "T187 Prepare second burger");

        // T188 取回第二个汉堡
        result = manager.TakeItem(
            7, itemManager, heldItem);

        Check(result.success &&
              heldItem == reusablePlateId,
              "T188 Take reused plate");

        // T189 检查第二个汉堡
        const PlateContents* secondPlate =
            itemManager.GetPlateContents(heldItem);

        Check(secondPlate != nullptr &&
              secondPlate->ingredients.size() == 4,
              "T189 Second burger ingredient count");

        // T190 第二次出餐检查
        DishInfo secondDish;

        result = manager.CheckServingDish(
            8, itemManager, heldItem, secondDish);

        Check(result.success &&
              secondDish.completed &&
              !secondDish.burnt &&
              firstDish.recipeId != kNoRecipe &&
              secondDish.recipeId != firstDish.recipeId,
              "T190 Serve second burger");
    }

    // ========================================
    // 十四、游戏重置测试
    // T191～T200
    // ========================================
    {
        bool initialized = InitializeCookingTest(
            manager, itemManager, map, heldItem);

        // T191 获取餐盘并放入装盘台
        bool platePlaced = initialized &&
            manager.SupplyPlate(
                7, itemManager, heldItem).success &&
            manager.PlaceItem(
                7, itemManager, heldItem).success;

        Check(platePlaced,
              "T191 Place plate before reset");

        ItemId oldPlateId =
            manager.GetStation(7)->itemId;

        // T192 获取肉饼并开始加热
        bool pattyPlaced =
            manager.SupplyIngredient(
                4, itemManager, heldItem).success &&
            manager.PlaceItem(
                6, itemManager, heldItem).success;

        Check(pattyPlaced,
              "T192 Start cooking before reset");

        ItemId oldPattyId =
            manager.GetStation(6)->itemId;

        // T193 加热2秒
        manager.Update(2.0f, itemManager);

        Check(manager.GetStation(6)->elapsedTime == 2.0f,
              "T193 Cooking progress before reset");

        // 模拟游戏重新开始
        manager.Reset();
        itemManager.Reset();
        heldItem = kNoItem;

        // T194 检查所有工位是否清空
        bool allEmpty = true;

        for (const auto& entry :
             manager.GetAllStations())
        {
            if (!entry.second.IsEmpty())
            {
                allEmpty = false;
            }
        }

        Check(allEmpty,
              "T194 All stations empty after reset");

        // T195 检查所有工位的加工状态
        bool allIdle = true;

        for (const auto& entry :
             manager.GetAllStations())
        {
            if (entry.second.processState !=
                    StationProcessState::Idle ||
                entry.second.elapsedTime != 0.0f)
            {
                allIdle = false;
            }
        }

        Check(allIdle,
              "T195 All station timers reset");

        // T196 上一局餐盘已删除
        Check(!itemManager.HasItem(oldPlateId),
              "T196 Old plate removed");

        // T197 上一局肉饼已删除
        Check(!itemManager.HasItem(oldPattyId),
              "T197 Old patty removed");

        // T198 食材箱配置仍然保留
        Check(manager.GetStation(1)->supplyIngredient ==
                  IngredientKind::Bun &&
              manager.GetStation(2)->supplyIngredient ==
                  IngredientKind::Lettuce &&
              manager.GetStation(3)->supplyIngredient ==
                  IngredientKind::Tomato &&
              manager.GetStation(4)->supplyIngredient ==
                  IngredientKind::Patty,
              "T198 Crate configuration preserved");

        // T199 重置后能够重新制作汉堡
        Check(MakeBurger(
                  manager, itemManager,
                  heldItem, true, true),
              "T199 Make burger after reset");

        // T200 重置后能够正常出餐
        DishInfo dish;

        ActionResult result =
            manager.CheckServingDish(
                8, itemManager, heldItem, dish);

        Check(result.success &&
              dish.completed &&
              !dish.burnt,
              "T200 Serve burger after reset");
    }

    // ========================================
    // 十五、异常工位恢复与出餐信息重置测试（T201～T206）
    // ========================================
    {
        // T201 模拟工位上的物品被其他模块异常删除
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreateIngredient(IngredientKind::Lettuce);
            ItemId oldId = heldItem;
            bool placed = initialized && oldId != kNoItem &&
                manager.PlaceItem(5, itemManager, heldItem).success;
            placed = placed && manager.StartChopping(5, itemManager).success;
            manager.Update(1.0f, itemManager);
            const StationState* before = manager.GetStation(5);
            bool occupied = before != nullptr && before->itemId == oldId;
            bool removed = placed && itemManager.RemoveItem(oldId);
            manager.Update(0.1f, itemManager);
            const StationState* state = manager.GetStation(5);
            Check(placed && occupied && removed && !itemManager.HasItem(oldId) &&
                  state != nullptr && state->IsEmpty() &&
                  state->processState == StationProcessState::Idle &&
                  state->elapsedTime == 0.0f && manager.GetProgress(5) == 0.0f,
                  "T201 Recover cutting board after item removal");
        }

        // T202 模拟工位上的物品被其他模块异常删除
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreateIngredient(IngredientKind::Patty);
            ItemId oldId = heldItem;
            bool placed = initialized && oldId != kNoItem &&
                manager.PlaceItem(6, itemManager, heldItem).success;
            manager.Update(1.0f, itemManager);
            const StationState* before = manager.GetStation(6);
            bool occupied = before != nullptr && before->itemId == oldId;
            bool removed = placed && itemManager.RemoveItem(oldId);
            manager.Update(0.1f, itemManager);
            const StationState* state = manager.GetStation(6);
            Check(placed && occupied && removed && !itemManager.HasItem(oldId) &&
                  state != nullptr && state->IsEmpty() &&
                  state->processState == StationProcessState::Idle &&
                  state->elapsedTime == 0.0f && manager.GetProgress(6) == 0.0f,
                  "T202 Recover stove after item removal");
        }

        // T203 模拟工位上的物品被其他模块异常删除
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreateIngredient(IngredientKind::Bun);
            ItemId oldId = heldItem;
            bool placed = initialized && oldId != kNoItem &&
                manager.PlaceItem(10, itemManager, heldItem).success;
            manager.Update(1.0f, itemManager);
            const StationState* before = manager.GetStation(10);
            bool occupied = before != nullptr && before->itemId == oldId;
            bool removed = placed && itemManager.RemoveItem(oldId);
            manager.Update(0.1f, itemManager);
            const StationState* state = manager.GetStation(10);
            Check(placed && occupied && removed && !itemManager.HasItem(oldId) &&
                  state != nullptr && state->IsEmpty() &&
                  state->processState == StationProcessState::Idle &&
                  state->elapsedTime == 0.0f && manager.GetProgress(10) == 0.0f,
                  "T203 Recover counter after item removal");
        }

        // T204 模拟工位上的物品被其他模块异常删除
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreatePlate();
            ItemId oldId = heldItem;
            bool placed = initialized && oldId != kNoItem &&
                manager.PlaceItem(7, itemManager, heldItem).success;
            manager.Update(1.0f, itemManager);
            const StationState* before = manager.GetStation(7);
            bool occupied = before != nullptr && before->itemId == oldId;
            bool removed = placed && itemManager.RemoveItem(oldId);
            manager.Update(0.1f, itemManager);
            const StationState* state = manager.GetStation(7);
            Check(placed && occupied && removed && !itemManager.HasItem(oldId) &&
                  state != nullptr && state->IsEmpty() &&
                  state->processState == StationProcessState::Idle &&
                  state->elapsedTime == 0.0f && manager.GetProgress(7) == 0.0f,
                  "T204 Recover plate station after item removal");
        }

        // T205 异常恢复后的工位能够再次放置物品
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreateIngredient(IngredientKind::Patty);
            ItemId oldId = heldItem;
            bool placed = initialized && oldId != kNoItem &&
                manager.PlaceItem(6, itemManager, heldItem).success;
            bool removed = placed && itemManager.RemoveItem(oldId);
            manager.Update(0.1f, itemManager);
            heldItem = itemManager.CreateIngredient(IngredientKind::Patty);
            ItemId newId = heldItem;
            bool replaced = removed && newId != kNoItem &&
                manager.PlaceItem(6, itemManager, heldItem).success;
            const StationState* state = manager.GetStation(6);
            Check(replaced && newId != oldId && heldItem == kNoItem &&
                  state != nullptr && state->itemId == newId &&
                  state->processState == StationProcessState::Processing &&
                  state->elapsedTime == 0.0f,
                  "T205 Reuse recovered station");
        }

        // T206 失败的出餐检查不能保留上一次成功的菜品信息
        {
            bool prepared = InitializeCookingTest(
                manager, itemManager, map, heldItem) &&
                MakeBurger(manager, itemManager, heldItem, false, false);
            DishInfo dish;
            ActionResult first = manager.CheckServingDish(
                8, itemManager, heldItem, dish);
            bool valid = prepared && first.success && dish.completed &&
                !dish.burnt && dish.recipeId != kNoRecipe;
            ActionResult second = manager.CheckServingDish(
                8, itemManager, kNoItem, dish);
            Check(valid && !second.success && !dish.completed &&
                  !dish.burnt && dish.recipeId == kNoRecipe,
                  "T206 Clear stale dish information after failed serving");
        }

        // T207 端着餐盘可以从放着食材的普通台面上直接装盘
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            ItemId plate = itemManager.CreatePlate();
            ItemId bun = itemManager.CreateIngredient(IngredientKind::Bun);
            heldItem = bun;
            bool placed = initialized && plate != kNoItem && bun != kNoItem &&
                manager.PlaceItem(10, itemManager, heldItem).success;
            heldItem = plate;
            ActionResult result =
                manager.PlateFromStation(10, itemManager, heldItem);
            const PlateContents* contents = itemManager.GetPlateContents(plate);
            const StationState* state = manager.GetStation(10);
            Check(placed && result.success && heldItem == plate &&
                  state != nullptr && state->IsEmpty() &&
                  contents != nullptr && contents->ingredients.size() == 1 &&
                  contents->ingredients[0] == bun,
                  "T207 Plate ingredient directly from counter with held plate");
        }

        // T208 工位正在加工时不能直接端着餐盘装走
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            ItemId plate = itemManager.CreatePlate();
            heldItem = itemManager.CreateIngredient(IngredientKind::Lettuce);
            bool placed = initialized && plate != kNoItem &&
                heldItem != kNoItem &&
                manager.PlaceItem(5, itemManager, heldItem).success &&
                manager.StartChopping(5, itemManager).success;
            manager.Update(1.0f, itemManager);
            heldItem = plate;
            ActionResult result =
                manager.PlateFromStation(5, itemManager, heldItem);
            const PlateContents* contents = itemManager.GetPlateContents(plate);
            Check(placed && !result.success &&
                  result.actionReason == ActionDenialReason::kProcessing &&
                  heldItem == plate && contents != nullptr &&
                  contents->ingredients.empty() &&
                  !manager.GetStation(5)->IsEmpty(),
                  "T208 Reject plating while station is processing");
        }

        // T209 端着餐盘可以直接从食材箱取食材装盘
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            ItemId plate = itemManager.CreatePlate();
            heldItem = plate;
            ActionResult result =
                manager.PlateFromCrate(1, itemManager, heldItem);
            const PlateContents* contents = itemManager.GetPlateContents(plate);
            Check(initialized && plate != kNoItem && result.success &&
                  heldItem == plate && contents != nullptr &&
                  contents->ingredients.size() == 1 &&
                  itemManager.GetItem(contents->ingredients[0]) != nullptr &&
                  itemManager.GetItem(contents->ingredients[0])->ingredient ==
                      IngredientKind::Bun,
                  "T209 Plate ingredient from crate with held plate");
        }

        // T210 餐盘里已有同类食材时从食材箱装盘失败且不残留多余食材
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            ItemId plate = itemManager.CreatePlate();
            heldItem = plate;
            ActionResult first =
                manager.PlateFromCrate(1, itemManager, heldItem);
            ActionResult second =
                manager.PlateFromCrate(1, itemManager, heldItem);
            const PlateContents* contents = itemManager.GetPlateContents(plate);
            Check(initialized && first.success && !second.success &&
                  second.actionReason ==
                      ActionDenialReason::kDuplicateIngredient &&
                  heldItem == plate && contents != nullptr &&
                  contents->ingredients.size() == 1,
                  "T210 Reject duplicate ingredient from crate");
        }

        // T211 餐盘放在普通台面上也能往上装食材
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            ItemId plate = itemManager.CreatePlate();
            heldItem = plate;
            bool placed = initialized && plate != kNoItem &&
                manager.PlaceItem(10, itemManager, heldItem).success;
            heldItem = itemManager.CreateIngredient(IngredientKind::Bun);
            ActionResult result =
                manager.AssembleDish(10, itemManager, heldItem);
            const StationState* state = manager.GetStation(10);
            const PlateContents* contents = itemManager.GetPlateContents(plate);
            Check(placed && result.success && heldItem == kNoItem &&
                  state != nullptr && state->itemId == plate &&
                  contents != nullptr && contents->ingredients.size() == 1,
                  "T211 Assemble dish onto plate placed on counter");
        }

        // T212 没端餐盘时不能直接从工位装盘
        {
            bool initialized = InitializeCookingTest(
                manager, itemManager, map, heldItem);
            heldItem = itemManager.CreateIngredient(IngredientKind::Bun);
            ItemId bun = heldItem;
            bool placed = initialized && bun != kNoItem &&
                manager.PlaceItem(10, itemManager, heldItem).success;
            heldItem = itemManager.CreateIngredient(IngredientKind::Tomato);
            ActionResult result =
                manager.PlateFromStation(10, itemManager, heldItem);
            Check(placed && !result.success &&
                  result.actionReason == ActionDenialReason::kInvalidItem &&
                  manager.GetStation(10)->itemId == bun,
                  "T212 Reject plating without holding a plate");
        }
    }

    // ========================================
    // 输出测试结果
    // ========================================

    cout << endl;
    cout << "===== Test Summary =====" << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "Total: " << passed + failed << endl;

    return failed == 0 ? 0 : 1;
}