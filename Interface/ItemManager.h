#pragma once

#include "ItemTypes.h"
#include "ActionResult.h"
#include <unordered_map>

namespace overcooked {

class ItemManager {
public:
    // 创建食材
    ItemId CreateIngredient(IngredientKind ingredient);

    // 创建餐盘
    ItemId CreatePlate();

    // 判断物品是否存在
    bool HasItem(ItemId id) const;

    // 查询物品状态
    const ItemState* GetItem(ItemId id) const;

    // 删除物品
    bool RemoveItem(ItemId id);

    // 重置物品管理系统
    void Reset();

    // 完成食材切配
    ActionResult ChopIngredient(ItemId id);

    // 完成肉饼加热
    ActionResult CookIngredient(ItemId id);

    // 将肉饼标记为烧焦
    ActionResult BurnIngredient(ItemId id);

    // 判断食材是否满足装盘条件
    bool IsIngredientReady(ItemId id) const;

private:
    // 所有物品及其状态
    std::unordered_map<ItemId, ItemState> items;

    // 下一个可分配的物品编号
    ItemId nextItemId = kMinItemId;

    // 分配物品编号
    ItemId AllocateItemId();
};

} // namespace overcooked