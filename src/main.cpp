#include "main.hpp"

#include <filesystem>

#include "avatar.hpp"

#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "custom-types/shared/register.hpp"

#include "GlobalNamespace/MainMenuViewController.hpp"
#include "HMUI/CurvedTextMeshPro.hpp"
#include "HMUI/ViewController.hpp"
#include "TMPro/FontStyles.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Transform.hpp"

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

MAKE_HOOK_MATCH(MainMenu_DidActivate, &GlobalNamespace::MainMenuViewController::DidActivate, void,
                GlobalNamespace::MainMenuViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    MainMenu_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);
    ca::ensureDriver();
}

static void DidActivate(HMUI::ViewController* self, bool firstActivation, bool, bool) {
    if (!firstActivation) return;
    auto container = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
    auto parent = container->get_transform();

    auto* status = BSML::Lite::CreateText(parent, "Choisis un avatar", TMPro::FontStyles::Normal, 4.0f);
    auto select = [status](std::string name) {
        ca::settings.avatar = name;
        ca::saveSettings();
        status->set_text(ca::applyAvatar());
    };

    BSML::Lite::CreateToggle(parent, "Cacher la tête", ca::settings.hideHead, [](bool value) {
        ca::settings.hideHead = value;
        ca::saveSettings();
        ca::applyAvatar();
    });
    BSML::Lite::CreateToggle(parent, "Textures (avatars PC)", ca::settings.textures, [](bool value) {
        ca::settings.textures = value;
        ca::saveSettings();
        ca::applyAvatar();
    });
    BSML::Lite::CreateIncrementSetting(parent, "Taille de l'avatar", 2, 0.05f, ca::settings.scale, 0.5f, 2.0f, [](float value) {
        ca::settings.scale = value;
        ca::saveSettings();
    });
    BSML::Lite::CreateUIButton(parent, "Calibrer ma hauteur (tiens-toi droit)", []() { ca::calibrateHeight(); });

    BSML::Lite::CreateUIButton(parent, "Aucun avatar", [select]() { select(""); });
    // La liste est lue à la première ouverture du menu.
    for (auto const& file : ca::listAvatars()) {
        BSML::Lite::CreateUIButton(parent, file, [select, file]() { select(file); });
    }
}

MOD_EXTERN_FUNC void setup(CModInfo* info) noexcept {
    *info = modInfo.to_c();
    Paper::Logger::RegisterFileContextId(PaperLogger.tag);
}

MOD_EXTERN_FUNC void late_load() noexcept {
    il2cpp_functions::Init();

    ca::dataDir = getDataDir(modInfo);
    while (!ca::dataDir.empty() && ca::dataDir.back() == '/') ca::dataDir.pop_back();
    std::error_code ec;
    std::filesystem::create_directories(ca::dataDir + "/Avatars", ec);
    ca::loadSettings();

    custom_types::Register::AutoRegister();
    BSML::Init();
    BSML::Register::RegisterSettingsMenu("Custom Avatars", DidActivate, false);

    INSTALL_HOOK(PaperLogger, MainMenu_DidActivate);
    PaperLogger.info("Custom Avatars chargé");
}
