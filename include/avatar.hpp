#pragma once
#include <string>
#include <vector>

#include "custom-types/shared/macros.hpp"
#include "UnityEngine/MonoBehaviour.hpp"

// Composant persistant : met à jour l'avatar après le tracking à chaque image.
DECLARE_CLASS_CODEGEN(CustomAvatars, Driver, UnityEngine::MonoBehaviour) {
    DECLARE_DEFAULT_CTOR();
    DECLARE_INSTANCE_METHOD(void, LateUpdate);
};

namespace ca {

struct Settings {
    std::string avatar;          // nom du fichier, vide = aucun
    float playerEyeHeight = 1.6f;
    float scale = 1.0f;          // multiplicateur manuel
    bool hideHead = true;
    bool textures = true;         // avatars PC convertis : textures ou couleur unie
};

extern Settings settings;
extern std::string dataDir;

void loadSettings();
void saveSettings();
std::vector<std::string> listAvatars();
// Charge settings.avatar (vide = retire l'avatar). Renvoie un message pour le menu.
std::string applyAvatar();
void calibrateHeight();
void ensureDriver();
void update();

}  // namespace ca
