// 声明 GameUi、菜谱查询回调和场景创建函数，供菜单、关卡编辑器与对局界面使用。

#pragma once

#include "LevelConfig.h"  // 菜谱查询使用的 RecipeId 来自 A 的 Ids.h。
#include <functional>
#include <vector>

namespace cocos2d {
class Node;
class Scene;
}

namespace overcooked {

enum class IngredientKind;
constexpr float kSidebarWidth = 238.0f;  // 场景和订单栏共用同一宽度。
const char* IngredientName(IngredientKind ingredient);

class GameSession;
struct GameSnapshot;
struct RoundResult;
struct CommandOutcome;

struct RecipeDef;  // B 在 Recipe.h 定义菜谱。

// B 按 RecipeId 返回目录中的菜谱地址，查不到返回 nullptr，C 的订单栏就显示编号。
using RecipeLookup = std::function<const RecipeDef*(RecipeId)>;

class GameUi {
public:
    virtual ~GameUi() = default;

    virtual void showMainMenu() = 0;

    // 选关后请求开局。成功才进厨房，失败留在选关页提示。
    virtual void showLevelSelect(const std::vector<LevelConfig>& levels,
                                 GameSession& session) = 0;

    // A 提供挂载节点，节点和 B 的菜谱目录在挂载期间有效。
    virtual void attachHud(cocos2d::Node& parent, RecipeLookup findRecipe) = 0;

    virtual void refreshHud(const GameSnapshot& state) = 0;

    virtual void showActionFeedback(const CommandOutcome& outcome) = 0;

    virtual void setPauseMenuVisible(bool visible, GameSession& session) = 0;

    virtual void showResult(const RoundResult& result, GameSession& session) = 0;

    // 场景销毁前解除监听，可重复调用。
    virtual void detachHud() = 0;
};

cocos2d::Scene* CreateMainMenuScene();

// 将关卡草稿交给编辑器，试玩与返回由菜单控制器处理。
cocos2d::Scene* CreateLevelEditorScene(const LevelConfig& initial,
                                      std::function<bool(const LevelConfig&)> play,
                                      std::function<void()> goBack);

}  // namespace overcooked
