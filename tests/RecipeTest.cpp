/**
 * 文件名称：RecipeTest.cpp
 * 文件功能：对菜谱管理模块进行独立功能测试，
 * 验证菜谱初始化、编号查询、食材加工要求、
 * 菜谱匹配及成菜判定等功能的正确性。
 */

#include "Recipe.h"
#include "ItemManager.h"
#include <cstddef>
#include <iostream>

using namespace std;
using namespace overcooked;

int passed = 0;
int failed = 0;

// 检查测试结果
void Check(bool condition, const char* name)
{
    if (condition)
    {
        cout << "[PASS] " << name << endl;
        passed++;
    }
    else
    {
        cout << "[FAIL] " << name << endl;
        failed++;
    }
}

// 创建已经加工完成的食材
ItemId CreateReadyIngredient(
    ItemManager& manager,
    IngredientKind kind)
{
    ItemId id = manager.CreateIngredient(kind);

    if (id == kNoItem)
    {
        return kNoItem;
    }

    // 生菜和番茄需要切配
    if (kind == IngredientKind::Lettuce ||
        kind == IngredientKind::Tomato)
    {
        if (!manager.ChopIngredient(id).success)
        {
            return kNoItem;
        }
    }

    // 肉饼需要煎熟
    if (kind == IngredientKind::Patty)
    {
        if (!manager.CookIngredient(id).success)
        {
            return kNoItem;
        }
    }

    return id;
}

// 根据指定食材集合创建餐盘
ItemId CreateDish(
    ItemManager& manager,
    const vector<IngredientKind>& ingredients)
{
    ItemId plateId = manager.CreatePlate();

    if (plateId == kNoItem)
    {
        return kNoItem;
    }

    for (std::size_t i = 0; i < ingredients.size(); i++)
    {
        ItemId id = CreateReadyIngredient(
            manager, ingredients[i]);

        if (id == kNoItem ||
            !manager.AddIngredientToPlate(
                plateId, id).success)
        {
            return kNoItem;
        }
    }

    return plateId;
}

// 检查成菜判定结果是否符合预期
bool CheckDish(
    const ItemManager& manager,
    ItemId plateId,
    RecipeId expectedRecipe,
    bool expectedCompleted,
    bool expectedBurnt = false)
{
    DishInfo dish = EvaluateDish(manager, plateId);

    return dish.recipeId == expectedRecipe &&
        dish.completed == expectedCompleted &&
        dish.burnt == expectedBurnt;
}

int main()
{
    // T01 检查菜谱总数
    const vector<RecipeDef>& recipes = GetAllRecipes();

    // 新增了芝士汉堡、烤面包汉堡、豪华烤堡三道菜，共 7 道
    Check(recipes.size() == 7,
        "T01 Recipe count");

    // T02 查询基础汉堡
    const RecipeDef* basic = GetRecipe(kBasicBurger);

    Check(basic != nullptr &&
        basic->recipeId == kBasicBurger &&
        basic->ingredients.size() == 2,
        "T02 Basic burger");

    // T03 查询生菜汉堡
    const RecipeDef* lettuce = GetRecipe(kLettuceBurger);

    Check(lettuce != nullptr &&
        lettuce->recipeId == kLettuceBurger &&
        lettuce->ingredients.size() == 3,
        "T03 Lettuce burger");

    // T04 查询番茄汉堡
    const RecipeDef* tomato = GetRecipe(kTomatoBurger);

    Check(tomato != nullptr &&
        tomato->recipeId == kTomatoBurger &&
        tomato->ingredients.size() == 3,
        "T04 Tomato burger");

    // T05 查询豪华汉堡
    const RecipeDef* deluxe = GetRecipe(kDeluxeBurger);

    Check(deluxe != nullptr &&
        deluxe->recipeId == kDeluxeBurger &&
        deluxe->ingredients.size() == 4,
        "T05 Deluxe burger");

    // T06 查询无效编号
    Check(GetRecipe(kNoRecipe) == nullptr,
        "T06 Invalid recipe ID");

    // T07 查询不存在的菜谱
    Check(GetRecipe(9999) == nullptr,
        "T07 Unknown recipe ID");

    // T08 检查肉饼加工要求
    Check(basic != nullptr &&
        basic->ingredients.size() == 2 &&
        basic->ingredients[1].ingredient ==
        IngredientKind::Patty &&
        basic->ingredients[1].quantity == 1 &&
        basic->ingredients[1].cutState ==
        CutState::Raw &&
        basic->ingredients[1].heatState ==
        HeatState::Cooked,
        "T08 Patty requirements");

    // T09 检查生菜加工要求
    Check(lettuce != nullptr &&
        lettuce->ingredients.size() == 3 &&
        lettuce->ingredients[2].ingredient ==
        IngredientKind::Lettuce &&
        lettuce->ingredients[2].cutState ==
        CutState::Chopped,
        "T09 Lettuce requirements");

    // T10 检查番茄加工要求
    Check(tomato != nullptr &&
        tomato->ingredients.size() == 3 &&
        tomato->ingredients[2].ingredient ==
        IngredientKind::Tomato &&
        tomato->ingredients[2].cutState ==
        CutState::Chopped,
        "T10 Tomato requirements");

    // T11 检查所有菜谱均要求餐盘
    bool requiresPlate = true;

    for (std::size_t i = 0; i < recipes.size(); i++)
    {
        if (!recipes[i].requiresPlate)
        {
            requiresPlate = false;
        }
    }

    Check(requiresPlate,
        "T11 Plate requirements");

    // T12 检查是否重复使用同一个菜谱集合
    Check(&GetAllRecipes() == &recipes,
        "T12 Static recipe storage");

    // ===== 菜谱匹配与成菜判定测试 =====

    ItemManager manager;

    // T13 基础汉堡
    manager.Reset();

    ItemId basicPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty
        });

    Check(basicPlate != kNoItem &&
        CheckDish(manager, basicPlate,
            kBasicBurger, true),
        "T13 Basic burger matching");


    // T14 生菜汉堡
    manager.Reset();

    ItemId lettucePlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty,
        IngredientKind::Lettuce
        });

    Check(lettucePlate != kNoItem &&
        CheckDish(manager, lettucePlate,
            kLettuceBurger, true),
        "T14 Lettuce burger matching");


    // T15 番茄汉堡
    manager.Reset();

    ItemId tomatoPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty,
        IngredientKind::Tomato
        });

    Check(tomatoPlate != kNoItem &&
        CheckDish(manager, tomatoPlate,
            kTomatoBurger, true),
        "T15 Tomato burger matching");


    // T16 豪华汉堡
    manager.Reset();

    ItemId deluxePlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty,
        IngredientKind::Lettuce,
        IngredientKind::Tomato
        });

    Check(deluxePlate != kNoItem &&
        CheckDish(manager, deluxePlate,
            kDeluxeBurger, true),
        "T16 Deluxe burger matching");


    // T17 不同装盘顺序
    manager.Reset();

    ItemId unorderedPlate = CreateDish(manager, {
        IngredientKind::Tomato,
        IngredientKind::Lettuce,
        IngredientKind::Patty,
        IngredientKind::Bun
        });

    Check(unorderedPlate != kNoItem &&
        CheckDish(manager, unorderedPlate,
            kDeluxeBurger, true),
        "T17 Different ingredient order");


    // T18 缺少面包胚
    manager.Reset();

    ItemId noBunPlate = CreateDish(manager, {
        IngredientKind::Patty,
        IngredientKind::Lettuce
        });

    Check(noBunPlate != kNoItem &&
        CheckDish(manager, noBunPlate,
            kNoRecipe, false),
        "T18 Missing bun");


    // T19 缺少肉饼
    manager.Reset();

    ItemId noPattyPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Lettuce
        });

    Check(noPattyPlate != kNoItem &&
        CheckDish(manager, noPattyPlate,
            kNoRecipe, false),
        "T19 Missing patty");


    // T20 存在多余食材
    manager.Reset();

    ItemId extraPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty,
        IngredientKind::Lettuce
        });

    const RecipeDef* basicRecipe =
        GetRecipe(kBasicBurger);

    Check(extraPlate != kNoItem &&
        basicRecipe != nullptr &&
        !MatchesRecipe(manager, extraPlate,
            *basicRecipe) &&
        CheckDish(manager, extraPlate,
            kLettuceBurger, true),
        "T20 Extra ingredient");


    // T21 食材数量相同但种类不同
    manager.Reset();

    ItemId wrongPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Tomato
        });

    Check(wrongPlate != kNoItem &&
        basicRecipe != nullptr &&
        !MatchesRecipe(manager, wrongPlate,
            *basicRecipe) &&
        CheckDish(manager, wrongPlate,
            kNoRecipe, false),
        "T21 Wrong ingredient type");


    // T22 空餐盘
    manager.Reset();

    ItemId emptyPlate = manager.CreatePlate();

    Check(emptyPlate != kNoItem &&
        CheckDish(manager, emptyPlate,
            kNoRecipe, false),
        "T22 Empty plate");


    // T23 无效餐盘编号
    manager.Reset();

    Check(CheckDish(manager, kNoItem,
        kNoRecipe, false),
        "T23 Invalid plate ID");


    // T24 将普通食材作为餐盘传入
    manager.Reset();

    ItemId normalItem =
        manager.CreateIngredient(IngredientKind::Bun);

    Check(normalItem != kNoItem &&
        CheckDish(manager, normalItem,
            kNoRecipe, false),
        "T24 Ingredient instead of plate");


    // T25 食材加工状态不符合菜谱要求
    manager.Reset();

    ItemId statePlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty
        });

    bool wrongStateRejected = false;

    if (statePlate != kNoItem &&
        basicRecipe != nullptr)
    {
        // 复制基础汉堡菜谱
        RecipeDef wrongStateRecipe = *basicRecipe;

        // 修改菜谱，要求肉饼处于未加热状态
        wrongStateRecipe.ingredients[1].heatState =
            HeatState::Unheated;

        // 实际餐盘中的肉饼已经煎熟
        wrongStateRejected =
            MatchesRecipe(manager, statePlate,
                *basicRecipe) &&
            !MatchesRecipe(manager, statePlate,
                wrongStateRecipe);
    }

    Check(wrongStateRejected,
        "T25 Wrong processing state");


    // T26 自定义菜谱的食材数量要求
    manager.Reset();

    ItemId quantityPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty
        });

    bool quantityRejected = false;

    if (quantityPlate != kNoItem &&
        basicRecipe != nullptr)
    {
        RecipeDef quantityRecipe = *basicRecipe;

        // 要求两个面包胚
        quantityRecipe.ingredients[0].quantity = 2;

        bool extraRequired =
            !MatchesRecipe(manager, quantityPlate,
                quantityRecipe);

        // 非法数量要求
        quantityRecipe.ingredients[0].quantity = 0;

        bool invalidQuantity =
            !MatchesRecipe(manager, quantityPlate,
                quantityRecipe);

        quantityRejected =
            extraRequired && invalidQuantity;
    }

    Check(quantityRejected,
        "T26 Ingredient quantity requirements");


    // T27 删除食材后重新判定
    manager.Reset();

    ItemId removePlate = manager.CreatePlate();

    ItemId bunId = CreateReadyIngredient(
        manager, IngredientKind::Bun);

    ItemId pattyId = CreateReadyIngredient(
        manager, IngredientKind::Patty);

    bool removeSetup =
        removePlate != kNoItem &&
        bunId != kNoItem &&
        pattyId != kNoItem &&
        manager.AddIngredientToPlate(
            removePlate, bunId).success &&
        manager.AddIngredientToPlate(
            removePlate, pattyId).success;

    bool beforeRemove =
        removeSetup &&
        CheckDish(manager, removePlate,
            kBasicBurger, true);

    bool removed =
        manager.RemoveItem(pattyId);

    Check(beforeRemove &&
        removed &&
        CheckDish(manager, removePlate,
            kNoRecipe, false),
        "T27 Evaluate after removing ingredient");


    // T28 清空餐盘后重新判定
    manager.Reset();

    ItemId clearPlate = CreateDish(manager, {
        IngredientKind::Bun,
        IngredientKind::Patty
        });

    bool beforeClear =
        clearPlate != kNoItem &&
        CheckDish(manager, clearPlate,
            kBasicBurger, true);

    bool cleared = manager.ClearPlate(clearPlate);

    Check(beforeClear &&
        cleared &&
        manager.HasItem(clearPlate) &&
        CheckDish(manager, clearPlate,
            kNoRecipe, false),
        "T28 Evaluate after clearing plate");

    // T29 拒绝空菜谱
    manager.Reset();
    ItemId testPlate = CreateDish(manager, {
        IngredientKind::Bun, IngredientKind::Patty
    });
    RecipeDef emptyRecipe;
    Check(testPlate != kNoItem &&
        !MatchesRecipe(manager, testPlate, emptyRecipe),
        "T29 Reject empty recipe");

    // T30 拒绝负数食材数量
    bool negativeRejected = false;
    if (basicRecipe != nullptr && testPlate != kNoItem)
    {
        RecipeDef negativeRecipe = *basicRecipe;
        negativeRecipe.ingredients[0].quantity = -1;
        negativeRejected = !MatchesRecipe(manager, testPlate, negativeRecipe);
    }
    Check(negativeRejected, "T30 Reject negative quantity");

    // T31 拒绝重复匹配同一份食材
    bool repeatedRejected = false;
    if (basicRecipe != nullptr && testPlate != kNoItem)
    {
        RecipeDef repeatedRecipe = *basicRecipe;
        repeatedRecipe.ingredients[1] = repeatedRecipe.ingredients[0];
        repeatedRejected = !MatchesRecipe(manager, testPlate, repeatedRecipe);
    }
    Check(repeatedRejected, "T31 Reject repeated ingredient matching");

    // 输出测试结果
    cout << endl;
    cout << "===== Test Summary =====" << endl;
    cout << "Passed: " << passed << endl;
    cout << "Failed: " << failed << endl;
    cout << "Total: " << passed + failed << endl;

    if (failed == 0)
    {
        cout << "All tests passed!" << endl;
    }

    return failed == 0 ? 0 : 1;
}