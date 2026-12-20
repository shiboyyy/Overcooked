// 5.10.4 第三批：双人竞争、连续出餐和生命周期。单独编译，不链接游戏入口。
#include "OvercookedInterfaces.h"
#include "PlayerManager.h"
#include "StationManager.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <utility>

using namespace overcooked;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

namespace {
constexpr StationId Counter = 1, Bin = 2, Stove = 3;
MapDefinition testMap() {
    MapDefinition map;
    map.cols = 7;
    map.rows = 5;
    map.tiles.assign(35, TileKind::kFloor);
    map.spawnPoints = {{2, 1}, {2, 3}};
    map.stations = {{Counter, StationKind::kCounter, {2, 2}},
                    {Bin, StationKind::kServingBin, {3, 1}},
                    {Stove, StationKind::kStove, {5, 2}}};
    return map;
}

// 仅为测试提供同刻生成的两张基础单和会话调度。没有调用 C 的生产实现。
struct Round {
    MapDefinition map;
    PlayerManager players;
    StationManager stations;
    ItemManager items;
    std::vector<OrderInfo> orders;
    std::set<std::pair<PlayerId, unsigned>> seen;
    RoundId id = 0;
    int score = 0, clears = 0;
    double elapsed = 0;
    RoundPhase phase = RoundPhase::Running;

    bool init(const MapDefinition& source, RoundId next) {
        map = source;
        if (!players.ResetPlayers(&map, 2) || !stations.Initialize(map)) return false;
        id = next;
        orders = {{1, kBasicBurger, 1, 30, 100, OrderStatus::Active},
                  {2, kBasicBurger, 2, 30, 100, OrderStatus::Active}};
        return true;
    }

    void frame(double seconds, MoveDir first = MoveDir::kNone, MoveDir second = MoveDir::kNone) {
        if (phase != RoundPhase::Running || seconds <= 0) return;
        const double dt = std::min(seconds, 60.0 - elapsed);
        elapsed += dt;
        PlayerCommand a, b;
        a.player = 1;
        b.player = 2;
        a.move = first;
        b.move = second;
        players.Update(static_cast<float>(dt), {a, b});
        stations.Update(static_cast<float>(dt), items);
        for (auto& order : orders) {
            if (order.status != OrderStatus::Active) continue;
            order.remainingSeconds = std::max(0.0, 30.0 - elapsed);
            if (order.remainingSeconds == 0) order.status = OrderStatus::Expired;
        }
        if (elapsed >= 60) phase = RoundPhase::Finished;
    }

    // 布置测试前置状态，使用 B 的真实物品和工位操作。
    ItemId put(StationId station, IngredientKind kind) {
        ItemId hand = items.CreateIngredient(kind);
        const ItemId original = hand;
        CHECK(stations.PlaceItem(station, items, hand).success && hand == kNoItem);
        return original;
    }

    void fillPlate(ItemId plate) {
        const auto bun = items.CreateIngredient(IngredientKind::Bun);
        const auto meat = items.CreateIngredient(IngredientKind::Patty);
        CHECK(items.CookIngredient(meat).success);
        CHECK(items.AddIngredientToPlate(plate, bun).success);
        CHECK(items.AddIngredientToPlate(plate, meat).success);
    }

    ActionResult take(PlayerId p) {
        CHECK(players.GetTarget(p).station == Counter);
        CHECK(players.CanInteractWith(p, Counter) == PlayerDenialReason::kNone);
        ItemId hand = players.GetHeldItem(p);
        auto result = stations.TakeItem(Counter, items, hand);
        if (result.success) CHECK(players.SetHeldItem(p, hand));
        return result;
    }

    // 局号随测试调度队列保存，PlayerCommand 本身没有局号。
    CommandOutcome submit(RoundId origin, const PlayerCommand& cmd) {
        CommandOutcome out;
        if (origin != id || phase != RoundPhase::Running || !cmd.interactPressed ||
            !cmd.sequence || !seen.emplace(cmd.player, cmd.sequence).second) return out;
        if (players.GetTarget(cmd.player).station != Bin ||
            players.CanInteractWith(cmd.player, Bin) != PlayerDenialReason::kNone) return out;
        const auto plate = players.GetHeldItem(cmd.player);
        DishInfo dish;
        if (!stations.CheckServingDish(Bin, items, plate, dish).success) return out;
        for (auto& order : orders) {
            if (order.status != OrderStatus::Active || order.recipeId != dish.recipeId) continue;
            ItemId held = plate;
            if (!ConsumeServedDish(items, held)) return out;
            CHECK(players.SetHeldItem(cmd.player, held));
            ++clears;
            order.status = OrderStatus::Delivered;
            out.action.success = out.completedOrder = true;
            out.completedOrderId = order.orderId;
            out.scoreDelta = order.points;
            score += out.scoreDelta;
            break;
        }
        return out;
    }

    bool result(RoundResult& out) const {
        if (phase != RoundPhase::Finished) return false;
        out = {id, 1, score, 200, score >= 200};
        return true;
    }
};

struct Fixture {
    std::unique_ptr<Round> active;
    bool start(const MapDefinition& map) {
        // 在堆上初始化候选局，避免移动后 PlayerManager 引用旧地图。
        auto next = std::make_unique<Round>();
        if (!next->init(map, active ? active->id + 1 : 1)) return false;
        active.swap(next);
        return true;
    }
    Fixture() { CHECK(start(testMap())); }
};

PlayerCommand press(unsigned sequence) {
    PlayerCommand cmd;
    cmd.player = 1;
    cmd.interactPressed = true;
    cmd.sequence = sequence;
    return cmd;
}

ItemId readyAtBin(Round& r) {
    const auto plate = r.items.CreatePlate();
    r.fillPlate(plate);
    CHECK(r.players.SetHeldItem(1, plate));
    r.frame(kTileSize / r.players.GetState(1)->moveSpeed, MoveDir::kRight);
    CHECK(r.players.GetTarget(1).station == Bin);
    return plate;
}

void contention(PlayerId first, PlayerId second) {
    Fixture f;
    auto& r = *f.active;
    const auto bun = r.put(Counter, IngredientKind::Bun);
    r.frame(0.125);
    CHECK(r.take(first).success);
    const auto denied = r.take(second);
    CHECK(!denied.success && denied.actionReason == ActionDenialReason::kStationEmpty);
    CHECK(r.players.GetHeldItem(first) == bun && r.players.GetHeldItem(second) == kNoItem);
    CHECK(r.stations.GetStation(Counter)->IsEmpty() && r.items.HasItem(bun));
}

void simultaneousMovement() {
    Fixture f;
    auto& r = *f.active;
    auto meat = r.put(Stove, IngredientKind::Patty);
    const float x = r.players.GetState(1)->position.x;
    const float y = r.players.GetState(2)->position.x;
    r.frame(0.125, MoveDir::kLeft, MoveDir::kRight);
    CHECK(r.players.GetState(1)->position.x < x && r.players.GetState(2)->position.x > y);
    for (int i = 1; i < 8; ++i) r.frame(0.125);
    CHECK(r.stations.GetStation(Stove)->elapsedTime == 1);
    CHECK(r.orders[0].remainingSeconds == 29);
    r.frame(3.875);
    CHECK(r.items.GetItem(meat)->heatState == HeatState::Unheated);
    r.frame(0.125);
    CHECK(r.items.GetItem(meat)->heatState == HeatState::Cooked);
}

void consecutiveOrders() {
    Fixture f;
    auto& r = *f.active;
    const auto firstPlate = readyAtBin(r);
    const auto first = r.submit(r.id, press(1));
    CHECK(first.completedOrder && first.completedOrderId == 1 && r.score == 100);
    CHECK(r.players.GetHeldItem(1) == kNoItem && !r.items.HasItem(firstPlate));
    // 换新盘装好第二份后才重放旧命令。
    const auto plate = readyAtBin(r);
    CHECK(plate != firstPlate);
    const auto ids = r.items.GetPlateContents(plate)->ingredients;
    CHECK(!r.submit(r.id, press(1)).completedOrder);
    CHECK(r.orders[1].status == OrderStatus::Active && r.clears == 1 && r.score == 100);
    CHECK(r.items.GetPlateContents(plate)->ingredients == ids);
    const auto second = r.submit(r.id, press(2));
    CHECK(second.completedOrder && second.completedOrderId == 2 && r.score == 200);
    CHECK(r.clears == 2 && r.players.GetHeldItem(1) == kNoItem);
    CHECK(!r.items.HasItem(plate) && !r.items.GetPlateContents(plate));
    for (auto id : ids) CHECK(!r.items.HasItem(id));
}

void pauseAndResume() {
    Fixture f;
    auto& r = *f.active;
    auto plate = readyAtBin(r);
    r.put(Stove, IngredientKind::Patty);
    r.frame(2);
    auto elapsed = r.elapsed;
    auto remaining = r.orders[0].remainingSeconds;
    auto x = r.players.GetState(1)->position.x;
    r.phase = RoundPhase::Paused;
    r.frame(5, MoveDir::kLeft, MoveDir::kRight);
    CHECK(!r.submit(r.id, press(1)).completedOrder);
    CHECK(r.elapsed == elapsed && r.orders[0].remainingSeconds == remaining);
    CHECK(r.stations.GetStation(Stove)->elapsedTime == 2 && r.score == 0);
    r.phase = RoundPhase::Running;
    r.frame(1);
    CHECK(r.players.GetState(1)->position.x == x && r.stations.GetStation(Stove)->elapsedTime == 3);
    CHECK(r.items.GetPlateContents(plate)->ingredients.size() == 2 && r.clears == 0);
    CHECK(r.submit(r.id, press(2)).completedOrder);
}

void restart() {
    Fixture f;
    const auto old = f.active->id;
    const auto plate = readyAtBin(*f.active);
    CHECK(f.active->submit(old, press(1)).completedOrder);
    auto meat = f.active->put(Stove, IngredientKind::Patty);
    CHECK(f.active->players.SetHeldItem(2, f.active->items.CreatePlate()));
    f.active->frame(2);
    auto invalid = testMap();
    invalid.stations.push_back(invalid.stations.front());
    CHECK(!f.start(invalid));
    CHECK(f.active->id == old && f.active->score == 100);
    CHECK(f.active->players.GetHeldItem(1) == kNoItem && f.active->stations.GetStation(Stove)->itemId == meat);
    CHECK(f.active->stations.GetStation(Stove)->elapsedTime == 2);
    CHECK(f.start(testMap()));
    auto& r = *f.active;
    CHECK(r.id != old && r.score == 0 && r.elapsed == 0 && r.orders[0].status == OrderStatus::Active);
    CHECK(r.players.GetHeldItem(1) == kNoItem && r.players.GetHeldItem(2) == kNoItem);
    CHECK(r.stations.GetStation(Stove)->IsEmpty() && !r.items.HasItem(meat) && !r.items.HasItem(plate));
    CHECK(readyAtBin(r) == plate);
    CHECK(!r.submit(old, press(2)).completedOrder && r.score == 0 && r.clears == 0);
    CHECK(r.submit(r.id, press(1)).completedOrder && r.score == 100);
}

void finish() {
    Fixture f;
    auto& r = *f.active;
    const auto plate = readyAtBin(r);
    RoundResult out;
    out.finalScore = -1;
    CHECK(!r.result(out) && out.finalScore == -1);
    r.frame(70);
    CHECK(r.phase == RoundPhase::Finished && r.elapsed == 60);
    CHECK(!r.submit(r.id, press(1)).completedOrder && r.seen.empty());
    CHECK(r.score == 0 && r.items.GetPlateContents(plate)->ingredients.size() == 2);
    CHECK(r.result(out) && out.roundId == r.id && out.finalScore == 0 && !out.reachedTarget);
}
}

int main() {
    contention(1, 2);
    contention(2, 1);
    std::puts("PASS contention in both orders");
    simultaneousMovement();
    std::puts("PASS one clock for two players");
    consecutiveOrders();
    std::puts("PASS replay blocked after refill");
    pauseAndResume();
    std::puts("PASS pause and resume");
    restart();
    std::puts("PASS invalid map, restart and stale command");
    finish();
    std::puts("PASS finish and result");
}
