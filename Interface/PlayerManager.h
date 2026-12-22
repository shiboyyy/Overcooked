#pragma once
// =============================================================================
// PlayerManager.h  —— 玩家管理员
// 负责人：A
//
// 【这个类管什么】
//   它是 A 模块唯一能"改角色状态"的地方。别的模块（B、C）只能读，不能改。
//   作业里 A 的三条验收点全落在这里：
//     · 角色能在两张地图移动、撞墙走不过去
//     · 一次只能拿一件物品（手持槽）
//     · 对工位发起交互前，能查"够不够得着、手空还是手满"
//
// 【为什么要做成一个类，而不是几个全局函数】
//   因为"所有玩家"的状态要放在一起统一管理：重置、更新、查询都要遍历它们。
//   类会自己保存这张地图和玩家列表，调用方不需要每次把一堆数据传进来。
//   这就是封装：数据私有，只通过方法访问。
//
// 【坐标与格子】
//   position 是连续像素坐标（移动才平滑），cell 是它落在哪一格。
//   每次移动后都会同步更新 cell，所以 B 和 C 读 cell 就是准的。
// =============================================================================

#include <cstddef>
#include <vector>

#include "Ids.h"
#include "MapDefinition.h"
#include "PlayerTypes.h"

namespace overcooked {

class PlayerManager {
public:
    PlayerManager() = default;

    // ---------------------------------------------------------------------------
    // 一、开局 / 重开（C 在开局、重开、退出时调用）
    // ---------------------------------------------------------------------------

    // 按地图的出生点重置所有玩家：位置、朝向、手持槽、交互目标全部复位。
    // map 传 nullptr 或者地图没有出生点，返回 false，状态保持不变。
    // playerCount 基础版传 1；选做同屏双人传 2。
    bool ResetPlayers(const MapDefinition* map, int playerCount = 1);

    // 只清空手持槽和交互目标，不动位置（比如交给 C 用在"清盘"之后）。
    void ClearAllHeldItems();

    // ---------------------------------------------------------------------------
    // 二、每帧更新（A 的 KitchenScene 每帧调用一次）
    // ---------------------------------------------------------------------------

    // 处理一帧：对每条命令执行移动，然后重算所有人的交互目标。
    // dtSeconds 是这一帧的秒数；暂停时调用方不要调用本函数。
    // （对局暂停由 C 统一管，A 这边只要"不被调用"就等于冻住了。）
    void Update(float dtSeconds, const std::vector<PlayerCommand>& commands);

    // 只更新一个人的移动（Update 内部用的就是它，联机时也可能单独用）
    void UpdateOne(float dtSeconds, const PlayerCommand& command);

    // ---------------------------------------------------------------------------
    // 三、读取状态（B、C 只读；C 用它拼 GameSnapshot）
    // ---------------------------------------------------------------------------

    const PlayerState* GetState(PlayerId player) const;
    const std::vector<PlayerState>& Players() const { return players_; }
    std::size_t PlayerCount() const { return players_.size(); }

    ItemId GetHeldItem(PlayerId player) const;
    InteractionTarget GetTarget(PlayerId player) const;

    const MapDefinition* GetMap() const { return map_; }

    // 当前这局已经进行了多少秒。会移动的工位（动态工位）按这个时间算位置。
    // C 的 GameSession 每帧推进前调用；不调用就按第 0 秒算。
    void SetElapsedSeconds(double seconds) { elapsedSeconds_ = seconds; }
    double GetElapsedSeconds() const { return elapsedSeconds_; }

    // ---------------------------------------------------------------------------
    // 四、手持槽的写入口（B 拿放成功、C 出餐成功时调用）
    //
    //    规则：手里已经有东西时，不能再放第二件 —— 返回 false，状态不变。
    //    传 kNoItem 表示"清空手"（B 清盘、C 交付成功后会把盘子收走或清空）。
    // ---------------------------------------------------------------------------
    bool SetHeldItem(PlayerId player, ItemId item);

    // ---------------------------------------------------------------------------
    // 五、交互资格（B 处理拿放前、C 出餐前调用）
    // ---------------------------------------------------------------------------

    // 玩家离这个工位是不是只有一格（上下左右）
    bool IsInRange(PlayerId player, StationId station) const;

    // 完整判断：返回"能不能操作"和"不能操作的原因"。
    // 能操作返回 PlayerDenialReason::kNone。
    // 注意：这里只判断角色侧（距离/手空手满）。物品是否适合加工由 B 判断。
    PlayerDenialReason CanInteractWith(PlayerId player, StationId station) const;

    // 按工位编号找它占的格子（画高亮框 / 判断距离用）
    GridPos StationCell(StationId station) const;

private:
    PlayerState* FindState(PlayerId player);
    const PlayerState* FindState(PlayerId player) const;

    // 移动一个人（内部做碰撞检查）
    void MoveOne(PlayerState& state, MoveDir dir, float dtSeconds);

    // 重新算"面前是哪个工位"
    void RefreshTarget(PlayerState& state);

    // 这一格现在能不能走：地图内 + 地板 + 当前没有工位（动态工位按当前时间算）
    bool IsCellWalkable(int col, int row) const;

    const MapDefinition* map_ = nullptr;
    double elapsedSeconds_ = 0.0;  // 本局已经过的秒数，用来算动态工位的位置
    std::vector<PlayerState> players_;
};

}  // namespace overcooked
