// 声明 GameSession，供游戏线程顺序处理开局、操作、计时与结算。

#pragma once

#include "Ids.h"
#include <memory>

namespace overcooked {

class PlayerManager;
struct PlayerCommand;  // A 在 PlayerTypes.h 定义玩家指令。
struct LevelConfig;
struct CommandOutcome;
struct GameSnapshot;
struct RoundResult;

class GameSession {
public:
    virtual ~GameSession() = default;

    // 校验配置，协调 A 初始化地图和角色、B 初始化工位和物品。
    // 成功时分数归零，生成第 0 秒的订单。失败时保留原对局。
    virtual bool startLevel(const LevelConfig& level) = 0;

    // 每帧先计时再交互。运行中统一推进移动、加工和订单，最多到关卡结束。
    // 忽略非正或非有限的帧时长。
    virtual void advance(double deltaSeconds) = 0;

    // 每帧先设置移动，再调用 advance。传入空指令停步，忽略不存在的玩家号。
    virtual void setMovement(const PlayerCommand& command) = 0;
    // 借用本局的玩家管理器，重开或离开关卡后需重新获取。
    virtual const PlayerManager& playerManager() const = 0;

    // A 每次交互提交一条指令，C 按提交顺序处理。拿放时一起更新手持槽和工位。
    // 出餐顺序：A 查距离和持盘 → B 判菜 → C 匹配订单 → B 消耗菜品和餐盘 → C 清空手持槽并加分。
    // 暂停或结束时拒绝操作。交付失败时餐盘、订单和分数保持原样。
    virtual CommandOutcome submit(const PlayerCommand& command) = 0;

    // 暂停时清空待处理动作和持续移动输入，继续时从原进度恢复。
    virtual void pause() = 0;
    virtual void resume() = 0;

    // 用原配置重开并换局号。无当前局或初始化失败时返回 false，保留原状态。
    virtual bool restartLevel() = 0;

    virtual void leaveLevel() = 0;  // 清理本局和输入，返回 Idle。

    // A 用返回的副本画厨房，C 用同一份数据刷新订单栏。修改副本不会改变对局。
    virtual GameSnapshot snapshot() const = 0;

    // 仅在 Finished 时写入结果并返回 true，否则保留 out。
    virtual bool tryGetResult(RoundResult& out) const = 0;

    // 联机客户端用：取出主机最近一次回传的操作结果。本地对局没有，返回 false。
    virtual bool takePendingOutcome(CommandOutcome& out) { (void)out; return false; }
};

std::unique_ptr<GameSession> CreateGameSession();

}  // namespace overcooked
