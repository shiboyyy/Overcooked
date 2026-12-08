// =============================================================================
// KitchenScene.cpp  —— 厨房场景的实现
// 负责人：A
//
// 职责：
//   1. 按地图编号把地图画出来
//   2. 每帧收键盘 -> 生成命令 -> 交给 PlayerManager 更新 -> 刷新画面
//   3. 高亮"现在能操作"的工位
//
// 说明：画面暂时全部用色块（DrawNode 画矩形/圆），不依赖任何图片素材。
//       等美术素材到了，只改 BuildGround / BuildStations / RefreshActors 即可。
// =============================================================================

#include "KitchenScene.h"

#include <string>

namespace overcooked {
namespace {

// 每种工位用什么颜色画（R, G, B）
cocos2d::Color4F StationColor(StationKind kind) {
    switch (kind) {
        case StationKind::kCrate:        return cocos2d::Color4F(0.95f, 0.75f, 0.30f, 1.0f);  // 橙黄：取料
        case StationKind::kCuttingBoard: return cocos2d::Color4F(0.75f, 0.55f, 0.35f, 1.0f);  // 木色：砧板
        case StationKind::kStove:        return cocos2d::Color4F(0.85f, 0.30f, 0.25f, 1.0f);  // 红：炉灶
        case StationKind::kPlateStation: return cocos2d::Color4F(0.90f, 0.90f, 0.95f, 1.0f);  // 白：装盘台
        case StationKind::kServingBin:   return cocos2d::Color4F(0.30f, 0.75f, 0.45f, 1.0f);  // 绿：出餐口
        case StationKind::kTrash:        return cocos2d::Color4F(0.40f, 0.40f, 0.45f, 1.0f);  // 灰：垃圾桶
        case StationKind::kNone:         break;
    }
    return cocos2d::Color4F(1.0f, 0.0f, 1.0f, 1.0f);  // 洋红 = 没定义，一眼能看出错
}

const cocos2d::Color4F kFloorColor(0.62f, 0.62f, 0.60f, 1.0f);
const cocos2d::Color4F kWallColor(0.18f, 0.18f, 0.22f, 1.0f);
const cocos2d::Color4F kActorColor(0.20f, 0.50f, 0.95f, 1.0f);
const cocos2d::Color4F kHighlightColor(1.0f, 1.0f, 0.20f, 1.0f);

const float kActorRadius = 20.0f;

}  // namespace

// -----------------------------------------------------------------------------
// 一、创建与初始化
// -----------------------------------------------------------------------------
KitchenScene* KitchenScene::createWithMap(MapId mapId) {
    KitchenScene* scene = new (std::nothrow) KitchenScene();
    if (scene == nullptr) {
        return nullptr;
    }
    // 先把地图编号记下来，再走 Cocos 的 init 流程
    scene->mapId_ = mapId;
    if (scene->init()) {
        scene->autorelease();  // 交给 Cocos 的内存管理，不需要手动 delete
        return scene;
    }
    CC_SAFE_DELETE(scene);
    return nullptr;
}

bool KitchenScene::init() {
    if (!Scene::init()) {
        return false;
    }

    if (!LoadMap(mapId_)) {
        CCLOG("KitchenScene: 地图 %d 不存在，场景创建失败", static_cast<int>(mapId_));
        return false;
    }

    // 画图用的四个图层，顺序就是叠放顺序：地面 -> 工位 -> 高亮 -> 角色
    // 地图内容统一放进一个容器：窗口大小变了，只要缩放这个容器就行，
    // 里面的坐标一律用"地图坐标"，不用关心屏幕多大。
    contentRoot_ = cocos2d::Node::create();
    addChild(contentRoot_, 0);

    groundNode_ = cocos2d::DrawNode::create();
    stationNode_ = cocos2d::DrawNode::create();
    highlightNode_ = cocos2d::DrawNode::create();
    actorNode_ = cocos2d::DrawNode::create();
    contentRoot_->addChild(groundNode_, 0);
    contentRoot_->addChild(stationNode_, 1);
    contentRoot_->addChild(highlightNode_, 2);
    contentRoot_->addChild(actorNode_, 3);

    // 给 C 留的空容器：订单栏、暂停菜单挂到这里
    hudRoot_ = cocos2d::Node::create();
    addChild(hudRoot_, 10);

    // 左上角提示文字
    hintLabel_ = cocos2d::Label::createWithSystemFont("", "Arial", 20);
    hintLabel_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    hintLabel_->setPosition(cocos2d::Vec2(12.0f, getContentSize().height - 12.0f));
    addChild(hintLabel_, 11);

    // 角色按出生点就位
    players_.ResetPlayers(map_, 1);

    FitToScreen();
    BuildGround();
    BuildStations();
    RefreshActors();
    RefreshHighlight();
    RefreshHint();

    InstallKeyboard();
    scheduleUpdate();  // 打开每帧回调 update()

    CCLOG("KitchenScene: 地图 %s 加载完成（%d x %d，%d 个工位）",
          map_ != nullptr ? map_->name.c_str() : "?",
          map_ != nullptr ? map_->cols : 0,
          map_ != nullptr ? map_->rows : 0,
          map_ != nullptr ? static_cast<int>(map_->stations.size()) : 0);
    return true;
}

bool KitchenScene::LoadMap(MapId mapId) {
    map_ = GetMapDefinition(mapId);
    return map_ != nullptr;
}

void KitchenScene::onExit() {
    // 场景销毁前解绑键盘监听，否则会收到已经死掉的场景的事件
    if (keyboardListener_ != nullptr) {
        _eventDispatcher->removeEventListener(keyboardListener_);
        keyboardListener_ = nullptr;
    }
    Scene::onExit();
}

// -----------------------------------------------------------------------------
// 二、画地图
// -----------------------------------------------------------------------------
// 把整张地图缩放到刚好放进窗口，并居中。
// 为什么要这样做：地图是 16x9 格 x 64 像素 = 1024x576，比默认窗口大，
// 不缩放的话只能看见左上角一小块。
void KitchenScene::FitToScreen() {
    if (map_ == nullptr || contentRoot_ == nullptr) {
        return;
    }
    const float mapWidth = static_cast<float>(map_->cols) * kTileSize;
    const float mapHeight = static_cast<float>(map_->rows) * kTileSize;
    if (mapWidth <= 0.0f || mapHeight <= 0.0f) {
        return;
    }

    const cocos2d::Size screen = getContentSize();
    const float scaleX = screen.width / mapWidth;
    const float scaleY = screen.height / mapHeight;
    const float scale = (scaleX < scaleY) ? scaleX : scaleY;  // 取小的，保证整张图都放得下

    contentRoot_->setScale(scale);
    // 地图坐标原点在左下角，容器缩放后要把图挪到屏幕中间
    contentRoot_->setPosition(cocos2d::Vec2(
        (screen.width - mapWidth * scale) * 0.5f,
        (screen.height - mapHeight * scale) * 0.5f));
}

void KitchenScene::BuildGround() {
    if (map_ == nullptr || groundNode_ == nullptr) {
        return;
    }
    groundNode_->clear();

    for (int row = 0; row < map_->rows; ++row) {
        for (int col = 0; col < map_->cols; ++col) {
            const cocos2d::Vec2 center(map_->CellCenterPixelX(col),
                                       map_->CellCenterPixelY(row));
            const cocos2d::Vec2 half(kTileSize * 0.5f, kTileSize * 0.5f);
            const cocos2d::Vec2 origin(center.x - half.x, center.y - half.y);

            const bool isWall = map_->TileAt(col, row) == TileKind::kWall;
            groundNode_->drawSolidRect(origin, cocos2d::Vec2(origin.x + kTileSize,
                                                             origin.y + kTileSize),
                                       isWall ? kWallColor : kFloorColor);
        }
    }
}

void KitchenScene::BuildStations() {
    if (map_ == nullptr || stationNode_ == nullptr) {
        return;
    }
    stationNode_->clear();

    for (std::size_t i = 0; i < map_->stations.size(); ++i) {
        const StationPlacement& station = map_->stations[i];
        const cocos2d::Vec2 center(map_->CellCenterPixelX(station.cell.col),
                                   map_->CellCenterPixelY(station.cell.row));
        const float inset = 6.0f;  // 往里缩一点，能看出格子边界
        const cocos2d::Vec2 origin(center.x - kTileSize * 0.5f + inset,
                                   center.y - kTileSize * 0.5f + inset);
        const cocos2d::Vec2 opposite(center.x + kTileSize * 0.5f - inset,
                                     center.y + kTileSize * 0.5f - inset);

        stationNode_->drawSolidRect(origin, opposite, StationColor(station.kind));

        // 工位编号写在中间，方便调试时对应 B 的数据
        cocos2d::Label* idLabel = cocos2d::Label::createWithSystemFont(
            std::to_string(station.id), "Arial", 16);
        idLabel->setPosition(center);
        stationNode_->addChild(idLabel);
    }
}

void KitchenScene::RefreshActors() {
    if (actorNode_ == nullptr || map_ == nullptr) {
        return;
    }
    actorNode_->clear();

    const std::vector<PlayerState>& list = players_.Players();
    for (std::size_t i = 0; i < list.size(); ++i) {
        actorNode_->drawSolidCircle(cocos2d::Vec2(list[i].position.x, list[i].position.y),
                                    kActorRadius, 0.0f, 24, kActorColor);
        // 黑边，让角色和地板区分开
        actorNode_->drawCircle(cocos2d::Vec2(list[i].position.x, list[i].position.y),
                               kActorRadius, 0.0f, 24, false, cocos2d::Color4F::BLACK);
    }
}

void KitchenScene::RefreshHighlight() {
    if (highlightNode_ == nullptr || map_ == nullptr) {
        return;
    }
    highlightNode_->clear();

    const std::vector<PlayerState>& list = players_.Players();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (!list[i].target.HasTarget()) {
            continue;  // 面前没有工位，不画
        }
        const GridPos cell = list[i].target.cell;
        const cocos2d::Vec2 center(map_->CellCenterPixelX(cell.col),
                                   map_->CellCenterPixelY(cell.row));
        const cocos2d::Vec2 half(kTileSize * 0.5f - 2.0f, kTileSize * 0.5f - 2.0f);
        const cocos2d::Vec2 origin(center.x - half.x, center.y - half.y);
        const cocos2d::Vec2 opposite(center.x + half.x, center.y + half.y);

        // 黄色方框 = "这个工位我现在能操作"
        highlightNode_->drawRect(origin, opposite, kHighlightColor);
    }
}

void KitchenScene::RefreshHint() {
    if (hintLabel_ == nullptr) {
        return;
    }
    const PlayerState* state = players_.GetState(1);
    if (state == nullptr) {
        hintLabel_->setString("No player");
        return;
    }

    std::string text = "WASD move / SPACE interact    ";
    text += "cell(" + std::to_string(state->cell.col) + "," +
            std::to_string(state->cell.row) + ")  ";

    if (state->target.HasTarget()) {
        const StationPlacement* placement = map_->FindStationById(state->target.station);
        text += "target=#" + std::to_string(state->target.station);
        if (placement != nullptr) {
            text += "(";
            text += StationKindName(placement->kind);
            text += ")";
        }
    } else {
        text += "target=none";
    }

    if (state->heldItem != kNoItem) {
        text += "  hand=item#" + std::to_string(state->heldItem);
    } else {
        text += "  hand=empty";
    }
    if (paused_) {
        text += "   [PAUSED]";
    }
    hintLabel_->setString(text);
}

// -----------------------------------------------------------------------------
// 三、键盘
// -----------------------------------------------------------------------------
void KitchenScene::InstallKeyboard() {
    keyboardListener_ = cocos2d::EventListenerKeyboard::create();
    keyboardListener_->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                             cocos2d::Event* /*event*/) {
        onKeyPressed(code);
    };
    keyboardListener_->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode code,
                                              cocos2d::Event* /*event*/) {
        onKeyReleased(code);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboardListener_, this);
}

void KitchenScene::onKeyPressed(cocos2d::EventKeyboard::KeyCode code) {
    if (paused_) {
        return;  // 暂停时概不接受输入
    }
    input_.OnKeyPressed(code);
}

void KitchenScene::onKeyReleased(cocos2d::EventKeyboard::KeyCode code) {
    // 暂停时也要处理松手，否则恢复后会"角色自己一直走"
    input_.OnKeyReleased(code);
}

// -----------------------------------------------------------------------------
// 四、暂停
// -----------------------------------------------------------------------------
void KitchenScene::SetPaused(bool paused) {
    paused_ = paused;
    // 清空按键状态：暂停期间玩家可能松手了，恢复后不该继续走
    input_.Reset();
    RefreshHint();
}

// -----------------------------------------------------------------------------
// 五、每帧更新
// -----------------------------------------------------------------------------
void KitchenScene::update(float deltaSeconds) {
    if (paused_ || map_ == nullptr) {
        return;
    }

    // 1. 收输入，生成这一帧的命令
    PlayerCommand command = input_.ConsumeCommand(1, ++sequenceCounter_);

    // 2. 交给 PlayerManager 推进（移动 + 重算目标）
    players_.Update(deltaSeconds, std::vector<PlayerCommand>(1, command));

    // 3. 交互：这一帧按了交互键，就把动作记录下来
    if (command.interactPressed) {
        SubmitInteract();
    }

    // 4. 刷新画面
    RefreshActors();
    RefreshHighlight();
    RefreshHint();
}

void KitchenScene::SubmitInteract() {
    const PlayerState* state = players_.GetState(1);
    if (state == nullptr) {
        return;
    }

    const InteractionTarget target = state->target;
    const PlayerDenialReason reason = players_.CanInteractWith(1, target.station);

    if (reason != PlayerDenialReason::kNone) {
        // 无法操作时给出原因（作业要求"当前无法执行的操作应有明确反馈"）
        CCLOG("交互被拒绝: %s", PlayerDenialName(reason));
        return;
    }

    // 第一阶段：A 只负责"把动作交出去"。
    // 真正的拿放、切配、加热由 B 的工位规则处理；
    // 出餐、计分由 C 的对局入口处理。
    // 等 B 交付 Station 的操作入口、C 交付 GameSession::submit 之后，
    // 这里换成把 command 交给对局即可，上层其他代码不用改。
    CCLOG("提交交互: player=1 station=%d cell(%d,%d) hand=%d seq=%u",
          static_cast<int>(target.station),
          target.cell.col, target.cell.row,
          static_cast<int>(state->heldItem),
          sequenceCounter_);
}

// -----------------------------------------------------------------------------
// 六、给 C 的 HUD 挂载点
// -----------------------------------------------------------------------------
void KitchenScene::attachHud(cocos2d::Node* hudNode) {
    if (hudNode == nullptr || hudRoot_ == nullptr) {
        return;
    }
    hudRoot_->addChild(hudNode, 0, "hud");
}

}  // namespace overcooked
