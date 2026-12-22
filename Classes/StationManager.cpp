/**
 * 文件名称：StationManager.cpp
 * 文件功能：实现工位管理类的具体功能。
 * 根据地图配置初始化工位，管理工位运行状态，
 * 实现食材供应、物品转移、加工计时、装盘、丢弃及出餐检查，
 * 为玩家交互和游戏对局提供工位操作支持。
 */

#include "StationManager.h"
#include "Recipe.h"
#include <cmath>

namespace overcooked
{

    // 食材加工时间，单位为秒；烧焦时间从开始加热计算
    const float StationManager::kChopTime = 3.0f;
    const float StationManager::kCookTime = 5.0f;
    const float StationManager::kBurnTime = 10.0f;
    const float StationManager::kOvenTime = 4.0f;
    const float StationManager::kOvenBurnTime = 9.0f;

    // 根据地图初始化所有工位
    bool StationManager::Initialize(const MapDefinition& map)
    {
        // 临时保存新地图的工位
        std::unordered_map<StationId, StationState>
            newStations;

        for (const StationPlacement& placement :
            map.stations)
        {
            // 检查工位编号是否合法
            if (placement.id == kNoStation)
            {
                return false;
            }

            // 检查工位类型是否合法
            int kind = static_cast<int>(placement.kind);

            if (kind <= 0 || kind >= kStationKindCount)
            {
                return false;
            }

            // 检查工位编号是否重复
            if (newStations.find(placement.id) !=
                newStations.end())
            {
                return false;
            }

            // 创建工位运行状态
            StationState state;

            state.id = placement.id;
            state.kind = placement.kind;
            state.supplyIngredient = placement.providesIngredient;
            state.itemId = kNoItem;
            state.processState = StationProcessState::Idle;
            state.elapsedTime = 0.0f;

            // 将工位加入临时容器
            newStations.emplace(state.id, state);
        }

        // 全部检查通过后替换原有工位
        stations.swap(newStations);

        return true;
    }

    // 判断工位是否存在
    bool StationManager::HasStation(
        StationId id) const
    {
        return stations.find(id) != stations.end();
    }

    // 查询指定工位的状态
    const StationState* StationManager::GetStation(
        StationId id) const
    {
        auto it = stations.find(id);

        if (it == stations.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    // 获取可修改的工位状态
    StationState* StationManager::GetMutableStation(
        StationId id)
    {
        auto it = stations.find(id);

        if (it == stations.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    // 获取所有工位的状态
    const std::unordered_map<StationId, StationState>&
        StationManager::GetAllStations() const
    {
        return stations;
    }

    // 获取工位数量
    int StationManager::GetStationCount() const
    {
        return static_cast<int>(stations.size());
    }

    // 设置食材箱供应的食材种类
    ActionResult StationManager::SetCrateIngredient(
        StationId id,
        IngredientKind ingredient)
    {
        ActionResult result;

        StationState* station = GetMutableStation(id);

        // 工位不存在
        if (station == nullptr)
        {
            result.actionReason =
                ActionDenialReason::kInvalidStation;

            return result;
        }

        // 只有食材箱可以配置供应食材
        if (station->kind != StationKind::kCrate)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;

            return result;
        }

        // 检查食材类型是否合法（新增芝士）
        if (ingredient != IngredientKind::Bun &&
            ingredient != IngredientKind::Lettuce &&
            ingredient != IngredientKind::Tomato &&
            ingredient != IngredientKind::Patty &&
            ingredient != IngredientKind::Cheese)
        {
            result.actionReason =
                ActionDenialReason::kWrongIngredient;

            return result;
        }

        // 设置供应的食材
        station->supplyIngredient = ingredient;

        result.success = true;

        return result;
    }

    // 重置工位运行状态
    void StationManager::Reset()
    {
        for (auto& entry : stations)
        {
            StationState& station = entry.second;

            station.itemId = kNoItem;
            station.processState = StationProcessState::Idle;

            station.elapsedTime = 0.0f;
        }
    }

    // 从食材箱获取食材
    ActionResult StationManager::SupplyIngredient(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 检查是否为食材箱
        if (station->kind != StationKind::kCrate)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 玩家已经持有物品
        if (heldItem != kNoItem)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查食材箱是否已配置
        if (station->supplyIngredient == IngredientKind::None)
        {
            result.actionReason = ActionDenialReason::kWrongIngredient;
            return result;
        }

        // 创建对应种类的食材
        ItemId newItem = itemManager.CreateIngredient(station->supplyIngredient);

        // 检查物品是否创建成功
        if (newItem == kNoItem)
        {
            result.actionReason = ActionDenialReason::kItemLimitReached;
            return result;
        }

        // 返回新创建的物品编号
        heldItem = newItem;

        result.success = true;

        return result;
    }

    // 从装盘台获取空餐盘
    ActionResult StationManager::SupplyPlate(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 检查是否为装盘台
        if (station->kind != StationKind::kPlateStation)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 玩家已经持有物品
        if (heldItem != kNoItem)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 装盘台就是一个不限量的盘子堆：台面上放着餐盘时，空手照样能再领一个
        // 新盘子（原来这里会以"工位被占用"拒绝，导致没有空位放盘子时拿不到盘子）。

        // 创建空餐盘
        ItemId newItem = itemManager.CreatePlate();

        // 检查餐盘是否创建成功
        if (newItem == kNoItem)
        {
            result.actionReason = ActionDenialReason::kItemLimitReached;
            return result;
        }

        // 返回餐盘编号
        heldItem = newItem;

        result.success = true;

        return result;
    }

    // 将玩家持有的物品放置到指定工位
    ActionResult StationManager::PlaceItem(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        StationState* station = GetMutableStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 检查玩家是否持有物品
        if (heldItem == kNoItem)
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 查询物品状态
        const ItemState* item = itemManager.GetItem(heldItem);

        if (item == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 已经装盘的食材不能单独放置
        if (itemManager.IsIngredientInPlate(heldItem))
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 防止同一物品同时出现在多个工位
        for (const auto& entry : stations)
        {
            if (entry.second.itemId == heldItem)
            {
                result.actionReason = ActionDenialReason::kWrongItem;
                return result;
            }
        }

        // 检查工位是否已经存放物品
        if (!station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationOccupied;
            return result;
        }

        // 根据工位类型检查物品是否符合要求
        switch (station->kind)
        {
            // 普通台面允许放置食材和餐盘
            case StationKind::kCounter:
            {
                if (item->kind != ItemKind::Ingredient &&
                    item->kind != ItemKind::Plate)
                {
                    result.actionReason = ActionDenialReason::kWrongItem;
                    return result;
                }

                break;
            }

            // 切菜台只允许放置生菜和番茄
            case StationKind::kCuttingBoard:
            {
                if (item->kind != ItemKind::Ingredient)
                {
                    result.actionReason = ActionDenialReason::kWrongItem;
                    return result;
                }

                if (item->ingredient != IngredientKind::Lettuce &&
                    item->ingredient != IngredientKind::Tomato)
                {
                    result.actionReason = ActionDenialReason::kWrongIngredient;
                    return result;
                }

                break;
            }

            // 炉灶只允许放置肉饼
            case StationKind::kStove:
            {
                if (item->kind != ItemKind::Ingredient)
                {
                    result.actionReason = ActionDenialReason::kWrongItem;
                    return result;
                }

                if (item->ingredient != IngredientKind::Patty)
                {
                    result.actionReason = ActionDenialReason::kWrongIngredient;
                    return result;
                }

                break;
            }

            // 烤箱只允许放置面包胚
            case StationKind::kOven:
            {
                if (item->kind != ItemKind::Ingredient)
                {
                    result.actionReason = ActionDenialReason::kWrongItem;
                    return result;
                }

                if (item->ingredient != IngredientKind::Bun)
                {
                    result.actionReason = ActionDenialReason::kWrongIngredient;
                    return result;
                }

                break;
            }

            // 装盘台只允许直接放置餐盘
            case StationKind::kPlateStation:
            {
                if (item->kind != ItemKind::Plate)
                {
                    result.actionReason = ActionDenialReason::kWrongItem;
                    return result;
                }

                break;
            }

            // 其他工位暂不支持物品放置
            default:
            {
                result.actionReason = ActionDenialReason::kWrongItem;
                return result;
            }
        }

        // 将物品放入工位
        station->itemId = heldItem;
        station->elapsedTime = 0.0f;
        station->processState = StationProcessState::Idle;

        // 根据肉饼当前状态设置炉灶加工状态
        if (station->kind == StationKind::kStove)
        {
            // 未加热的肉饼，从0秒开始加热
            if (item->heatState == HeatState::Unheated)
            {
                station->processState =
                    StationProcessState::Processing;
            }

            // 已煎熟的肉饼，从煎熟时间继续加热
            else if (item->heatState == HeatState::Cooked)
            {
                station->elapsedTime = kCookTime;

                station->processState =
                    StationProcessState::Finished;
            }

            // 已烧焦的肉饼不再继续加热
            else if (item->heatState == HeatState::Burnt)
            {
                station->elapsedTime = kBurnTime;

                station->processState =
                    StationProcessState::Burnt;
            }
        }

        // 根据面包胚当前状态设置烤箱加工状态
        if (station->kind == StationKind::kOven)
        {
            if (item->heatState == HeatState::Unheated)
            {
                station->processState = StationProcessState::Processing;
            }
            else if (item->heatState == HeatState::Cooked)
            {
                station->elapsedTime = kOvenTime;
                station->processState = StationProcessState::Finished;
            }
            else if (item->heatState == HeatState::Burnt)
            {
                station->elapsedTime = kOvenBurnTime;
                station->processState = StationProcessState::Burnt;
            }
        }

        // 清空玩家手持物品
        heldItem = kNoItem;

        result.success = true;
        return result;
    }

    // 从指定工位取回物品
    ActionResult StationManager::TakeItem(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        StationState* station = GetMutableStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 检查工位是否支持物品取回
        switch (station->kind)
        {
            case StationKind::kCounter:
            case StationKind::kCuttingBoard:
            case StationKind::kStove:
            case StationKind::kPlateStation:
            case StationKind::kOven:
                break;

            default:
                result.actionReason = ActionDenialReason::kWrongItem;
                return result;
        }

        // 玩家已经持有物品
        if (heldItem != kNoItem)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查工位是否为空
        if (station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationEmpty;
            return result;
        }

        // 检查工位上的物品是否仍然存在
        if (!itemManager.HasItem(station->itemId))
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 将工位上的物品交给玩家
        heldItem = station->itemId;

        // 清除工位上的物品记录
        station->itemId = kNoItem;

        // 重置工位加工状态
        station->elapsedTime = 0.0f;
        station->processState = StationProcessState::Idle;

        result.success = true;

        return result;
    }

    // 开始切配食材
    ActionResult StationManager::StartChopping(StationId id, ItemManager& itemManager)
    {
        ActionResult result;

        StationState* station = GetMutableStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason =
                ActionDenialReason::kInvalidStation;
            return result;
        }

        // 只有切菜台可以执行切配操作
        if (station->kind != StationKind::kCuttingBoard)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查切菜台上是否存在物品
        if (station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationEmpty;
            return result;
        }

        // 查询食材状态
        const ItemState* item = itemManager.GetItem(station->itemId);

        if (item == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 检查物品类型
        if (item->kind != ItemKind::Ingredient)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 只有生菜和番茄可以切配
        if (item->ingredient != IngredientKind::Lettuce && item->ingredient != IngredientKind::Tomato)
        {
            result.actionReason = ActionDenialReason::kWrongIngredient;
            return result;
        }

        // 已经装盘的食材不能加工
        if (itemManager.IsIngredientInPlate(station->itemId))
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 已经切好的食材不能再次切配
        if (item->cutState == CutState::Chopped)
        {
            result.actionReason = ActionDenialReason::kAlreadyChopped;
            return result;
        }

        // 防止重复启动加工
        if (station->processState == StationProcessState::Processing)
        {
            result.actionReason = ActionDenialReason::kProcessing;
            return result;
        }

        // 开始加工，初始化计时
        station->elapsedTime = 0.0f;

        station->processState = StationProcessState::Processing;

        result.success = true;

        return result;
    }

    // 查询指定工位的加工进度
    float StationManager::GetProgress(StationId id) const
    {
        const StationState* station = GetStation(id);

        // 无效工位或空工位
        if (station == nullptr || station->IsEmpty())
        {
            return 0.0f;
        }

        float progress = 0.0f;

        // 切菜台进度
        if (station->kind == StationKind::kCuttingBoard)
        {
            if (station->processState == StationProcessState::Processing)
            {
                progress = station->elapsedTime / kChopTime;
            }
            else if (station->processState == StationProcessState::Finished)
            {
                progress = 1.0f;
            }
        }

        // 炉灶进度
        else if (station->kind == StationKind::kStove)
        {
            // 煎熟前的加工进度
            if (station->processState == StationProcessState::Processing)
            {
                progress = station->elapsedTime / kCookTime;
            }

            // 煎熟后的烧焦进度
            else if (station->processState == StationProcessState::Finished)
            {
                progress = (station->elapsedTime - kCookTime) / (kBurnTime - kCookTime);
            }

            // 已经烧焦
            else if (station->processState == StationProcessState::Burnt)
            {
                progress = 1.0f;
            }
        }

        // 烤箱进度：烤香前按 kOvenTime 计算，烤香后按到烤焦的比例计算
        else if (station->kind == StationKind::kOven)
        {
            if (station->processState == StationProcessState::Processing)
            {
                progress = station->elapsedTime / kOvenTime;
            }
            else if (station->processState == StationProcessState::Finished)
            {
                progress = (station->elapsedTime - kOvenTime) / (kOvenBurnTime - kOvenTime);
            }
            else if (station->processState == StationProcessState::Burnt)
            {
                progress = 1.0f;
            }
        }

        // 将进度限制在0~1之间
        if (progress < 0.0f)
        {
            return 0.0f;
        }

        if (progress > 1.0f)
        {
            return 1.0f;
        }

        return progress;
    }


    // 更新所有工位的加工状态
    void StationManager::Update(float deltaTime, ItemManager& itemManager)
    {
        // 忽略无效的时间参数
        if (!std::isfinite(deltaTime) || deltaTime <= 0.0f)
        {
            return;
        }

        // 遍历所有工位
        for (auto& entry : stations)
        {
            StationState& station = entry.second;

            // 空工位不需要更新
            if (station.IsEmpty())
            {
                continue;
            }

            // 清除已被物品管理器删除的物品记录
            if (!itemManager.HasItem(station.itemId))
            {
                station.itemId = kNoItem;
                station.elapsedTime = 0.0f;
                station.processState = StationProcessState::Idle;
                continue;
            }

            // 根据工位类型执行对应的加工逻辑
            switch (station.kind)
            {
                case StationKind::kCuttingBoard:
                    UpdateCuttingBoard(station, deltaTime, itemManager);
                    break;

                case StationKind::kStove:
                    UpdateStove(station, deltaTime, itemManager);
                    break;

                case StationKind::kOven:
                    UpdateOven(station, deltaTime, itemManager);
                    break;

                default:
                    break;
            }
        }
    }

    // 更新切菜台加工状态
    void StationManager::UpdateCuttingBoard(StationState& station, float deltaTime, ItemManager& itemManager)
    {
        // 只更新正在加工的切菜台
        if (station.processState != StationProcessState::Processing)
        {
            return;
        }

        // 检查食材是否存在
        if (!itemManager.HasItem(station.itemId))
        {
            station.elapsedTime = 0.0f;

            station.processState = StationProcessState::Idle;

            return;
        }

        // 累加加工时间
        station.elapsedTime += deltaTime;

        // 尚未达到加工时间
        if (station.elapsedTime < kChopTime)
        {
            return;
        }

        // 完成食材切配
        ActionResult result = itemManager.ChopIngredient(station.itemId);

        if (result.success)
        {
            station.elapsedTime = kChopTime;

            station.processState = StationProcessState::Finished;
        }
        else
        {
            // 加工失败，重置加工状态
            station.elapsedTime = 0.0f;

            station.processState = StationProcessState::Idle;
        }
    }

    // 更新炉灶加热状态
    void StationManager::UpdateStove(StationState& station, float deltaTime, ItemManager& itemManager)
    {
        // 只有正在加热或已经煎熟的肉饼需要继续计时
        if (station.processState !=
            StationProcessState::Processing &&
            station.processState !=
            StationProcessState::Finished)
        {
            return;
        }

        // 获取炉灶上的食材
        const ItemState* item = itemManager.GetItem(station.itemId);

        // 检查食材是否存在
        if (item == nullptr)
        {
            station.elapsedTime = 0.0f;

            station.processState = StationProcessState::Idle;

            return;
        }

        // 累加加热时间
        station.elapsedTime += deltaTime;

        // 第一阶段：将生肉饼煎熟
        if (item->heatState == HeatState::Unheated && station.elapsedTime >= kCookTime)
        {
            ActionResult result = itemManager.CookIngredient(station.itemId);

            if (!result.success)
            {
                station.elapsedTime = 0.0f;

                station.processState = StationProcessState::Idle;

                return;
            }

            station.processState = StationProcessState::Finished;
        }

        // 重新获取肉饼状态
        item = itemManager.GetItem(station.itemId);

        // 第二阶段：将过度加热的肉饼烧焦
        if (item != nullptr &&
            item->heatState == HeatState::Cooked &&
            station.elapsedTime >= kBurnTime)
        {
            ActionResult result = itemManager.BurnIngredient(station.itemId);

            if (!result.success)
            {
                station.elapsedTime = kCookTime;

                station.processState = StationProcessState::Finished;

                return;
            }

            station.elapsedTime = kBurnTime;

            station.processState = StationProcessState::Burnt;
        }
    }

    // 更新烤箱加工状态：先烤香，再烤焦
    void StationManager::UpdateOven(StationState& station, float deltaTime, ItemManager& itemManager)
    {
        // 只有正在烤或已经烤香的面包胚需要继续计时
        if (station.processState != StationProcessState::Processing &&
            station.processState != StationProcessState::Finished)
        {
            return;
        }

        const ItemState* item = itemManager.GetItem(station.itemId);

        if (item == nullptr)
        {
            station.elapsedTime = 0.0f;
            station.processState = StationProcessState::Idle;
            return;
        }

        station.elapsedTime += deltaTime;

        // 第一阶段：把生面包胚烤香
        if (item->heatState == HeatState::Unheated && station.elapsedTime >= kOvenTime)
        {
            ActionResult result = itemManager.CookIngredient(station.itemId);

            if (!result.success)
            {
                station.elapsedTime = 0.0f;
                station.processState = StationProcessState::Idle;
                return;
            }

            station.processState = StationProcessState::Finished;
        }

        item = itemManager.GetItem(station.itemId);

        // 第二阶段：烤过头变焦
        if (item != nullptr &&
            item->heatState == HeatState::Cooked &&
            station.elapsedTime >= kOvenBurnTime)
        {
            ActionResult result = itemManager.BurnIngredient(station.itemId);

            if (!result.success)
            {
                station.elapsedTime = kOvenTime;
                station.processState = StationProcessState::Finished;
                return;
            }

            station.elapsedTime = kOvenBurnTime;
            station.processState = StationProcessState::Burnt;
        }
    }

    // 丢弃玩家手持物品
    ActionResult StationManager::DiscardItem(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 只有垃圾桶可以执行丢弃操作
        if (station->kind != StationKind::kTrash)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查手持物品是否有效
        if (heldItem == kNoItem ||
            !itemManager.HasItem(heldItem))
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 已经装盘的食材不能单独丢弃
        if (itemManager.IsIngredientInPlate(heldItem))
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 防止删除仍然位于其他工位上的物品
        for (const auto& entry : stations)
        {
            if (entry.second.itemId == heldItem)
            {
                result.actionReason = ActionDenialReason::kWrongItem;
                return result;
            }
        }

        // 删除物品
        if (!itemManager.RemoveItem(heldItem))
        {
            result.actionReason = ActionDenialReason::kConsumeFailed;
            return result;
        }

        // 删除成功后清空玩家手持槽
        heldItem = kNoItem;

        result.success = true;

        return result;
    }

    // 将手持食材加入装盘台上的餐盘
    ActionResult StationManager::AssembleDish(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 装盘台和普通台面都可以执行装盘操作（台面上放着餐盘即可）
        if (station->kind != StationKind::kPlateStation &&
            station->kind != StationKind::kCounter)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 工位上必须放着餐盘
        if (station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationEmpty;
            return result;
        }

        // 检查玩家手持物品
        if (heldItem == kNoItem || !itemManager.HasItem(heldItem))
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 检查手持物品是否仍位于其他工位
        for (const auto& entry : stations)
        {
            if (entry.second.itemId == heldItem)
            {
                result.actionReason = ActionDenialReason::kWrongItem;
                return result;
            }
        }

        // 调用物品管理模块执行装盘
        result = itemManager.AddIngredientToPlate(station->itemId, heldItem);

        // 只有装盘成功才清空玩家手持槽
        if (result.success)
        {
            heldItem = kNoItem;
        }

        return result;
    }

    // 端着餐盘时，把工位上的食材直接装进手里的餐盘
    ActionResult StationManager::PlateFromStation(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 只有能暂存食材的工位才能"从工位装盘"
        if (station->kind != StationKind::kCounter &&
            station->kind != StationKind::kCuttingBoard &&
            station->kind != StationKind::kStove &&
            station->kind != StationKind::kOven)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查玩家手里拿的确实是餐盘
        const ItemState* plate = itemManager.GetItem(heldItem);

        if (plate == nullptr || plate->kind != ItemKind::Plate)
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 工位上没有食材
        if (station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationEmpty;
            return result;
        }

        // 正在加工中的食材还不能装盘
        if (station->processState == StationProcessState::Processing)
        {
            result.actionReason = ActionDenialReason::kProcessing;
            return result;
        }

        // 先尝试把工位上的食材装进餐盘，成功了才清空工位
        result = itemManager.AddIngredientToPlate(heldItem, station->itemId);

        if (result.success)
        {
            StationState* mutableStation = GetMutableStation(id);

            mutableStation->itemId = kNoItem;
            mutableStation->elapsedTime = 0.0f;
            mutableStation->processState = StationProcessState::Idle;
        }

        return result;
    }

    // 端着餐盘时，直接从食材箱取一份食材装进手里的餐盘
    ActionResult StationManager::PlateFromCrate(StationId id, ItemManager& itemManager, ItemId& heldItem)
    {
        ActionResult result;

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason = ActionDenialReason::kInvalidStation;
            return result;
        }

        // 只有食材箱能直接"取料装盘"
        if (station->kind != StationKind::kCrate)
        {
            result.actionReason = ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查玩家手里拿的确实是餐盘
        const ItemState* plate = itemManager.GetItem(heldItem);

        if (plate == nullptr || plate->kind != ItemKind::Plate)
        {
            result.actionReason = ActionDenialReason::kInvalidItem;
            return result;
        }

        // 食材箱没有配置出什么食材
        if (station->supplyIngredient == IngredientKind::None)
        {
            result.actionReason = ActionDenialReason::kWrongIngredient;
            return result;
        }

        // 先取出一份食材
        ItemId newItem = itemManager.CreateIngredient(station->supplyIngredient);

        if (newItem == kNoItem)
        {
            result.actionReason = ActionDenialReason::kItemLimitReached;
            return result;
        }

        // 装进手里的餐盘；装不进去就把这份食材撤掉，餐盘保持原样
        result = itemManager.AddIngredientToPlate(heldItem, newItem);

        if (!result.success)
        {
            itemManager.RemoveItem(newItem);
        }

        return result;
    }

    // 检查玩家手中的菜品是否满足出餐条件
    ActionResult StationManager::CheckServingDish(
        StationId id,
        const ItemManager& itemManager,
        ItemId heldItem,
        DishInfo& dish) const
    {
        ActionResult result;

        // 防止检查失败时保留上一次的菜品信息
        dish = DishInfo();

        const StationState* station = GetStation(id);

        // 检查工位是否存在
        if (station == nullptr)
        {
            result.actionReason =
                ActionDenialReason::kInvalidStation;
            return result;
        }

        // 只有出餐口可以执行出餐检查
        if (station->kind != StationKind::kServingBin)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        // 检查玩家手持物品
        const ItemState* item =
            itemManager.GetItem(heldItem);

        if (item == nullptr)
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        // 必须手持餐盘才能出餐
        if (item->kind != ItemKind::Plate)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        // 防止提交仍位于其他工位上的餐盘
        for (const auto& entry : stations)
        {
            if (entry.second.itemId == heldItem)
            {
                result.actionReason =
                    ActionDenialReason::kWrongItem;
                return result;
            }
        }

        // 调用菜谱模块判断菜品
        DishInfo currentDish = EvaluateDish(itemManager, heldItem);

        // 检查菜品是否烧焦
        if (currentDish.burnt)
        {
            result.actionReason =
                ActionDenialReason::kBurnt;
            return result;
        }

        // 检查菜品是否完整
        if (!currentDish.completed ||
            currentDish.recipeId == kNoRecipe)
        {
            result.actionReason =
                ActionDenialReason::kDishIncomplete;
            return result;
        }

        // 检查通过，返回菜品信息
        dish = currentDish;

        result.success = true;

        return result;
    }

} // namespace overcooked
