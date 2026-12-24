#pragma once
#include <string>
#include <vector>

#include "custom-types/shared/macros.hpp"
#include "UnityEngine/MonoBehaviour.hpp"

// Persistent component: updates the avatar after tracking, every frame.
DECLARE_CLASS_CODEGEN(CustomAvatars, Driver, UnityEngine::MonoBehaviour) {
    DECLARE_DEFAULT_CTOR();
    DECLARE_INSTANCE_METHOD(void, LateUpdate);
};

namespace ca {

struct Settings {
    std::string avatar;          // file name, empty = none
    float playerEyeHeight = 1.6f;
    float scale = 1.0f;          // manual multiplier
    bool hideHead = true;
    bool textures = true;         // converted PC avatars: textures or flat color
};

extern Settings settings;
extern std::string dataDir;

void loadSettings();
void saveSettings();
std::vector<std::string> listAvatars();
// Loads settings.avatar (empty = remove the avatar). Returns a menu message.
std::string applyAvatar();
void calibrateHeight();
void ensureDriver();
void update();

}  // namespace ca
