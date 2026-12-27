// C 的单人逻辑回归测试。与 A 的玩家、地图及 B 的工位、菜谱、物品模块一起编译。
// 不打开游戏窗口，直接检查玩家指令、订单和结算结果。
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "GameSession.h"
#include "Recipe.h"
#include "GameSnapshot.h"
#include "LevelConfig.h"
#include "OrderSystem.h"

#include <cassert>
#include <iostream>
#include <limits>

using namespace overcooked;

// 取第一关第 130 秒。第一张番茄汉堡单到期，第二张还有 15 秒。
void testDelivery() {
    auto orders = CreateOrderSystem();
    orders->reset(DefaultLevels().front());
    orders->advanceTo(130);
    DishInfo burger;
    burger.completed = true;
    burger.recipeId = kTomatoBurger;

    const auto failed = orders->tryDeliver(burger, [] { return false; });
    assert(!failed.action.success && failed.scoreDelta == 0);
    assert(orders->orders()[4].status == OrderStatus::Active);

    // 模拟错误回调。清盘还没结束，不能再交一次，也不能用新订单表覆盖旧表。
    int cleared = 0;
    CommandOutcome nested;
    const auto served = orders->tryDeliver(burger, [&] {
        ++cleared;
        nested = orders->tryDeliver(burger, [&] { ++cleared; return true; });
        orders->advanceTo(150);
        orders->reset(LevelConfig());
        return true;
    });
    assert(!nested.completedOrder && cleared == 1);
    assert(orders->orders().size() == 5);
    assert(orders->orders()[4].remainingSeconds == 15);
    assert(served.completedOrderId == 5 && served.scoreDelta == 30);
    assert(orders->orders()[4].status == OrderStatus::Delivered);
}

void testRound() {
    auto game = CreateGameSession();
    const auto& level = DefaultLevels().front();
    const bool started = game->startLevel(level);
    assert(started);
    const auto initial = game->snapshot();

    // 失效的帧时长不能让倒计时倒退或跳到结算页。
    game->advance(-1);
    game->advance(std::numeric_limits<double>::quiet_NaN());
    game->advance(std::numeric_limits<double>::infinity());
    assert(game->snapshot().remainingSeconds == initial.remainingSeconds);

    PlayerCommand right;
    right.player = 1;
    right.move = MoveDir::kRight;
    game->setMovement(right);
    PlayerCommand unknown;
    unknown.player = 99;
    game->setMovement(unknown);
    game->advance(0.05);
    const auto moved = game->snapshot();
    assert(moved.players.front().position.x > initial.players.front().position.x);

    game->pause();
    game->advance(100);
    assert(game->snapshot().remainingSeconds == moved.remainingSeconds);
    game->resume();
    game->advance(0.05);
    assert(game->snapshot().players.front().position.x == moved.players.front().position.x);

    auto invalid = level;
    invalid.displayName = "  \t";
    assert(!IsValidLevel(invalid));
    invalid = level;
    invalid.schedule.front().points = -1;
    const bool replaced = game->startLevel(invalid);
    assert(!replaced && game->snapshot().roundId == initial.roundId);

    game->advance(level.durationSeconds);
    assert(game->snapshot().remainingSeconds == 0);
    assert(game->snapshot().phase == RoundPhase::Finished);
    const bool restarted = game->restartLevel();
    assert(restarted && game->snapshot().roundId != initial.roundId);
    assert(game->snapshot().remainingSeconds == level.durationSeconds);
    assert(game->snapshot().items.empty());
}

void testOrderGapsAndExpiry() {
    auto level = DefaultLevels().front();
    level.targetScore = 15;
    level.schedule = {{kBasicBurger, 0, 5, 15}, {kBasicBurger, 10, 5, 15}};
    auto game = CreateGameSession();
    assert(game->startLevel(level));

    game->advance(5);
    const auto gap = game->snapshot();
    assert(gap.orders.size() == 1 && gap.orders.front().status == OrderStatus::Expired);
    assert(gap.phase == RoundPhase::Running);
    game->advance(5);
    const auto next = game->snapshot();
    assert(next.orders.size() == 2 && next.orders.back().status == OrderStatus::Active);

    game->advance(5);
    RoundResult result;
    assert(game->tryGetResult(result) && !result.reachedTarget && result.finalScore == 0);
    assert(game->snapshot().remainingSeconds == level.durationSeconds - 15);

    // 一帧跨过两单的出单和截止时间，也要直接结算。
    assert(game->restartLevel());
    game->advance(16);
    assert(game->tryGetResult(result));
    assert(game->snapshot().orders.size() == 2);
}

void testInteractionSequencesBelongToPlayers() {
    auto game = CreateGameSession();
    auto level = DefaultLevels().front();
    level.playerCount = 2;
    assert(game->startLevel(level));

    // 即使在出生点因距离太远被拒绝，首次交互也会有回执。重复指令才静默丢弃。
    const auto received = [&](PlayerId player, std::uint32_t sequence) {
        const auto action = game->submit({player, MoveDir::kNone, true, sequence}).action;
        return action.success || action.playerReason != PlayerDenialReason::kNone ||
               action.actionReason != ActionDenialReason::kNone;
    };
    assert(received(1, 100));
    assert(!received(1, 100));
    assert(received(2, 1));
    assert(!received(2, 1));
    assert(game->restartLevel());
    assert(received(1, 1));
}

int main() {
    testDelivery();
    testRound();
    testOrderGapsAndExpiry();
    testInteractionSequencesBelongToPlayers();
    std::cout << "C gameplay tests passed.\n";
}
