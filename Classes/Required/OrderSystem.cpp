// 从本局第 0 秒开始出单。只返回这一单应得的分数，累计分数由对局维护。
#include "OrderSystem.h"
#include "ItemTypes.h"
#include "LevelConfig.h"

#include <algorithm>
#include <cmath>

namespace overcooked {
namespace {

class ScheduledOrders final : public OrderSystem {
public:
    void reset(const LevelConfig& level) override {
        // 消费餐盘时正在使用 orders_ 中某一行的引用，换表会使这个引用失效。
        if (clearingPlate_) {
            return;
        }
        schedule_ = level.schedule;
        orders_.clear();
        orders_.reserve(schedule_.size());
        elapsed_ = 0.0;
        updateOrders();
    }

    void advanceTo(double seconds) override {
        if (clearingPlate_ || !std::isfinite(seconds) || seconds <= elapsed_) {
            return;
        }
        elapsed_ = seconds;
        updateOrders();
    }

    const std::vector<OrderInfo>& orders() const override {
        return orders_;
    }

    bool allOrdersFinished() const override {
        // 订单栏可能暂时为空。还没到出单时刻的订单也要等。
        return orders_.size() == schedule_.size() &&
               std::none_of(orders_.begin(), orders_.end(), [](const OrderInfo& order) {
                   return order.status == OrderStatus::Active;
               });
    }

    CommandOutcome tryDeliver(const DishInfo& dish,
                              const std::function<bool()>& consumePlate) override {
        return tryDeliver(dish, consumePlate, false);
    }

    CommandOutcome tryDeliver(const DishInfo& dish,
                              const std::function<bool()>& consumePlate,
                              bool packaged) override {
        if (clearingPlate_) {
            return CommandOutcome::denied(ActionDenialReason::kConsumeFailed);
        }
        if (dish.burnt) {
            return CommandOutcome::denied(ActionDenialReason::kBurnt);
        }
        if (!dish.completed || !IsValidId(dish.recipeId)) {
            return CommandOutcome::denied(ActionDenialReason::kDishIncomplete);
        }
        // 默认是错单。若见到同菜过期单且最终没找到有效单，才提示超时。
        auto failure = ActionDenialReason::kWrongOrder;
        for (auto& order : orders_) {
            if (order.recipeId != dish.recipeId || order.requiresPackaging != packaged ||
                order.status == OrderStatus::Delivered) {
                continue;
            }
            if (order.status == OrderStatus::Expired) {
                failure = ActionDenialReason::kOrderExpired;
                continue;  // 后面可能还有同菜的有效单。
            }
            // 只尝试这一单。即使消费餐盘失败，也不能拿同一只盘继续试下一单。
            return completeOrder(order, consumePlate);
        }
        return CommandOutcome::denied(failure);
    }

private:
    // active 引用订单系统中的 clearingPlate_。离开函数时析构，失败或异常也会复位。
    struct DeliveryGuard {
        explicit DeliveryGuard(bool& flag) : active(flag) { active = true; }
        ~DeliveryGuard() { active = false; }
        bool& active;
    };

    CommandOutcome completeOrder(OrderInfo& order, const std::function<bool()>& consumePlate) {
        if (!consumePlate) {
            return CommandOutcome::denied(ActionDenialReason::kConsumeFailed);
        }

        // 消费餐盘尚未返回时，另一条交付指令不能再次使用这一单。
        DeliveryGuard guard(clearingPlate_);
        if (!consumePlate()) {
            return CommandOutcome::denied(ActionDenialReason::kConsumeFailed);
        }
        order.status = OrderStatus::Delivered;
        auto result = CommandOutcome::success();
        result.completedOrder = true;
        result.completedOrderId = order.orderId;
        result.scoreDelta = order.points;
        return result;
    }

    // 已经出过的订单始终保留原编号。长帧跨过多次出单时，按计划补齐新单。
    void updateOrders() {
        while (orders_.size() < schedule_.size()) {
            const auto& spawn = schedule_[orders_.size()];
            if (spawn.spawnAtSeconds > elapsed_) {
                break;
            }
            auto& order = orders_.emplace_back();
            order.orderId = static_cast<OrderId>(orders_.size());
            order.creationSequence = static_cast<std::uint32_t>(order.orderId);
            order.recipeId = spawn.recipeId;
            order.points = spawn.points;
            order.requiresPackaging = spawn.requiresPackaging;
        }

        // 即便一张订单刚补出来就已过期，也照原定截止时间计算。
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            orders_[i].updateRemaining(schedule_[i].deadline() - elapsed_);
        }
    }

    std::vector<OrderSpawn> schedule_;
    std::vector<OrderInfo> orders_;
    double elapsed_ = 0.0;  // 本局累计秒数，用来和出单时刻、截止时刻比较。
    bool clearingPlate_ = false;  // 消费餐盘期间只允许读取订单。
};

}  // namespace

std::unique_ptr<OrderSystem> CreateOrderSystem() {
    return std::make_unique<ScheduledOrders>();
}

}  // namespace overcooked
