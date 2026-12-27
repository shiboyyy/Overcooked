#pragma once
// 厨房场景。createForSession 接正式对局，createWithMap 供单独调试地图和移动。
#include "cocos2d.h"

#include <functional>
#include <string>
#include <vector>

#include "Ids.h"
#include "InputMapper.h"
#include "MapDefinition.h"
#include "PlayerManager.h"

namespace overcooked {

class GameSession;
struct GameSnapshot;
struct CommandOutcome;

class KitchenScene : public cocos2d::Scene {
public:
    // 预览地图。地图编号不存在时返回 nullptr，调用方要判空。
    static KitchenScene* createWithMap(MapId mapId);
    using FrameObserver = std::function<void(float, const GameSnapshot&, const CommandOutcome*)>;

    // localPlayerMask：这台电脑控制哪些玩家（按位）。
    //   0x1 = 只控 1 号（联机主机），0x2 = 只控 2 号（联机客户端），
    //   0x3 = 两个都控（单人/同屏双人）。
    static KitchenScene* createForSession(GameSession& session, MapId mapId, FrameObserver observe,
                                          unsigned int localPlayerMask = 0x3);

    // 生命周期（Cocos 的固定写法，由基类调用）
    bool init() override;
    void onExit() override;

    // ---------------------------------------------------------------------
    // 给 C 用的入口
    // ---------------------------------------------------------------------

    // 把订单栏、暂停菜单等界面挂进厨房。
    void attachHud(cocos2d::Node* hudNode);

    // 暂停 / 继续。
    // 暂停时：停止接受键盘输入、不再推进角色、清空按键状态（防止松手事件丢失）。
    // 注意：订单计时和加工计时不由 A 管，C 要用同一份时间统一冻结。
    void SetPaused(bool paused);
    bool IsPaused() const { return paused_; }

    // 读玩家状态（只读）。C 用它拼 GameSnapshot，B 用它查手上拿着什么。
    const PlayerManager& GetPlayers() const;

    MapId GetMapId() const { return mapId_; }
    const MapDefinition* GetMap() const { return map_; }

    // 每帧更新（Cocos 通过 scheduleUpdate 自动调）
    void update(float deltaSeconds) override;

private:
    KitchenScene() = default;
    static KitchenScene* createScene(MapId mapId, GameSession* session, FrameObserver observe,
                                     unsigned int localPlayerMask);

    cocos2d::Vec2 CellCenter(GridPos cell) const;
    void BuildGround();      // 铺地板和墙
    void BuildStations();    // 预览模式：摆一次工位
    void RefreshStations(const GameSnapshot& state);  // 正式对局：按快照刷新工位（含会移动的工位）
    void RefreshItems(const GameSnapshot& state);     // 物品图标与加工进度条

    // 用同一帧的位置、朝向和目标刷新角色、手持物与高亮框。
    // state 为空（预览模式）时只画角色本身。
    void RefreshPlayers(const std::vector<PlayerState>& players, const GameSnapshot* state = nullptr);

    void AnimateAction(PlayerId player, bool success);  // 交互成功：厨师弹一下；失败：左右晃一下
    void SpawnScorePop(const CommandOutcome& outcome, const GameSnapshot& state);  // 出餐得分飘字

    void RefreshHint();      // 更新左上角的提示文字（预览模式）
    void FitToScreen();      // 把整张地图缩放到窗口大小
    void InstallKeyboard();

    void onKeyPressed(cocos2d::EventKeyboard::KeyCode code);
    void onKeyReleased(cocos2d::EventKeyboard::KeyCode code);

    MapId mapId_ = kNoMap;
    const MapDefinition* map_ = nullptr;

    PlayerManager players_;
    GameSession* session_ = nullptr;
    FrameObserver observe_;
    InputMapper input_;
    unsigned int localPlayerMask_ = 0x3;  // 这台电脑控制哪些玩家

    cocos2d::Node* contentRoot_ = nullptr;        // 地图内容的容器（缩放用）
    cocos2d::Node* groundNode_ = nullptr;         // 地板 + 墙（贴图）
    cocos2d::Node* stationNode_ = nullptr;        // 工位底座和名字
    cocos2d::Node* stationIcons_ = nullptr;       // 工位图标（贴图），由场景树持有
    cocos2d::Node* stationItems_ = nullptr;       // 工位上的物品、加工进度条
    cocos2d::Node* highlightNode_ = nullptr;      // 角色面前的目标高亮
    cocos2d::Node* actorNode_ = nullptr;          // 角色（厨师、名牌、手持物）
    cocos2d::Node* floatTextNode_ = nullptr;      // 出餐得分飘字
    cocos2d::Label* hintLabel_ = nullptr;         // 预览模式的提示文字

    std::string stationSignature_;  // 工位布局签名：动态工位换格后才重画
    bool paused_ = false;
    float animationTime_ = 0.0f;   // 累计时间，用来做高亮框的呼吸动画
    std::uint32_t sequenceCounter_ = 0;  // 给每条命令编号（C 排序、去重用）
};

}  // namespace overcooked
