// B 模块：统一食材的加工状态文字、资源路径和订单标题。
#include "FoodPresentation.h"

namespace overcooked {

FoodVisual GetFoodVisual(IngredientKind kind, CutState cut, HeatState heat) {
    switch (kind) {
    case IngredientKind::Bun:
        return {"Bun", "food/bun.png"};
    case IngredientKind::Lettuce:
        if (cut == CutState::Chopped)
            return {"Chopped Lettuce", "food/chopped_lettuce.png"};
        return {"Lettuce", "food/lettuce.png"};
    case IngredientKind::Tomato:
        if (cut == CutState::Chopped)
            return {"Chopped Tomato", "food/chopped_tomato.png"};
        return {"Tomato", "food/tomato.png"};
    case IngredientKind::Patty:
        if (heat == HeatState::Burnt)
            return {"Burnt Patty", "food/burnt_patty.png"};
        if (heat == HeatState::Cooked)
            return {"Cooked Patty", "food/cooked_patty.png"};
        return {"Patty", "food/patty.png"};
    default:
        return {"", ""};
    }
}

FoodVisual GetFoodVisual(const ItemState& item) {
    if (item.kind == ItemKind::Plate) return {"Plate", "food/plate.png"};
    return GetFoodVisual(item.ingredient, item.cutState, item.heatState);
}

const char* GetBurgerIcon(RecipeId id) {
    switch (id) {
    case kBasicBurger:   return "food/basic_burger.png";
    case kLettuceBurger: return "food/lettuce_burger.png";
    case kTomatoBurger:  return "food/tomato_burger.png";
    case kDeluxeBurger:  return "food/deluxe_burger.png";
    default:             return "";
    }
}

std::string FormatBurgerOrder(const RecipeDef& recipe, int points) {
    return recipe.name + (points >= 0 ? " +" : " ") + std::to_string(points);
}

} // namespace overcooked
