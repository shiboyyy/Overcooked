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

// 炉灶煎熟后，B 的进度改为从熟到焦的比例。保留加工阶段以区分两段。
struct StationView {
    StationState state;
    float progress;
    GridPos cell;  // 这一刻工位在哪一格（会移动的工位每帧可能不同）
};

struct PlateView {
    ItemId plateId{};  // 与角色手持或工位占用的物品编号对应，用它查这只盘的内容。
    PlateContents contents;

    PlateView() = default;
    explicit PlateView(const PlateContents& plate) : plateId(plate.plateId), contents(plate) {}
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
    int comboCount = 0;  // 当前连击数（0 或 1 表示没有连击）
    std::vector<PlayerState> players;
    std::vector<StationView> stations;
    std::vector<ItemState> items;
    std::vector<PlateView> plates;
    std::vector<OrderInfo> orders;  // 订单栏显示 Active 项。

    // 查询结果借用当前快照，不能存到下一帧。
    const ItemState* findItem(ItemId id) const {
        for (const auto& item : items) {
            if (item.id == id) {
                return &item;
            }
        }
        return nullptr;
    }
};

struct RoundResult {
    RoundId roundId{};
    LevelId levelId{};
    int finalScore = 0;
    int targetScore = 0;
    bool reachedTarget = false;  // finalScore >= targetScore。
};

}  // namespace overcooked
