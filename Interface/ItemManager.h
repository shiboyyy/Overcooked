/**
 * 文件名称：ItemManager.h
 * 文件功能：声明物品管理类及其相关功能接口。
 * 负责物品创建、查询、删除及编号分配，
 * 提供食材加工、状态判断、食材装盘、
 * 餐盘内容查询及清盘等功能接口，
 * 为菜谱管理、工位管理和游戏交互提供支持。
 */
#pragma once

#include "ItemTypes.h"
#include "ActionResult.h"
#include <unordered_map>

namespace overcooked 
{

class ItemManager 
{
public:
    // 创建食材
    ItemId CreateIngredient(IngredientKind ingredient);

    // 创建餐盘
    ItemId CreatePlate();

    // 判断物品是否存在
    bool HasItem(ItemId id) const;

    // 查询物品状态
    const ItemState* GetItem(ItemId id) const;

    // 删除物品
    bool RemoveItem(ItemId id);

    // 重置物品管理系统
    void Reset();

    // 完成食材切配
    ActionResult ChopIngredient(ItemId id);

    // 完成肉饼加热
    ActionResult CookIngredient(ItemId id);

    // 将肉饼标记为烧焦
    ActionResult BurnIngredient(ItemId id);

    // 判断食材是否满足装盘条件
    bool IsIngredientReady(ItemId id) const;

 // ===== 餐盘管理 =====

    // 将食材放入指定餐盘
    ActionResult AddIngredientToPlate(
        ItemId plateId, ItemId ingredientId);

    // 查询餐盘内容
    const PlateContents* GetPlateContents(ItemId plateId) const;

    // 判断食材是否已经装盘
    bool IsIngredientInPlate(ItemId ingredientId) const;

    // 清空餐盘，保留餐盘本身
    bool ClearPlate(ItemId plateId);

private:
    // 所有物品及其状态
    std::unordered_map<ItemId, ItemState> items;

    // 下一个可分配的物品编号
    ItemId nextItemId = kMinItemId;

    // 分配物品编号
    ItemId AllocateItemId();

    // 保存所有餐盘及其内部食材
    std::unordered_map<ItemId, PlateContents> plates;

    // 餐盘允许容纳的最大食材数量
    static const int kMaxPlateIngredients;
};

} // namespace overcooked