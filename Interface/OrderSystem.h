// 声明 OrderSystem，负责订单初始化、计时、查询和交付。

#pragma once

#include "OrderTypes.h"
#include <functional>
#include <memory>
#include <vector>

namespace overcooked {

struct LevelConfig;
struct DishInfo;  // B 在 ItemTypes.h 定义成菜判定结果。

class OrderSystem {
public:
    virtual ~OrderSystem() = default;

    // 保存已校验的出单安排，生成第 0 秒的订单。
    virtual void reset(const LevelConfig& level) = 0;

    // 接收本局累计秒数，只推进到更晚的有限时刻，按表补出跨过的订单。
    // 按预定生成时刻加有效期计算截止时间，到达截止时刻即过期。
    virtual void advanceTo(double roundElapsedSeconds) = 0;

    // 按生成顺序返回，引用在下次更新前有效。
    virtual const std::vector<OrderInfo>& orders() const = 0;

    // 本关的订单是不是已经全部结束（没有进行中的，也没有还没到点的）。
    // 全部结束对局就没东西可做了，GameSession 会直接提前结算，不再空等倒计时。
    virtual bool allOrdersFinished() const { return false; }

    // 先拒绝烧焦或未成菜，再匹配菜谱与打包要求均符合的最早有效单。
    // C 传入消费餐盘及食材的回调。匹配后同步调用一次，成功才完成订单。
    // 失败时保留原盘、订单和分数。回调期间忽略重置和计时，拒绝再次交付。
    virtual CommandOutcome tryDeliver(const DishInfo& dish,
                                      const std::function<bool()>& consumePlate) = 0;

    virtual CommandOutcome tryDeliver(const DishInfo& dish,
                                      const std::function<bool()>& consumePlate,
                                      bool packaged) {
        if (packaged) return CommandOutcome::denied(ActionDenialReason::kWrongOrder);
        return tryDeliver(dish, consumePlate);
    }
};

std::unique_ptr<OrderSystem> CreateOrderSystem();

}  // namespace overcooked
