/**
 * 文件名称：ItemManager.cpp
 * 文件功能：实现 ItemManager 类中的各项物品管理功能。
 * 使用哈希表统一存储和管理游戏中的食材与餐盘，
 * 实现物品编号分配、创建、查询、删除及系统重置，
 * 同时处理食材的切配、煎熟、烧焦等状态转换，
 * 并判断食材是否满足装盘条件。
 */
#include "ItemManager.h"

namespace overcooked {

    // 分配物品编号
    ItemId ItemManager::AllocateItemId()
    {
        if (nextItemId > kMaxItemId)
        {
            return kNoItem;
        }

        return nextItemId++;
    }

    // 创建食材
    ItemId ItemManager::CreateIngredient(
        IngredientKind ingredient)
    {
        if (ingredient == IngredientKind::None)
        {
            return kNoItem;
        }

        ItemId id = AllocateItemId();

        if (id == kNoItem)
        {
            return kNoItem;
        }

        ItemState item;

        item.id = id;
        item.kind = ItemKind::Ingredient;
        item.ingredient = ingredient;
        item.cutState = CutState::Raw;
        item.heatState = HeatState::Unheated;

        items.emplace(id, item);

        return id;
    }

    // 创建空餐盘
    ItemId ItemManager::CreatePlate()
    {
        ItemId id = AllocateItemId();

        if (id == kNoItem)
        {
            return kNoItem;
        }

        ItemState item;

        item.id = id;
        item.kind = ItemKind::Plate;
        item.ingredient = IngredientKind::None;

        items.emplace(id, item);

        return id;
    }

    // 判断物品是否存在
    bool ItemManager::HasItem(ItemId id) const
    {
        return items.find(id) != items.end();
    }

    // 查询物品状态
    const ItemState* ItemManager::GetItem(ItemId id) const
    {
        auto it = items.find(id);

        if (it == items.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    // 删除物品
    bool ItemManager::RemoveItem(ItemId id)
    {
        return items.erase(id) > 0;
    }

    // 重置物品管理系统
    void ItemManager::Reset()
    {
        items.clear();

        nextItemId = kMinItemId;
    }

    // 完成食材切配
    ActionResult ItemManager::ChopIngredient(ItemId id)
    {
        ActionResult result;

        auto it = items.find(id);

        if (it == items.end())
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        ItemState& item = it->second;

        if (item.kind != ItemKind::Ingredient)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        // 只有生菜和番茄可以切配
        if (item.ingredient != IngredientKind::Lettuce &&
            item.ingredient != IngredientKind::Tomato)
        {
            result.actionReason =
                ActionDenialReason::kWrongIngredient;
            return result;
        }

        if (item.cutState == CutState::Chopped)
        {
            result.actionReason =
                ActionDenialReason::kAlreadyChopped;
            return result;
        }

        item.cutState = CutState::Chopped;
        result.success = true;

        return result;
    }

    // 完成肉饼加热
    ActionResult ItemManager::CookIngredient(ItemId id)
    {
        ActionResult result;

        auto it = items.find(id);

        if (it == items.end())
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        ItemState& item = it->second;

        if (item.kind != ItemKind::Ingredient)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        // 只有肉饼可以加热
        if (item.ingredient != IngredientKind::Patty)
        {
            result.actionReason =
                ActionDenialReason::kWrongIngredient;
            return result;
        }

        if (item.heatState == HeatState::Burnt)
        {
            result.actionReason =
                ActionDenialReason::kBurnt;
            return result;
        }

        if (item.heatState == HeatState::Cooked)
        {
            result.actionReason =
                ActionDenialReason::kAlreadyCooked;
            return result;
        }

        item.heatState = HeatState::Cooked;
        result.success = true;

        return result;
    }
    // 将肉饼标记为烧焦
    ActionResult ItemManager::BurnIngredient(ItemId id)
    {
        ActionResult result;

        auto it = items.find(id);

        if (it == items.end())
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        ItemState& item = it->second;

        if (item.kind != ItemKind::Ingredient)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        if (item.ingredient != IngredientKind::Patty)
        {
            result.actionReason =
                ActionDenialReason::kWrongIngredient;
            return result;
        }

        if (item.heatState == HeatState::Burnt)
        {
            result.actionReason =
                ActionDenialReason::kBurnt;
            return result;
        }

        // 必须先煎熟，才能进入烧焦状态
        if (item.heatState != HeatState::Cooked)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        item.heatState = HeatState::Burnt;
        result.success = true;

        return result;
    }

    // 判断食材是否满足装盘条件
    bool ItemManager::IsIngredientReady(ItemId id) const
    {
        const ItemState* item = GetItem(id);

        if (item == nullptr)
        {
            return false;
        }

        if (item->kind != ItemKind::Ingredient)
        {
            return false;
        }

        if (item->heatState == HeatState::Burnt)
        {
            return false;
        }

        switch (item->ingredient)
        {
            case IngredientKind::Bun:
                return true;

            case IngredientKind::Lettuce:
            case IngredientKind::Tomato:
                return item->cutState == CutState::Chopped;

            case IngredientKind::Patty:
                return item->heatState == HeatState::Cooked;

            default:
                return false;
        }
    }

} // namespace overcooked