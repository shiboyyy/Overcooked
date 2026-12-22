// 5.10.4 第二批：验证出餐失败、切配中断和烧焦恢复。独立测试程序。
#include "OvercookedInterfaces.h"
#include "PlayerManager.h"
#include "StationManager.h"
#include <cstdio>
#include <cstdlib>

using namespace overcooked;
using Reason = ActionDenialReason;
using Kind = StationKind;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

namespace {
// 仅模拟一张零秒订单。错误码及计分是测试约定，不能替代 C 的实现验收。
class OrderDouble final : public OrderSystem {
    std::vector<OrderInfo> rows;
    double deadline = 0;
public:
    int calls = 0;
    void reset(const LevelConfig& level) override {
        const auto& first = level.schedule.at(0);
        deadline = first.lifetimeSeconds;
        rows = {{1, first.recipeId, 1, deadline, first.points, OrderStatus::Active}};
        calls = 0;
    }
    const std::vector<OrderInfo>& orders() const override { return rows; }
    void advanceTo(double t) override {
        auto& row = rows.front();
        if (row.status != OrderStatus::Active) return;
        row.remainingSeconds = deadline - t;
        if (t >= deadline) {
            row.remainingSeconds = 0;
            row.status = OrderStatus::Expired;
        }
    }
    CommandOutcome tryDeliver(const DishInfo& dish,
                              const std::function<bool()>& consume) override {
        ++calls;
        auto& row = rows.front();
        CommandOutcome out;
        if (row.status != OrderStatus::Active) out.action.actionReason = Reason::kOrderExpired;
        else if (row.recipeId != dish.recipeId) out.action.actionReason = Reason::kWrongOrder;
        else if (!consume || !consume()) out.action.actionReason = Reason::kConsumeFailed;
        else {
            row.status = OrderStatus::Delivered;
            out.completedOrder = out.action.success = true;
            out.completedOrderId = row.orderId;
            out.scoreDelta = row.points;
        }
        return out;
    }
};

// 仅供测试的小地图：每个工位的列号等于其编号，玩家沿下一行行走。
enum : StationId { Plate=1, Bun, Patty, Stove, Bin, Trash, Lettuce, Board };
struct Kitchen {
    MapDefinition map;
    PlayerManager player;
    StationManager stations;
    ItemManager items;
    OrderDouble orders;
    ItemId plate = kNoItem;
    double elapsed = 0;
    int clears = 0, score = 0;

    explicit Kitchen(RecipeId recipe = kBasicBurger) {
        map.cols = 10;
        map.rows = 4;
        map.tiles.assign(40, TileKind::kFloor);
        map.spawnPoints.emplace_back(1, 2);
        StationId id = 1;
        for (auto kind : {Kind::kPlateStation, Kind::kCrate, Kind::kCrate, Kind::kStove,
                          Kind::kServingBin, Kind::kTrash, Kind::kCrate, Kind::kCuttingBoard}) {
            map.stations.push_back({id, kind, GridPos(id, 1)});
            ++id;
        }
        CHECK(player.ResetPlayers(&map, 1));
        CHECK(stations.Initialize(map));
        CHECK(stations.SetCrateIngredient(Bun, IngredientKind::Bun).success);
        CHECK(stations.SetCrateIngredient(Patty, IngredientKind::Patty).success);
        CHECK(stations.SetCrateIngredient(Lettuce, IngredientKind::Lettuce).success);
        LevelConfig level;
        level.durationSeconds = 60;
        level.schedule = {{recipe, 0, 30, 100}};
        orders.reset(level);
    }

    void tick(float dt, MoveDir move = MoveDir::kNone) {
        PlayerCommand cmd;
        cmd.player = 1;
        cmd.move = move;
        player.Update(dt, {cmd});
        stations.Update(dt, items);
        elapsed += dt;
        orders.advanceTo(elapsed);
    }

    void visit(StationId id) {
        const int dx = id - player.GetState(1)->cell.col;
        for (int i = 0; i < std::abs(dx); ++i)
            tick(kTileSize / player.GetState(1)->moveSpeed, dx > 0 ? MoveDir::kRight : MoveDir::kLeft);
        CHECK(player.GetTarget(1).station == id);
        CHECK(player.CanInteractWith(1, id) == PlayerDenialReason::kNone);
    }

    ItemId hand() const { return player.GetHeldItem(1); }
    using Operation = ActionResult (StationManager::*)(StationId, ItemManager&, ItemId&);
    ItemId act(StationId id, Operation op, Reason expected = Reason::kNone) {
        visit(id);
        ItemId local = hand();
        auto result = (stations.*op)(id, items, local);
        CHECK(result.success == (expected == Reason::kNone));
        CHECK(result.actionReason == expected);
        if (result.success) CHECK(player.SetHeldItem(1, local));
        CHECK(local == hand());
        return local;
    }

    void prepareBun() {
        plate = act(Plate, &StationManager::SupplyPlate);
        act(Plate, &StationManager::PlaceItem);
        act(Bun, &StationManager::SupplyIngredient);
        act(Plate, &StationManager::AssembleDish);
    }

    ItemId heat(float seconds) {
        auto meat = act(Patty, &StationManager::SupplyIngredient);
        act(Stove, &StationManager::PlaceItem);
        tick(seconds);
        CHECK(act(Stove, &StationManager::TakeItem) == meat);
        return meat;
    }

    void finishBurger() {
        heat(5);
        act(Plate, &StationManager::AssembleDish);
        CHECK(act(Plate, &StationManager::TakeItem) == plate);
        visit(Bin);
    }

    CommandOutcome deliver(bool failClear = false) {
        visit(Bin);
        ItemId held = hand();
        DishInfo dish;
        CommandOutcome out;
        out.action = stations.CheckServingDish(Bin, items, held, dish);
        if (!out.action.success) return out;
        out = orders.tryDeliver(dish, [this, &held, failClear]() {
            ++clears;
            return !failClear && ConsumeServedDish(items, held);
        });
        if (out.completedOrder) CHECK(player.SetHeldItem(1, held));
        score += out.scoreDelta;
        return out;
    }

    void reject(Reason reason, int expectedCalls, int expectedClears) {
        CHECK(hand() == plate && items.GetPlateContents(plate));
        const auto before = items.GetPlateContents(plate)->ingredients;
        CHECK(!before.empty());
        const auto status = orders.orders().front().status;
        const auto out = deliver(reason == Reason::kConsumeFailed);
        CHECK(!out.action.success && out.action.actionReason == reason);
        CHECK(!out.completedOrder && out.scoreDelta == 0 && score == 0);
        CHECK(orders.calls == expectedCalls && clears == expectedClears);
        CHECK(orders.orders().front().status == status);
        CHECK(hand() == plate && items.GetPlateContents(plate));
        CHECK(items.GetPlateContents(plate)->ingredients == before);
        for (auto id : before) CHECK(items.HasItem(id) && items.IsIngredientInPlate(id));
    }

    void accept() {
        const auto before = items.GetPlateContents(plate)->ingredients;
        const int previous = clears;
        const auto out = deliver();
        CHECK(out.action.success && out.completedOrder && out.completedOrderId == 1);
        CHECK(score == 100 && clears == previous + 1);
        CHECK(orders.orders().front().status == OrderStatus::Delivered);
        CHECK(hand() == kNoItem && !items.HasItem(plate));
        CHECK(!items.GetPlateContents(plate));
        for (auto id : before) CHECK(!items.HasItem(id));
    }
};
}

int main() {
    {
        Kitchen k;
        k.prepareBun();
        k.act(Plate, &StationManager::TakeItem);
        k.reject(Reason::kDishIncomplete, 0, 0);
        std::puts("PASS incomplete dish blocked before order lookup");
    }
    {
        Kitchen k(kLettuceBurger);
        k.prepareBun();
        k.finishBurger();
        k.reject(Reason::kWrongOrder, 1, 0);
        std::puts("PASS wrong order preserves burger");
    }
    {
        Kitchen k;
        k.prepareBun();
        k.finishBurger();
        // 订单接口接收累计秒数，用 double 精确推进到截止时刻。
        k.orders.advanceTo(29.999);
        CHECK(k.orders.orders().front().status == OrderStatus::Active);
        k.orders.advanceTo(30.0);
        CHECK(k.orders.orders().front().status == OrderStatus::Expired);
        k.reject(Reason::kOrderExpired, 1, 0);
        std::puts("PASS deadline inclusive");
    }
    {
        Kitchen k;
        k.prepareBun();
        k.finishBurger();
        k.reject(Reason::kConsumeFailed, 1, 1);
        k.accept();
        CHECK(k.orders.calls == 2 && k.clears == 2);
        std::puts("PASS failed callback and retry on same plate");
    }
    {
        Kitchen k;
        auto leaf = k.act(Lettuce, &StationManager::SupplyIngredient);
        k.act(Board, &StationManager::PlaceItem);
        CHECK(k.stations.StartChopping(Board, k.items).success);
        k.tick(2);
        CHECK(k.act(Board, &StationManager::TakeItem) == leaf);
        CHECK(k.items.GetItem(leaf)->cutState == CutState::Raw);
        k.act(Board, &StationManager::PlaceItem);
        CHECK(k.stations.GetProgress(Board) == 0);
        CHECK(k.stations.StartChopping(Board, k.items).success);
        k.tick(2.875f);
        CHECK(k.items.GetItem(leaf)->cutState == CutState::Raw);
        k.tick(0.125f);
        CHECK(k.items.GetItem(leaf)->cutState == CutState::Chopped);
        CHECK(k.act(Board, &StationManager::TakeItem) == leaf);
        std::puts("PASS interrupted chopping requires full 3 seconds");
    }
    {
        Kitchen k;
        k.prepareBun();
        const auto burnt = k.heat(10);
        CHECK(k.items.GetItem(burnt)->heatState == HeatState::Burnt);
        const auto before = k.items.GetPlateContents(k.plate)->ingredients;
        CHECK(k.act(Plate, &StationManager::AssembleDish, Reason::kBurnt) == burnt);
        CHECK(k.items.GetPlateContents(k.plate)->ingredients == before);
        CHECK(k.act(Trash, &StationManager::DiscardItem) == kNoItem);
        CHECK(!k.items.HasItem(burnt));
        k.finishBurger();
        k.accept();
        std::puts("PASS burnt patty discarded and replacement delivered");
    }
}
