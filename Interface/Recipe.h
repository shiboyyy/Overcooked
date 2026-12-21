/**
 * 文件名称：Recipe.h
 * 文件功能：定义游戏中的菜谱数据结构及相关功能接口。
 * 记录菜品编号、名称、所需食材及加工要求，
 * 提供菜谱查询、菜谱匹配和成菜判定功能，
 * 为烹饪系统与订单系统之间的信息交互提供支持。
 */

#pragma once

#include "ItemTypes.h"
#include <string>
#include <vector>

namespace overcooked {

    // 提前声明物品管理类
    class ItemManager;

    // 单种食材的加工要求
    struct IngredientRequirement {
        IngredientKind ingredient = IngredientKind::None;

        // 当前装盘规则仅允许每种食材一份
        int quantity = 1;

        CutState cutState = CutState::Raw;

        HeatState heatState = HeatState::Unheated;
    };

    // 菜谱定义
    struct RecipeDef {
        RecipeId recipeId = kNoRecipe;

        std::string name;

        std::vector<IngredientRequirement> ingredients;

        // 当前匹配接口仅支持餐盘菜品
        bool requiresPlate = true;
    };

    // 菜谱编号
    constexpr RecipeId kBasicBurger = 1;
    constexpr RecipeId kLettuceBurger = 2;
    constexpr RecipeId kTomatoBurger = 3;
    constexpr RecipeId kDeluxeBurger = 4;
    // 新增：用到芝士（直接装盘）和烤箱（面包胚烤香）的菜谱
    constexpr RecipeId kCheeseBurger = 5;
    constexpr RecipeId kToastedBurger = 6;
    constexpr RecipeId kToastedDeluxe = 7;

    // 获取全部菜谱
    const std::vector<RecipeDef>& GetAllRecipes();

    // 根据编号查询菜谱
    const RecipeDef* GetRecipe(RecipeId recipeId);

    // 判断餐盘是否符合指定菜谱
    bool MatchesRecipe(const ItemManager& manager, ItemId plateId, const RecipeDef& recipe);

    // 根据餐盘内容进行成菜判定
    DishInfo EvaluateDish(const ItemManager& manager, ItemId plateId);

    // 仅在订单匹配后的同步回调中调用。传入独立的手持编号副本。
    // 成功删除完整菜品和盘子并置空编号，失败保留原状态。
    bool ConsumeServedDish(ItemManager& manager, ItemId& heldItem);

} // namespace overcooked