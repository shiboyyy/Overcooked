/**
 * 文件名称：Recipe.cpp
 * 文件功能：实现游戏中的菜谱管理与成菜判定功能。
 * 定义各类汉堡所需的食材及加工要求，
 * 提供菜谱初始化、菜谱查询、菜谱匹配和成菜判定功能，
 * 为订单系统判断玩家制作的菜品提供依据。
 */

#include "Recipe.h"
#include "ItemManager.h"
#include <cstddef>

namespace overcooked {

    // 获取全部菜谱
    const std::vector<RecipeDef>& GetAllRecipes()
    {
        // 定义四种食材的加工要求
        static const IngredientRequirement bun = {
            IngredientKind::Bun,
            1,
            CutState::Raw,
            HeatState::Unheated
        };

        static const IngredientRequirement patty = {
            IngredientKind::Patty,
            1,
            CutState::Raw,
            HeatState::Cooked
        };

        static const IngredientRequirement lettuce = {
            IngredientKind::Lettuce,
            1,
            CutState::Chopped,
            HeatState::Unheated
        };

        static const IngredientRequirement tomato = {
            IngredientKind::Tomato,
            1,
            CutState::Chopped,
            HeatState::Unheated
        };

        // 烤过的面包胚：heatState 变成 Cooked（烤箱烤香），和生面包胚区分开
        static const IngredientRequirement toastedBun = {
            IngredientKind::Bun,
            1,
            CutState::Raw,
            HeatState::Cooked
        };

        // 芝士：从取料箱拿出来就能直接装盘
        static const IngredientRequirement cheese = {
            IngredientKind::Cheese,
            1,
            CutState::Raw,
            HeatState::Unheated
        };

        // 初始化全部菜谱
        static const std::vector<RecipeDef> recipes = {

            // 基础汉堡
            {
                kBasicBurger,
                "基础汉堡",
                {bun, patty},
                true
            },

            // 生菜汉堡
            {
                kLettuceBurger,
                "生菜汉堡",
                {bun, patty, lettuce},
                true
            },

            // 番茄汉堡
            {
                kTomatoBurger,
                "番茄汉堡",
                {bun, patty, tomato},
                true
            },

            // 豪华汉堡
            {
                kDeluxeBurger,
                "豪华汉堡",
                {bun, patty, lettuce, tomato},
                true
            },

            // 芝士汉堡
            {
                kCheeseBurger,
                "芝士汉堡",
                {bun, patty, cheese},
                true
            },

            // 烤面包汉堡：面包胚要先放进烤箱烤香
            {
                kToastedBurger,
                "烤面包汉堡",
                {toastedBun, patty},
                true
            },

            // 豪华烤堡：烤香面包 + 肉饼 + 生菜 + 番茄
            {
                kToastedDeluxe,
                "豪华烤堡",
                {toastedBun, patty, lettuce, tomato},
                true
            }
        };

        return recipes;
    }

    // 根据编号查询指定菜谱
    const RecipeDef* GetRecipe(RecipeId recipeId)
    {
        const std::vector<RecipeDef>& recipes =
            GetAllRecipes();

        // 遍历全部菜谱
        for (std::size_t i = 0; i < recipes.size(); i++)
        {
            if (recipes[i].recipeId == recipeId)
            {
                return &recipes[i];
            }
        }

        // 未找到对应菜谱
        return nullptr;
    }

    // 判断餐盘中的食材是否符合指定菜谱
    bool MatchesRecipe(
        const ItemManager& manager,
        ItemId plateId,
        const RecipeDef& recipe)
    {
        // 1. 查询餐盘物品状态
        const ItemState* plate = manager.GetItem(plateId);

        // 检查物品是否为有效餐盘
        if (plate == nullptr || plate->kind != ItemKind::Plate)
        {
            return false;
        }

        // 2. 获取餐盘中的食材编号
        const PlateContents* contents =
            manager.GetPlateContents(plateId);

        if (contents == nullptr)
        {
            return false;
        }

        // 3. 计算菜谱要求的食材总数量
        std::size_t requiredCount = 0;

        for (std::size_t i = 0;
            i < recipe.ingredients.size(); i++)
        {
            if (recipe.ingredients[i].quantity <= 0)
            {
                return false;
            }

            requiredCount += recipe.ingredients[i].quantity;
        }

        // 食材数量必须完全一致
        if (requiredCount == 0 ||
            contents->ingredients.size() != requiredCount)
        {
            return false;
        }

        // 记录每个盘内食材是否已经参与匹配
        std::vector<bool> matched(
            contents->ingredients.size(), false);

        // 4. 逐项检查菜谱中的食材要求
        for (std::size_t i = 0;
            i < recipe.ingredients.size(); i++)
        {
            const IngredientRequirement& requirement =
                recipe.ingredients[i];

            int count = 0;

            // 遍历餐盘中的实际食材
            for (std::size_t j = 0;
                j < contents->ingredients.size(); j++)
            {
                // 跳过已经匹配的食材
                if (matched[j])
                {
                    continue;
                }

                ItemId ingredientId =
                    contents->ingredients[j];

                const ItemState* item =
                    manager.GetItem(ingredientId);

                // 检查食材是否有效
                if (item == nullptr ||
                    item->kind != ItemKind::Ingredient)
                {
                    return false;
                }

                // 检查种类及加工状态
                if (item->ingredient == requirement.ingredient &&
                    item->cutState == requirement.cutState &&
                    item->heatState == requirement.heatState)
                {
                    matched[j] = true;
                    count++;

                    // 已满足当前食材的数量要求
                    if (count == requirement.quantity)
                    {
                        break;
                    }
                }
            }

            // 当前食材数量不满足要求
            if (count != requirement.quantity)
            {
                return false;
            }
        }

        // 所有食材均符合菜谱要求
        return true;
    }

    // 根据餐盘内容判断最终菜品
    DishInfo EvaluateDish(
        const ItemManager& manager,
        ItemId plateId)
    {
        // 初始化默认判定结果
        DishInfo dish;

        // 1. 检查餐盘是否合法
        const ItemState* plate = manager.GetItem(plateId);

        if (plate == nullptr || plate->kind != ItemKind::Plate)
        {
            return dish;
        }

        // 2. 获取餐盘内容
        const PlateContents* contents = manager.GetPlateContents(plateId);

        if (contents == nullptr || contents->ingredients.empty())
        {
            return dish;
        }

        // 3. 检查食材是否存在烧焦情况
        for (std::size_t i = 0; i < contents->ingredients.size(); i++)
        {
            const ItemState* item = manager.GetItem(contents->ingredients[i]);

            if (item == nullptr || item->kind != ItemKind::Ingredient)
            {
                return dish;
            }

            if (item->heatState == HeatState::Burnt)
            {
                dish.burnt = true;
            }
        }

        // 烧焦菜品不能正常出餐
        if (dish.burnt)
        {
            return dish;
        }

        // 4. 获取全部菜谱
        const std::vector<RecipeDef>& recipes =
            GetAllRecipes();

        // 5. 逐个匹配菜谱
        for (std::size_t i = 0; i < recipes.size(); i++)
        {
            if (MatchesRecipe(manager, plateId, recipes[i]))
            {
                dish.recipeId = recipes[i].recipeId;
                dish.completed = true;

                return dish;
            }
        }

        // 未匹配任何菜谱
        return dish;
    }


    // 保留 ClearPlate 的复用语义，只有正式出餐才消耗整盘。
    bool ConsumeServedDish(ItemManager& manager, ItemId& heldItem)
    {
        const DishInfo dish = EvaluateDish(manager, heldItem);
        if (!dish.completed || dish.burnt || !manager.RemoveItem(heldItem))
        {
            return false;
        }
        heldItem = kNoItem;
        return true;
    }

} // namespace overcooked