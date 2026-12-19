/**
 * 文件名称：StationManager.cpp
 * 文件功能：实现工位管理类的具体功能。
 * 根据地图配置初始化工位，管理工位运行状态，
 * 提供工位查询、食材箱配置及状态重置等操作，
 * 为后续食材加工和工位交互提供基础支持。
 */

#include "StationManager.h"
#include <algorithm>
#include <cmath>

namespace overcooked {

    const float StationManager::kChopTime = 3.0f;//切菜所需时间

    // 根据地图初始化所有工位
    bool StationManager::Initialize(
        const MapDefinition& map)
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
            state.supplyIngredient = IngredientKind::None;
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

        // 检查食材类型是否合法
        if (ingredient != IngredientKind::Bun &&
            ingredient != IngredientKind::Lettuce &&
            ingredient != IngredientKind::Tomato &&
            ingredient != IngredientKind::Patty)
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
    ActionResult StationManager::SupplyIngredient(
        StationId id,
        ItemManager& itemManager,
        ItemId& heldItem)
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
            result.actionReason =  ActionDenialReason::kItemLimitReached;
            return result;
        }

        // 返回新创建的物品编号
        heldItem = newItem;

        result.success = true;

        return result;
    }

    // 从装盘台获取空餐盘
    ActionResult StationManager::SupplyPlate(StationId id,ItemManager& itemManager,ItemId& heldItem)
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

        // 装盘台上已有物品时不能供应新餐盘
        if (!station->IsEmpty())
        {
            result.actionReason = ActionDenialReason::kStationOccupied;
            return result;
        }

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
    ActionResult StationManager::PlaceItem(StationId id,ItemManager& itemManager,ItemId& heldItem)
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

        // 所有检查通过后进行物品转移
        station->itemId = heldItem;

        // 初始化工位加工状态
        station->elapsedTime = 0.0f;
        station->processState = StationProcessState::Idle;

        // 玩家不再持有该物品
        heldItem = kNoItem;

        result.success = true;

        return result;
    }

    // 从指定工位取回物品
    ActionResult StationManager::TakeItem(StationId id,ItemManager& itemManager,ItemId& heldItem)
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
    ActionResult StationManager::StartChopping(StationId id,ItemManager& itemManager)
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

    // 更新所有工位的加工状态
    void StationManager::Update(float deltaTime,ItemManager& itemManager)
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

            // 本阶段只处理切菜台
            if (station.kind != StationKind::kCuttingBoard)
            {
                continue;
            }

            // 只更新正在加工的工位
            if (station.processState != StationProcessState::Processing)
            {
                continue;
            }

            // 检查工位上的物品是否有效
            if (station.IsEmpty() || !itemManager.HasItem(station.itemId))
            {
                station.elapsedTime = 0.0f;

                station.processState = StationProcessState::Idle;

                continue;
            }

            // 累加加工时间
            station.elapsedTime += deltaTime;

            // 尚未达到加工时间
            if (station.elapsedTime < kChopTime)
            {
                continue;
            }

            // 达到加工时间，完成食材切配
            ActionResult result =
                itemManager.ChopIngredient(station.itemId);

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

        // 本阶段只支持切菜台
        if (station->kind != StationKind::kCuttingBoard)
        {
            return 0.0f;
        }

        // 尚未开始加工
        if (station->processState == StationProcessState::Idle)
        {
            return 0.0f;
        }

        // 已经加工完成
        if (station->processState == StationProcessState::Finished)
        {
            return 1.0f;
        }

        // 计算当前加工进度
        float progress = station->elapsedTime / kChopTime;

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

} // namespace overcooked