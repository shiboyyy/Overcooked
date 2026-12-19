/**
 * 文件名称：StationManager.h
 * 文件功能：声明工位管理类及相关操作接口。
 * 负责工位初始化、状态查询、物品存放、
 * 食材供应及加工进度管理，
 * 为玩家交互和游戏对局提供工位操作支持。
 */

#pragma once

#include "Station.h"
#include "MapDefinition.h"
#include "ItemManager.h"
#include <unordered_map>

namespace overcooked {

class StationManager {
public:

    // 根据地图初始化所有工位
    bool Initialize(const MapDefinition& map);

    // 判断指定工位是否存在
    bool HasStation(StationId id) const;

    // 查询指定工位的状态
    const StationState* GetStation(StationId id) const;

    // 获取所有工位的状态
    const std::unordered_map<StationId, StationState>&GetAllStations() const;

    // 获取工位数量
    int GetStationCount() const;

    // 设置食材箱供应的食材种类
    ActionResult SetCrateIngredient(StationId id,IngredientKind ingredient);

    // ===== 物品转移功能 =====

    // 将玩家持有的物品放置到指定工位
    ActionResult PlaceItem(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // 从指定工位取回物品
    ActionResult TakeItem(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // 重置工位运行状态，保留工位配置
    void Reset();

    // ===== 物品供应功能 =====

    // 从食材箱获取食材
    ActionResult SupplyIngredient(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // 从装盘台获取空餐盘
    ActionResult SupplyPlate(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // ===== 切菜台加工功能 =====

    // 开始切配食材
    ActionResult StartChopping(StationId id,ItemManager& itemManager);

    // 更新所有工位的加工状态
    void Update(float deltaTime,ItemManager& itemManager);

    // 查询指定工位的加工进度（0~1）
    float GetProgress(StationId id) const;

    // ===== 垃圾桶、装盘台与出餐功能 =====

    // 丢弃玩家手持物品
    ActionResult DiscardItem(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // 将手持食材加入工位上的餐盘
    ActionResult AssembleDish(StationId id,ItemManager& itemManager,ItemId& heldItem);

    // 检查玩家手中的菜品是否满足出餐条件
    ActionResult CheckServingDish(StationId id,const ItemManager& itemManager,ItemId heldItem,DishInfo& dish) const;

private:

    // 保存所有工位及其运行状态
    std::unordered_map<StationId, StationState> stations;

    // 获取可修改的工位状态，仅供内部使用
    StationState* GetMutableStation(StationId id);

    // 食材加工时间常量，单位为秒
    static const float kChopTime;
    static const float kCookTime;
    static const float kBurnTime;

    // 更新切菜台加工状态
    void UpdateCuttingBoard(StationState& station,float deltaTime,ItemManager& itemManager);

    // 更新炉灶加工状态
    void UpdateStove(StationState& station,float deltaTime,ItemManager& itemManager);
};

} // namespace overcooked