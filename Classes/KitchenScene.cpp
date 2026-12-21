// 厨房画面与键盘输入。正式对局交给 GameSession 推进，createWithMap 供 A 单独预览地图。
#include "KitchenScene.h"
#include "FoodPresentation.h"
#include "GameSession.h"
#include "GameUi.h"
#include "GameSnapshot.h"

#include <algorithm>
#include <string>
#include <utility>

namespace overcooked {
namespace {

cocos2d::Sprite* CreateFoodSprite(const char* path, float size) {
    if (!path || !*path || !cocos2d::FileUtils::getInstance()->isFileExist(path)) {
        return nullptr;
    }
    auto* icon = cocos2d::Sprite::create(path);
    if (icon) {
        const auto bounds = icon->getContentSize();
        icon->setScale(size / std::max(bounds.width, bounds.height));
    }
    return icon;
}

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

const char* StationLabel(const StationPlacement& station) {
    if (station.IsCrate()) {
        return station.ProvidesIngredient() ? IngredientName(station.providesIngredient) : "Crate";
    }
    switch (station.kind) {
        case StationKind::kCuttingBoard: return "Chop";
        case StationKind::kStove: return "Stove";
        case StationKind::kPlateStation: return "Plate";
        case StationKind::kServingBin: return "Serve";
        case StationKind::kTrash: return "Trash";
        default: return "";
    }
}

cocos2d::Color4F ItemColor(const ItemState& item) {
    if (item.heatState == HeatState::Burnt) {
        return cocos2d::Color4F(0.13f, 0.09f, 0.08f, 1.0f);
    }
    if (item.kind == ItemKind::Plate) {
        return cocos2d::Color4F::WHITE;
    }
    switch (item.ingredient) {
        case IngredientKind::Bun: return cocos2d::Color4F(1.0f, 0.68f, 0.25f, 1.0f);
        case IngredientKind::Lettuce: return cocos2d::Color4F(0.18f, 0.70f, 0.16f, 1.0f);
        case IngredientKind::Tomato: return cocos2d::Color4F(0.95f, 0.23f, 0.18f, 1.0f);
        case IngredientKind::Patty: return cocos2d::Color4F(0.55f, 0.24f, 0.15f, 1.0f);
        case IngredientKind::None: return cocos2d::Color4F::GRAY;
    }
    return cocos2d::Color4F::GRAY;
}

}  // namespace

// -----------------------------------------------------------------------------
// 一、创建与初始化
// -----------------------------------------------------------------------------
KitchenScene* KitchenScene::createWithMap(MapId mapId) {
    return createScene(mapId, nullptr, {});
}

KitchenScene* KitchenScene::createForSession(GameSession& session, MapId mapId, FrameObserver observe) {
    const auto* map = session.playerManager().GetMap();
    return map && map->id == mapId ? createScene(mapId, &session, std::move(observe)) : nullptr;
}

KitchenScene* KitchenScene::createScene(MapId mapId, GameSession* session, FrameObserver observe) {
    auto* scene = new (std::nothrow) KitchenScene();
    if (!scene) {
        return nullptr;
    }
    scene->session_ = session;
    scene->mapId_ = mapId;
    scene->observe_ = std::move(observe);
    if (!scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    return scene;
}

const PlayerManager& KitchenScene::GetPlayers() const {
    return session_ ? session_->playerManager() : players_;
}

bool KitchenScene::init() {
    if (!Scene::init()) {
        return false;
    }

    map_ = GetMapDefinition(mapId_);
    if (!map_ || map_->cols <= 0 || map_->rows <= 0) {
        CCLOG("KitchenScene: 地图 %d 不存在，场景创建失败", static_cast<int>(mapId_));
        return false;
    }

    contentRoot_ = cocos2d::Node::create();
    addChild(contentRoot_);
    const auto layer = [this](int z) {
        auto* node = cocos2d::DrawNode::create();
        contentRoot_->addChild(node, z);
        return node;
    };
    groundNode_ = layer(0);
    stationNode_ = layer(1);
    itemsNode_ = layer(2);
    stationItems_ = cocos2d::Node::create();
    contentRoot_->addChild(stationItems_, 2);
    highlightNode_ = layer(3);
    actorNode_ = layer(4);

    if (!session_) {
        if (!players_.ResetPlayers(map_, 1)) {
            return false;
        }
        hintLabel_ = cocos2d::Label::createWithSystemFont("", "Arial", 20);
        hintLabel_->setAnchorPoint(cocos2d::Vec2(0, 1));
        hintLabel_->setPosition(12, getContentSize().height - 12);
        addChild(hintLabel_, 11);
        RefreshHint();
    }

    FitToScreen();
    BuildGround();
    BuildStations();
    RefreshPlayers(GetPlayers().Players());
    InstallKeyboard();
    scheduleUpdate();
    return true;
}

void KitchenScene::onExit() {
    // 退出时清空按键。基类会暂停绑定到本场景的监听，场景销毁时引擎负责移除。
    input_.Reset();
    Scene::onExit();
}

// -----------------------------------------------------------------------------
// 二、画地图
// -----------------------------------------------------------------------------
// 把整张地图缩放到刚好放进窗口，并居中。
// 为什么要这样做：地图是 16x9 格 x 64 像素 = 1024x576，比默认窗口大，
// 不缩放的话只能看见左上角一小块。
void KitchenScene::FitToScreen() {
    const float mapWidth = map_->cols * kTileSize;
    const float mapHeight = map_->rows * kTileSize;
    const cocos2d::Size screen = getContentSize();
    // 正式对局右侧留给订单栏，上下留给计时器和操作提示。
    const float areaWidth = session_ ? screen.width - kSidebarWidth - 12.0f : screen.width;
    const float areaHeight = session_ ? screen.height - 168.0f : screen.height;
    const float bottom = session_ ? 110.0f : 0.0f;
    const float scaleX = areaWidth / mapWidth;
    const float scaleY = areaHeight / mapHeight;
    const float scale = std::min(scaleX, scaleY);  // 保证整张图都放得下

    contentRoot_->setScale(scale);
    // 地图坐标原点在左下角，容器缩放后要把图挪到屏幕中间
    contentRoot_->setPosition(cocos2d::Vec2(
        (areaWidth - mapWidth * scale) * 0.5f,
        bottom + (areaHeight - mapHeight * scale) * 0.5f));
}

cocos2d::Vec2 KitchenScene::CellCenter(GridPos cell) const {
    return cocos2d::Vec2(map_->CellCenterPixelX(cell.col), map_->CellCenterPixelY(cell.row));
}

void KitchenScene::BuildGround() {
    const cocos2d::Vec2 half(kTileSize / 2, kTileSize / 2);
    for (int row = 0; row < map_->rows; ++row) {
        for (int col = 0; col < map_->cols; ++col) {
            const auto center = CellCenter(GridPos(col, row));
            const bool wall = map_->TileAt(col, row) == TileKind::kWall;
            groundNode_->drawSolidRect(center - half, center + half, wall ? kWallColor : kFloorColor);
        }
    }
}

void KitchenScene::BuildStations() {
    const cocos2d::Vec2 half(kTileSize / 2 - 6, kTileSize / 2 - 6);
    for (const auto& station : map_->stations) {
        const auto center = CellCenter(station.cell);
        stationNode_->drawSolidRect(center - half, center + half, StationColor(station.kind));
        const std::string label = session_ ? StationLabel(station) : std::to_string(station.id);
        cocos2d::Label* idLabel = cocos2d::Label::createWithSystemFont(label, "Arial", 13);
        idLabel->setPosition(center + cocos2d::Vec2(0, session_ ? 15.0f : 0.0f));
        if (session_) {
            idLabel->setTextColor(cocos2d::Color4B(25, 23, 30, 255));
        }
        stationNode_->addChild(idLabel);
        if (session_ && station.ProvidesIngredient()) {
            const auto visual = GetFoodVisual(station.providesIngredient);
            if (auto* icon = CreateFoodSprite(visual.iconPath, 35.0f)) {
                icon->setPosition(center + cocos2d::Vec2(0, -6.0f));
                stationNode_->addChild(icon);
            }
        }
    }
}

void KitchenScene::RefreshItems(const GameSnapshot& state) {
    using cocos2d::Color4F;
    using cocos2d::Vec2;
    itemsNode_->clear();
    for (auto* icon : stationItems_->getChildren()) {
        icon->setVisible(false);
    }
    for (const auto& view : state.stations) {
        const auto& station = view.state;
        if (station.itemId == kNoItem) {
            continue;
        }
        const auto* placement = map_->FindStationById(station.id);
        const auto* item = state.findItem(station.itemId);
        if (!placement || !item) {
            continue;
        }
        const auto center = CellCenter(placement->cell) - Vec2(0, 1);
        // 同一工位的食材状态变化时才换图，例如生肉煎熟或烧焦。
        const auto visual = GetFoodVisual(*item);
        const int tag = static_cast<int>(station.id);
        auto* icon = stationItems_->getChildByTag(tag);
        if (!icon || icon->getName() != visual.iconPath) {
            if (icon) icon->removeFromParent();
            icon = CreateFoodSprite(visual.iconPath, 30.0f);
            if (icon) {
                icon->setName(visual.iconPath);
                stationItems_->addChild(icon, 0, tag);
            }
        }
        if (icon) {
            icon->setPosition(center);
            icon->setVisible(true);
        } else {
            itemsNode_->drawSolidCircle(center, 9, 0, 18, ItemColor(*item));
            itemsNode_->drawCircle(center, 9, 0, 18, false, Color4F::BLACK);
        }
        if (station.kind != StationKind::kStove && station.kind != StationKind::kCuttingBoard) {
            continue;
        }
        const Vec2 left = center + Vec2(-22, -19);
        const Color4F dark(0.19f, 0.17f, 0.18f, 1.0f);
        itemsNode_->drawSolidRect(left, left + Vec2(44, 6), dark);
        if (item->heatState == HeatState::Burnt) {
            itemsNode_->drawSolidRect(left, left + Vec2(44, 6), Color4F::BLACK);
        } else if (station.processState == StationProcessState::Finished) {
            const auto color = station.kind == StationKind::kCuttingBoard || view.progress < 0.6f
                ? Color4F(0.22f, 0.84f, 0.40f, 1.0f) : Color4F(1.0f, 0.42f, 0.16f, 1.0f);
            itemsNode_->drawSolidRect(left, left + Vec2(44, 6), color);
        } else if (view.progress > 0.0) {
            itemsNode_->drawSolidRect(left, left + Vec2(44 * static_cast<float>(view.progress), 6),
                                      Color4F(1.0f, 0.76f, 0.20f, 1.0f));
        }
    }
}

void KitchenScene::RefreshPlayers(const std::vector<PlayerState>& players) {
    actorNode_->clear();
    highlightNode_->clear();
    const cocos2d::Vec2 half(kTileSize / 2 - 2, kTileSize / 2 - 2);
    for (const auto& player : players) {
        actorNode_->drawSolidCircle(player.position, kActorRadius, 0, 24, kActorColor);
        actorNode_->drawCircle(player.position, kActorRadius, 0, 24, false, cocos2d::Color4F::BLACK);
        if (player.target.HasTarget()) {
            const auto center = CellCenter(player.target.cell);
            highlightNode_->drawRect(center - half, center + half, kHighlightColor);
        }
    }
}

void KitchenScene::RefreshHint() {
    if (!hintLabel_) {
        return;
    }
    const auto& player = players_.Players().front();
    const auto* target = map_->FindStationById(player.target.station);
    std::string text = "WASD move / SPACE interact    cell(" + std::to_string(player.cell.col) +
                       "," + std::to_string(player.cell.row) + ")   target=";
    text += target ? "#" + std::to_string(target->id) + "(" + StationKindName(target->kind) + ")" : "none";
    text += player.IsHandEmpty() ? "  hand=empty" : "  hand=item#" + std::to_string(player.heldItem);
    hintLabel_->setString(paused_ ? text + "   [PAUSED]" : text);
}

// -----------------------------------------------------------------------------
// 三、键盘
// -----------------------------------------------------------------------------
void KitchenScene::InstallKeyboard() {
    auto* keyboard = cocos2d::EventListenerKeyboard::create();
    keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code, cocos2d::Event*) {
        onKeyPressed(code);
    };
    keyboard->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode code, cocos2d::Event*) {
        onKeyReleased(code);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_MAC || CC_TARGET_PLATFORM == CC_PLATFORM_LINUX
    // 切到其他窗口后可能收不到松键事件，也不要把尚未处理的空格带回游戏。
    auto* focusLost = cocos2d::EventListenerCustom::create(
        cocos2d::GLViewImpl::EVENT_WINDOW_UNFOCUSED,
        [this](cocos2d::EventCustom*) { input_.Reset(); });
    _eventDispatcher->addEventListenerWithSceneGraphPriority(focusLost, this);
#endif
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

    const auto command = input_.ConsumeCommand(1, ++sequenceCounter_);
    if (!session_) {
        // 预览模式只测试移动和交互距离，不推进正式对局。
        players_.Update(deltaSeconds, {command});
        if (command.interactPressed) {
            const auto target = players_.GetTarget(1);
            const auto reason = players_.CanInteractWith(1, target.station);
            CCLOG("Preview: station=%d, %s", target.station, PlayerDenialName(reason));
        }
        RefreshHint();
        RefreshPlayers(players_.Players());
        return;
    }

    // 先移动、计时，再按移动后的目标处理这次空格。
    session_->setMovement(command);
    session_->advance(deltaSeconds);
    CommandOutcome outcome;
    if (command.interactPressed) {
        outcome = session_->submit(command);
    }

    // 角色、高亮、工位和订单栏共用这一帧的快照，画完再通知界面。
    const GameSnapshot state = session_->snapshot();
    RefreshItems(state);
    RefreshPlayers(state.players);
    if (observe_) {
        observe_(deltaSeconds, state, command.interactPressed ? &outcome : nullptr);
    }
}

void KitchenScene::attachHud(cocos2d::Node* hudNode) {
    if (hudNode) {
        addChild(hudNode, 10, "hud");
    }
}

}  // namespace overcooked
