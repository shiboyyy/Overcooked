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

    // 先拒绝烧焦或未成菜，再匹配最早的同菜有效单。没有有效单时区分超时和错单。
    // C 把“清空这一只盘”的操作作为 consumePlate 传入。匹配后才同步调用一次。
    // B 清盘成功返回 true；失败返回 false 且保留原盘。回调缺失或失败时订单和分数不变。
    // 回调同步执行。期间再次交付会返回 kConsumeFailed，重置和推进时间会被忽略。
    // 清盘成功后完成订单，由对局加分。清盘失败时，回调本身应保证盘中食材完整。
    virtual CommandOutcome tryDeliver(const DishInfo& dish,
                                      const std::function<bool()>& consumePlate) = 0;
};

std::unique_ptr<OrderSystem> CreateOrderSystem();

}  // namespace overcooked
