// 把一次交互分派给 B 的工位管理器。C 只衔接手持槽、订单与显示快照。
#include "Kitchen.h"
#include "GameSnapshot.h"
#include "OrderSystem.h"
#include "PlayerManager.h"
#include "Recipe.h"

#include <algorithm>
#include <cassert>
#include <limits>

namespace overcooked {

void Kitchen::advance(double seconds) {
    // 对局使用 double，B 使用 float。极长帧也要让已经上炉的食材进入终态。
    const double limit = std::numeric_limits<float>::max();
    stations_.Update(static_cast<float>(std::min(seconds, limit)), items_);
}

CommandOutcome Kitchen::interact(const PlayerState& player, PlayerManager& players, OrderSystem& orders) {
    const auto* station = stations_.GetStation(player.target.station);
    if (!station) {
        return CommandOutcome::denied(ActionDenialReason::kInvalidStation);
    }

    // 空手无法丢弃或出餐，手里已有物品时不能再取原料。
    if (player.IsHandEmpty() &&
        (station->kind == StationKind::kServingBin || station->kind == StationKind::kTrash)) {
        return CommandOutcome::denied(PlayerDenialReason::kHandEmpty);
    }
    if (!player.IsHandEmpty() && station->kind == StationKind::kCrate) {
        return CommandOutcome::denied(PlayerDenialReason::kHandFull);
    }

    // 拿放和出餐先更新局部编号，成功后统一写回 A 的手持槽。
    ItemId held = player.heldItem;
    CommandOutcome result;
    if (station->kind == StationKind::kServingBin) {
        result = deliver(station->id, held, orders);
    } else {
        result.action = transfer(*station, held);
    }
    if (result.action.success && held != player.heldItem) {
        // 同一帧内只在空手和持物间切换，玩家已由对局检查。
        const bool written = players.SetHeldItem(player.player, held);
        assert(written);
        (void)written;
    }
    return result;
}

ActionResult Kitchen::transfer(const StationState& station, ItemId& held) {
    const auto id = station.id;
    if (station.kind == StationKind::kCrate) {
        return stations_.SupplyIngredient(id, items_, held);
    }
    if (station.kind == StationKind::kTrash) {
        return stations_.DiscardItem(id, items_, held);
    }
    if (held == kNoItem) {
        if (station.kind == StationKind::kPlateStation && station.IsEmpty()) {
            return stations_.SupplyPlate(id, items_, held);
        }
        if (station.processState == StationProcessState::Processing) {
            ActionResult busy;
            busy.actionReason = ActionDenialReason::kProcessing;
            return busy;
        }
        return stations_.TakeItem(id, items_, held);
    }

    const auto* item = items_.GetItem(held);
    if (station.kind == StationKind::kPlateStation && item && item->kind == ItemKind::Ingredient) {
        return stations_.AssembleDish(id, items_, held);
    }

    // 放下未切蔬菜即启动计时。已切好的蔬菜不重复加工。
    const auto placed = stations_.PlaceItem(id, items_, held);
    if (placed.success && station.kind == StationKind::kCuttingBoard &&
        item && item->cutState == CutState::Raw) {
        const auto started = stations_.StartChopping(id, items_);
        if (!started.success) {
            stations_.TakeItem(id, items_, held);
            return started;
        }
    }
    return placed;
}

CommandOutcome Kitchen::deliver(StationId station, ItemId& plate, OrderSystem& orders) {
    // 烧焦的肉饼无法装盘，直接送到出餐口也应提示烧焦。
    const auto* item = items_.GetItem(plate);
    if (item && item->heatState == HeatState::Burnt) {
        return CommandOutcome::denied(ActionDenialReason::kBurnt);
    }
    DishInfo dish;
    CommandOutcome result;
    result.action = stations_.CheckServingDish(station, items_, plate, dish);
    if (!result.action.success) {
        return result;
    }
    // 回调同步执行。只有匹配到有效订单才消耗餐盘和食材。
    return orders.tryDeliver(dish, [this, &plate] { return ConsumeServedDish(items_, plate); });
}

void Kitchen::copyItem(ItemId id, GameSnapshot& state) const {
    const auto* item = items_.GetItem(id);
    if (!item) return;
    state.items.push_back(*item);
    const auto* plate = items_.GetPlateContents(id);
    if (!plate) return;
    state.plates.emplace_back(*plate);
    for (ItemId ingredient : plate->ingredients) {
        if (const auto* food = items_.GetItem(ingredient)) {
            state.items.push_back(*food);
        }
    }
}

void Kitchen::copyTo(GameSnapshot& state, const MapDefinition& map, double elapsed) const {
    for (const auto& player : state.players) {
        copyItem(player.heldItem, state);
    }
    // 沿用地图的工位顺序。用固定编号查物品，用局内秒数求餐车当前的格子。
    state.stations.reserve(map.stations.size());
    for (const auto& placement : map.stations) {
        const auto* station = stations_.GetStation(placement.id);
        if (!station) {
            continue;
        }
        state.stations.push_back({*station, stations_.GetProgress(station->id), placement.CellAt(elapsed)});
        copyItem(station->itemId, state);
    }
}

}  // namespace overcooked
