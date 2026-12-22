// B 模块：统一食材的加工状态文字、资源路径和订单标题。
#include "FoodPresentation.h"

namespace overcooked {

FoodVisual GetFoodVisual(IngredientKind kind, CutState cut, HeatState heat) {
    switch (kind) {
    case IngredientKind::Bun:
        // 面包胚在烤箱里烤过之后变成"烤面包"，烤过头变焦
        if (heat == HeatState::Burnt)
            return {"焦面包胚", "food/burnt_bun.png"};
        if (heat == HeatState::Cooked)
            return {"烤面包胚", "food/toasted_bun.png"};
        return {"面包胚", "food/bun.png"};
    case IngredientKind::Cheese:
        return {"芝士", "food/cheese.png"};
    case IngredientKind::Lettuce:
        if (cut == CutState::Chopped)
            return {"切好的生菜", "food/chopped_lettuce.png"};
        return {"生菜", "food/lettuce.png"};
    case IngredientKind::Tomato:
        if (cut == CutState::Chopped)
            return {"切好的番茄", "food/chopped_tomato.png"};
        return {"番茄", "food/tomato.png"};
    case IngredientKind::Patty:
        if (heat == HeatState::Burnt)
            return {"焦肉饼", "food/burnt_patty.png"};
        if (heat == HeatState::Cooked)
            return {"煎熟的肉饼", "food/cooked_patty.png"};
        return {"肉饼", "food/patty.png"};
    default:
        return {"", ""};
    }
}

FoodVisual GetFoodVisual(const ItemState& item) {
    if (item.kind == ItemKind::Plate) return {"餐盘", "food/plate.png"};
    return GetFoodVisual(item.ingredient, item.cutState, item.heatState);
}

const char* GetBurgerIcon(RecipeId id) {
    switch (id) {
    case kBasicBurger:    return "food/basic_burger.png";
    case kLettuceBurger:  return "food/lettuce_burger.png";
    case kTomatoBurger:   return "food/tomato_burger.png";
    case kDeluxeBurger:   return "food/deluxe_burger.png";
    case kCheeseBurger:   return "food/cheese_burger.png";
    case kToastedBurger:  return "food/toasted_burger.png";
    case kToastedDeluxe:  return "food/toasted_deluxe.png";
    default:              return "";
    }
}

std::string FormatBurgerOrder(const RecipeDef& recipe, int points) {
    return recipe.name + (points >= 0 ? " +" : " ") + std::to_string(points) + "分";
}

} // namespace overcooked
