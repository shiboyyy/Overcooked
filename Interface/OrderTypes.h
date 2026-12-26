// 定义订单状态 OrderStatus、订单数据 OrderInfo 和操作回执 CommandOutcome。

#pragma once

#include "Ids.h"  // A 提供 OrderId、RecipeId。
#include "ActionResult.h"  // B 提供 ActionResult，统一操作反馈。
#include <cstddef>
#include <cstdint>

namespace overcooked {

// 第一单无额外分，后续每连加 5 分，单次奖励最多 20 分。
constexpr std::size_t kComboBonusStep = 5;
constexpr int kMaxComboBonus = 20;
constexpr int DeliveryComboBonus(std::size_t precedingDeliveries) {
    constexpr auto maxSteps = kMaxComboBonus / kComboBonusStep;
    const auto steps = precedingDeliveries < maxSteps ? precedingDeliveries : maxSteps;
    return static_cast<int>(steps * kComboBonusStep);
}

enum class OrderStatus { Active, Delivered, Expired };

struct OrderInfo {
    OrderId orderId{};
    RecipeId recipeId{};
    std::uint32_t creationSequence = 0;  // 本局内的生成顺序。
    double remainingSeconds = 0.0;  // 过期归零，完成时冻结。
    int points = 0;
    OrderStatus status = OrderStatus::Active;
    bool requiresPackaging = false;

    // 已交付的剩余时间固定，过期单也不能被后续更新重新激活。
    void updateRemaining(double seconds) {
        if (status != OrderStatus::Active) {
            return;
        }
        if (seconds > 0.0) {
            remainingSeconds = seconds;
            return;
        }
        remainingSeconds = 0.0;
        status = OrderStatus::Expired;
    }
};

struct CommandOutcome {
    ActionResult action;  // A、B、C 共用的操作结果；普通拿放也会返回它。
    bool completedOrder = false;  // 零分订单也能完成。
    OrderId completedOrderId{};  // completedOrder 为 true 时有效。
    int scoreDelta = 0;  // 本单得分 + 连击奖励（如果有）

    // ---- 连续出餐奖励 ----
    int comboCount = 0;  // 交付成功时是第几连（1 = 刚开头，没有奖励）
    int comboBonus = 0;  // 这次额外拿到的连击奖励分数

    static CommandOutcome success() {
        CommandOutcome result;
        result.action.success = true;
        return result;
    }

    static CommandOutcome denied(ActionDenialReason reason) {
        CommandOutcome result;
        result.action.actionReason = reason;
        return result;
    }

    static CommandOutcome denied(PlayerDenialReason reason) {
        CommandOutcome result;
        result.action.playerReason = reason;
        return result;
    }
};

}  // namespace overcooked
