#pragma once
// 厨房场景。createForSession 接正式对局，createWithMap 供单独调试地图和移动。
#include "cocos2d.h"

#include <functional>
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
    static KitchenScene* createForSession(GameSession& session, MapId mapId, FrameObserver observe);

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
    static KitchenScene* createScene(MapId mapId, GameSession* session, FrameObserver observe);

    cocos2d::Vec2 CellCenter(GridPos cell) const;
    void BuildGround();      // 画地板和墙
    void BuildStations();    // 画工位
    void RefreshItems(const GameSnapshot& state);
    void RefreshPlayers(const std::vector<PlayerState>& players);  // 用同一帧的位置和目标绘制角色及高亮框
    void RefreshHint();      // 更新左上角的提示文字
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

    cocos2d::Node* contentRoot_ = nullptr;        // 地图内容的容器（缩放用）
    cocos2d::DrawNode* groundNode_ = nullptr;     // 地板 + 墙
    cocos2d::DrawNode* stationNode_ = nullptr;    // 工位
    cocos2d::DrawNode* highlightNode_ = nullptr;  // 目标高亮
    cocos2d::Node* stationItems_ = nullptr;       // 工位上物品的贴图，由场景树持有
    cocos2d::DrawNode* itemsNode_ = nullptr;
    cocos2d::DrawNode* actorNode_ = nullptr;      // 角色
    cocos2d::Label* hintLabel_ = nullptr;         // 提示文字

    bool paused_ = false;
    std::uint32_t sequenceCounter_ = 0;  // 给每条命令编号（C 排序、去重用）
};

}  // namespace overcooked
