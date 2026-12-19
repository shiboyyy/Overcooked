/**
 * 文件名称：StationManager.cpp
 * 文件功能：实现工位管理类的具体功能。
 * 根据地图配置初始化工位，管理工位运行状态，
 * 提供工位查询、食材箱配置及状态重置等操作，
 * 为后续食材加工和工位交互提供基础支持。
 */

#include "StationManager.h"

namespace overcooked {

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

} // namespace overcooked