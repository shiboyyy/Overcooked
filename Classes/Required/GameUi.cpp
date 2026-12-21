// 顺着 CreateMainMenuScene → mainMenu → showLevelSelect → startKitchen 阅读。
// 游戏规则由 GameSession 判断，这里负责显示快照和把按钮点击转成请求。
#include "GameUi.h"
#include "FoodPresentation.h"
#include "GameSession.h"
#include "GameSnapshot.h"
#include "KitchenScene.h"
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
        return "Order delivered. +" + std::to_string(outcome.scoreDelta) + " points";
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
            text += std::string("  |  ") + GetFoodVisual(*ingredient).label;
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
    Menu* pauseButton = nullptr;
    Label* stats = nullptr;
    Node* orderList = nullptr;
    Node* handIcon = nullptr;
    Label* held = nullptr;
    std::vector<OrderId> visibleOrderIds;
    std::vector<Label*> orderTimers;
    std::string handIconPath;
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

    void refreshHand(const GameSnapshot& state, ItemId id) {
        const auto* item = state.findItem(id);
        const char* path = item ? GetFoodVisual(*item).iconPath : "";
        if (handIconPath != path) {
            handIconPath = path;
            handIcon->removeAllChildren();
            AddFoodIcon(*handIcon, path, 26, 0, 0);
        }
        held->setPositionX(*path ? 48.0f : 18.0f);
        SetText(*held, "In hand: " + ItemText(state, id));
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
        pauseButton->setVisible(true);
    }
};

class CocosGameUi final : public GameUi, public std::enable_shared_from_this<CocosGameUi> {
public:
    Scene* mainMenu() {
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        AddText(*scene, "Overcooked", 54, size.width / 2, size.height * 0.68f);
        // 按钮会在 mainMenu 返回以后才被点击。保存控制器的共享指针，让它活到回调结束。
        const auto self = shared_from_this();
        AddButton(*scene, "Start game", size.width / 2, size.height * 0.46f,
            [self](Ref*) { self->openLevelSelect(); });
        AddText(*scene, "WASD to move   |   Space to interact", 17, size.width / 2, size.height * 0.31f);
        AddText(*scene, "At Plate, press Space twice with empty hands to set down a new plate.",
                16, size.width / 2, size.height * 0.24f);
        return scene;
    }

    void showMainMenu() override {
        exitKitchen();
        Director::getInstance()->replaceScene(mainMenu());
    }

    void showLevelSelect(const std::vector<LevelConfig>& levels, GameSession& session) override {
        exitKitchen();
        auto* scene = MakeScreen();
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddText(*scene, "Select a kitchen", 38, x, size.height - 100);
        auto* feedback = AddText(*scene, "", 17, x, 85);
        auto self = shared_from_this();
        float y = size.height - 218;
        // 每个按钮各保存一份 level，这样两个按钮分别记住自己的关卡。
        for (const auto& level : levels) {
            AddButton(*scene, level.displayName, x, y,
                [self, level, &session, feedback](Ref*) {
                    if (!self->startKitchen(level, session)) {
                        feedback->setString("Unable to load this kitchen.");
                    }
                });
            AddText(*scene, Seconds(level.durationSeconds) + "   |   Target "
                    + std::to_string(level.targetScore) + " points", 16, x, y - 35);
            y -= 110;
        }
        AddButton(*scene, "Back", x, 135, [self](Ref*) { self->showMainMenu(); });
        Director::getInstance()->replaceScene(scene);
    }

    void attachHud(Node& parent, RecipeLookup lookup) override {
        detachHud();
        hud_.lookup = std::move(lookup);
        auto* root = Node::create();
        hud_.root = root;
        auto* background = EventListenerCustom::create("overcooked.background", [this](EventCustom*) {
            if (kitchen_ && session_) setPauseMenuVisible(true, *session_);
        });
        parent.getEventDispatcher()->addEventListenerWithSceneGraphPriority(background, root);
        parent.addChild(root, 20);
        const auto size = parent.getContentSize();
        const float left = size.width - kSidebarWidth;
        auto* panel = LayerColor::create(Color4B(23, 35, 51, 255), kSidebarWidth, size.height);
        panel->setPosition(left, 0);
        root->addChild(panel);
        hud_.stats = AddText(*root, "", 23, 18, size.height - 33, true);
        hud_.held = AddText(*root, "", 15, 18, 78, true);
        hud_.handIcon = Node::create();
        hud_.handIcon->setPosition(30, 78);
        root->addChild(hud_.handIcon);
        hud_.feedback = AddText(*root, "", 17, 18, 51, true);
        AddText(*root, "WASD  Move   |   SPACE  Use   |   Empty Plate station: SPACE twice to set a plate", 15, 18, 23, true);
        AddText(*root, "Current orders", 24, left + 16, size.height - 35, true);
        hud_.orderList = Node::create();
        hud_.orderList->setPosition(left + 15, size.height - 78);
        root->addChild(hud_.orderList);
        hud_.pauseButton = AddButton(*root, "Pause", left + kSidebarWidth / 2, 45,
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
        SetText(*hud_.stats, "Time  " + Seconds(state.remainingSeconds) + "     Score  " +
                std::to_string(state.score) + " / " + std::to_string(state.targetScore));
        const auto hand = state.players.empty() ? kNoItem : state.players.front().heldItem;
        hud_.refreshHand(state, hand);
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
            openOverlay(nullptr);
        } else if (!visible && hud_.overlay && phase == RoundPhase::Paused) {
            session.resume();
            hud_.closeOverlay();
            kitchen_->SetPaused(false);
        }
    }

    void showResult(const RoundResult& result, GameSession& session) override {
        if (!kitchen_ || !hud_.root || hud_.overlay || &session != session_) {
            return;
        }
        // 重开后旧局的结果不应盖住新厨房。
        const auto state = session.snapshot();
        if (state.phase == RoundPhase::Finished && state.roundId == result.roundId) {
            openOverlay(&result);
        }
    }

private:
    void openLevelSelect() {
        showLevelSelect(DefaultLevels(), *session_);
    }

    void exitKitchen() {
        if (kitchen_) {
            kitchen_->SetPaused(true);
            detachHud();
            session_->leaveLevel();
            kitchen_ = nullptr;
        }
    }

    bool startKitchen(const LevelConfig& level, GameSession& session) {
        if (kitchen_ || !session.startLevel(level)) {
            return false;
        }
        auto self = shared_from_this();
        kitchen_ = KitchenScene::createForSession(session, level.mapId,
            [self](float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
                self->onFrame(delta, state, outcome);
            });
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

    void onFrame(float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
        if (!hud_.root) {
            return;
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
        hud_.root->addChild(panel, 1);
        hud_.pauseButton->setVisible(false);
        if (result) {
            const char* title = result->reachedTarget ? "Target reached" : "Target missed";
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
        AddButton(*panel, "Level select", x, size.height * 0.32f,
            [this](Ref*) { openLevelSelect(); });
    }

    void restartFromOverlay() {
        // 第一次重开会移除弹窗，后续点击不能再重置刚开始的那一局。
        if (!kitchen_ || !hud_.overlay) {
            return;
        }
        if (!session_->restartLevel()) {
            // 沿用同一条提示，连续失败也不会叠加文字节点。
            if (!hud_.overlay->getChildByName("restartError")) {
                AddText(*hud_.overlay, "Unable to restart. Please select a level.", 17,
                        kitchen_->getContentSize().width / 2, 80)->setName("restartError");
            }
            return;
        }

        // 新局已经是 Running。只恢复场景输入，避免把“重开”当作“继续”。
        hud_.closeOverlay();
        hud_.message("");
        kitchen_->SetPaused(false);
        refreshHud(session_->snapshot());
    }

    // 控制器由当前场景的回调持有，场景由 Director 管理。
    std::unique_ptr<GameSession> localSession_ = CreateGameSession();
    GameSession* session_ = localSession_.get();
    KitchenScene* kitchen_ = nullptr;
    Hud hud_;
};

}  // namespace

cocos2d::Scene* CreateMainMenuScene() {
    return std::make_shared<CocosGameUi>()->mainMenu();
}

}  // namespace overcooked
