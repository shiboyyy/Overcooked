// 顺着 CreateMainMenuScene → mainMenu → showLevelSelect → startKitchen 阅读。
// 游戏规则由 GameSession 判断，这里负责显示快照和把按钮点击转成请求。
// 联机部分：主菜单 → LAN Multiplayer → Host / Join 两个大厅，
// 主机和客户端各用一个实现了 GameSession 的联机会话（NetHostSession / NetClientSession）。
#include "GameUi.h"
#include "FoodPresentation.h"
#include "GameSession.h"
#include "GameSnapshot.h"
#include "KitchenScene.h"
#include "LevelEditorScene.h"
#include "NetSession.h"
#include "Recipe.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <memory>
#include <utility>

namespace overcooked {

const char* IngredientName(IngredientKind ingredient) {
    return GetFoodVisual(ingredient).label;
}

namespace {

using namespace cocos2d;

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
const char* kFont = "Microsoft YaHei";
#else
const char* kFont = "Arial";
#endif

Label* AddText(Node& parent, const std::string& text, float size,
               float x, float y, bool leftAligned = false) {
    auto* label = Label::createWithSystemFont(text, kFont, size);
    label->setPosition(x, y);
    if (leftAligned) {
        label->setAnchorPoint(Vec2(0, 0.5f));
    }
    parent.addChild(label);
    return label;
}

Menu* AddButton(Node& parent, const std::string& title, float x, float y,
               const ccMenuCallback& action) {
    auto* label = Label::createWithSystemFont(title, kFont, 23);
    label->setColor(Color3B(126, 228, 202));
    auto* item = MenuItemLabel::create(label, action);
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(x, y);
    parent.addChild(menu);
    return menu;
}

Scene* MakeScreen() {
    auto* scene = Scene::create();
    scene->addChild(LayerColor::create(Color4B(19, 29, 43, 255)), -1);
    return scene;
}

std::string Seconds(double seconds) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(0) << std::ceil(std::max(0.0, seconds)) << 's';
    return text.str();
}

std::string Feedback(const CommandOutcome& outcome) {
    if (outcome.completedOrder) {
        std::string text = "Order delivered! +" + std::to_string(outcome.scoreDelta) + " points";
        if (outcome.comboBonus > 0) {
            text += "  (COMBO x" + std::to_string(outcome.comboCount) +
                    ", +" + std::to_string(outcome.comboBonus) + " bonus)";
        }
        return text;
    }
    if (outcome.action.success) {
        return {};
    }
    if (outcome.action.playerReason != PlayerDenialReason::kNone) {
        return PlayerDenialName(outcome.action.playerReason);
    }
    switch (outcome.action.actionReason) {
        case ActionDenialReason::kNone: return {};
        case ActionDenialReason::kInvalidItem: return "Item unavailable.";
        case ActionDenialReason::kInvalidStation: return "Station unavailable.";
        case ActionDenialReason::kStationOccupied: return "This station is occupied.";
        case ActionDenialReason::kStationEmpty: return "This station is empty.";
        case ActionDenialReason::kWrongItem: return "This station needs a different item.";
        case ActionDenialReason::kWrongIngredient: return "Check the ingredient and its preparation.";
        case ActionDenialReason::kAlreadyChopped: return "Already chopped.";
        case ActionDenialReason::kAlreadyCooked: return "Already cooked.";
        case ActionDenialReason::kProcessing: return "Still processing. Wait for the green bar.";
        case ActionDenialReason::kBurnt: return "Burnt. Take it to the trash.";
        case ActionDenialReason::kPlateFull: return "The plate is full.";
        case ActionDenialReason::kDuplicateIngredient: return "This ingredient is already on the plate.";
        case ActionDenialReason::kDishIncomplete: return "That plate does not make a complete dish.";
        case ActionDenialReason::kWrongOrder: return "No current order asks for that dish.";
        case ActionDenialReason::kOrderExpired: return "That order has expired.";
        case ActionDenialReason::kConsumeFailed: return "Could not serve the plate. Try again.";
        case ActionDenialReason::kItemLimitReached: return "Item limit reached.";
        case ActionDenialReason::kGameNotRunning: return "The round is over.";
    }
    return {};
}

std::string ItemText(const GameSnapshot& state, ItemId id) {
    const auto* item = state.findItem(id);
    if (!item) {
        return "empty";
    }
    if (item->kind == ItemKind::Ingredient) {
        return GetFoodVisual(*item).label;
    }
    // 玩家拿着的是盘子。按盘号找到内容，再把食材编号翻译成人能读懂的名称。
    for (const auto& plate : state.plates) {
        if (plate.plateId != id) {
            continue;
        }
        if (plate.contents.ingredients.empty()) {
            return "Empty plate";
        }
        std::string text = "Plate";
        for (ItemId ingredientId : plate.contents.ingredients) {
            const auto* ingredient = state.findItem(ingredientId);
            if (!ingredient || ingredient->kind != ItemKind::Ingredient) {
                return "Plate (contents unavailable)";
            }
            text += std::string(" | ") + GetFoodVisual(*ingredient).label;
        }
        return text;
    }
    return "Plate (contents unavailable)";
}

void SetText(Label& label, const std::string& text) {
    if (label.getString() != text) {
        label.setString(text);
    }
}

void AddFoodIcon(Node& parent, const char* path, float size, float x, float y) {
    if (!path || !*path || !FileUtils::getInstance()->isFileExist(path)) {
        return;
    }
    if (auto* icon = Sprite::create(path)) {
        const auto bounds = icon->getContentSize();
        icon->setScale(size / std::max(bounds.width, bounds.height));
        icon->setPosition(x, y);
        parent.addChild(icon);
    }
}

// 节点由场景树持有，HUD 统一管理文字、反馈的寿命和弹窗。
struct Hud {
    Node* root = nullptr;
    Node* overlay = nullptr;
    bool overlayIsResult = false;
    Menu* pauseButton = nullptr;
    Label* stats = nullptr;
    Label* combo = nullptr;
    Node* orderList = nullptr;
    Node* handIcons[2] = {nullptr, nullptr};
    Label* handLabels[2] = {nullptr, nullptr};
    std::string handIconPath[2];
    std::vector<OrderId> visibleOrderIds;
    std::vector<Label*> orderTimers;
    bool orderListInitialized = false;
    Label* feedback = nullptr;
    RecipeLookup lookup;
    float feedbackTime = 0.0f;

    // 订单列表变化时才重新排版，每帧只刷新剩余秒数。
    void refreshOrders(const GameSnapshot& state) {
        std::vector<OrderId> activeIds;
        for (const auto& order : state.orders) {
            if (order.status == OrderStatus::Active) {
                activeIds.push_back(order.orderId);
            }
        }
        if (!orderListInitialized || activeIds != visibleOrderIds) {
            orderListInitialized = true;
            visibleOrderIds = std::move(activeIds);
            orderList->removeAllChildren();
            orderTimers.clear();
            float y = 0.0f;
            for (const auto& order : state.orders) {
                if (order.status == OrderStatus::Active) {
                    orderTimers.push_back(addOrder(order, y));
                    y -= 78.0f;
                }
            }
            if (orderTimers.empty()) {
                AddText(*orderList, "No active orders", 14, 0, 0, true);
            }
        }
        std::size_t index = 0;
        for (const auto& order : state.orders) {
            if (order.status == OrderStatus::Active) {
                SetText(*orderTimers[index++], Seconds(order.remainingSeconds));
            }
        }
    }

    Label* addOrder(const OrderInfo& order, float y) {
        const auto* recipe = lookup ? lookup(order.recipeId) : nullptr;
        const auto title = recipe ? FormatBurgerOrder(*recipe, order.points)
            : "Recipe " + std::to_string(order.recipeId) + " +" + std::to_string(order.points);
        AddFoodIcon(*orderList, GetBurgerIcon(order.recipeId), 32, 16, y - 4);
        AddText(*orderList, title, 16, 36, y, true);
        auto* timer = AddText(*orderList, "", 14, 207, y);
        timer->setAnchorPoint(Vec2(1, 0.5f));

        // 两列列出加工要求，为四种原料的豪华汉堡保留两行。
        if (recipe) {
            for (std::size_t i = 0; i < recipe->ingredients.size(); ++i) {
                const auto& part = recipe->ingredients[i];
                const auto visual = GetFoodVisual(part.ingredient, part.cutState, part.heatState);
                const float x = static_cast<float>(i % 2) * 105.0f;
                const float lineY = y - 29.0f - static_cast<float>(i / 2) * 20.0f;
                AddFoodIcon(*orderList, visual.iconPath, 19, x + 9, lineY);
                AddText(*orderList, visual.label, 11, x + 21, lineY, true);
            }
        }
        return timer;
    }

    void refreshHand(const GameSnapshot& state, int index, ItemId id, bool visible) {
        if (!handLabels[index] || !handIcons[index]) {
            return;
        }
        handLabels[index]->setVisible(visible);
        handIcons[index]->setVisible(visible);
        if (!visible) {
            return;
        }
        const auto* item = state.findItem(id);
        const char* path = item ? GetFoodVisual(*item).iconPath : "";
        if (handIconPath[index] != path) {
            handIconPath[index] = path;
            handIcons[index]->removeAllChildren();
            AddFoodIcon(*handIcons[index], path, 22, 0, 0);
        }
        SetText(*handLabels[index], "P" + std::to_string(index + 1) + "  " + ItemText(state, id));
    }

    void message(const std::string& text, bool success = true) {
        feedbackTime = text.empty() ? 0.0f : 3.0f;
        feedback->setColor(success ? Color3B(126, 228, 202) : Color3B(255, 185, 130));
        SetText(*feedback, text);
    }

    void updateFeedback(float delta) {
        if (feedbackTime <= 0.0f || !std::isfinite(delta) || delta <= 0.0f) {
            return;
        }
        feedbackTime -= delta;
        if (feedbackTime <= 0.0f) {
            message("");
        }
    }

    void closeOverlay() {
        overlay->removeFromParent();
        overlay = nullptr;
        overlayIsResult = false;
        pauseButton->setVisible(true);
    }
};

class CocosGameUi final : public GameUi, public std::enable_shared_from_this<CocosGameUi> {
public:
    Scene* mainMenu() {
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        // 标题两边放厨师和汉堡图标，一眼能看出是厨房游戏
        AddFoodIcon(*scene, "icons/chef1.png", 64, x - 210, size.height * 0.74f);
        AddText(*scene, "Overcooked", 58, x, size.height * 0.74f);
        AddFoodIcon(*scene, "icons/burger.png", 64, x + 210, size.height * 0.74f);

        // 按钮会在 mainMenu 返回以后才被点击。保存控制器的共享指针，让它活到回调结束。
        const auto self = shared_from_this();
        AddButton(*scene, "Play  (Solo / 2 Players Co-op)", x, size.height * 0.52f,
            [self](Ref*) { self->openLevelSelect(); });
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
        // 本轮联机交付面向两台 Windows 电脑。其他平台仍可进入本地玩法。
        AddButton(*scene, "Windows LAN", x, size.height * 0.42f,
            [self](Ref*) { self->openLanMenu(); });
#endif
        AddButton(*scene, "Level editor", x, size.height * 0.32f,
            [self](Ref*) { self->openLevelEditor(); });
        AddText(*scene, "P1: WASD + Space    |    P2: Arrows + Enter", 15, x, size.height * 0.245f);
        AddButton(*scene, "Quit", x, size.height * 0.19f,
            [](Ref*) { Director::getInstance()->end(); });
        AddText(*scene, "At Plate, press Space twice with empty hands to set down a new plate.", 13, x, size.height * 0.09f);
        return scene;
    }

    void showMainMenu() override {
        stopKitchen();
        resetNetworkSessions();
        Director::getInstance()->replaceScene(mainMenu());
    }

    void showLevelSelect(const std::vector<LevelConfig>& levels, GameSession& session) override {
        // 只停掉厨房，不碰 session：它可能就是联机主机的 hostSession_
        stopKitchen();
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddText(*scene, "Select a kitchen", 36, x, size.height - 56);
        auto* feedback = AddText(*scene, "", 16, x, 52);
        auto self = shared_from_this();
        // 玩家数开关：点上面的按钮切换，再点关卡就按当前人数开局。
        auto mode = std::make_shared<int>(1);
        auto* modeLabel = AddText(*scene, "Mode: 1 Player", 16, x, size.height - 142);
        modeLabel->setColor(Color3B(255, 210, 90));
        AddButton(*scene, "1 Player", x - 120, size.height - 108, [mode, modeLabel](Ref*) {
            *mode = 1;
            modeLabel->setString("Mode: 1 Player");
        });
        AddButton(*scene, "2 Players (Co-op)", x + 120, size.height - 108, [mode, modeLabel](Ref*) {
            *mode = 2;
            modeLabel->setString("Mode: 2 Players (Co-op) - P1 WASD+Space, P2 Arrows+Enter");
        });

        // 2 列 × N 行的关卡卡片
        for (std::size_t i = 0; i < levels.size(); ++i) {
            const auto& level = levels[i];
            const float cx = (i % 2 == 0) ? size.width * 0.27f : size.width * 0.73f;
            const float cy = size.height - 215.0f - static_cast<float>(i / 2) * 132.0f;
            auto* card = LayerColor::create(Color4B(28, 44, 64, 255), 400, 112);
            card->setPosition(cx - 200, cy - 56);
            scene->addChild(card, -1);
            AddButton(*scene, level.displayName, cx, cy + 26,
                [self, level, &session, feedback, mode](Ref*) {
                    LevelConfig chosen = level;
                    chosen.playerCount = *mode;
                    if (!self->startKitchen(chosen, session)) {
                        feedback->setString("Unable to load this kitchen.");
                    }
                });
            AddText(*scene, Seconds(level.durationSeconds) + "  |  Target " +
                    std::to_string(level.targetScore) + " pts  |  Map " + std::to_string(level.mapId),
                    14, cx, cy - 4);
            // 这一关会出现的菜：图标 + 菜名（最多显示 3 个）
            float iconX = cx - 108.0f;
            int shown = 0;
            for (const auto& spawn : level.schedule) {
                if (shown >= 3) break;
                const auto* recipe = GetRecipe(spawn.recipeId);
                if (!recipe) continue;
                AddFoodIcon(*scene, GetBurgerIcon(spawn.recipeId), 24, iconX, cy - 32);
                AddText(*scene, recipe->name, 11, iconX + 14, cy - 32, true);
                iconX += 86.0f;
                ++shown;
            }
        }
        AddButton(*scene, "Back", x, 92, [self](Ref*) { self->showMainMenu(); });
        // 联机主机停留在选关界面时继续轮询网络：客户端随时可以连进来（或重连）
        if (hostSession_) {
            scene->schedule([self](float) {
                if (self->hostSession_) {
                    self->hostSession_->advance(0.0);
                }
            }, "lan_host_levelselect_poll");
        }
        Director::getInstance()->replaceScene(scene);
    }

    void attachHud(Node& parent, RecipeLookup lookup) override {
        detachHud();
        hud_.lookup = std::move(lookup);
        auto* root = Node::create();
        hud_.root = root;
        auto* background = EventListenerCustom::create("overcooked.background", [this](EventCustom*) {
            if (!kitchen_ || !session_) return;
            if (clientSession_) {
                // 客机切后台只停本机角色。动画恢复后，由主机快照决定是否继续。
                kitchen_->SetPaused(true);
                clientSession_->setMovement(PlayerCommand());
                clientSession_->advance(0.0);
            } else {
                setPauseMenuVisible(true, *session_);
            }
        });
        parent.getEventDispatcher()->addEventListenerWithSceneGraphPriority(background, root);
        parent.addChild(root, 20);
        const auto size = parent.getContentSize();
        const float left = size.width - kSidebarWidth;
        auto* panel = LayerColor::create(Color4B(23, 35, 51, 255), kSidebarWidth, size.height);
        panel->setPosition(left, 0);
        root->addChild(panel);

        // 左上：时间、分数；下面一行连击
        AddFoodIcon(*root, "icons/stopwatch.png", 22, 22, size.height - 30);
        hud_.stats = AddText(*root, "", 20, 40, size.height - 30, true);
        hud_.combo = AddText(*root, "", 18, 18, size.height - 62, true);
        hud_.combo->setColor(Color3B(255, 210, 90));

        // 右上：订单列表
        AddFoodIcon(*root, "icons/bento.png", 22, left + 26, size.height - 30);
        AddText(*root, "Current orders", 22, left + 44, size.height - 30, true);
        hud_.orderList = Node::create();
        hud_.orderList->setPosition(left + 15, size.height - 78);
        root->addChild(hud_.orderList);

        // 右侧栏下方：两名玩家的手持（1 号、2 号各一行）
        for (int i = 0; i < 2; ++i) {
            const float y = 196.0f - i * 26.0f;
            hud_.handIcons[i] = Node::create();
            hud_.handIcons[i]->setPosition(left + 24, y);
            root->addChild(hud_.handIcons[i]);
            hud_.handLabels[i] = AddText(*root, "", 13, left + 38, y, true);
            hud_.handLabels[i]->setWidth(190.0f);
            hud_.handLabels[i]->setOverflow(Label::Overflow::CLAMP);
            hud_.handLabels[i]->setHorizontalAlignment(TextHAlignment::LEFT);
        }
        hud_.feedback = AddText(*root, "", 13, left + 16, 144, true);
        hud_.feedback->setWidth(206.0f);
        hud_.feedback->setOverflow(Label::Overflow::CLAMP);
        hud_.feedback->setHorizontalAlignment(TextHAlignment::LEFT);

        AddText(*root, "WASD Move | SPACE Use", 13, 18, 100, true);
        AddText(*root, "Co-op P2: Arrows | ENTER", 13, 18, 80, true);
        hud_.pauseButton = AddButton(*root, "Pause", left + kSidebarWidth / 2, 40,
            [this](Ref*) { setPauseMenuVisible(true, *session_); });
    }

    void detachHud() override {
        if (hud_.root) {
            hud_.root->removeFromParent();
            hud_ = Hud();
        }
    }

    void refreshHud(const GameSnapshot& state) override {
        if (!hud_.root) {
            return;
        }
        SetText(*hud_.stats, Seconds(state.remainingSeconds) + "   " +
                std::to_string(state.score) + " / " + std::to_string(state.targetScore));
        // 和 develop 一致，最后十秒用红色提醒。
        hud_.stats->setColor(state.remainingSeconds <= 10.0 ? Color3B(255, 110, 110)
                                                            : Color3B(255, 255, 255));
        if (state.comboCount >= 2) {
            SetText(*hud_.combo, "COMBO x" + std::to_string(state.comboCount));
        } else {
            SetText(*hud_.combo, "");
        }
        const int playerCount = static_cast<int>(state.players.size());
        for (int i = 0; i < 2; ++i) {
            const bool visible = i < playerCount;
            const ItemId hand = visible ? state.players[static_cast<std::size_t>(i)].heldItem : kNoItem;
            hud_.refreshHand(state, i, hand, visible);
        }
        hud_.refreshOrders(state);
    }

    void showActionFeedback(const CommandOutcome& outcome) override {
        const auto message = Feedback(outcome);
        if (hud_.root && (outcome.action.success || !message.empty())) {
            hud_.message(message, outcome.action.success);
        }
    }

    void setPauseMenuVisible(bool visible, GameSession& session) override {
        if (!kitchen_ || !hud_.root || &session != session_) {
            return;
        }

        // 两种弹窗都遮住厨房，但只有暂停页允许继续。重复点击不改变当前状态。
        const auto phase = session.snapshot().phase;
        if (visible && !hud_.overlay && phase == RoundPhase::Running) {
            session.pause();
            if (!clientSession_) openOverlay(nullptr);
        } else if (!visible && hud_.overlay && !hud_.overlayIsResult && phase == RoundPhase::Paused) {
            session.resume();
            if (!clientSession_) {
                hud_.closeOverlay();
                kitchen_->SetPaused(false);
            }
        }
    }

    void showResult(const RoundResult& result, GameSession& session) override {
        if (!kitchen_ || !hud_.root || &session != session_) {
            return;
        }
        // 重开后旧局的结果不应盖住新厨房；同一局结果只弹一次。
        if (result.roundId == shownResultRound_) {
            return;
        }
        const auto state = session.snapshot();
        if (state.phase == RoundPhase::Finished && state.roundId == result.roundId) {
            if (hud_.overlay) hud_.closeOverlay();
            shownResultRound_ = result.roundId;
            openOverlay(&result);
        }
    }

private:
    void openLevelEditor() {
        auto self = shared_from_this();
        auto* editor = CreateLevelEditorScene(editorDraft_,
            [self](const LevelConfig& level) {
                if (!self->startKitchen(level, *self->localSession_)) return false;
                self->editorDraft_ = level;
                self->playingEditorDraft_ = true;
                return true;
            },
            [self] { self->showMainMenu(); });
        if (editor) Director::getInstance()->replaceScene(editor);
    }

    void openLevelSelect() {
        // 联机客户端没有选关权：回去就等于离开联机
        if (clientSession_) {
            showMainMenu();
            return;
        }
        if (playingEditorDraft_) {
            stopKitchen();
            openLevelEditor();
            return;
        }
        showLevelSelect(DefaultLevels(), *session_);
    }

    // 停掉当前厨房（如果有），但不动联机会话
    void stopKitchen() {
        if (kitchen_) {
            kitchen_->SetPaused(true);
            detachHud();
            if (session_) {
                session_->leaveLevel();
            }
            kitchen_ = nullptr;
        }
        shownResultRound_ = kNoRound;
        requestedRestartRound_ = kNoRound;
        playingEditorDraft_ = false;
    }

    // 离开联机：把联机会话收掉，回到本地会话
    void resetNetworkSessions() {
        hostSession_.reset();
        clientSession_.reset();
        session_ = localSession_.get();
    }

    bool startKitchen(const LevelConfig& level, GameSession& session) {
        if (kitchen_ || !session.startLevel(level)) {
            return false;
        }
        // 联机主机只控制 1 号玩家；单机/同屏双人两个都控制
        const unsigned int mask = (dynamic_cast<NetHostSession*>(&session) != nullptr) ? 0x1u : 0x3u;
        auto self = shared_from_this();
        kitchen_ = KitchenScene::createForSession(session, level.mapId,
            [self](float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
                self->onFrame(delta, state, outcome);
            }, mask);
        if (!kitchen_) {
            session.leaveLevel();
            return false;
        }
        session_ = &session;
        kitchen_->addChild(LayerColor::create(Color4B(19, 29, 43, 255)), -1);
        attachHud(*kitchen_, GetRecipe);
        refreshHud(session.snapshot());
        Director::getInstance()->replaceScene(kitchen_);
        return true;
    }

    // 联机客户端：等主机发来开局消息后进入厨房，只控制 2 号玩家
    bool startClientKitchen(MapId mapId) {
        if (kitchen_ || !clientSession_) {
            return false;
        }
        auto self = shared_from_this();
        kitchen_ = KitchenScene::createForSession(*clientSession_, mapId,
            [self](float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
                self->onFrame(delta, state, outcome);
            }, 0x2u);
        if (!kitchen_) {
            return false;
        }
        session_ = clientSession_.get();
        kitchen_->addChild(LayerColor::create(Color4B(19, 29, 43, 255)), -1);
        attachHud(*kitchen_, GetRecipe);
        refreshHud(session_->snapshot());
        Director::getInstance()->replaceScene(kitchen_);
        return true;
    }

    void onFrame(float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
        if (!hud_.root) {
            return;
        }
        // 联机客户端：掉线或主机退出时回到主菜单
        if (clientSession_ && !clientSession_->IsConnected()) {
            showMainMenu();
            return;
        }
        if (hostSession_ || clientSession_) {
            // 两端都能发请求，等房主快照确认之后再改变弹窗。
            if (state.phase == RoundPhase::Paused && !hud_.overlay) {
                openOverlay(nullptr);
            } else if (state.phase == RoundPhase::Running && kitchen_->IsPaused()) {
                const bool sameResult = hud_.overlayIsResult && shownResultRound_ == state.roundId;
                if (!sameResult) {
                    if (hud_.overlay) hud_.closeOverlay();
                    kitchen_->SetPaused(false);
                    hud_.message("");
                }
            }
        }
        // 先更新上一条提示，再显示本帧的新结果，让新提示完整保留 3 秒。
        hud_.updateFeedback(delta);
        if (outcome && state.phase == RoundPhase::Running) {
            showActionFeedback(*outcome);
        }
        refreshHud(state);
        RoundResult result;
        if (state.phase == RoundPhase::Finished && session_->tryGetResult(result)) {
            showResult(result, *session_);
        }
    }

    // 暂停页和结算页共用重开与返回按钮。只有结算页传入本局结果。
    void openOverlay(const RoundResult* result) {
        kitchen_->SetPaused(true);
        const auto size = kitchen_->getContentSize();
        const float x = size.width / 2;
        auto* panel = LayerColor::create(Color4B(11, 19, 31, 240), size.width, size.height);
        hud_.overlay = panel;
        hud_.overlayIsResult = result != nullptr;
        hud_.root->addChild(panel, 1);
        hud_.pauseButton->setVisible(false);
        if (result) {
            AddFoodIcon(*panel, result->reachedTarget ? "icons/trophy.png" : "icons/cross.png",
                        72, x, size.height * 0.80f);
            const char* title = result->reachedTarget ? "Target reached!" : "Target missed";
            AddText(*panel, title, 40, x, size.height * 0.68f);
            AddText(*panel, "Final score  " + std::to_string(result->finalScore) + " / " +
                    std::to_string(result->targetScore), 24, x, size.height * 0.55f);
        } else {
            AddText(*panel, "Paused", 40, x, size.height * 0.68f);
            AddButton(*panel, "Resume", x, size.height * 0.52f,
                [this](Ref*) { setPauseMenuVisible(false, *session_); });
        }
        AddButton(*panel, result ? "Play again" : "Restart round", x, size.height * 0.42f,
            [this](Ref*) { restartFromOverlay(); });
        const char* backLabel = clientSession_ ? "Leave game" : (playingEditorDraft_ ? "Level editor" : "Level select");
        AddButton(*panel, backLabel, x, size.height * 0.32f,
            [this](Ref*) { openLevelSelect(); });
    }

    void restartFromOverlay() {
        // 第一次重开会移除弹窗，后续点击不能再重置刚开始的那一局。
        if (!kitchen_ || !hud_.overlay) {
            return;
        }
        const RoundId currentRound = session_->snapshot().roundId;
        if (clientSession_ && currentRound == requestedRestartRound_) return;
        if (!session_->restartLevel()) {
            // 沿用同一条提示，连续失败也不会叠加文字节点。
            if (!hud_.overlay->getChildByName("restartError")) {
                AddText(*hud_.overlay, "Unable to restart. Please select a level.", 17,
                        kitchen_->getContentSize().width / 2, 80)->setName("restartError");
            }
            return;
        }

        if (clientSession_) {
            // 点一次就等房主回新局号，连点不会重复发重开请求。
            requestedRestartRound_ = currentRound;
            return;
        }
        // 新局已经是 Running。只恢复场景输入，避免把“重开”当作“继续”。
        hud_.closeOverlay();
        hud_.message("");
        kitchen_->SetPaused(false);
        refreshHud(session_->snapshot());
    }

    // ---------------------------------------------------------------------
    // 联机界面：主菜单 → LAN Multiplayer → Host / Join
    // ---------------------------------------------------------------------
    void openLanMenu() {
        stopKitchen();
        resetNetworkSessions();
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddFoodIcon(*scene, "icons/globe.png", 52, x - 190, size.height * 0.80f);
        AddText(*scene, "Windows LAN", 38, x, size.height * 0.80f);
        AddFoodIcon(*scene, "icons/gamepad.png", 52, x + 190, size.height * 0.80f);
        auto self = shared_from_this();
        AddButton(*scene, "Host a game (you are Player 1)", x, size.height * 0.56f,
            [self](Ref*) { self->startHosting(); });
        AddButton(*scene, "Join a game (you are Player 2)", x, size.height * 0.44f,
            [self](Ref*) { self->showJoinScreen(); });
        AddText(*scene, "Same game version and local network on both Windows PCs.", 15, x, size.height * 0.30f);
        AddText(*scene, "Testing on one PC: host in one window, join 127.0.0.1 in another.", 14, x, size.height * 0.26f);
        AddButton(*scene, "Back", x, 90, [self](Ref*) { self->showMainMenu(); });
        Director::getInstance()->replaceScene(scene);
    }

    void startHosting() {
        stopKitchen();
        resetNetworkSessions();
        hostSession_.reset(new NetHostSession());
        if (!hostSession_->StartListening()) {
            showMessageScreen("Could not listen on port " + std::to_string(net::kDefaultPort) + "\nIs another game already hosting?");
            return;
        }
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddText(*scene, "Hosting a LAN game", 34, x, size.height - 100);
        AddText(*scene, "Your IP address:", 18, x, size.height - 190);
        AddText(*scene, NetHostSession::LocalAddresses(), 26, x, size.height - 228);
        AddText(*scene, "Port: " + std::to_string(net::kDefaultPort), 18, x, size.height - 266);
        AddText(*scene, "Waiting for Player 2 to join...", 20, x, size.height - 330);
        auto self = shared_from_this();
        AddButton(*scene, "Cancel", x, 100, [self](Ref*) { self->showMainMenu(); });
        // 每帧看一眼：先轮询网络（accept 新连接），有客户端连进来就进入选关
        scene->schedule([self](float) {
            if (!self->hostSession_) {
                return;
            }
            self->hostSession_->advance(0.0);  // 轮询网络：接受新连接
            if (self->hostSession_->HasClient()) {
                self->showLevelSelect(DefaultLevels(), *self->hostSession_);
            }
        }, "lan_host_poll");
        Director::getInstance()->replaceScene(scene);
    }

    void showMessageScreen(const std::string& message) {
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        AddText(*scene, message, 22, size.width / 2, size.height / 2 + 20);
        auto self = shared_from_this();
        AddButton(*scene, "Back", size.width / 2, 120, [self](Ref*) { self->showMainMenu(); });
        Director::getInstance()->replaceScene(scene);
    }

    void showJoinScreen() {
        stopKitchen();
        resetNetworkSessions();
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddText(*scene, "Join a LAN game", 34, x, size.height - 90);
        AddText(*scene, "Type the host's IP address, then press Enter.", 16, x, size.height - 150);
        auto ip = std::make_shared<std::string>("127.0.0.1");
        auto* ipText = AddText(*scene, *ip, 32, x, size.height - 230);
        ipText->setColor(Color3B(255, 220, 120));
        AddText(*scene, "Digits and '.' to edit  |  Backspace to delete  |  Enter to connect",
                14, x, size.height - 285);
        auto* status = AddText(*scene, "", 16, x, size.height - 330);
        status->setColor(Color3B(255, 150, 130));

        auto self = shared_from_this();
        auto listener = EventListenerKeyboard::create();
        listener->onKeyPressed = [self, ip, ipText, status](EventKeyboard::KeyCode code, Event*) {
            if (code >= EventKeyboard::KeyCode::KEY_0 && code <= EventKeyboard::KeyCode::KEY_9) {
                const int digit = static_cast<int>(code) - static_cast<int>(EventKeyboard::KeyCode::KEY_0);
                if (ip->size() < 15) ip->push_back(static_cast<char>('0' + digit));
            } else if (code == EventKeyboard::KeyCode::KEY_PERIOD) {
                if (ip->size() < 15) ip->push_back('.');
            } else if (code == EventKeyboard::KeyCode::KEY_BACKSPACE) {
                if (!ip->empty()) ip->pop_back();
            } else if (code == EventKeyboard::KeyCode::KEY_ENTER ||
                       code == EventKeyboard::KeyCode::KEY_RETURN) {
                self->tryJoin(*ip, status);
                return;
            } else {
                return;
            }
            ipText->setString(*ip);
        };
        scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, scene);

        AddButton(*scene, "Connect", x, size.height - 400, [self, ip, status](Ref*) {
            self->tryJoin(*ip, status);
        });
        AddButton(*scene, "Back", x, 80, [self](Ref*) { self->showMainMenu(); });
        Director::getInstance()->replaceScene(scene);
    }

    void tryJoin(const std::string& ip, Label* status) {
        if (ip.empty()) {
            if (status) status->setString("Please type an IP address first.");
            return;
        }
        clientSession_.reset(new NetClientSession());
        if (!clientSession_->Connect(ip)) {
            clientSession_.reset();
            if (status) status->setString("Could not connect to " + ip + " : " + std::to_string(net::kDefaultPort));
            return;
        }
        showClientLobby();
    }

    void showClientLobby() {
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddText(*scene, "Connected!", 34, x, size.height - 110);
        AddText(*scene, "Waiting for the host to choose a kitchen...", 20, x, size.height - 200);
        auto self = shared_from_this();
        AddButton(*scene, "Leave", x, 110, [self](Ref*) { self->showMainMenu(); });
        scene->schedule([self](float) {
            if (!self->clientSession_) {
                return;
            }
            if (!self->clientSession_->IsConnected()) {
                self->showMainMenu();
                return;
            }
            MapId mapId = kNoMap;
            if (self->clientSession_->PollStartLevel(mapId)) {
                self->startClientKitchen(mapId);
            }
        }, "lan_client_poll");
        Director::getInstance()->replaceScene(scene);
    }

    // 控制器由当前场景的回调持有，场景由 Director 管理。
    std::unique_ptr<GameSession> localSession_ = CreateGameSession();
    LevelConfig editorDraft_ = [] {
        auto level = DefaultLevels().front();
        level.displayName = "Custom kitchen";
        return level;
    }();
    bool playingEditorDraft_ = false;
    RoundId requestedRestartRound_ = kNoRound;
    std::unique_ptr<NetHostSession> hostSession_;
    std::unique_ptr<NetClientSession> clientSession_;
    GameSession* session_ = localSession_.get();
    KitchenScene* kitchen_ = nullptr;
    RoundId shownResultRound_ = kNoRound;
    Hud hud_;
};

}  // namespace

cocos2d::Scene* CreateMainMenuScene() {
    return std::make_shared<CocosGameUi>()->mainMenu();
}

}  // namespace overcooked
