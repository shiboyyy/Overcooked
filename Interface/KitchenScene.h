#pragma once
// =============================================================================
// KitchenScene.h  —— 厨房场景（厨房这个画面本身）
// 负责人：A
//
// 【谁创建它】
//   C 从主菜单点"开始游戏"之后调用 KitchenScene::createWithMap(地图编号)。
//   场景自己负责：把地图画出来、把角色画出来、收键盘、每帧更新。
//
// 【C 会用到这几个入口】
//   createWithMap(mapId)        建场景
//   attachHud(node)             把订单栏 / 暂停菜单挂进来（A 给 C 留的位置）
//   SetPaused(true/false)       暂停时停止接受输入（订单和加热计时由 C 自己管）
//   GetPlayers()                读玩家状态（C 拼 GameSnapshot 用）
//
// 【画面暂时用色块】
//   作业要求有图形界面，但美术素材还没定。
//   现在用彩色方块代替：地板灰、墙深灰、每种工位不同颜色、角色是蓝色圆。
//   等素材到了，只要改 BuildGround/BuildStations 里画图的地方，别处不用动。
// =============================================================================

#include "cocos2d.h"

#include "Ids.h"
#include "InputMapper.h"
#include "MapDefinition.h"
#include "PlayerManager.h"

namespace overcooked {

class KitchenScene : public cocos2d::Scene {
public:
    // 建场景的唯一入口。地图编号不存在时返回 nullptr，调用方要判空。
    static KitchenScene* createWithMap(MapId mapId);

    // 生命周期（Cocos 的固定写法，由基类调用）
    bool init() override;
    void onExit() override;

    // ---------------------------------------------------------------------
    // 给 C 用的入口
    // ---------------------------------------------------------------------

    // 把订单栏、暂停菜单等界面挂进厨房。
    // A 已经建好一个空容器节点，C 把节点加进去就会跟着场景一起移动、显示。
    void attachHud(cocos2d::Node* hudNode);

    // 暂停 / 继续。
    // 暂停时：停止接受键盘输入、不再推进角色、清空按键状态（防止松手事件丢失）。
    // 注意：订单计时和加工计时不由 A 管，C 要用同一份时间统一冻结。
    void SetPaused(bool paused);
    bool IsPaused() const { return paused_; }

    // 读玩家状态（只读）。C 用它拼 GameSnapshot，B 用它查手上拿着什么。
    const PlayerManager& GetPlayers() const { return players_; }

    MapId GetMapId() const { return mapId_; }
    const MapDefinition* GetMap() const { return map_; }

    // 每帧更新（Cocos 通过 scheduleUpdate 自动调）
    void update(float deltaSeconds) override;

private:
    KitchenScene() = default;

    bool LoadMap(MapId mapId);
    void BuildGround();      // 画地板和墙
    void BuildStations();    // 画工位
    void RefreshActors();    // 画角色
    void RefreshHighlight(); // 画"当前能操作"的高亮框
    void RefreshHint();      // 更新左上角的提示文字
    void FitToScreen();      // 把整张地图缩放到窗口大小
    void InstallKeyboard();
    void SubmitInteract();

    void onKeyPressed(cocos2d::EventKeyboard::KeyCode code);
    void onKeyReleased(cocos2d::EventKeyboard::KeyCode code);

    MapId mapId_ = kNoMap;
    const MapDefinition* map_ = nullptr;

    PlayerManager players_;
    InputMapper input_;

    cocos2d::Node* contentRoot_ = nullptr;        // 地图内容的容器（缩放用）
    cocos2d::DrawNode* groundNode_ = nullptr;     // 地板 + 墙
    cocos2d::DrawNode* stationNode_ = nullptr;    // 工位
    cocos2d::DrawNode* highlightNode_ = nullptr;  // 目标高亮
    cocos2d::DrawNode* actorNode_ = nullptr;      // 角色
    cocos2d::Node* hudRoot_ = nullptr;            // 留给 C 挂界面
    cocos2d::Label* hintLabel_ = nullptr;         // 提示文字

    cocos2d::EventListenerKeyboard* keyboardListener_ = nullptr;
    bool paused_ = false;
    std::uint32_t sequenceCounter_ = 0;  // 给每条命令编号（C 排序、去重用）
};

}  // namespace overcooked
