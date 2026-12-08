#pragma once
// =============================================================================
// PlayerTypes.h  —— 玩家的"输入"和"状态"
// 负责人：A
//
// 这个文件解决两件事，一定要分清楚，混了就必出 bug：
//
//   ① PlayerCommand —— "玩家想干什么"
//        这是"命令"，是玩家按键产生的。属于输入。
//        它会被交给 C 的对局入口（GameSession）排队处理。
//
//   ② PlayerState   —— "玩家现在是什么样"
//        这是"状态"，是 A 算出来的结果。
//        C 只读它来画界面、做联机同步，不许直接改里面的字段。
//
// 【为什么要分成两个】
//   因为两个人同时抢同一个番茄时，必须由 C 统一排序：
//   1 号玩家的命令先处理，抢到了；2 号玩家的命令后处理，失败。
//   如果两边各自直接改状态，就会出现"两个人都以为抢到了"，
//   于是手里和台面上各有一个番茄。
//
// 【移动和交互的差别 —— 这条最容易写错】
//   移动 = 持续输入。按住方向键，每一帧都会产生一条"想往左走"的命令。
//   交互 = 单次动作。按一下交互键，只有那一帧带 interactPressed = true。
//   千万不要让"按住不放"产生连续拾取/连续出餐，否则一秒钟能捡十件东西。
// =============================================================================

#include <cstdint>

#include "cocos2d.h"

#include "Ids.h"
#include "MapDefinition.h"

namespace overcooked {

// -----------------------------------------------------------------------------
// 一、移动方向
//     8 个方向 + "不动"。
//     斜向要做归一化：斜着走的速度不能比直着走快，
//     也就是把 X/Y 分量各乘 0.7071（= 1/√2）。这一步在 KitchenScene 里做。
// -----------------------------------------------------------------------------
enum class MoveDir : std::int32_t {
    kNone = 0,
    kUp,
    kDown,
    kLeft,
    kRight,
    kUpLeft,
    kUpRight,
    kDownLeft,
    kDownRight,
};

// 把移动方向拆成 X / Y 上的分量（取值 -1、0、+1），方便算速度。
// 例：kUpLeft -> dx = -1, dy = +1
inline void MoveDirToAxis(MoveDir dir, int* outX, int* outY) {
    int dx = 0;
    int dy = 0;
    switch (dir) {
        case MoveDir::kUp:        dy = 1;  break;
        case MoveDir::kDown:      dy = -1; break;
        case MoveDir::kLeft:      dx = -1; break;
        case MoveDir::kRight:     dx = 1;  break;
        case MoveDir::kUpLeft:    dx = -1; dy = 1;  break;
        case MoveDir::kUpRight:   dx = 1;  dy = 1;  break;
        case MoveDir::kDownLeft:  dx = -1; dy = -1; break;
        case MoveDir::kDownRight: dx = 1;  dy = -1; break;
        case MoveDir::kNone:      break;
    }
    // dy 这里用 +1 表示"往上"，换算成像素时还要配合 cocos 的 Y 轴朝上。
    if (outX) { *outX = dx; }
    if (outY) { *outY = dy; }
}

// -----------------------------------------------------------------------------
// 二、玩家命令（输入）
//     这是"我要干什么"，还没生效。C 拿到它之后决定处理顺序。
// -----------------------------------------------------------------------------
struct PlayerCommand {
    PlayerId player = kNoPlayer;  // 谁在操作（双人时区分用）

    MoveDir move = MoveDir::kNone;    // 持续输入：这一帧想往哪走
    bool interactPressed = false;     // 单次动作：这一帧有没有按交互键

    // 序号：C 用它排序、去重。
    // 联机时同一个动作可能重复到达，靠这个序号识别"这条我已经处理过了"。
    std::uint32_t sequence = 0;

    // 这条命令是不是什么都没干（可以用来跳过空命令）
    bool IsEmpty() const {
        return move == MoveDir::kNone && !interactPressed;
    }
};

// -----------------------------------------------------------------------------
// 三、交互目标
//     "我现在正面盯着哪一个工位"。由 A 每帧算好，B 和 C 只读。
// -----------------------------------------------------------------------------
struct InteractionTarget {
    StationId station = kNoStation;  // kNoStation = 面前没有工位
    GridPos cell;                    // 目标工位在哪一格（画高亮框要用）
    bool inRange = false;            // 够不够得着（太远就是 false）

    bool HasTarget() const {
        return station != kNoStation;
    }
};

// -----------------------------------------------------------------------------
// 四、玩家状态
//     A 负责写，B 和 C 只读。
//
//     【"一次只能拿一件"是怎么保证的】
//       heldItem 只有一个值，装了一件就没地方装第二件。
//       这不是靠代码去"检查"，是数据结构本身就装不下两件，
//       所以永远不可能出现拿两件的情况。
// -----------------------------------------------------------------------------
struct PlayerState {
    PlayerId player = kNoPlayer;  // 玩家编号

    // 位置用连续像素坐标，这样移动才平滑（不是一格一格跳）
    cocos2d::Vec2 position;

    // 当前站在哪一格。由 position 换算出来，方便 B 和 C 直接用，
    // 不用自己去算（换算规则见 MapDefinition.h 开头）。
    GridPos cell;

    Facing facing = Facing::kDown;  // 面朝哪边（决定"正面那一格"是哪个）

    ItemId heldItem = kNoItem;      // 手里拿着什么；kNoItem 就是空手

    float moveSpeed = 220.0f;       // 移动速度，单位：像素/秒

    // 当前盯着的工位，每帧由 KitchenScene 重新算
    InteractionTarget target;

    // 手里是不是空的
    bool IsHandEmpty() const {
        return heldItem == kNoItem;
    }
};

// -----------------------------------------------------------------------------
// 【下一步会在这里加什么】
//
//   本文件只放"数据"。真正操作这些数据的接口会放在 KitchenScene / Actor 里：
//
//   1. 手持槽的读写入口（B 拿放物品时要改，C 出餐时要读）
//         ItemId GetHeldItem(PlayerId) const;
//         void   SetHeldItem(PlayerId, ItemId);      // 只能被"操作成功的那个时刻"调用
//
//   2. 能不能操作指定工位的检查（给 B 和 C 用）
//         bool CanInteractWith(PlayerId, StationId) const;
//
//   3. 按出生点重置玩家、清空手持和残留输入（C 开局/重开时调用）
//         void ResetPlayers(const MapDefinition& map);
//
//   这三个接口写完，A 的第一轮就齐了：角色能走、能高亮目标、能交出一条动作。
// -----------------------------------------------------------------------------

}  // namespace overcooked
