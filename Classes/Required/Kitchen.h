// C 的交互入口。A 管角色手持槽，B 管工位、食材和餐盘，对局负责计分。
#pragma once

#include "StationManager.h"
#include "OrderTypes.h"

namespace overcooked {

class PlayerManager;
class OrderSystem;
struct GameSnapshot;

class Kitchen {
public:
    bool initialize(const MapDefinition& map) { return stations_.Initialize(map); }
    void advance(double seconds);
    CommandOutcome interact(const PlayerState& player, PlayerManager& players, OrderSystem& orders);
    // 先由对局写入玩家，再按同一时刻补齐每个工位的位置和物品。
    void copyTo(GameSnapshot& state, const MapDefinition& map, double elapsed) const;

private:
    ActionResult transfer(const StationState& station, ItemId& held);
    CommandOutcome deliver(StationId station, ItemId& plate, OrderSystem& orders);
    void copyItem(ItemId id, GameSnapshot& state) const;

    StationManager stations_;
    ItemManager items_;
};

}  // namespace overcooked
