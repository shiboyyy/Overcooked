#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace overcooked {

struct LevelConfig;
cocos2d::Scene* CreateLevelEditorScene(const LevelConfig& initial,
                                      std::function<bool(const LevelConfig&)> play,
                                      std::function<void()> goBack);

}  // namespace overcooked
