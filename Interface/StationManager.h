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

    // ===== 基础工位管理 =====

    // 根据地图初始化所有工位
    bool Initialize(const MapDefinition& map);

    // 判断指定工位是否存在
    bool HasStation(StationId id) const;

    // 查询指定工位的状态，不存在时返回nullptr
    // 成功重新初始化工位后，原有工位指针失效
    const StationState* GetStation(StationId id) const;

    // 获取所有工位的状态
    const std::unordered_map<StationId, StationState>& GetAllStations() const;

    // 获取工位数量
    int GetStationCount() const;

    // 重置工位运行状态，保留工位配置，不删除物品对象
    void Reset();

    // ===== 物品供应功能 =====

    // 设置食材箱供应的食材种类
    ActionResult SetCrateIngredient(StationId id, IngredientKind ingredient);

    // 从食材箱获取食材
    ActionResult SupplyIngredient(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // 从装盘台拿一个干净的空餐盘。装盘台就是盘子堆，不限量：
    // 就算台面上已经放着餐盘，空手时照样能再领一个新盘子。
    ActionResult SupplyPlate(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // ===== 物品转移功能 =====

    // 将玩家持有的物品放置到指定工位
    ActionResult PlaceItem(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // 从指定工位取回物品
    ActionResult TakeItem(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // ===== 食材加工功能 =====

    // 开始切配食材
    ActionResult StartChopping(StationId id, ItemManager& itemManager);

    // 更新所有工位的加工状态
    void Update(float deltaTime, ItemManager& itemManager);

    // 查询指定工位的加工进度（0~1），煎熟后重新计算烧焦进度
    float GetProgress(StationId id) const;

    // ===== 物品丢弃 =====

    // 丢弃玩家手持物品
    ActionResult DiscardItem(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // ===== 装盘与出餐 =====

    // 将手持食材加入工位上的餐盘（装盘台或放着餐盘的普通台面）
    ActionResult AssembleDish(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // 端着餐盘时，把工位上已经加工好的食材直接装进手里的餐盘，工位随即清空。
    // 工位正在加工时拒绝（kProcessing），食材不满足装盘条件时原样留在工位上。
    ActionResult PlateFromStation(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // 端着餐盘时，直接从食材箱取一份食材装进手里的餐盘，餐盘仍拿在手上。
    // 食材不能装盘（生菜/番茄没切、肉饼没熟、重复、盘满）时撤掉这份食材并说明原因。
    ActionResult PlateFromCrate(StationId id, ItemManager& itemManager, ItemId& heldItem);

    // 检查玩家手中的菜品是否满足出餐条件，不消耗物品
    // 失败时将dish恢复为默认值
    ActionResult CheckServingDish(StationId id, const ItemManager& itemManager, ItemId heldItem, DishInfo& dish) const;

private:

    // 保存所有工位及其运行状态
    std::unordered_map<StationId, StationState> stations;

    // 获取可修改的工位状态，仅供内部使用
    StationState* GetMutableStation(StationId id);

    // 食材加工时间常量，单位为秒；烧焦时间从开始加热计算
    static const float kChopTime;
    static const float kCookTime;
    static const float kBurnTime;

    // 更新切菜台加工状态
    void UpdateCuttingBoard(StationState& station, float deltaTime, ItemManager& itemManager);

    // 更新炉灶加工状态
    void UpdateStove(StationState& station, float deltaTime, ItemManager& itemManager);

    // 更新烤箱加工状态（面包胚烤香，烤过头变焦）
    void UpdateOven(StationState& station, float deltaTime, ItemManager& itemManager);

    // 烤箱烤香时间与烤焦时间，单位为秒
    static const float kOvenTime;
    static const float kOvenBurnTime;
};

} // namespace overcooked
