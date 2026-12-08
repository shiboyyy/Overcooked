// 定义对局阶段 RoundPhase、餐盘视图 PlateView、快照 GameSnapshot 和结算 RoundResult。

#pragma once

#include "Ids.h"  // A 提供 ItemId、RoundId、LevelId、MapId。
#include "OrderTypes.h"
#include "PlayerTypes.h"  // A 提供 PlayerState。
#include "Station.h"  // B 提供 StationState。
#include "ItemTypes.h"  // B 提供 ItemState、PlateContents。
#include <vector>

namespace overcooked {

enum class RoundPhase { Idle, Running, Paused, Finished };

struct PlateView {
    ItemId plateId{};  // 与角色手持或工位占用的物品编号对应，用它查这只盘的内容。
    PlateContents contents;
};

// 更新或结算完成后生成值副本。Idle 时集合为空，关卡和对局编号无效。
struct GameSnapshot {
    RoundPhase phase = RoundPhase::Idle;
    RoundId roundId{};
    LevelId levelId{};
    MapId mapId{};
    double remainingSeconds = 0.0;
    int score = 0;
    int targetScore = 0;
    std::vector<PlayerState> players;
    std::vector<StationState> stations;
    std::vector<ItemState> items;
    std::vector<PlateView> plates;
    std::vector<OrderInfo> orders;  // 订单栏显示 Active 项。
};

struct RoundResult {
    RoundId roundId{};
    LevelId levelId{};
    int finalScore = 0;
    int targetScore = 0;
    bool reachedTarget = false;  // finalScore >= targetScore。
};

}  // namespace overcooked
