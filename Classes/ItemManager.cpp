/**
 * 文件名称：ItemManager.cpp
 * 文件功能：实现物品管理模块的具体功能。
 * 包括物品编号分配、物品创建与删除、
 * 食材加工状态转换、食材装盘及餐盘清理，
 * 负责维护物品状态和餐盘内容的一致性。
 */

#include "ItemManager.h"
#include <algorithm>
#include <cstddef>


namespace overcooked
{
    // 餐盘最大食材数量
    const int ItemManager::kMaxPlateIngredients = 4;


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
        // 检查食材类型是否合法（新增芝士）
        if (ingredient != IngredientKind::Bun &&
            ingredient != IngredientKind::Lettuce &&
            ingredient != IngredientKind::Tomato &&
            ingredient != IngredientKind::Patty &&
            ingredient != IngredientKind::Cheese)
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

        // 创建餐盘物品
        ItemState item;

        item.id = id;
        item.kind = ItemKind::Plate;
        item.ingredient = IngredientKind::None;

        items.emplace(id, item);

        // 创建餐盘内容
        PlateContents contents;

        contents.plateId = id;

        plates.emplace(id, contents);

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

    // 删除物品及其关联数据
    bool ItemManager::RemoveItem(ItemId id)
    {
        auto it = items.find(id);

        if (it == items.end())
        {
            return false;
        }

        // 如果删除的是餐盘
        if (it->second.kind == ItemKind::Plate)
        {
            // 先清除餐盘中的食材
            if (!ClearPlate(id))
            {
                return false;
            }

            // 删除餐盘内容记录
            plates.erase(id);
        }
        else
        {
            // 如果删除的是食材
            // 同时移除餐盘中的对应编号
            for (auto& entry : plates)
            {
                auto& ingredients = entry.second.ingredients;

                ingredients.erase(
                    std::remove(
                        ingredients.begin(),
                        ingredients.end(),
                        id),
                    ingredients.end());
            }
        }

        // 删除物品本身
        items.erase(id);

        return true;
    }

    // 重置物品管理系统
    void ItemManager::Reset()
    {
        items.clear();

        plates.clear();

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

        // 已经装盘的食材不能继续单独加工
        if (IsIngredientInPlate(id))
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

        // 已经装盘的食材不能继续单独加工
        if (IsIngredientInPlate(id))
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;

            return result;
        }

        // 肉饼在炉灶上煎熟，面包胚在烤箱里烤香；其他食材不能加热
        if (item.ingredient != IngredientKind::Patty &&
            item.ingredient != IngredientKind::Bun)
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

        // 已经装盘的食材不能继续单独加工
        if (IsIngredientInPlate(id))
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;

            return result;
        }

        // 炉灶上的肉饼、烤箱里的面包胚都会烧焦
        if (item.ingredient != IngredientKind::Patty &&
            item.ingredient != IngredientKind::Bun)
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

        // 必须先煎熟/烤好，才能进入烧焦状态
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

            case IngredientKind::Cheese:
                return true;

            default:
                return false;
        }
    }

    // 查询餐盘内容
    const PlateContents* ItemManager::GetPlateContents(
        ItemId plateId) const
    {
        auto it = plates.find(plateId);

        if (it == plates.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    // 判断食材是否已经装盘
    bool ItemManager::IsIngredientInPlate(
        ItemId ingredientId) const
    {
        // 遍历所有餐盘
        for (const auto& entry : plates)
        {
            const auto& ingredients =
                entry.second.ingredients;

            // 遍历当前餐盘中的食材
            for (size_t i = 0; i < ingredients.size(); i++)
            {
                if (ingredients[i] == ingredientId)
                {
                    return true;
                }
            }
        }

        return false;
    }

    // 将食材放入指定餐盘
    ActionResult ItemManager::AddIngredientToPlate(ItemId plateId, ItemId ingredientId)
    {
        ActionResult result;

        const ItemState* plate = GetItem(plateId);

        const ItemState* ingredient = GetItem(ingredientId);

        // 判断两个物品是否存在
        if (plate == nullptr || ingredient == nullptr)
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        // 判断物品类型是否正确
        if (plate->kind != ItemKind::Plate || ingredient->kind != ItemKind::Ingredient)
        {
            result.actionReason =
                ActionDenialReason::kWrongItem;
            return result;
        }

        // 查找餐盘内容
        auto it = plates.find(plateId);

        if (it == plates.end())
        {
            result.actionReason =
                ActionDenialReason::kInvalidItem;
            return result;
        }

        // 防止同一个食材重复装盘
        if (IsIngredientInPlate(ingredientId))
        {
            result.actionReason =
                ActionDenialReason::kDuplicateIngredient;
            return result;
        }

        // 烧焦食材不能装盘
        if (ingredient->heatState == HeatState::Burnt)
        {
            result.actionReason =
                ActionDenialReason::kBurnt;
            return result;
        }

        // 判断食材是否加工完成
        if (!IsIngredientReady(ingredientId))
        {
            result.actionReason =
                ActionDenialReason::kDishIncomplete;
            return result;
        }

        PlateContents& contents = it->second;

        // 一个餐盘最多容纳四种食材
        // 判断餐盘是否已满
        if (contents.ingredients.size() >= kMaxPlateIngredients)
        {
            result.actionReason =
                ActionDenialReason::kPlateFull;

            return result;
        }

        // 防止同类食材重复装盘
        for (size_t i = 0; i < contents.ingredients.size(); i++)
        {
            const ItemState* existing =
                GetItem(contents.ingredients[i]);

            if (existing != nullptr &&
                existing->ingredient == ingredient->ingredient)
            {
                result.actionReason =
                    ActionDenialReason::kDuplicateIngredient;
                return result;
            }
        }

        // 将食材编号加入餐盘
        contents.ingredients.push_back(ingredientId);

        result.success = true;

        return result;
    }

    // 清空餐盘中的食材，保留餐盘
    bool ItemManager::ClearPlate(ItemId plateId)
    {
        const ItemState* plate = GetItem(plateId);

        // 判断餐盘是否存在且类型正确
        if (plate == nullptr ||
            plate->kind != ItemKind::Plate)
        {
            return false;
        }

        auto it = plates.find(plateId);

        if (it == plates.end())
        {
            return false;
        }

        PlateContents& contents = it->second;

        // 先检查所有食材是否有效
        for (size_t i = 0; i < contents.ingredients.size(); i++)
        {
            const ItemState* item =
                GetItem(contents.ingredients[i]);

            if (item == nullptr ||
                item->kind != ItemKind::Ingredient)
            {
                return false;
            }
        }

        // 删除餐盘中的所有食材对象
        for (size_t i = 0; i < contents.ingredients.size(); i++)
        {
            items.erase(contents.ingredients[i]);
        }

        // 清空餐盘中的食材编号
        contents.ingredients.clear();

        return true;
    }
} // namespace overcooked