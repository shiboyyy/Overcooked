// 5.10.4 第一批：真实玩家与工位，单笔订单替身。测试程序独立编译。
#include "OvercookedInterfaces.h"
#include "PlayerManager.h"
#include "StationManager.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

using namespace overcooked;

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (false)

// 只实现本用例的零秒单，不代替 C 的多订单系统。
class SingleOrder final : public OrderSystem {
    std::vector<OrderInfo> list;
    double deadline = 0;
public:
    void reset(const LevelConfig& level) override {
        const auto& spawn = level.schedule.at(0);
        deadline = spawn.lifetimeSeconds;
        list = {{1, spawn.recipeId, 1, deadline, spawn.points, OrderStatus::Active}};
    }
    void advanceTo(double elapsed) override {
        auto& order = list.front();
        if (order.status != OrderStatus::Active) return;
        order.remainingSeconds = deadline - elapsed;
        if (elapsed >= deadline) order.status = OrderStatus::Expired;
    }
    const std::vector<OrderInfo>& orders() const override { return list; }
    CommandOutcome tryDeliver(const DishInfo& dish,
                              const std::function<bool()>& consume) override {
        auto& order = list.front();
        CommandOutcome out;
        if (order.status != OrderStatus::Active || !dish.completed || dish.burnt ||
            dish.recipeId != order.recipeId || !consume || !consume()) return out;
        order.status = OrderStatus::Delivered;
        out.action.success = out.completedOrder = true;
        out.completedOrderId = order.orderId;
        out.scoreDelta = order.points;
        return out;
    }
};

// 按地图头文件的实际字段选择测试布局，不给已配置的地图重复补箱。
template<class T, class = void>
struct HasSupply : std::false_type {};

template<class T>
struct HasSupply<T, std::void_t<decltype(T::providesIngredient)>> : std::true_type {};

template<class T>
IngredientKind crateKind(const T& station) {
    if constexpr (HasSupply<T>::value) {
        return station.providesIngredient;
    } else {
        switch (station.cell.col) {
            case 3: return IngredientKind::Bun;
            case 4: return IngredientKind::Lettuce;
            case 5: return IngredientKind::Tomato;
            case 7: return IngredientKind::Patty;
            default: return IngredientKind::None;
        }
    }
}

int main() {
    LevelConfig level;
    level.levelId = 1;
    level.mapId = 1;
    level.durationSeconds = 60;
    level.schedule = {{kBasicBurger, 0, 30, 100}};
    const auto* original = GetMapDefinition(level.mapId);
    CHECK(original);
    MapDefinition map = *original;
    using K = StationKind;
    using I = IngredientKind;
    using D = MoveDir;
    constexpr bool configured = HasSupply<StationPlacement>::value;
    if (!configured) {
        // 单箱旧地图仅在内存副本中补齐食材。
        for (int x : {4, 5, 7}) {
            CHECK(map.IsWalkable(x, 2));
            map.stations.push_back({100 + x, K::kCrate, GridPos(x, 2)});
        }
    }
    PlayerManager players;
    StationManager stations;
    ItemManager items;
    SingleOrder orders;
    CHECK(players.ResetPlayers(&map, 1));
    CHECK(stations.Initialize(map));
    orders.reset(level);
    int bun = -1, patty = -1, stove = -1, plate = -1, bin = -1;
    std::vector<I> types;
    for (const auto& s : map.stations) {
        const int x = s.cell.col;
        if (s.kind == K::kStove) stove = x;
        if (s.kind == K::kPlateStation) plate = x;
        if (s.kind == K::kServingBin) bin = x;
        if (s.kind != K::kCrate) continue;
        const auto kind = crateKind(s);
        CHECK(stations.SetCrateIngredient(s.id, kind).success);
        if (kind == I::Bun) bun = x;
        if (kind == I::Patty) patty = x;
        types.push_back(kind);
    }
    for (I required : {I::Bun, I::Lettuce, I::Tomato, I::Patty})
        CHECK(std::count(types.begin(), types.end(), required) == 1);
    CHECK(stove >= 0 && plate >= 0 && bin >= 0);
    double time = 0;
    auto step = [&](D dir, float seconds) {
        PlayerCommand cmd;
        cmd.player = 1;
        cmd.move = dir;
        players.Update(seconds, {cmd});
        stations.Update(seconds, items);
        time += seconds;
        orders.advanceTo(time);
    };
    // 地图 1 的第 3 行为横向通道。每次移动一格，朝工位走时碰撞停住。
    auto walk = [&](D dir, int count) {
        for (int i = 0; i < count; ++i)
            step(dir, kTileSize / players.GetState(1)->moveSpeed);
    };
    auto face = [&](int x, int row) {
        const int dx = x - players.GetState(1)->cell.col;
        walk(dx > 0 ? D::kRight : D::kLeft, std::abs(dx));
        const int dy = row - players.GetState(1)->cell.row;
        CHECK(dy != 0);
        walk(dy > 0 ? D::kDown : D::kUp, std::abs(dy));
        const auto* target = map.FindStationAt(GridPos(x, row));
        CHECK(target && players.GetTarget(1).station == target->id);
        CHECK(players.CanInteractWith(1, target->id) == PlayerDenialReason::kNone);
        return target->id;
    };
    auto act = [&](StationId id, auto operation) {
        CHECK(players.GetTarget(1).station == id);
        CHECK(players.CanInteractWith(1, id) == PlayerDenialReason::kNone);
        ItemId hand = players.GetHeldItem(1);
        CHECK((stations.*operation)(id, items, hand).success);
        CHECK(players.SetHeldItem(1, hand));
        CHECK(players.GetHeldItem(1) == hand);
        return hand;
    };
    if (configured) walk(D::kRight, 1);
    walk(D::kUp, configured ? 3 : 1);
    const int workRow = configured ? 4 : 2;
    const int binRow = configured ? 4 : 6;
    CHECK(players.GetState(1)->cell.row == 3);
    const auto counter = face(plate, workRow);
    const auto plateId = act(counter, &StationManager::SupplyPlate);
    CHECK(act(counter, &StationManager::PlaceItem) == kNoItem);
    const auto bread = act(face(bun, 2), &StationManager::SupplyIngredient);
    CHECK(act(face(plate, workRow), &StationManager::AssembleDish) == kNoItem);
    const auto meat = act(face(patty, 2), &StationManager::SupplyIngredient);
    const auto grill = face(stove, workRow);
    CHECK(act(grill, &StationManager::PlaceItem) == kNoItem);
    for (int i = 0; i < 40; ++i) step(D::kNone, 0.125f);
    CHECK(items.GetItem(meat) && items.GetItem(meat)->heatState == HeatState::Cooked);
    CHECK(act(grill, &StationManager::TakeItem) == meat);
    CHECK(act(face(plate, workRow), &StationManager::AssembleDish) == kNoItem);
    CHECK(act(counter, &StationManager::TakeItem) == plateId);
    DishInfo dish;
    CHECK(stations.CheckServingDish(face(bin, binRow), items, players.GetHeldItem(1), dish).success);
    CHECK(dish.completed && !dish.burnt && dish.recipeId == kBasicBurger);
    CHECK(items.GetPlateContents(plateId) && items.GetPlateContents(plateId)->ingredients.size() == 2);
    int clears = 0, score = 0;
    ItemId held = players.GetHeldItem(1);
    auto result = orders.tryDeliver(dish, [&items, &held, &clears]() {
        ++clears;
        return ConsumeServedDish(items, held);
    });
    CHECK(result.action.success && result.completedOrder && result.completedOrderId == 1);
    score += result.scoreDelta;
    CHECK(time < 30 && score == 100 && clears == 1);
    CHECK(orders.orders().front().status == OrderStatus::Delivered);
    CHECK(players.SetHeldItem(1, held));
    CHECK(players.GetHeldItem(1) == kNoItem && !items.HasItem(plateId));
    CHECK(!items.GetPlateContents(plateId));
    CHECK(!items.HasItem(bread) && !items.HasItem(meat));
    std::printf("PASS time=%.3f score=%d clears=%d hand=%d\n", time, score, clears, held);
}
