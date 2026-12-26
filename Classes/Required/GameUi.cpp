// 顺着 CreateMainMenuScene → mainMenu → showLevelSelect → startKitchen 阅读。
// 游戏规则由 GameSession 判断，这里负责显示快照和把按钮点击转成请求。
// 界面贴图（Resources/ui 下的背景、九宫格按钮、卡片、弹窗）由 tools/make_ui_assets.py 生成；
// 找不到贴图时会退回纯色节点，不影响任何游戏逻辑。
// 联机部分：主菜单 → 局域网联机 → 创建房间 / 加入房间，
// 主机和客户端各用一个实现了 GameSession 的联机会话（NetHostSession / NetClientSession）。
#include "GameUi.h"
#include "FoodPresentation.h"
#include "GameSession.h"
#include "GameSnapshot.h"
#include "KitchenScene.h"
#include "NetSession.h"
#include "Recipe.h"
#include "ui/UIScale9Sprite.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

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

// 界面统一配色，和 Resources/ui 下的贴图是一套色板。
const Color3B kTextWhite(255, 255, 255);
const Color3B kTextGold(255, 214, 110);
const Color3B kTextSoft(200, 220, 235);
const Color3B kTextMuted(140, 170, 190);
const Color3B kTextWarn(255, 160, 140);
const Color3B kTextOk(126, 228, 202);

// 九宫格的拉伸参数：origin 是左上角，size 是中间不变形的区域。
// 必须用常量，传 Rect::ZERO 会被 Scale9Sprite 当成“四等分”处理。
const Rect kCardPaperInsets(16, 16, 32, 32);
const Rect kButtonInsets(18, 18, 28, 28);
const Rect kDialogInsets(30, 30, 36, 36);
const Rect kPillInsets(16, 15, 32, 2);

bool ResourceExists(const std::string& path) {
    return FileUtils::getInstance()->isFileExist(path);
}

Label* AddText(Node& parent, const std::string& text, float size,
               float x, float y, bool leftAligned = false, int z = 0) {
    auto* label = Label::createWithSystemFont(text, kFont, size);
    label->setPosition(x, y);
    if (leftAligned) {
        label->setAnchorPoint(Vec2(0, 0.5f));
    }
    parent.addChild(label, z);
    return label;
}

// 大标题：白色描边在 Windows 系统字体上无效，改用阴影让文字从背景里浮出来。
Label* AddTitle(Node& parent, const std::string& text, float size, float x, float y,
                const Color3B& color = Color3B(255, 255, 255),
                float shadowOffset = -2.0f, int z = 0) {
    auto* label = AddText(parent, text, size, x, y, false, z);
    label->setColor(color);
    label->enableShadow(Color4B(0, 0, 0, 170), Size(0.0f, shadowOffset), 2);
    return label;
}

void AddFoodIcon(Node& parent, const char* path, float size, float x, float y, int z = 0) {
    if (!path || !*path || !ResourceExists(path)) {
        return;
    }
    if (auto* icon = Sprite::create(path)) {
        const auto bounds = icon->getContentSize();
        icon->setScale(size / std::max(bounds.width, bounds.height));
        icon->setPosition(x, y);
        parent.addChild(icon, z);
    }
}

// 标题、结算图标背后的柔光，纯装饰，贴图不存在就跳过。
void AddGlow(Node& parent, float x, float y, float size, int opacity, int z = -1) {
    if (!ResourceExists("ui/glow.png")) {
        return;
    }
    if (auto* glow = Sprite::create("ui/glow.png")) {
        glow->setScale(size / glow->getContentSize().width);
        glow->setPosition(x, y);
        glow->setOpacity(static_cast<GLubyte>(opacity));
        parent.addChild(glow, z);
    }
}

// 九宫格面板，anchor 是中心；贴图缺失返回 nullptr，调用方自己画纯色兜底。
ui::Scale9Sprite* MakePanel(const std::string& path, const Rect& insets,
                            float width, float height) {
    if (!ResourceExists(path)) {
        return nullptr;
    }
    auto* panel = ui::Scale9Sprite::create(insets, path);
    if (!panel) {
        return nullptr;
    }
    panel->setPreferredSize(Size(width, height));
    return panel;
}

enum class ButtonStyle { Orange, Teal, Slate };

const char* ButtonTexture(ButtonStyle style, bool pressed) {
    switch (style) {
        case ButtonStyle::Orange:
            return pressed ? "ui/btn_orange_pressed.png" : "ui/btn_orange.png";
        case ButtonStyle::Teal:
            return pressed ? "ui/btn_teal_pressed.png" : "ui/btn_teal.png";
        case ButtonStyle::Slate:
        default:
            return pressed ? "ui/btn_slate_pressed.png" : "ui/btn_slate.png";
    }
}

// 圆角贴图按钮：常态一张图、按下换另一张图。没有贴图时退回原版的文字按钮。
Menu* AddButton(Node& parent, const std::string& title, float x, float y,
                const ccMenuCallback& action, ButtonStyle style = ButtonStyle::Orange,
                float width = 320.0f, float height = 54.0f, float fontSize = 22.0f) {
    MenuItem* item = nullptr;
    auto* normal = MakePanel(ButtonTexture(style, false), kButtonInsets, width, height);
    auto* pressed = MakePanel(ButtonTexture(style, true), kButtonInsets, width, height);
    if (normal && pressed) {
        item = MenuItemSprite::create(normal, pressed, action);
        // MenuItem 的子节点以内容盒左下角为原点，文字放在正中央。
        auto* text = Label::createWithSystemFont(title, kFont, fontSize);
        text->setColor(kTextWhite);
        text->enableShadow(Color4B(0, 0, 0, 140), Size(0, -2), 2);
        text->setPosition(width * 0.5f, height * 0.5f);
        item->addChild(text, 1);
    } else {
        auto* text = Label::createWithSystemFont(title, kFont, fontSize);
        text->setColor(kTextOk);
        item = MenuItemLabel::create(text, action);
    }
    // 给 item 打 tag，方便后面用 SetButtonDim 调整透明度。
    item->setTag(1);
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(x, y);
    parent.addChild(menu);
    return menu;
}

// 变暗表示“当前没选这个”。MenuItemSprite 开了级联透明，贴图和文字一起变。
void SetButtonDim(Menu* menu, bool dimmed) {
    if (!menu) {
        return;
    }
    if (auto* item = menu->getChildByTag(1)) {
        item->setOpacity(dimmed ? 110 : 255);
    }
}

Scene* MakeScreen(const char* backdrop = nullptr) {
    auto* scene = Scene::create();
    scene->addChild(LayerColor::create(Color4B(19, 29, 43, 255)), -3);
    if (backdrop && ResourceExists(backdrop)) {
        if (auto* image = Sprite::create(backdrop)) {
            image->setPosition(scene->getContentSize() / 2);
            scene->addChild(image, -2);
        }
    }
    return scene;
}

std::string Seconds(double seconds) {
    return std::to_string(static_cast<int>(std::ceil(std::max(0.0, seconds)))) + " 秒";
}

std::string Feedback(const CommandOutcome& outcome) {
    if (outcome.completedOrder) {
        std::string text = "订单完成 +" + std::to_string(outcome.scoreDelta) + " 分";
        if (outcome.comboBonus > 0) {
            text += "  连击x" + std::to_string(outcome.comboCount) +
                    " +" + std::to_string(outcome.comboBonus) + "分";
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
        case ActionDenialReason::kInvalidItem: return "物品不可用。";
        case ActionDenialReason::kInvalidStation: return "工位不可用。";
        case ActionDenialReason::kStationOccupied: return "这个工位已经有东西了。";
        case ActionDenialReason::kStationEmpty: return "这个工位是空的。";
        case ActionDenialReason::kWrongItem: return "这个工位需要别的物品。";
        case ActionDenialReason::kWrongIngredient: return "食材或加工方式不对。";
        case ActionDenialReason::kAlreadyChopped: return "已经切好了。";
        case ActionDenialReason::kAlreadyCooked: return "已经熟了。";
        case ActionDenialReason::kProcessing: return "还在加工，等进度条走完。";
        case ActionDenialReason::kBurnt: return "已经焦了，丢进垃圾桶。";
        case ActionDenialReason::kPlateFull: return "盘子装满了。";
        case ActionDenialReason::kDuplicateIngredient: return "盘里已经有这种食材了。";
        case ActionDenialReason::kDishIncomplete: return "这盘食材还凑不成一道菜。";
        case ActionDenialReason::kWrongOrder: return "当前没有订单要这道菜。";
        case ActionDenialReason::kOrderExpired: return "这个订单已经过期。";
        case ActionDenialReason::kConsumeFailed: return "出餐失败，请再试一次。";
        case ActionDenialReason::kItemLimitReached: return "物品数量达到上限。";
        case ActionDenialReason::kGameNotRunning: return "本局已经结束。";
    }
    return {};
}

// 订单卡和手持栏空间窄，用短名字。
std::string CompactIngredientName(const ItemState& item) {
    switch (item.ingredient) {
        case IngredientKind::Bun:
            if (item.heatState == HeatState::Burnt) return "焦面包";
            if (item.heatState == HeatState::Cooked) return "烤面包";
            return "面包";
        case IngredientKind::Lettuce:
            return "生菜";
        case IngredientKind::Tomato:
            return "番茄";
        case IngredientKind::Patty:
            if (item.heatState == HeatState::Burnt) return "焦肉饼";
            if (item.heatState == HeatState::Cooked) return "熟肉饼";
            return "肉饼";
        case IngredientKind::Cheese:
            return "芝士";
        default:
            return GetFoodVisual(item).label;
    }
}

std::string ItemText(const GameSnapshot& state, ItemId id) {
    const auto* item = state.findItem(id);
    if (!item) {
        return "空手";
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
            return "空盘";
        }
        std::string text = "盘: ";
        bool first = true;
        for (ItemId ingredientId : plate.contents.ingredients) {
            const auto* ingredient = state.findItem(ingredientId);
            if (!ingredient || ingredient->kind != ItemKind::Ingredient) {
                return "盘: ?";
            }
            if (!first) {
                text += "·";
            }
            first = false;
            text += CompactIngredientName(*ingredient);
        }
        return text;
    }
    return "盘: ?";
}

void SetText(Label& label, const std::string& text) {
    if (label.getString() != text) {
        label.setString(text);
    }
}

// 节点由场景树持有，HUD 统一管理文字、反馈的寿命和弹窗。
// 每位玩家的文字、图标和资源路径一起更新，节点由场景树管理。
struct HandDisplay {
    Node* icon = nullptr;
    Label* label = nullptr;
    std::string iconPath;

    void attach(Node& parent, float left, float y) {
        icon = Node::create();
        icon->setPosition(left + 24, y);
        parent.addChild(icon);
        label = AddText(parent, "", 12, left + 38, y, true);
        label->setColor(kTextSoft);
    }

    void refresh(const GameSnapshot& state, std::size_t index) {
        const bool visible = index < state.players.size();
        label->setVisible(visible);
        icon->setVisible(visible);
        if (!visible) {
            return;
        }
        const ItemId held = state.players[index].heldItem;
        const auto* item = state.findItem(held);
        const char* path = item ? GetFoodVisual(*item).iconPath : "";
        if (iconPath != path) {
            iconPath = path;
            icon->removeAllChildren();
            AddFoodIcon(*icon, path, 22, 0, 0);
        }
        SetText(*label, (index == 0 ? "1P  " : "2P  ") + ItemText(state, held));
    }
};

struct Hud {
    Node* root = nullptr;
    Node* overlay = nullptr;
    bool overlayIsResult = false;  // 当前弹窗是结算页（false 表示暂停页）
    Menu* pauseButton = nullptr;
    Label* stats = nullptr;
    Label* combo = nullptr;
    Node* orderList = nullptr;
    std::array<HandDisplay, kMaxPlayerCount> hands;
    struct OrderRow {
        OrderId id;
        Label* timer;
        bool urgent = false;
    };
    std::vector<OrderRow> rows;
    bool statsUrgent = false;
    Label* feedback = nullptr;
    RecipeLookup lookup;
    float feedbackTime = 0.0f;

    // 订单编号顺序变化时重排，其他帧只更新现有标签。
    void refreshOrders(const GameSnapshot& state) {
        std::size_t index = 0;
        for (const auto& order : state.orders) {
            if (order.status != OrderStatus::Active) {
                continue;
            }
            if (index == rows.size() || rows[index].id != order.orderId) {
                rebuildOrders(state);
                return;
            }
            auto& row = rows[index++];
            SetText(*row.timer, Seconds(order.remainingSeconds));
            const bool urgent = order.remainingSeconds <= 5.0;
            if (urgent != row.urgent) {
                row.urgent = urgent;
                row.timer->setColor(urgent ? Color3B(205, 50, 40) : Color3B(150, 80, 30));
            }
        }
        if (index != rows.size() || orderList->getChildrenCount() == 0) {
            rebuildOrders(state);
        }
    }

    void rebuildOrders(const GameSnapshot& state) {
        orderList->removeAllChildren();
        rows.clear();
        for (const auto& order : state.orders) {
            if (order.status == OrderStatus::Active) {
                const float y = 486.0f - 78.0f * static_cast<float>(rows.size());
                auto* timer = addOrder(order, y);
                SetText(*timer, Seconds(order.remainingSeconds));
                const bool urgent = order.remainingSeconds <= 5.0;
                if (urgent) {
                    timer->setColor(Color3B(205, 50, 40));
                }
                rows.push_back({order.orderId, timer, urgent});
            }
        }
        if (rows.empty()) {
            AddText(*orderList, "暂无订单", 14, 107, 486)->setColor(kTextMuted);
            AddText(*orderList, "等待新订单…", 12, 107, 464)->setColor(kTextMuted);
        }
    }

    // 一张订单卡：浅色纸片底、菜名、倒计时、食材要求。centerY 是卡片中心的 y。
    Label* addOrder(const OrderInfo& order, float centerY) {
        const float kCardWidth = 214.0f;
        const float kCardHeight = 70.0f;
        auto* card = Node::create();
        card->setPosition(0.0f, centerY - kCardHeight * 0.5f);
        orderList->addChild(card);

        if (auto* paper = MakePanel("ui/card_paper.png", kCardPaperInsets, kCardWidth, kCardHeight)) {
            paper->setPosition(kCardWidth * 0.5f, kCardHeight * 0.5f);
            card->addChild(paper, -1);
        } else {
            auto* fill = LayerColor::create(Color4B(255, 247, 226, 255), kCardWidth, kCardHeight);
            card->addChild(fill, -1);
        }

        const auto* recipe = lookup ? lookup(order.recipeId) : nullptr;
        const auto title = recipe ? FormatBurgerOrder(*recipe, order.points)
            : "菜谱 " + std::to_string(order.recipeId) + " +" + std::to_string(order.points) + "分";
        AddFoodIcon(*card, GetBurgerIcon(order.recipeId), 26, 22, 55);
        auto* titleLabel = AddText(*card, title, 14, 40, 55, true);
        titleLabel->setColor(Color3B(74, 42, 18));
        auto* timer = AddText(*card, "", 12, 207, 55);
        timer->setAnchorPoint(Vec2(1, 0.5f));
        timer->setColor(Color3B(150, 80, 30));

        // 两列列出加工要求，为四种原料的豪华汉堡保留两行。
        if (recipe) {
            for (std::size_t i = 0; i < recipe->ingredients.size(); ++i) {
                const auto& part = recipe->ingredients[i];
                const auto visual = GetFoodVisual(part.ingredient, part.cutState, part.heatState);
                const float x = static_cast<float>(i % 2) * 104.0f;
                const float lineY = 32.0f - static_cast<float>(i / 2) * 17.0f;
                AddFoodIcon(*card, visual.iconPath, 16, x + 11, lineY);
                AddText(*card, visual.label, 10, x + 22, lineY, true)->setColor(Color3B(90, 52, 24));
            }
        }
        return timer;
    }

    void message(const std::string& text, bool success = true) {
        if (!feedback) {
            return;
        }
        feedbackTime = text.empty() ? 0.0f : 3.0f;
        feedback->setColor(success ? kTextOk : Color3B(255, 185, 130));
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
        if (!overlay) {
            return;
        }
        overlay->removeFromParent();
        overlay = nullptr;
        overlayIsResult = false;
        if (pauseButton) {
            pauseButton->setVisible(true);
        }
    }
};

class CocosGameUi final : public GameUi, public std::enable_shared_from_this<CocosGameUi> {
public:
    Scene* mainMenu() {
        auto* scene = MakeScreen("ui/bg_menu.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        const float titleY = 490.0f;
        // 标题后面一团暖光，两边各站一位厨师。
        AddGlow(*scene, x, titleY, 460.0f, 175, -1);
        AddFoodIcon(*scene, "icons/chef1.png", 104, x - 258, titleY);
        AddFoodIcon(*scene, "icons/chef3.png", 104, x + 258, titleY);
        AddTitle(*scene, "胡闹厨房", 78, x, titleY, kTextGold, -4.0f);
        AddText(*scene, "双人合作烹饪大乱斗", 22, x, 408)->setColor(Color3B(180, 220, 235));

        // 按钮会在 mainMenu 返回以后才被点击。保存控制器的共享指针，让它活到回调结束。
        const auto self = shared_from_this();
        AddButton(*scene, "开始游戏", x, 336,
            [self](Ref*) { self->openLevelSelect(); }, ButtonStyle::Orange, 360.0f, 66.0f, 28.0f);
        AddButton(*scene, "局域网联机", x, 256,
            [self](Ref*) { self->openLanMenu(); }, ButtonStyle::Teal, 360.0f, 58.0f, 24.0f);
        AddButton(*scene, "关卡编辑器", x, 188,
            [self](Ref*) { self->openLevelEditor(); }, ButtonStyle::Teal, 300.0f, 50.0f, 22.0f);
        AddButton(*scene, "退出游戏", x, 130,
            [](Ref*) { Director::getInstance()->end(); }, ButtonStyle::Slate, 240.0f, 46.0f, 20.0f);
        AddText(*scene, "WASD 移动  ·  空格 互动", 16, x, 82)->setColor(kTextSoft);
        AddText(*scene, "双人同屏 2P：方向键移动 · 回车互动", 15, x, 56)->setColor(kTextMuted);
        AddText(*scene, "小提示：装盘台的空盘拿不完，空手按互动键就能再拿一个。", 13, x, 28)
            ->setColor(Color3B(110, 140, 160));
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
        auto* scene = MakeScreen("ui/bg_select.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddTitle(*scene, "选择厨房", 36, x, 586, kTextWhite, -2.0f);
        auto* feedback = AddText(*scene, "", 16, x, 150);
        feedback->setColor(kTextWarn);
        auto self = shared_from_this();

        // 玩家数开关：点上面的按钮切换，再点关卡就按当前人数开局。
        auto mode = std::make_shared<int>(1);
        if (auto* pill = MakePanel("ui/pill.png", kPillInsets, 480.0f, 30.0f)) {
            pill->setPosition(x, 462);
            scene->addChild(pill, 0);
        }
        auto* modeLabel = AddText(*scene, "", 16, x, 462, false, 1);
        modeLabel->setColor(Color3B(255, 210, 90));
        auto soloButton = std::make_shared<Menu*>(nullptr);
        auto duoButton = std::make_shared<Menu*>(nullptr);
        auto setModeLabel = [modeLabel](int players) {
            modeLabel->setString(players == 1
                ? "单人：WASD 移动 · 空格互动"
                : "双人：1P WASD+空格 ｜ 2P 方向键+回车");
        };
        setModeLabel(1);
        *soloButton = AddButton(*scene, "单人游戏", x - 110, 508,
            [mode, soloButton, duoButton, setModeLabel](Ref*) {
                *mode = 1;
                setModeLabel(1);
                SetButtonDim(*soloButton, false);
                SetButtonDim(*duoButton, true);
            }, ButtonStyle::Teal, 190.0f, 46.0f, 20.0f);
        *duoButton = AddButton(*scene, "双人同屏", x + 110, 508,
            [mode, soloButton, duoButton, setModeLabel](Ref*) {
                *mode = 2;
                setModeLabel(2);
                SetButtonDim(*soloButton, true);
                SetButtonDim(*duoButton, false);
            }, ButtonStyle::Teal, 190.0f, 46.0f, 20.0f);
        SetButtonDim(*duoButton, true);

        // 2 列 × N 行的关卡卡片
        for (std::size_t i = 0; i < levels.size(); ++i) {
            const auto& level = levels[i];
            const float cx = (i % 2 == 0) ? size.width * 0.27f : size.width * 0.73f;
            const float cy = (i < 2) ? 372.0f : 244.0f;
            const ccMenuCallback open = [self, level, &session, feedback, mode](Ref*) {
                LevelConfig chosen = level;
                chosen.playerCount = *mode;
                if (!self->startKitchen(chosen, session)) {
                    feedback->setString("无法加载这个厨房。");
                }
            };
            auto* normal = Sprite::create("ui/card_level.png");
            auto* highlighted = Sprite::create("ui/card_level_hl.png");
            if (normal && highlighted) {
                // 整张卡片就是一个按钮：平时一张图，鼠标移上去换成高亮图。
                auto* item = MenuItemSprite::create(normal, highlighted, open);
                auto* nameLabel = AddText(*item, level.displayName, 24, 20, 84, true, 1);
                nameLabel->setColor(kTextWhite);
                nameLabel->enableShadow(Color4B(0, 0, 0, 170), Size(0, -2), 2);
                AddText(*item, Seconds(level.durationSeconds) + "  ｜  目标 " +
                        std::to_string(level.targetScore) + " 分  ｜  地图 " +
                        std::to_string(level.mapId),
                        13, 20, 58, true, 1)->setColor(Color3B(190, 215, 235));
                // 这一关会出现的菜：图标 + 菜名，按文字宽度排，放不下就停。
                float iconX = 20.0f;
                std::vector<RecipeId> shownRecipes;
                for (const auto& spawn : level.schedule) {
                    if (std::find(shownRecipes.begin(), shownRecipes.end(), spawn.recipeId) !=
                        shownRecipes.end()) {
                        continue;
                    }
                    const auto* recipe = GetRecipe(spawn.recipeId);
                    if (!recipe) {
                        continue;
                    }
                    auto* label = AddText(*item, recipe->name, 10, iconX + 22.0f, 28.0f, true, 1);
                    const float textWidth = label->getContentSize().width;
                    if (iconX + 22.0f + textWidth > 384.0f) {
                        label->removeFromParent();
                        break;
                    }
                    shownRecipes.push_back(spawn.recipeId);
                    label->setColor(Color3B(255, 240, 210));
                    AddFoodIcon(*item, GetBurgerIcon(spawn.recipeId), 18, iconX + 9.0f, 28.0f, 1);
                    iconX += 22.0f + textWidth + 8.0f;
                }
                auto* menu = Menu::create(item, nullptr);
                menu->setPosition(cx, cy);
                scene->addChild(menu);
            } else {
                // 贴图缺失时的兜底：纯色卡片 + 文字按钮。
                auto* card = LayerColor::create(Color4B(28, 44, 64, 255), 400, 112);
                card->setPosition(cx - 200, cy - 56);
                scene->addChild(card, -1);
                AddButton(*scene, level.displayName, cx, cy, open, ButtonStyle::Orange,
                          360.0f, 60.0f, 24.0f);
                AddText(*scene, Seconds(level.durationSeconds) + "  ｜  目标 " +
                        std::to_string(level.targetScore) + " 分  ｜  地图 " +
                        std::to_string(level.mapId),
                        13, cx, cy - 44)->setColor(Color3B(190, 215, 235));
            }
        }
        AddButton(*scene, "返回", x, 80, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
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
            if (kitchen_ && session_) setPauseMenuVisible(true, *session_);
        });
        parent.getEventDispatcher()->addEventListenerWithSceneGraphPriority(background, root);
        parent.addChild(root, 20);
        const auto size = parent.getContentSize();
        const float left = size.width - kSidebarWidth;

        // 右侧栏底图（带顶部深色标题带）；贴图缺失时退回纯色。
        if (auto* sidebar = Sprite::create("ui/sidebar.png")) {
            sidebar->setAnchorPoint(Vec2(0, 0));
            sidebar->setPosition(left, 0);
            root->addChild(sidebar, -1);
        } else {
            auto* panel = LayerColor::create(Color4B(23, 35, 51, 255), kSidebarWidth, size.height);
            panel->setPosition(left, 0);
            root->addChild(panel, -1);
        }

        // 顶部：时间、分数；下面一行连击
        AddFoodIcon(*root, "icons/stopwatch.png", 22, left + 22, size.height - 32, 1);
        hud_.stats = AddText(*root, "", 18, left + 38, size.height - 32, true, 1);
        hud_.stats->setColor(kTextWhite);
        hud_.combo = AddText(*root, "", 15, left + 38, size.height - 60, true, 1);
        hud_.combo->setColor(Color3B(255, 210, 90));

        // 订单区标题 + 列表
        AddFoodIcon(*root, "icons/bento.png", 20, left + 22, size.height - 99, 1);
        AddText(*root, "当前订单", 17, left + 40, size.height - 99, true, 1)->setColor(kTextGold);
        hud_.orderList = Node::create();
        hud_.orderList->setPosition(left + 12, 0);
        root->addChild(hud_.orderList);

        // 右侧栏下方：两名玩家的手持（1 号、2 号各一行）
        for (std::size_t i = 0; i < hud_.hands.size(); ++i) {
            hud_.hands[i].attach(*root, left, 208.0f - 28.0f * static_cast<float>(i));
        }
        hud_.feedback = AddText(*root, "", 13, left + 16, 142, true);
        hud_.feedback->setColor(kTextOk);

        AddText(*root, "1P：WASD 移动 ｜ 空格 互动", 13, left + 16, 100, true)
            ->setColor(Color3B(170, 195, 215));
        AddText(*root, "2P：方向键 ｜ 回车", 13, left + 16, 80, true)
            ->setColor(Color3B(170, 195, 215));
        hud_.pauseButton = AddButton(*root, "暂停", left + kSidebarWidth / 2, 40,
            [this](Ref*) { setPauseMenuVisible(true, *session_); }, ButtonStyle::Slate,
            180.0f, 42.0f, 19.0f);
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
        // 最后 10 秒时间变红，提醒玩家快结束了。颜色只在状态切换时设一次。
        const bool urgent = state.remainingSeconds <= 10.0;
        if (urgent != hud_.statsUrgent) {
            hud_.statsUrgent = urgent;
            hud_.stats->setColor(urgent ? Color3B(255, 110, 110) : kTextWhite);
        }
        if (state.comboCount >= 2) {
            SetText(*hud_.combo, "连击 x" + std::to_string(state.comboCount));
        } else {
            SetText(*hud_.combo, "");
        }
        for (std::size_t i = 0; i < hud_.hands.size(); ++i) {
            hud_.hands[i].refresh(state, i);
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
            if (hud_.overlay && !hud_.overlayIsResult) {
                hud_.closeOverlay();  // 暂停页让位给结算页
            }
            if (hud_.overlay) {
                return;
            }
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
        // 主机只收 1 号玩家的键盘输入。同屏模式收两位玩家的输入。
        const unsigned int mask = (&session == hostSession_.get()) ? 0x1u : 0x3u;
        if (enterKitchen(session, level.mapId, mask)) {
            return true;
        }
        session.leaveLevel();
        return false;
    }

    // 客机接到房主的开局消息后直接进入场景，只收 2 号玩家输入。
    bool startClientKitchen(MapId mapId) {
        return clientSession_ && !kitchen_ && enterKitchen(*clientSession_, mapId, 0x2u);
    }

    bool enterKitchen(GameSession& session, MapId mapId, unsigned int playerMask) {
        auto self = shared_from_this();
        kitchen_ = KitchenScene::createForSession(session, mapId,
            [self](float delta, const GameSnapshot& state, const CommandOutcome* outcome) {
                self->onFrame(delta, state, outcome);
            }, playerMask);
        if (!kitchen_) {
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
        auto* panel = LayerColor::create(Color4B(8, 14, 24, 215), size.width, size.height);
        hud_.overlay = panel;
        hud_.overlayIsResult = (result != nullptr);
        hud_.root->addChild(panel, 1);
        hud_.pauseButton->setVisible(false);
        // 半透明遮罩上放一张弹窗底板，所有文字按钮都压在底板上。
        if (auto* dialog = MakePanel("ui/dialog.png", kDialogInsets, 520.0f, 420.0f)) {
            dialog->setPosition(x, 330.0f);
            panel->addChild(dialog, -1);
        }
        const char* backLabel = clientSession_ ? "离开房间" :
            (playingEditorDraft_ ? "返回关卡编辑器" : "选择关卡");
        if (result) {
            AddGlow(*panel, x, 470, 150.0f, 170, 0);
            AddFoodIcon(*panel, result->reachedTarget ? "icons/trophy.png" : "icons/cross.png",
                        72, x, 470, 1);
            AddTitle(*panel, result->reachedTarget ? "达成目标！" : "未达成目标", 36, x, 400,
                     result->reachedTarget ? kTextGold : kTextWarn, -3.0f, 1);
            AddText(*panel, "最终得分  " + std::to_string(result->finalScore) + " / " +
                    std::to_string(result->targetScore), 22, x, 350, false, 1)
                ->setColor(Color3B(225, 235, 245));
            AddButton(*panel, "再来一局", x, 284, [this](Ref*) { restartFromOverlay(); },
                      ButtonStyle::Orange, 300.0f, 56.0f, 24.0f);
            AddButton(*panel, backLabel, x, 214, [this](Ref*) { openLevelSelect(); },
                      ButtonStyle::Teal, 260.0f, 48.0f, 22.0f);
        } else {
            AddFoodIcon(*panel, "icons/pause.png", 56, x, 486, 1);
            AddTitle(*panel, "已暂停", 38, x, 426, kTextWhite, -3.0f, 1);
            AddButton(*panel, "继续游戏", x, 356,
                      [this](Ref*) { setPauseMenuVisible(false, *session_); },
                      ButtonStyle::Orange, 300.0f, 56.0f, 24.0f);
            AddButton(*panel, "重新开始本局", x, 278, [this](Ref*) { restartFromOverlay(); },
                      ButtonStyle::Teal, 280.0f, 48.0f, 22.0f);
            AddButton(*panel, backLabel, x, 206, [this](Ref*) { openLevelSelect(); },
                      ButtonStyle::Slate, 260.0f, 48.0f, 22.0f);
        }
    }

    void restartFromOverlay() {
        // 第一次重开会移除弹窗，后续点击不能再重置刚开始的那一局。
        if (!kitchen_ || !hud_.overlay) {
            return;
        }
        const RoundId currentRound = session_->snapshot().roundId;
        if (clientSession_ && currentRound == requestedRestartRound_) {
            return;
        }
        if (!session_->restartLevel()) {
            // 沿用同一条提示，连续失败也不会叠加文字节点。
            if (!hud_.overlay->getChildByName("restartError")) {
                auto* error = AddText(*hud_.overlay, "无法重新开始，请选择一个关卡。", 15,
                        kitchen_->getContentSize().width / 2, 140);
                error->setColor(kTextWarn);
                error->setName("restartError");
            }
            return;
        }

        if (clientSession_) {
            // 客机等主机确认新局号，重复点击不会发送多次请求。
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
    // 联机界面：主菜单 → 局域网联机 → 创建房间 / 加入房间
    // ---------------------------------------------------------------------
    void openLanMenu() {
        stopKitchen();
        resetNetworkSessions();
        auto* scene = MakeScreen("ui/bg_menu.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        const float titleY = size.height * 0.80f;
        AddGlow(*scene, x, titleY, 420.0f, 150, -1);
        AddFoodIcon(*scene, "icons/globe.png", 52, x - 190, titleY);
        AddTitle(*scene, "局域网联机", 38, x, titleY, kTextWhite, -3.0f);
        AddFoodIcon(*scene, "icons/gamepad.png", 52, x + 190, titleY);
        auto self = shared_from_this();
        AddButton(*scene, "创建房间（你是 1 号玩家）", x, size.height * 0.56f,
            [self](Ref*) { self->startHosting(); }, ButtonStyle::Orange, 400.0f, 58.0f, 23.0f);
        AddButton(*scene, "加入房间（你是 2 号玩家）", x, size.height * 0.44f,
            [self](Ref*) { self->showJoinScreen(); }, ButtonStyle::Teal, 400.0f, 58.0f, 23.0f);
        AddText(*scene, "两台电脑需要连在同一个局域网里。", 15, x, size.height * 0.30f)
            ->setColor(kTextSoft);
        AddText(*scene, "同一台电脑测试：一个窗口创建房间，另一个窗口加入 127.0.0.1。", 14, x,
                size.height * 0.26f)->setColor(kTextMuted);
        AddButton(*scene, "返回", x, 90, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
        Director::getInstance()->replaceScene(scene);
    }

    void startHosting() {
        stopKitchen();
        resetNetworkSessions();
        hostSession_.reset(new NetHostSession());
        if (!hostSession_->StartListening()) {
            showMessageScreen("无法监听端口 " + std::to_string(net::kDefaultPort) +
                              "\n是不是已经开了另一个房间？");
            return;
        }
        auto* scene = MakeScreen("ui/bg_select.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddTitle(*scene, "正在创建局域网房间", 34, x, size.height - 100, kTextWhite, -3.0f);
        AddText(*scene, "你的 IP 地址：", 18, x, size.height - 190)->setColor(kTextSoft);
        AddTitle(*scene, NetHostSession::LocalAddresses(), 26, x, size.height - 228,
                 Color3B(255, 220, 120), -2.0f);
        AddText(*scene, "端口：" + std::to_string(net::kDefaultPort), 18, x, size.height - 266)
            ->setColor(kTextSoft);
        AddText(*scene, "等待 2 号玩家加入…", 20, x, size.height - 330)->setColor(kTextGold);
        auto self = shared_from_this();
        AddButton(*scene, "取消", x, 100, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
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
        auto* text = AddText(*scene, message, 22, size.width / 2, size.height / 2 + 20);
        text->setColor(kTextWarn);
        auto self = shared_from_this();
        AddButton(*scene, "返回", size.width / 2, 120, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
        Director::getInstance()->replaceScene(scene);
    }

    void showJoinScreen() {
        stopKitchen();
        resetNetworkSessions();
        auto* scene = MakeScreen("ui/bg_select.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddTitle(*scene, "加入局域网游戏", 34, x, size.height - 90, kTextWhite, -3.0f);
        AddText(*scene, "输入房主的 IP 地址，然后按回车。", 16, x, size.height - 150)
            ->setColor(kTextSoft);
        auto ip = std::make_shared<std::string>("127.0.0.1");
        auto* ipText = AddTitle(*scene, *ip, 32, x, size.height - 230, Color3B(255, 220, 120), -2.0f);
        AddText(*scene, "用数字和 . 输入 ｜ 退格删除 ｜ 回车连接", 14, x, size.height - 285)
            ->setColor(kTextMuted);
        auto* status = AddText(*scene, "", 16, x, size.height - 330);
        status->setColor(kTextWarn);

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

        AddButton(*scene, "连接", x, size.height - 400, [self, ip, status](Ref*) {
            self->tryJoin(*ip, status);
        }, ButtonStyle::Teal, 240.0f, 50.0f, 22.0f);
        AddButton(*scene, "返回", x, 80, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
        Director::getInstance()->replaceScene(scene);
    }

    void tryJoin(const std::string& ip, Label* status) {
        if (ip.empty()) {
            if (status) status->setString("请先输入 IP 地址。");
            return;
        }
        clientSession_.reset(new NetClientSession());
        if (!clientSession_->Connect(ip)) {
            clientSession_.reset();
            if (status) status->setString("无法连接到 " + ip + " : " + std::to_string(net::kDefaultPort));
            return;
        }
        showClientLobby();
    }

    void showClientLobby() {
        auto* scene = MakeScreen("ui/bg_select.png");
        const auto size = scene->getContentSize();
        const float x = size.width / 2;
        AddTitle(*scene, "已连接！", 34, x, size.height - 110, kTextWhite, -3.0f);
        AddText(*scene, "等待房主选择厨房…", 20, x, size.height - 200)->setColor(kTextSoft);
        auto self = shared_from_this();
        AddButton(*scene, "离开", x, 110, [self](Ref*) { self->showMainMenu(); },
                  ButtonStyle::Slate, 220.0f, 44.0f, 20.0f);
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
        level.displayName = "自定义厨房";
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
