#pragma once

#include "PlayerTypes.h"

namespace overcooked {

    // 物品、工位及游戏操作失败原因
    enum class ActionDenialReason {
        kNone = 0,          // 无错误
        kInvalidItem,       // 物品不存在
        kInvalidStation,    // 工位不存在
        kStationOccupied,   // 工位已被占用
        kStationEmpty,      // 工位上没有物品
        kWrongItem,         // 物品类型不符合要求
        kWrongIngredient,   // 食材种类不符合要求
        kAlreadyChopped,    // 食材已经切配
        kAlreadyCooked,     // 食材已经煎熟
        kProcessing,        // 食材正在加工
        kBurnt,             // 食材或菜品已经烧焦
        kPlateFull,         // 餐盘已满
        kDuplicateIngredient, // 餐盘中已有同类食材
        kDishIncomplete,    // 菜品尚未完成
        kWrongOrder,        // 菜品与订单不匹配
        kOrderExpired,      // 订单已经过期
        kConsumeFailed,     // 清盘失败
        kItemLimitReached,  // 达到物品编号上限
        kGameNotRunning     // 游戏未处于运行状态
    };

    // 统一操作结果
    struct ActionResult {
        bool success = false;

        // 玩家侧失败原因，由 A 提供
        PlayerDenialReason playerReason =
            PlayerDenialReason::kNone;

        // 其他操作失败原因
        ActionDenialReason actionReason =
            ActionDenialReason::kNone;
    };

} // namespace overcooked