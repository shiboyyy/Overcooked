#pragma once

#include "Ids.h"
#include <vector>

namespace overcooked {

// 物品类别
enum class ItemKind {
    Ingredient,
    Plate
};

// 食材种类
enum class IngredientKind {
    None,
    Bun,        // 面包胚
    Lettuce,    // 生菜
    Tomato,     // 番茄
    Patty       // 肉饼
};

// 切配状态
enum class CutState {
    Raw,        // 未切配
    Chopped     // 已切配
};

// 加热状态
enum class HeatState {
    Unheated,   // 未加热
    Cooked,     // 已煎熟
    Burnt       // 已烧焦
};

// 单个物品的状态
struct ItemState {
    ItemId id = kNoItem;

    ItemKind kind = ItemKind::Ingredient;
    IngredientKind ingredient = IngredientKind::None;
    CutState cutState = CutState::Raw;
    HeatState heatState = HeatState::Unheated;
};

// 餐盘内容
struct PlateContents {
    ItemId plateId = kNoItem;         // 餐盘编号
    std::vector<ItemId> ingredients; // 餐盘中的食材编号
};

// 成菜判定结果
struct DishInfo {
    RecipeId recipeId = kNoRecipe;

    bool completed = false;
    bool burnt = false;
};

}