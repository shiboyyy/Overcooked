#pragma once

/**
 * ItemTypes.h · 定义食材、餐盘、加工状态和菜品判定结果。
 */

#include "Ids.h"
#include <vector>

namespace overcooked {

    // 物品类别
    enum class ItemKind
    {
        Ingredient,     // 食材
        Plate           // 餐盘
    };

    // 食材种类
    enum class IngredientKind
    {
        None,           // 无食材
        Bun,            // 面包胚
        Lettuce,        // 生菜
        Tomato,         // 番茄
        Patty,          // 肉饼
        Cheese          // 芝士，可直接装盘
    };

    // 切配状态
    enum class CutState
    {
        Raw,            // 未切配
        Chopped         // 已切配
    };

    // 加热状态
    enum class HeatState
    {
        Unheated,       // 未加热
        Cooked,         // 已煎熟或烤香
        Burnt           // 已烧焦
    };

    // 单个物品的状态
    struct ItemState
    {
        ItemId id = kNoItem;  // 物品编号

        // 物品类别
        ItemKind kind = ItemKind::Ingredient;

        // 食材种类，餐盘对应 None
        IngredientKind ingredient = IngredientKind::None;

        // 食材切配状态
        CutState cutState = CutState::Raw;

        // 食材加热状态
        HeatState heatState = HeatState::Unheated;
    };

    // 餐盘内容
    struct PlateContents
    {
        ItemId plateId = kNoItem;          // 餐盘编号
        std::vector<ItemId> ingredients;  // 盘内食材编号
    };

    // 成菜判定结果
    struct DishInfo
    {
        RecipeId recipeId = kNoRecipe;    // 对应菜谱编号

        bool completed = false;          // 菜品是否完整
        bool burnt = false;              // 菜品是否包含烧焦食材
    };

} // namespace overcooked