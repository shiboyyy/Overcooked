// 从本局第 0 秒开始出单。只返回这一单应得的分数，累计分数由对局维护。
#include "OrderSystem.h"
#include "ItemTypes.h"
#include "LevelConfig.h"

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

    // 计划里的订单都出过了，而且每一张都已交付或过期，才算全部结束。
    bool allOrdersFinished() const override {
        if (orders_.size() < schedule_.size()) {
            return false;  // 还有没到出单时间的订单
        }
        for (const auto& order : orders_) {
            if (order.status == OrderStatus::Active) {
                return false;
            }
        }
        return true;
    }

    CommandOutcome tryDeliver(const DishInfo& dish,
                              const std::function<bool()>& consumePlate) override {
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
            if (order.recipeId != dish.recipeId || order.status == OrderStatus::Delivered) {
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

    // 计划按生成时间排好序，orders_ 只保存已经到点的那一段。
    void updateOrders() {
        for (std::size_t i = 0; i < schedule_.size(); ++i) {
            const auto& spawn = schedule_[i];
            if (spawn.spawnAtSeconds > elapsed_) {
                break;
            }
            // 完成或过期的订单保留在原位，所以数组长度就是下一张新单的下标。
            if (i == orders_.size()) {
                OrderInfo order;
                order.orderId = static_cast<OrderId>(i + 1);
                order.creationSequence = static_cast<std::uint32_t>(i + 1);
                order.recipeId = spawn.recipeId;
                order.points = spawn.points;
                orders_.push_back(order);
            }
            orders_[i].updateRemaining(spawn.deadline() - elapsed_);
        }
    }

    std::vector<OrderSpawn> schedule_;
    std::vector<OrderInfo> orders_;
    double elapsed_ = 0.0;  // 本局累计秒数，用来和出单时刻、截止时刻比较。
    bool clearingPlate_ = false;  // 消费餐盘期间只允许读取订单。
};

}  // namespace

std::unique_ptr<OrderSystem> CreateOrderSystem() {
    return std::unique_ptr<OrderSystem>(new ScheduledOrders());
}

}  // namespace overcooked
