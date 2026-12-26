// B 模块出餐与显示回归。可选用 develop 真实订单系统复验。
#include "FoodPresentation.h"
#include "ItemManager.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
#ifdef WITH_ORDER_SYSTEM
#include "OrderSystem.h"
#include "LevelConfig.h"
#endif

using namespace overcooked;

int main() {
    ItemManager items;
    std::set<std::string> icons;
    auto checkIcon = [&](const char* path) {
        assert(path && *path);
        std::ifstream file(std::string("Resources/") + path, std::ios::binary);
        assert(file.good());
        icons.insert(path);
    };
    using I = IngredientKind;
    for (auto kind : {I::Bun, I::Patty, I::Tomato, I::Lettuce})
        checkIcon(GetFoodVisual(kind).iconPath);
    assert(std::string(GetFoodVisual(I::Patty).label) == "肉饼");
    assert(std::string(GetBurgerIcon(kNoRecipe)).empty());
    ItemId held = kNoItem;
    assert(!ConsumeServedDish(items, held));
    held = items.CreateIngredient(I::Patty);
    assert(items.CookIngredient(held).success && items.BurnIngredient(held).success);
    auto burnt = GetFoodVisual(*items.GetItem(held));
    assert(std::string(burnt.label) == "焦肉饼");
    assert(std::string(GetFoodVisual(I::Cheese).label) == "芝士");
    assert(std::string(GetFoodVisual(I::Lettuce).label) == "生菜");
    assert(std::string(GetFoodVisual(I::Tomato).label) == "番茄");
    checkIcon(burnt.iconPath);
    const ItemId rejected = held;
    assert(!ConsumeServedDish(items, held) && held == rejected && items.HasItem(held));
    assert(items.RemoveItem(held));
    held = items.CreatePlate();
    const ItemId empty = held;
    assert(!ConsumeServedDish(items, held) && held == empty);
    assert(items.ClearPlate(held) && items.HasItem(empty));
    assert(items.RemoveItem(held));
    held = kNoItem;

    for (const auto& recipe : GetAllRecipes()) {
        assert(held == kNoItem);
        held = items.CreatePlate();
        const auto plate = held;
        checkIcon(GetFoodVisual(*items.GetItem(plate)).iconPath);
        checkIcon(GetBurgerIcon(recipe.recipeId));
        assert(FormatBurgerOrder(recipe, 42) == recipe.name + " +42分");
        assert(FormatBurgerOrder(recipe, 0) == recipe.name + " +0分");
        for (const auto& part : recipe.ingredients) {
            auto id = items.CreateIngredient(part.ingredient);
            if (part.cutState == CutState::Chopped) assert(items.ChopIngredient(id).success);
            if (part.heatState == HeatState::Cooked) assert(items.CookIngredient(id).success);
            assert(items.AddIngredientToPlate(plate, id).success);
            const auto visual = GetFoodVisual(*items.GetItem(id));
            checkIcon(visual.iconPath);
            const std::string name = visual.label;
            if (part.ingredient == I::Bun) {
                assert(name == (part.heatState == HeatState::Cooked ? "烤面包胚" : "面包胚"));
            }
            if (part.ingredient == I::Patty) assert(name == "煎熟的肉饼");
            if (part.ingredient == I::Lettuce) assert(name == "切好的生菜");
            if (part.ingredient == I::Tomato) assert(name == "切好的番茄");
            if (items.GetPlateContents(plate)->ingredients.size() == 1) {
                assert(!ConsumeServedDish(items, held) && held == plate && items.HasItem(id));
            }
        }
        const auto ids = items.GetPlateContents(plate)->ingredients;
        auto dish = EvaluateDish(items, plate);
        assert(dish.completed && dish.recipeId == recipe.recipeId);
#ifdef WITH_ORDER_SYSTEM
        auto orders = CreateOrderSystem();
        auto level = DefaultLevels().front();
        const auto other = dish.recipeId == kBasicBurger ? kLettuceBurger : kBasicBurger;
        level.schedule = {{other, 0, 20, 42}};
        orders->reset(level);
        int calls = 0;
        auto consume = [&] { ++calls; return ConsumeServedDish(items, held); };
        assert(!orders->tryDeliver(dish, consume).completedOrder && calls == 0);
        level.schedule = {{dish.recipeId, 0, 20, 42}};
        orders->reset(level);
        orders->advanceTo(20);
        assert(!orders->tryDeliver(dish, consume).completedOrder && calls == 0);
        orders->reset(level);
        assert(!orders->tryDeliver(dish, [] { return false; }).completedOrder);
        assert(held == plate && items.GetPlateContents(plate)->ingredients == ids);
        const auto result = orders->tryDeliver(dish, consume);
        assert(result.completedOrder && result.scoreDelta == 42 && calls == 1);
        assert(!orders->tryDeliver(dish, consume).completedOrder && calls == 1);
#else
        assert(ConsumeServedDish(items, held));
#endif
        assert(held == kNoItem && !items.HasItem(plate) && !items.GetPlateContents(plate));
        for (auto id : ids) assert(!items.HasItem(id));
        assert(!ConsumeServedDish(items, held));
        std::cout << "PASS " << recipe.name << std::endl;
    }
    // 新增 6 个图标：cheese、toasted_bun、burnt_bun、cheese_burger、toasted_burger、toasted_deluxe
    assert(icons.size() == 18);
    std::cout << "PASS 13 visual resources" << std::endl;
}
