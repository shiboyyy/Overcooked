// 厨房画面与键盘输入。正式对局交给 GameSession 推进，createWithMap 供 A 单独预览地图。
#include "KitchenScene.h"
#include "FoodPresentation.h"
#include "GameSession.h"
#include "GameUi.h"
#include "GameSnapshot.h"
#include "Recipe.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace overcooked {
namespace {

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
const char* const kSceneFont = "Microsoft YaHei";
#else
const char* const kSceneFont = "Arial";
#endif

// 厨师贴图大小与中心位置（相对角色节点原点，也就是角色所在的像素坐标）
const float kChefSize = 40.0f;
const cocos2d::Vec2 kChefPosition(0.0f, 1.0f);

// 挂在节点上的固定 tag：每帧刷新时按 tag 找回旧节点，避免反复重建。
const int kItemIconTag = 100;   // 工位上的物品图标
const int kBarBackTag = 101;    // 进度条底
const int kBarFillTag = 102;    // 进度条填充
const int kFallbackTag = 103;   // 没贴图时画的色块
const int kHeldTag = 104;       // 角色手里拿的东西
const int kChefTag = 105;       // 厨师贴图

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

// 按原尺寸加载一张界面贴图，不存在时返回 nullptr。
cocos2d::Sprite* LoadUiSprite(const char* path) {
    if (!path || !*path || !cocos2d::FileUtils::getInstance()->isFileExist(path)) {
        return nullptr;
    }
    return cocos2d::Sprite::create(path);
}

cocos2d::Color3B ToColor3B(const cocos2d::Color4F& color) {
    return cocos2d::Color3B(static_cast<GLubyte>(color.r * 255.0f + 0.5f),
                            static_cast<GLubyte>(color.g * 255.0f + 0.5f),
                            static_cast<GLubyte>(color.b * 255.0f + 0.5f));
}

// 每种工位用什么颜色画（R, G, B）。贴图缺失时用这个颜色兜底。
cocos2d::Color4F StationColor(StationKind kind) {
    switch (kind) {
        case StationKind::kCrate:        return cocos2d::Color4F(0.95f, 0.75f, 0.30f, 1.0f);  // 橙黄：取料
        case StationKind::kCuttingBoard: return cocos2d::Color4F(0.80f, 0.60f, 0.40f, 1.0f);  // 木色：砧板
        case StationKind::kStove:        return cocos2d::Color4F(0.88f, 0.36f, 0.28f, 1.0f);  // 红：炉灶
        case StationKind::kOven:         return cocos2d::Color4F(0.95f, 0.58f, 0.20f, 1.0f);  // 橙：烤箱
        case StationKind::kPlateStation: return cocos2d::Color4F(0.90f, 0.90f, 0.95f, 1.0f);  // 白：装盘台
        case StationKind::kServingBin:   return cocos2d::Color4F(0.30f, 0.78f, 0.48f, 1.0f);  // 绿：出餐口
        case StationKind::kTrash:        return cocos2d::Color4F(0.45f, 0.45f, 0.52f, 1.0f);  // 灰：垃圾桶
        case StationKind::kCounter:      return cocos2d::Color4F(0.72f, 0.66f, 0.58f, 1.0f);  // 米色：普通台面/小餐车
        case StationKind::kNone:         break;
    }
    return cocos2d::Color4F(1.0f, 0.0f, 1.0f, 1.0f);  // 洋红 = 没定义，一眼能看出错
}

// 工位图标（Resources/icons 下，来源 Twemoji，CC-BY 4.0）
const char* StationIconPath(StationKind kind) {
    switch (kind) {
        case StationKind::kCrate:        return "icons/package.png";
        case StationKind::kCuttingBoard: return "icons/knife.png";
        case StationKind::kStove:        return "icons/cooking.png";
        case StationKind::kOven:         return "icons/fire.png";
        case StationKind::kPlateStation: return "icons/plate.png";
        case StationKind::kServingBin:   return "icons/bell.png";
        case StationKind::kTrash:        return "icons/trash.png";
        case StationKind::kCounter:      return "icons/basket.png";
        case StationKind::kNone:         break;
    }
    return "";
}

// 工位底座贴图（Resources/ui 下，tools/make_ui_assets.py 自绘的原创素材）
const char* StationBasePath(StationKind kind, bool moves) {
    switch (kind) {
        case StationKind::kCrate:        return "ui/station_crate.png";
        case StationKind::kCuttingBoard: return "ui/station_cutting.png";
        case StationKind::kStove:        return "ui/station_stove.png";
        case StationKind::kOven:         return "ui/station_oven.png";
        case StationKind::kPlateStation: return "ui/station_plate.png";
        case StationKind::kServingBin:   return "ui/station_serving.png";
        case StationKind::kTrash:        return "ui/station_trash.png";
        case StationKind::kCounter:      return moves ? "ui/station_cart.png" : "ui/station_counter.png";
        case StationKind::kNone:         break;
    }
    return "";
}

// 在 center 处摆一块工位底座。贴图缺失时退回到色块，保证任何情况下都看得见工位。
void AddStationBase(cocos2d::Node* parent, StationKind kind, bool moves, const cocos2d::Vec2& center) {
    if (auto* sprite = LoadUiSprite(StationBasePath(kind, moves))) {
        sprite->setPosition(center);
        parent->addChild(sprite);
        return;
    }
    auto* fallback = cocos2d::DrawNode::create();
    const cocos2d::Vec2 half(kTileSize / 2 - 6, kTileSize / 2 - 6);
    fallback->drawSolidRect(center - half, center + half, StationColor(kind));
    parent->addChild(fallback);
}

const cocos2d::Color4F kFloorColor(0.62f, 0.62f, 0.60f, 1.0f);
const cocos2d::Color4F kWallColor(0.18f, 0.18f, 0.22f, 1.0f);

// 1 号玩家蓝色，2 号玩家橙色，一眼能分清谁是谁
cocos2d::Color4F PlayerColor(PlayerId player) {
    return player == 2 ? cocos2d::Color4F(0.95f, 0.55f, 0.15f, 1.0f)
                       : cocos2d::Color4F(0.20f, 0.50f, 0.95f, 1.0f);
}

cocos2d::Color4F PlayerHighlightColor(PlayerId player) {
    return player == 2 ? cocos2d::Color4F(0.40f, 1.0f, 0.45f, 1.0f)
                       : cocos2d::Color4F(0.85f, 0.95f, 0.35f, 1.0f);
}

const char* PlayerIconPath(PlayerId player) {
    return player == 2 ? "icons/chef2.png" : "icons/chef1.png";
}

const char* StationLabel(const StationPlacement& station) {
    if (station.IsCrate()) {
        return station.ProvidesIngredient() ? IngredientName(station.providesIngredient) : "食材箱";
    }
    switch (station.kind) {
        case StationKind::kCuttingBoard: return "切菜台";
        case StationKind::kStove: return "炉灶";
        case StationKind::kOven: return "烤箱";
        case StationKind::kPlateStation: return "装盘台";
        case StationKind::kServingBin: return "出餐口";
        case StationKind::kTrash: return "垃圾桶";
        case StationKind::kCounter: return station.moves ? "餐车" : "台面";
        default: return "";
    }
}

// 贴图缺失时兜底用的颜色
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
        case IngredientKind::Cheese: return cocos2d::Color4F(1.0f, 0.85f, 0.20f, 1.0f);
        case IngredientKind::None: return cocos2d::Color4F::GRAY;
    }
    return cocos2d::Color4F::GRAY;
}

// ---- 餐盘里的菜是否凑成了一道菜（和 Recipe.cpp 的 MatchesRecipe 判定同一套规则）----
// 场景只拿得到快照，没有 ItemManager，所以按快照里的物品把规则重放一遍：
// 盘内食材数量要刚好等于菜谱要求的总数，并且逐条要求都能找到状态完全一致的食材。
bool PlateMatchesRecipe(const std::vector<const ItemState*>& contents, const RecipeDef& recipe) {
    std::size_t requiredCount = 0;
    for (const auto& requirement : recipe.ingredients) {
        requiredCount += static_cast<std::size_t>(requirement.quantity);
    }
    if (contents.size() != requiredCount) {
        return false;
    }
    std::vector<bool> matched(contents.size(), false);
    for (const auto& requirement : recipe.ingredients) {
        int found = 0;
        for (std::size_t i = 0; i < contents.size() && found < requirement.quantity; ++i) {
            if (matched[i] || !contents[i]) {
                continue;
            }
            const ItemState& ingredient = *contents[i];
            if (ingredient.kind == ItemKind::Ingredient &&
                ingredient.ingredient == requirement.ingredient &&
                ingredient.cutState == requirement.cutState &&
                ingredient.heatState == requirement.heatState) {
                matched[i] = true;
                ++found;
            }
        }
        if (found < requirement.quantity) {
            return false;
        }
    }
    return true;
}

// 餐盘装成了哪道菜；还没装成或里面有烧焦的食材时返回 kNoRecipe。
RecipeId CompletedRecipeId(const ItemState& item, const GameSnapshot& state) {
    if (item.kind != ItemKind::Plate) {
        return kNoRecipe;
    }
    const PlateView* plateView = nullptr;
    for (const auto& view : state.plates) {
        if (view.plateId == item.id) {
            plateView = &view;
            break;
        }
    }
    if (!plateView) {
        return kNoRecipe;
    }
    std::vector<const ItemState*> contents;
    contents.reserve(plateView->contents.ingredients.size());
    for (const ItemId ingredientId : plateView->contents.ingredients) {
        const ItemState* ingredient = state.findItem(ingredientId);
        if (!ingredient || ingredient->heatState == HeatState::Burnt) {
            return kNoRecipe;  // 有烧焦食材的餐盘不算任何一道菜
        }
        contents.push_back(ingredient);
    }
    for (const auto& recipe : GetAllRecipes()) {
        if (!recipe.requiresPlate) {
            continue;
        }
        if (PlateMatchesRecipe(contents, recipe)) {
            return recipe.recipeId;
        }
    }
    return kNoRecipe;
}

// 物品该显示哪张图：装好的餐盘换成对应汉堡的成品图，其余按食材状态取图。
const char* ItemIconPath(const ItemState& item, const GameSnapshot& state) {
    if (item.kind == ItemKind::Plate) {
        const RecipeId recipeId = CompletedRecipeId(item, state);
        if (recipeId != kNoRecipe) {
            const char* burgerIcon = GetBurgerIcon(recipeId);
            if (burgerIcon && *burgerIcon) {
                return burgerIcon;
            }
        }
    }
    return GetFoodVisual(item).iconPath;
}

// 一个角色节点：脚下阴影、阵营色圆环、厨师贴图、名牌。
cocos2d::Node* CreateActorNode(PlayerId player) {
    auto* actor = cocos2d::Node::create();
    if (auto* shadow = LoadUiSprite("ui/shadow.png")) {
        shadow->setPosition(0.0f, -16.0f);
        shadow->setScaleX(1.25f);
        actor->addChild(shadow, 0);
    }
    if (auto* ring = CreateFoodSprite("ui/actor_ring.png", 56.0f)) {
        ring->setColor(ToColor3B(PlayerColor(player)));
        ring->setPosition(0.0f, -6.0f);
        actor->addChild(ring, 1);
    }
    if (auto* chef = CreateFoodSprite(PlayerIconPath(player), kChefSize)) {
        chef->setPosition(kChefPosition);
        actor->addChild(chef, 2, kChefTag);
    }
    cocos2d::Label* name = cocos2d::Label::createWithSystemFont(player == 2 ? "2号" : "1号", kSceneFont, 12);
    name->setTextColor(cocos2d::Color4B(255, 255, 255, 255));
    name->enableShadow(cocos2d::Color4B(0, 0, 0, 200), cocos2d::Size(0, -2), 2);
    name->setPosition(0.0f, -25.0f);
    actor->addChild(name, 3);
    return actor;
}

}  // namespace

// -----------------------------------------------------------------------------
// 一、创建与初始化
// -----------------------------------------------------------------------------
KitchenScene* KitchenScene::createWithMap(MapId mapId) {
    return createScene(mapId, nullptr, {}, 0x3);
}

KitchenScene* KitchenScene::createForSession(GameSession& session, MapId mapId, FrameObserver observe,
                                             unsigned int localPlayerMask) {
    const auto* map = session.playerManager().GetMap();
    return map && map->id == mapId
        ? createScene(mapId, &session, std::move(observe), localPlayerMask)
        : nullptr;
}

KitchenScene* KitchenScene::createScene(MapId mapId, GameSession* session, FrameObserver observe,
                                        unsigned int localPlayerMask) {
    auto* scene = new (std::nothrow) KitchenScene();
    if (!scene) {
        return nullptr;
    }
    scene->session_ = session;
    scene->mapId_ = mapId;
    scene->observe_ = std::move(observe);
    scene->localPlayerMask_ = localPlayerMask;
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
    // 自下而上的图层：地面 → 工位底座 → 工位图标 → 物品/进度条 → 目标高亮 → 角色 → 得分飘字
    const auto layer = [this](int z) {
        auto* node = cocos2d::Node::create();
        contentRoot_->addChild(node, z);
        return node;
    };
    groundNode_ = layer(0);
    stationNode_ = layer(1);
    stationIcons_ = layer(2);
    stationItems_ = layer(3);
    highlightNode_ = layer(4);
    actorNode_ = layer(5);
    floatTextNode_ = layer(7);

    if (!session_) {
        if (!players_.ResetPlayers(map_, 1)) {
            return false;
        }
        hintLabel_ = cocos2d::Label::createWithSystemFont("", kSceneFont, 18);
        hintLabel_->setAnchorPoint(cocos2d::Vec2(0, 1));
        hintLabel_->setPosition(12, getContentSize().height - 12);
        hintLabel_->setTextColor(cocos2d::Color4B(255, 255, 255, 255));
        hintLabel_->enableShadow(cocos2d::Color4B(0, 0, 0, 200), cocos2d::Size(0, -2), 2);
        addChild(hintLabel_, 11);
        RefreshHint();
    }

    FitToScreen();
    BuildGround();
    if (session_) {
        RefreshStations(session_->snapshot());
        RefreshItems(session_->snapshot());
    } else {
        BuildStations();
    }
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
    cocos2d::DrawNode* fallback = nullptr;  // 贴图缺失时才创建
    for (int row = 0; row < map_->rows; ++row) {
        for (int col = 0; col < map_->cols; ++col) {
            const auto center = CellCenter(GridPos(col, row));
            const bool wall = map_->TileAt(col, row) == TileKind::kWall;
            // 地板深浅相间，像瓷砖地面；墙用深色墙砖
            const char* tilePath = wall ? "ui/tile_wall.png"
                                        : ((col + row) % 2 == 0 ? "ui/tile_floor_a.png" : "ui/tile_floor_b.png");
            if (auto* tile = LoadUiSprite(tilePath)) {
                tile->setPosition(center);
                groundNode_->addChild(tile);
                continue;
            }
            if (!fallback) {
                fallback = cocos2d::DrawNode::create();
                groundNode_->addChild(fallback, -1);
            }
            fallback->drawSolidRect(center - half, center + half, wall ? kWallColor : kFloorColor);
            if (!wall) {
                fallback->drawRect(center - half, center + half, cocos2d::Color4F(0.55f, 0.55f, 0.53f, 0.6f));
            }
        }
    }
}

// 预览模式：工位不会动，摆一次就行
void KitchenScene::BuildStations() {
    for (const auto& station : map_->stations) {
        const auto center = CellCenter(station.cell);
        AddStationBase(stationNode_, station.kind, station.moves, center);
        // 预览模式没有物品栏，直接在工位中间写编号，方便调试时对照
        cocos2d::Label* idLabel = cocos2d::Label::createWithSystemFont(
            std::to_string(station.id), kSceneFont, 13);
        idLabel->setPosition(center);
        idLabel->setTextColor(cocos2d::Color4B(255, 255, 255, 255));
        idLabel->enableShadow(cocos2d::Color4B(0, 0, 0, 200), cocos2d::Size(0, -2), 2);
        stationNode_->addChild(idLabel);
    }
}

// 正式对局：按快照里的工位列表画。会移动的工位每帧位置可能变，
// 用签名判断有没有变化，没变就不重画，避免每帧重建节点。
void KitchenScene::RefreshStations(const GameSnapshot& state) {
    std::string signature;
    for (const auto& view : state.stations) {
        signature += std::to_string(view.state.id) + "@" +
                     std::to_string(view.cell.col) + "," + std::to_string(view.cell.row) + ";";
    }
    if (!stationSignature_.empty() && signature == stationSignature_) {
        return;
    }
    stationSignature_ = signature;
    stationNode_->removeAllChildren();
    stationIcons_->removeAllChildren();

    for (const auto& view : state.stations) {
        const StationPlacement* placement = map_->FindStationById(view.state.id);
        if (!placement) {
            continue;
        }
        // 快照里的 cell 就是这一帧的位置（动态工位会变）；没填时退回地图初始格
        GridPos cell = view.cell;
        if (!map_->IsInside(cell.col, cell.row)) {
            cell = placement->cell;
        }
        const auto center = CellCenter(cell);
        const StationKind kind = view.state.kind;

        // 工位底座（贴图）
        AddStationBase(stationNode_, kind, placement->moves, center);

        // 工位名字：白字加深色阴影，放在底座上沿，任何底色都看得清
        cocos2d::Label* label = cocos2d::Label::createWithSystemFont(StationLabel(*placement), kSceneFont, 12);
        label->setPosition(center + cocos2d::Vec2(0.0f, 20.0f));
        label->setTextColor(cocos2d::Color4B(255, 255, 255, 255));
        label->enableShadow(cocos2d::Color4B(0, 0, 0, 200), cocos2d::Size(0, -2), 2);
        stationNode_->addChild(label);

        // 工位图标
        const float iconSize = placement->IsCrate() ? 34.0f : 26.0f;
        const auto iconCenter = placement->IsCrate() ? center + cocos2d::Vec2(0.0f, -5.0f)
                                                     : center + cocos2d::Vec2(0.0f, -4.0f);
        const char* iconPath = placement->IsCrate() && placement->ProvidesIngredient()
            ? GetFoodVisual(placement->providesIngredient).iconPath
            : StationIconPath(kind);
        if (auto* icon = CreateFoodSprite(iconPath, iconSize)) {
            icon->setPosition(iconCenter);
            stationIcons_->addChild(icon);
        }
    }
}

void KitchenScene::RefreshItems(const GameSnapshot& state) {
    using cocos2d::Vec2;
    // 先全部藏起来，只把这一帧真的有东西的工位重新显示出来。
    for (auto* slot : stationItems_->getChildren()) {
        slot->setVisible(false);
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
        GridPos cell = view.cell;
        if (!map_->IsInside(cell.col, cell.row)) {
            cell = placement->cell;
        }
        const Vec2 center = CellCenter(cell) - Vec2(0, 1);

        // 每个工位一个"插槽"节点，里面放物品图标和进度条；同一个工位复用同一个插槽。
        const int tag = static_cast<int>(station.id);
        auto* slot = stationItems_->getChildByTag(tag);
        if (!slot) {
            slot = cocos2d::Node::create();
            stationItems_->addChild(slot, 0, tag);
        }
        slot->setPosition(center);
        slot->setVisible(true);

        // 物品图标：同一工位只在图变了的时候才换（例如生肉煎熟、烧焦，或餐盘装成了汉堡）
        const char* iconPath = ItemIconPath(*item, state);
        auto* icon = slot->getChildByTag(kItemIconTag);
        if (!icon || icon->getName() != iconPath) {
            if (icon) {
                icon->removeFromParent();
            }
            icon = CreateFoodSprite(iconPath, 30.0f);
            if (icon) {
                icon->setName(iconPath);
                slot->addChild(icon, 1, kItemIconTag);
            }
        }
        auto* fallback = slot->getChildByTag(kFallbackTag);
        if (icon) {
            icon->setVisible(true);
            if (fallback) {
                fallback->setVisible(false);
            }
        } else {
            // 没贴图时画一个色块，至少能看出这里有个东西
            if (!fallback) {
                fallback = cocos2d::DrawNode::create();
                slot->addChild(fallback, 0, kFallbackTag);
            }
            auto* drawn = static_cast<cocos2d::DrawNode*>(fallback);
            drawn->clear();
            drawn->drawSolidCircle(Vec2::ZERO, 9, 0, 18, ItemColor(*item));
            drawn->drawCircle(Vec2::ZERO, 9, 0, 18, false, cocos2d::Color4F::BLACK);
            drawn->setVisible(true);
        }

        // 加工进度条：只有切菜台、炉灶、烤箱需要
        if (station.kind != StationKind::kStove && station.kind != StationKind::kCuttingBoard &&
            station.kind != StationKind::kOven) {
            continue;
        }
        if (!slot->getChildByTag(kBarBackTag)) {
            if (auto* back = LoadUiSprite("ui/bar_bg.png")) {
                back->setPosition(0.0f, -19.0f);
                slot->addChild(back, 2, kBarBackTag);
            }
        }
        auto* fill = slot->getChildByTag(kBarFillTag);
        if (!fill) {
            fill = LoadUiSprite("ui/bar_fill.png");
            if (fill) {
                fill->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
                fill->setPosition(-22.0f, -19.0f);
                slot->addChild(fill, 3, kBarFillTag);
            }
        }
        if (!fill) {
            continue;
        }
        // 进度条颜色：黄色 = 正在加工；绿色 = 切好了 / 刚熟；橙色 = 快焦了；深色 = 已经焦了
        float fraction = 0.0f;
        cocos2d::Color3B color(255, 194, 51);
        bool show = true;
        if (item->heatState == HeatState::Burnt) {
            fraction = 1.0f;
            color = cocos2d::Color3B(46, 38, 36);
        } else if (station.processState == StationProcessState::Finished) {
            fraction = 1.0f;
            color = station.kind == StationKind::kCuttingBoard || view.progress < 0.6f
                ? cocos2d::Color3B(62, 214, 102) : cocos2d::Color3B(255, 110, 45);
        } else if (view.progress > 0.0) {
            fraction = std::min(1.0f, std::max(0.04f, static_cast<float>(view.progress)));
        } else {
            show = false;  // 还没开始加工：只留空槽
        }
        fill->setVisible(show);
        if (show) {
            fill->setColor(color);
            fill->setScaleX(fraction);
        }
    }
}

void KitchenScene::RefreshPlayers(const std::vector<PlayerState>& players, const GameSnapshot* state) {
    // 先全部藏起来；这一帧不在的玩家（例如单人模式）就不显示。
    for (auto* child : actorNode_->getChildren()) {
        child->setVisible(false);
    }
    for (auto* child : highlightNode_->getChildren()) {
        child->setVisible(false);
    }
    // 高亮框呼吸：opacity 和大小随时间的正弦变化，让人一眼注意到"面前选中的工位"
    const float pulse = 0.5f + 0.5f * std::sin(animationTime_ * 6.0f);

    for (const auto& player : players) {
        const int tag = static_cast<int>(player.player);
        auto* actor = actorNode_->getChildByTag(tag);
        if (!actor) {
            actor = CreateActorNode(player.player);
            actorNode_->addChild(actor, 0, tag);
        }
        actor->setPosition(player.position);
        actor->setVisible(true);

        // 朝左走时把厨师贴图水平翻转，看起来像在转向
        if (auto* chef = actor->getChildByTag(kChefTag)) {
            static_cast<cocos2d::Sprite*>(chef)->setFlippedX(player.facing == Facing::kLeft);
        }

        // 手里拿着的东西，举在头顶
        const ItemState* held = (state && player.heldItem != kNoItem) ? state->findItem(player.heldItem) : nullptr;
        auto* heldIcon = actor->getChildByTag(kHeldTag);
        if (held) {
            const char* path = ItemIconPath(*held, *state);
            if (!heldIcon || heldIcon->getName() != path) {
                if (heldIcon) {
                    heldIcon->removeFromParent();
                }
                heldIcon = CreateFoodSprite(path, 24.0f);
                if (heldIcon) {
                    heldIcon->setName(path);
                    actor->addChild(heldIcon, 4, kHeldTag);
                }
            }
            if (heldIcon) {
                heldIcon->setPosition(0.0f, 30.0f);
                heldIcon->setVisible(true);
            }
        } else if (heldIcon) {
            heldIcon->setVisible(false);
        }

        // 面前有目标工位时，把它框出来
        if (player.target.HasTarget()) {
            auto* highlight = highlightNode_->getChildByTag(tag);
            if (!highlight) {
                highlight = CreateFoodSprite("ui/highlight.png", kTileSize);
                if (highlight) {
                    highlight->setTag(tag);
                    highlightNode_->addChild(highlight, 0);
                }
            }
            if (highlight) {
                const auto bounds = highlight->getContentSize();
                const float baseScale = kTileSize / std::max(bounds.width, bounds.height);
                highlight->setColor(ToColor3B(PlayerHighlightColor(player.player)));
                highlight->setPosition(CellCenter(player.target.cell));
                highlight->setScale(baseScale * (1.0f + 0.05f * pulse));
                highlight->setOpacity(static_cast<GLubyte>(150.0f + 90.0f * pulse));
                highlight->setVisible(true);
            }
        }
    }
}

void KitchenScene::AnimateAction(PlayerId player, bool success) {
    auto* actor = actorNode_->getChildByTag(static_cast<int>(player));
    if (!actor) {
        return;
    }
    auto* chefNode = actor->getChildByTag(kChefTag);
    if (!chefNode) {
        return;
    }
    auto* chef = static_cast<cocos2d::Sprite*>(chefNode);
    const auto bounds = chef->getContentSize();
    const float base = kChefSize / std::max(bounds.width, bounds.height);
    chef->stopAllActions();
    chef->setPosition(kChefPosition);
    chef->setScale(base);
    if (success) {
        // 操作成功：厨师弹一下
        chef->runAction(cocos2d::Sequence::create(
            cocos2d::ScaleTo::create(0.07f, base * 1.22f),
            cocos2d::EaseBackOut::create(cocos2d::ScaleTo::create(0.24f, base)),
            nullptr));
    } else {
        // 操作失败：左右晃一下，表示"这里不行"
        chef->runAction(cocos2d::Sequence::create(
            cocos2d::MoveBy::create(0.045f, cocos2d::Vec2(4.0f, 0.0f)),
            cocos2d::MoveBy::create(0.08f, cocos2d::Vec2(-8.0f, 0.0f)),
            cocos2d::MoveBy::create(0.045f, cocos2d::Vec2(4.0f, 0.0f)),
            cocos2d::CallFunc::create([chef, base]() {
                chef->setPosition(kChefPosition);
                chef->setScale(base);
            }),
            nullptr));
    }
}

void KitchenScene::SpawnScorePop(const CommandOutcome& outcome, const GameSnapshot& state) {
    // 从出餐口上方冒出得分；找不到出餐口就从地图正中冒出来。
    cocos2d::Vec2 origin(map_->cols * kTileSize * 0.5f, map_->rows * kTileSize * 0.5f);
    for (const auto& view : state.stations) {
        if (view.state.kind != StationKind::kServingBin) {
            continue;
        }
        if (map_->IsInside(view.cell.col, view.cell.row)) {
            origin = CellCenter(view.cell);
            break;
        }
    }
    std::string text = "+" + std::to_string(outcome.scoreDelta) + " 分";
    if (outcome.comboBonus > 0) {
        text += "\n连击 x" + std::to_string(outcome.comboCount) + "  +" +
                std::to_string(outcome.comboBonus) + " 分";
    }
    auto* label = cocos2d::Label::createWithSystemFont(text, kSceneFont, 28);
    label->setAlignment(cocos2d::TextHAlignment::CENTER);
    label->setTextColor(cocos2d::Color4B(255, 224, 120, 255));
    label->enableShadow(cocos2d::Color4B(0, 0, 0, 140), cocos2d::Size(0, -2), 2);
    label->setPosition(origin + cocos2d::Vec2(0.0f, 26.0f));
    floatTextNode_->addChild(label);
    label->runAction(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(0.10f, 1.15f),
        cocos2d::ScaleTo::create(0.10f, 1.0f),
        cocos2d::Spawn::create(cocos2d::MoveBy::create(0.85f, cocos2d::Vec2(0.0f, 46.0f)),
                               cocos2d::FadeOut::create(0.85f), nullptr),
        cocos2d::RemoveSelf::create(),
        nullptr));
}

void KitchenScene::RefreshHint() {
    if (!hintLabel_) {
        return;
    }
    const auto& player = players_.Players().front();
    const auto* target = map_->FindStationById(player.target.station);
    std::string text = "WASD 移动 / 空格 互动   格子(" + std::to_string(player.cell.col) +
                       "," + std::to_string(player.cell.row) + ")  目标=";
    text += target ? "#" + std::to_string(target->id) + "(" + StationKindName(target->kind) + ")" : "无";
    text += player.IsHandEmpty() ? "  手里=空" : "  手里=物品#" + std::to_string(player.heldItem);
    hintLabel_->setString(paused_ ? text + "   [已暂停]" : text);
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
    if (map_ == nullptr) {
        return;
    }
    animationTime_ += deltaSeconds;
    if (paused_) {
        // 联机时暂停期间也要收发消息（主机要收到"继续"，客户端要收到新快照）。
        // 还要把最新快照交给界面：主机恢复、重开或结束时，这边的弹窗要能自动关掉或切换。
        if (session_) {
            session_->advance(0.0);
            if (observe_) {
                observe_(0.0f, session_->snapshot(), nullptr);
            }
        }
        return;
    }

    if (!session_) {
        // 预览模式只测试移动和交互距离，不推进正式对局。
        const auto command = input_.ConsumeCommand(1, ++sequenceCounter_);
        players_.Update(deltaSeconds, {command});
        bool interacted = false;
        bool success = false;
        if (command.interactPressed) {
            const auto target = players_.GetTarget(1);
            const auto reason = players_.CanInteractWith(1, target.station);
            CCLOG("Preview: station=%d, %s", target.station, PlayerDenialName(reason));
            interacted = true;
            success = reason == PlayerDenialReason::kNone;
        }
        RefreshHint();
        RefreshPlayers(players_.Players());
        if (interacted) {
            AnimateAction(1, success);
        }
        return;
    }

    // 收集这台电脑控制的玩家的命令：单人只有 1 号，同屏双人 1、2 号都有，
    // 联机时只处理自己控制的那一个（localPlayerMask_ 决定）。
    const std::size_t playerCount = GetPlayers().PlayerCount();
    std::vector<PlayerCommand> localCommands;
    for (std::size_t i = 0; i < playerCount; ++i) {
        const PlayerId id = static_cast<PlayerId>(i + 1);
        if ((localPlayerMask_ & (1u << (id - 1))) == 0) {
            continue;
        }
        PlayerCommand command = input_.ConsumeCommand(id, ++sequenceCounter_);
        session_->setMovement(command);
        localCommands.push_back(command);
    }

    // 先移动、计时，再按移动后的目标处理这一帧按下的交互键。
    session_->advance(deltaSeconds);
    CommandOutcome outcome;
    bool hasOutcome = false;
    PlayerId outcomePlayer = kNoPlayer;
    for (const auto& command : localCommands) {
        if (command.interactPressed) {
            outcome = session_->submit(command);
            hasOutcome = true;
            outcomePlayer = command.player;
        }
    }
    // 联机客户端：主机回传的操作结果可能晚几帧到（默认算在本地操控的玩家头上）
    CommandOutcome remoteOutcome;
    if (session_->takePendingOutcome(remoteOutcome)) {
        outcome = remoteOutcome;
        hasOutcome = true;
        if (outcomePlayer == kNoPlayer && !localCommands.empty()) {
            outcomePlayer = localCommands.front().player;
        }
    }

    // 角色、高亮、工位和订单栏共用这一帧的快照，画完再通知界面。
    const GameSnapshot state = session_->snapshot();
    RefreshStations(state);
    RefreshItems(state);
    RefreshPlayers(state.players, &state);
    if (hasOutcome && outcomePlayer != kNoPlayer) {
        AnimateAction(outcomePlayer, outcome.action.success);
        if (outcome.action.success && outcome.completedOrder) {
            SpawnScorePop(outcome, state);
        }
    }
    if (observe_) {
        observe_(deltaSeconds, state, hasOutcome ? &outcome : nullptr);
    }
}

void KitchenScene::attachHud(cocos2d::Node* hudNode) {
    if (hudNode) {
        addChild(hudNode, 10, "hud");
    }
}

}  // namespace overcooked
