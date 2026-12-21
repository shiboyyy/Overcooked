// B 模块：为场景、盘内食材和订单提供名称与透明 PNG 路径。
#pragma once
#include "Recipe.h"

namespace overcooked {

struct FoodVisual {
    const char* label;
    const char* iconPath;
};

// 可直接传入取料箱的种类、盘内 ItemState 或菜谱中的加工要求。
FoodVisual GetFoodVisual(IngredientKind kind, CutState cut = CutState::Raw,
                         HeatState heat = HeatState::Unheated);
FoodVisual GetFoodVisual(const ItemState& item);
const char* GetBurgerIcon(RecipeId id);

// 分数来自当前订单，不能由菜谱编号推算。
std::string FormatBurgerOrder(const RecipeDef& recipe, int points);

} // namespace overcooked
