// 编辑器界面持有草稿。校验和读写统一走 LevelConfig。
#include "GameUi.h"

#include "LevelConfig.h"
#include "MapDefinition.h"
#include "Recipe.h"
#include "cocos2d.h"
#include "ui/UITextField.h"

#include <algorithm>
#include <iterator>
#include <sstream>
#include <utility>

namespace overcooked {
namespace {

using namespace cocos2d;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
constexpr const char* kFont = "Microsoft YaHei";
#else
constexpr const char* kFont = "Arial";
#endif

// 切换地图和菜谱共用首尾循环规则。当前值缺失时，向前选最后一个，向后选第一个。
template <typename Iterator>
Iterator CycleChoice(Iterator begin, Iterator end, Iterator current, int direction) {
    if (begin == end) {
        return end;
    }
    if (direction < 0) {
        return std::prev(current == begin ? end : current);
    }
    if (current == end) {
        return begin;
    }
    const auto next = std::next(current);
    return next == end ? begin : next;
}

class LevelEditorScene final : public Scene {
public:
    CREATE_FUNC(LevelEditorScene);

    bool init() override {
        if (!Scene::init()) {
            return false;
        }
        auto* background = LayerColor::create(Color4B(19, 29, 43, 255));
        addChild(background, -1);

        const auto size = getContentSize();
        const float center = size.width * 0.5f;
        const float top = size.height;
        label("Level editor", center, top - 50, 38);
        label("Choose a built-in map, then adjust the schedule. Play test uses the current draft.",
              center, top - 95, 16);
        buildLevelControls(top);
        buildOrderControls(top, center);

        status_ = label("", center, 141, 16);
        status_->setTextColor(Color4B(254, 205, 132, 255));

        button("Back", 130, 68, [this] { if (goBack) goBack(); });
        button("Load", 323, 68, [this] { load(); });
        button("Save", 502, 68, [this] { save(); });
        button("Play test", 744, 68, [this] { preview(); });
        return true;
    }

    void setDraft(const LevelConfig& level) {
        draft_ = level;
        if (draft_.schedule.empty()) {
            draft_.schedule.emplace_back(kBasicBurger, 0, 60, 15);
        }
        selected_ = 0;
        name_->setString(draft_.displayName);
        refresh();
    }

    std::function<bool(const LevelConfig&)> play;
    std::function<void()> goBack;

private:
    void buildLevelControls(float top) {
        label("Name", 140, top - 150, 19);
        name_ = ui::TextField::create("Level name", kFont, 20);
        name_->setMaxLengthEnabled(true);
        name_->setMaxLength(static_cast<int>(kEditorMaxNameBytes));
        name_->setPosition(Vec2(349, top - 150));
        addChild(name_);

        mapLabel_ = label("", 670, top - 150, 18);
        button("Prev map", 527, top - 150, [this] { cycleMap(-1); });
        button("Next map", 815, top - 150, [this] { cycleMap(1); });

        duration_ = stepper(158, top - 219, [this](int dir) {
            draft_.durationSeconds = std::clamp(draft_.durationSeconds + dir * 5.0,
                                                kEditorMinSeconds, kEditorMaxSeconds);
        });
        target_ = stepper(476, top - 219, [this](int dir) {
            draft_.targetScore = std::clamp(draft_.targetScore + dir * 5, 0, 9999);
        });
        players_ = stepper(797, top - 219, [this](int) {
            draft_.playerCount = draft_.playerCount == 1 ? 2 : 1;
        });
    }

    void buildOrderControls(float top, float center) {
        orderNumber_ = label("", center, top - 290, 20);
        button("Prev order", 179, top - 290, [this] {
            if (selected_ > 0) --selected_;
            refresh();
        });
        button("Next order", 780, top - 290, [this] {
            if (selected_ + 1 < draft_.schedule.size()) ++selected_;
            refresh();
        });

        recipe_ = stepper(171, top - 347, [this](int dir) { cycleRecipe(dir); });
        spawn_ = stepper(392, top - 347, [this](int dir) {
            current().spawnAtSeconds = std::clamp(current().spawnAtSeconds + dir * 5.0, 0.0, kEditorMaxSeconds - 1);
        }, 83);
        lifetime_ = stepper(612, top - 347, [this](int dir) {
            current().lifetimeSeconds = std::clamp(current().lifetimeSeconds + dir * 5.0, 1.0, kEditorMaxSeconds);
        }, 83);
        points_ = stepper(819, top - 347, [this](int dir) {
            current().points = std::clamp(current().points + dir * 5, 0, 9999);
        }, 76);

        button("Add after", 352, top - 410, [this] {
            if (draft_.schedule.size() >= kEditorMaxOrders) {
                status_->setString("At most 64 orders.");
                return;
            }
            const OrderSpawn copy = current();
            ++selected_;
            draft_.schedule.insert(draft_.schedule.begin() + selected_, copy);
            refresh();
        });
        button("Remove order", 596, top - 410, [this] {
            if (draft_.schedule.size() <= 1) {
                status_->setString("Keep at least one order.");
                return;
            }
            draft_.schedule.erase(draft_.schedule.begin() + selected_);
            selected_ = std::min(selected_, draft_.schedule.size() - 1);
            refresh();
        });
    }

    Label* label(const std::string& text, float x, float y, float size) {
        auto* node = Label::createWithSystemFont(text, kFont, size);
        node->setPosition(x, y);
        addChild(node);
        return node;
    }

    void button(const char* text, float x, float y, std::function<void()> action) {
        auto* item = MenuItemLabel::create(Label::createWithSystemFont(text, kFont, 18),
            [action](Ref*) { action(); });
        item->setColor(Color3B(126, 228, 202));
        auto* menu = Menu::create(item, nullptr);
        menu->setPosition(x, y);
        addChild(menu);
    }

    Label* stepper(float x, float y, std::function<void(int)> edit, float distance = 106) {
        button("-", x - distance, y, [this, edit] { edit(-1); refresh(); });
        button("+", x + distance, y, [this, edit] { edit(1); refresh(); });
        return label("", x, y, 17);
    }

    OrderSpawn& current() { return draft_.schedule[selected_]; }

    void cycleMap(int direction) {
        const auto maps = ListMapIds();
        const auto currentMap = std::find(maps.begin(), maps.end(), draft_.mapId);
        const auto next = CycleChoice(maps.begin(), maps.end(), currentMap, direction);
        if (next != maps.end()) {
            draft_.mapId = *next;
            refresh();
        }
    }

    void cycleRecipe(int direction) {
        const auto& recipes = GetAllRecipes();
        const auto recipe = std::find_if(recipes.begin(), recipes.end(), [this](const RecipeDef& value) {
            return value.recipeId == current().recipeId;
        });
        const auto next = CycleChoice(recipes.begin(), recipes.end(), recipe, direction);
        if (next != recipes.end()) {
            current().recipeId = next->recipeId;
        }
    }

    std::string timeText(double value) {
        std::ostringstream out;
        out << value << "s";
        return out.str();
    }

    void refresh() {
        const std::string position = "Order " + std::to_string(selected_ + 1) + " / " +
                                     std::to_string(draft_.schedule.size());
        orderNumber_->setString(position);
        mapLabel_->setString("Map " + std::to_string(draft_.mapId));
        duration_->setString("Round " + timeText(draft_.durationSeconds));
        target_->setString("Goal " + std::to_string(draft_.targetScore));
        players_->setString("Players " + std::to_string(draft_.playerCount));
        const auto* recipe = GetRecipe(current().recipeId);
        recipe_->setString(recipe ? recipe->name : "Unknown recipe");
        spawn_->setString("Start " + timeText(current().spawnAtSeconds));
        lifetime_->setString("Lifetime " + timeText(current().lifetimeSeconds));
        points_->setString("Points " + std::to_string(current().points));
        draft_.displayName = name_->getString();
        std::string error;
        ValidateEditableLevel(draft_, error);
        status_->setString(error.empty() ? "Ready to save or play." : error);
    }

    std::string savePath() const {
        return FileUtils::getInstance()->getWritablePath() + "custom-kitchen.oc";
    }

    void save() {
        draft_.displayName = name_->getString();
        std::ostringstream out;
        std::string error;
        if (!WriteLevel(out, draft_, error)) {
            status_->setString(error);
            return;
        }
        status_->setString(FileUtils::getInstance()->writeStringToFile(out.str(), savePath())
            ? "Saved custom-kitchen.oc." : "Could not save custom-kitchen.oc.");
    }

    void load() {
        auto* files = FileUtils::getInstance();
        const std::string path = savePath();
        const auto bytes = files->getFileSize(path);
        if (bytes <= 0 || static_cast<std::size_t>(bytes) > kEditorMaxFileBytes) {
            status_->setString("No readable custom-kitchen.oc file.");
            return;
        }
        std::istringstream input(files->getStringFromFile(path));
        std::string error;
        if (!ReadLevel(input, draft_, error)) {
            status_->setString(error);
            return;
        }
        selected_ = 0;
        name_->setString(draft_.displayName);
        refresh();
        status_->setString("Loaded custom-kitchen.oc.");
    }

    void preview() {
        draft_.displayName = name_->getString();
        std::string error;
        if (!ValidateEditableLevel(draft_, error)) {
            status_->setString(error);
        } else if (!play || !play(draft_)) {
            status_->setString("Could not start this kitchen.");
        }
    }

    LevelConfig draft_;
    std::size_t selected_ = 0;
    ui::TextField* name_ = nullptr;
    Label* mapLabel_ = nullptr;
    Label* duration_ = nullptr;
    Label* target_ = nullptr;
    Label* players_ = nullptr;
    Label* orderNumber_ = nullptr;
    Label* recipe_ = nullptr;
    Label* spawn_ = nullptr;
    Label* lifetime_ = nullptr;
    Label* points_ = nullptr;
    Label* status_ = nullptr;
};

}  // namespace

cocos2d::Scene* CreateLevelEditorScene(const LevelConfig& initial,
                                      std::function<bool(const LevelConfig&)> play,
                                      std::function<void()> goBack) {
    auto* scene = LevelEditorScene::create();
    if (scene) {
        scene->setDraft(initial);
        scene->play = std::move(play);
        scene->goBack = std::move(goBack);
    }
    return scene;
}

}  // namespace overcooked
