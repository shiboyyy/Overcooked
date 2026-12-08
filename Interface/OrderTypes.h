// 定义订单状态 OrderStatus、订单数据 OrderInfo 和操作回执 CommandOutcome。

#pragma once

#include "Ids.h"  // A 提供 OrderId、RecipeId。
#include "ActionResult.h"  // B 提供 ActionResult，统一操作反馈。
#include <cstdint>

namespace overcooked {

enum class OrderStatus { Active, Delivered, Expired };

struct OrderInfo {
    OrderId orderId{};
    RecipeId recipeId{};
    std::uint32_t creationSequence = 0;  // 本局内的生成顺序。
    double remainingSeconds = 0.0;  // 过期归零，完成时冻结。
    int points = 0;
    OrderStatus status = OrderStatus::Active;
};

struct CommandOutcome {
    ActionResult action;  // A、B、C 共用的操作结果；普通拿放也会返回它。
    bool completedOrder = false;  // 零分订单也能完成。
    OrderId completedOrderId{};  // completedOrder 为 true 时有效。
    int scoreDelta = 0;
};

}  // namespace overcooked
