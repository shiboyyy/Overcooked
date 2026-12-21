#pragma once

/**
 * 文件名称：ItemTypes.h
 * 文件功能：定义游戏中的物品类型及其状态，
 * 包括食材种类、切配状态、加热状态、餐盘内容
 * 以及菜品判定结果，为物品管理、工位管理和
 * 订单系统提供统一的数据类型。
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
        Cheese          // 芝士（新增：取出来就能装盘，不需要加工）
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
        Cooked,         // 已煎熟
        Burnt           // 已烧焦
    };

    // 单个物品的状态
    struct ItemState
    {
        ItemId id = kNoItem;  // 物品编号

        // 物品类别
        ItemKind kind = ItemKind::Ingredient;

        // 食材种类，餐盘对应None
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