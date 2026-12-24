#include "avatar.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <memory>

#include "convert.hpp"
#include "main.hpp"
#include "math.hpp"

#include "custom-types/shared/register.hpp"

#include "GlobalNamespace/VRController.hpp"
#include "UnityEngine/Animator.hpp"
#include "UnityEngine/AssetBundle.hpp"
#include "UnityEngine/Camera.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Material.hpp"
#include "UnityEngine/Shader.hpp"
#include "UnityEngine/Texture.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/HumanBodyBones.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/Quaternion.hpp"
#include "UnityEngine/Renderer.hpp"
#include "UnityEngine/Resources.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/XR/XRNode.hpp"

DEFINE_TYPE(CustomAvatars, Driver);

using namespace UnityEngine;
namespace fs = std::filesystem;

namespace ca {

Settings settings;
std::string dataDir;

namespace {

using Tr = SafePtrUnity<Transform>;

V3 pos(Transform* t) { auto v = t->get_position(); return {v.x, v.y, v.z}; }
Q rot(Transform* t) { auto q = t->get_rotation(); return {q.x, q.y, q.z, q.w}; }
void setPos(Transform* t, V3 v) { t->set_position({v.x, v.y, v.z}); }
void setRot(Transform* t, Q q) { t->set_rotation({q.x, q.y, q.z, q.w}); }

// Os pilotés par l'IK
enum Bone { Hips, HeadB, LUpArm, LLoArm, LHand, RUpArm, RLoArm, RHand, LUpLeg, LLoLeg, LFoot, RUpLeg, RLoLeg, RFoot, Count };

struct Target {
    Tr object;          // Head / LeftHand / RightHand du prefab
    V3 posOffset;       // os par rapport à la cible, dans le repère de la cible
    Q rotOffset;
};

struct Instance {
    SafePtrUnity<GameObject> go;
    Tr root;
    Target head, left, right;
    std::array<Tr, Count> bones;
    std::array<Q, Count> restRot;
    V3 hipsRestLocal;
    V3 leftFoot, rightFoot;  // position au repos, repère de la racine
    Q leftFootRot, rightFootRot;
    V3 headInRoot;           // position de Head dans le repère de la racine
    V3 baseScale;
    float eyeHeight = 1.6f;
    bool humanoid = false;
    float yaw = 0;
    bool yawInit = false;
};

Instance current;
SafePtrUnity<GameObject> driverObject;
SafePtrUnity<GlobalNamespace::VRController> leftController, rightController;
float searchTimer = 0;

void destroyCurrent() {
    if (current.go.isAlive()) Object::Destroy(static_cast<Object*>(current.go.ptr()));
    // SafePtrUnity n'a pas d'affectation par copie : on reconstruit l'objet.
    std::destroy_at(&current);
    std::construct_at(&current);
}

bool active(SafePtrUnity<GlobalNamespace::VRController>& c) {
    return c.isAlive() && c->get_isActiveAndEnabled();
}

void findControllers() {
    if (active(leftController) && active(rightController)) return;
    searchTimer -= Time::get_deltaTime();
    if (searchTimer > 0) return;
    searchTimer = 0.5f;
    for (auto c : Resources::FindObjectsOfTypeAll<GlobalNamespace::VRController*>()) {
        if (!c || !c->get_isActiveAndEnabled()) continue;
        auto node = c->get_node().value__;
        if (node == XR::XRNode::LeftHand.value__ && !active(leftController)) leftController = c;
        if (node == XR::XRNode::RightHand.value__ && !active(rightController)) rightController = c;
    }
}

void setHeadHidden(bool hidden) {
    if (current.humanoid) return;  // géré à chaque image par l'échelle de l'os
    if (!current.head.object.isAlive()) return;
    for (auto r : current.head.object->get_gameObject()->GetComponentsInChildren<Renderer*>(true)) {
        r->set_enabled(!hidden);
    }
}

void capture(Target& t, Transform* bone) {
    Transform* obj = t.object.ptr();
    Q inv = inverse(rot(obj));
    t.posOffset = inv * (pos(bone) - pos(obj));
    t.rotOffset = inv * rot(bone);
}

// Les shaders PC (DirectX) ne tournent pas sur Quest : on les remplace par un shader du jeu.
void replaceShaders(GameObject* go) {
    bool textured = settings.textures;
    auto shader = Shader::Find("Unlit/Texture");  // texture + profondeur, s'il est présent
    bool glowAlpha = false;
    if (!shader) {
        glowAlpha = !textured;
        shader = Shader::Find(textured ? "Sprites/Default" : "Custom/SimpleLit");
    }
    if (!shader) {
        PaperLogger.error("Aucun shader de remplacement trouvé");
        return;
    }
    PaperLogger.info("Shader de remplacement : {}", static_cast<std::string>(shader->get_name()));
    for (auto renderer : go->GetComponentsInChildren<Renderer*>(true)) {
        for (auto material : renderer->get_materials()) {
            if (!material) continue;
            // Les shaders PC ne nomment pas tous leur texture "_MainTex".
            PaperLogger.info("Matériau {}", static_cast<std::string>(material->get_name()));
            auto texture = material->GetTexture("_MainTex");
            if (!texture) texture = material->GetTexture("_Tex");  // nom utilisé par BeatSaber/CellShading
            for (auto property : material->GetTexturePropertyNames()) {
                auto candidate = material->GetTexture(property);
                if (!candidate) continue;
                auto key = static_cast<std::string>(property);
                PaperLogger.info("  texture {} = {}", key, static_cast<std::string>(candidate->get_name()));
                bool secondary = false;  // relief, masques, reflets : pas la couleur de l'avatar
                for (auto word : {"Bump", "Normal", "Mask", "Metal", "Occlusion", "Emission", "MatCap", "Ramp", "Spec"}) {
                    if (key.find(word) != std::string::npos) secondary = true;
                }
                if (!texture && !secondary) texture = candidate;
            }
            Color color{1.0f, 1.0f, 1.0f, 1.0f};
            if (material->HasProperty("_Color")) color = material->GetColor("_Color");
            material->set_shader(shader.ptr());
            if (texture) material->set_mainTexture(texture.ptr());
            // SimpleLit : l'alpha contrôle la lueur, 0 évite un avatar éblouissant
            color.a = glowAlpha ? 0.0f : 1.0f;
            material->set_color(color);
        }
    }
}

// Doit être appelé avec la racine à l'origine, sans rotation, à l'échelle du prefab.
void captureRig(Animator* animator) {
    using B = HumanBodyBones;
    const std::array<B, Count> ids = {B::Hips, B::Head,
        B::LeftUpperArm, B::LeftLowerArm, B::LeftHand,
        B::RightUpperArm, B::RightLowerArm, B::RightHand,
        B::LeftUpperLeg, B::LeftLowerLeg, B::LeftFoot,
        B::RightUpperLeg, B::RightLowerLeg, B::RightFoot};
    for (int i = 0; i < Count; i++) {
        auto bone = animator->GetBoneTransform(ids[i]);
        if (!bone) {
            PaperLogger.warn("Os humanoïde {} manquant : IK désactivée", i);
            return;
        }
        current.bones[i] = bone.ptr();
        auto q = bone->get_localRotation();
        current.restRot[i] = {q.x, q.y, q.z, q.w};
    }
    auto hl = current.bones[Hips]->get_localPosition();
    current.hipsRestLocal = {hl.x, hl.y, hl.z};
    current.leftFoot = pos(current.bones[LFoot].ptr());
    current.rightFoot = pos(current.bones[RFoot].ptr());
    current.leftFootRot = rot(current.bones[LFoot].ptr());
    current.rightFootRot = rot(current.bones[RFoot].ptr());
    capture(current.head, current.bones[HeadB].ptr());
    capture(current.left, current.bones[LHand].ptr());
    capture(current.right, current.bones[RHand].ptr());
    animator->set_enabled(false);
    current.humanoid = true;
}

void limb(Bone upper, Bone lower, Bone end, V3 target, V3 pole) {
    Transform* u = current.bones[upper].ptr();
    Transform* l = current.bones[lower].ptr();
    Transform* e = current.bones[end].ptr();
    auto s = solveTwoBone(pos(u), pos(l), pos(e), target, pole);
    setRot(u, fromTo(pos(l) - pos(u), s.mid - pos(u)) * rot(u));
    setRot(l, fromTo(pos(e) - pos(l), s.end - pos(l)) * rot(l));
}

// Renvoie le bundle à charger : le fichier lui-même s'il est déjà Android,
// sinon sa version convertie, gardée en cache dans le dossier Converted.
std::string prepareBundle(std::string const& source, std::string const& name, bool& converted) {
    fs::path folder = dataDir + "/Converted";
    fs::create_directories(folder);
    // La taille et la date dans le nom : un fichier remplacé est reconverti.
    auto stamp = fs::last_write_time(source).time_since_epoch().count();
    std::string prefix = name + ".";
    std::string cached = (folder / (prefix + std::to_string(fs::file_size(source)) + "." +
                                    std::to_string(static_cast<long long>(stamp)) + ".bundle")).string();
    converted = true;
    if (fs::exists(cached)) return cached;

    for (auto const& entry : fs::directory_iterator(folder)) {
        auto old = entry.path().filename().string();
        if (old.starts_with(prefix) && (old.ends_with(".bundle") || old.ends_with(".tmp"))) fs::remove(entry.path());
    }
    std::string temporary = cached + ".tmp";
    if (convertBundle(source, temporary) == BundleResult::AlreadyAndroid) {
        converted = false;
        return source;
    }
    fs::rename(temporary, cached);
    PaperLogger.info("Avatar {} converti pour Quest", name);
    return cached;
}

}  // namespace

void loadSettings() {
    std::ifstream in(dataDir + "/settings.txt");
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "avatar") settings.avatar = value;
        else if (key == "eyeHeight") settings.playerEyeHeight = std::strtof(value.c_str(), nullptr);
        else if (key == "scale") settings.scale = std::strtof(value.c_str(), nullptr);
        else if (key == "textures") settings.textures = value == "1";
        else if (key == "hideHead") settings.hideHead = value == "1";
    }
    settings.playerEyeHeight = std::clamp(settings.playerEyeHeight, 0.8f, 2.3f);
    settings.scale = std::clamp(settings.scale, 0.5f, 2.0f);
}

void saveSettings() {
    std::ofstream out(dataDir + "/settings.txt", std::ios::trunc);
    out << "avatar=" << settings.avatar << "\neyeHeight=" << settings.playerEyeHeight
        << "\nscale=" << settings.scale << "\ntextures=" << (settings.textures ? 1 : 0) << "\nhideHead=" << (settings.hideHead ? 1 : 0) << "\n";
}

std::vector<std::string> listAvatars() {
    std::vector<std::string> files;
    std::error_code ec;
    for (fs::directory_iterator it(dataDir + "/Avatars", ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".avatar") files.push_back(it->path().filename().string());
    }
    std::sort(files.begin(), files.end());
    return files;
}

static std::string loadAvatar() {
    destroyCurrent();
    if (settings.avatar.empty()) return "Aucun avatar";

    std::string path = dataDir + "/Avatars/" + settings.avatar;
    std::error_code ec;
    if (!fs::exists(path, ec)) return "Fichier introuvable : " + settings.avatar;

    bool converted = false;
    std::string bundlePath;
    try {
        bundlePath = prepareBundle(path, settings.avatar, converted);
    } catch (std::exception const& e) {
        PaperLogger.error("Conversion de {} : {}", settings.avatar, e.what());
        return std::string("Conversion impossible : ") + e.what();
    }

    auto bundle = AssetBundle::LoadFromFile(bundlePath);
    if (!bundle) return "Unity refuse ce fichier";

    auto asset = bundle->LoadAsset("Assets/_CustomAvatar.prefab", csTypeOf(GameObject*));
    if (!asset) {
        bundle->Unload(true);
        return "Assets/_CustomAvatar.prefab absent du bundle";
    }
    auto clone = Object::Instantiate(static_cast<Object*>(asset.ptr()));
    bundle->Unload(false);
    if (!clone) return "Instanciation impossible";

    auto* go = reinterpret_cast<GameObject*>(clone.ptr());
    Object::DontDestroyOnLoad(static_cast<Object*>(go));
    go->SetActive(true);
    current.go = go;
    current.root = go->get_transform().ptr();
    Transform* root = current.root.ptr();
    setPos(root, {0, 0, 0});
    setRot(root, {});
    auto s = root->get_localScale();
    current.baseScale = {s.x, s.y, s.z};

    auto head = root->Find("Head"), left = root->Find("LeftHand"), right = root->Find("RightHand");
    if (!head || !left || !right) {
        destroyCurrent();
        return "Objets Head / LeftHand / RightHand manquants";
    }
    current.head.object = head.ptr();
    current.left.object = left.ptr();
    current.right.object = right.ptr();
    current.headInRoot = pos(head.ptr());
    current.eyeHeight = std::max(current.headInRoot.y, 0.1f);

    if (converted || settings.avatar.ends_with(".pc.avatar")) replaceShaders(go);

    // Les couches "première/troisième personne" du PC n'existent pas ici.
    for (auto r : go->GetComponentsInChildren<Renderer*>(true)) r->get_gameObject()->set_layer(0);

    auto animator = go->GetComponentInChildren<Animator*>(true);
    if (animator && animator->get_isHuman()) captureRig(animator);
    setHeadHidden(settings.hideHead);

    PaperLogger.info("Avatar {} chargé (humanoïde : {})", settings.avatar, current.humanoid);
    return "Chargé : " + settings.avatar;
}

// Un témoin reste sur le disque si le jeu plante pendant le chargement d'un avatar.
std::string applyAvatar() {
    std::string marker = dataDir + "/loading";
    std::ofstream(marker) << settings.avatar;
    auto message = loadAvatar();
    std::error_code ec;
    fs::remove(marker, ec);
    return message;
}

void calibrateHeight() {
    auto camera = Camera::get_main();
    if (!camera) return;
    auto t = camera->get_transform();
    auto parent = t->get_parent();
    float floor = parent ? pos(parent.ptr()).y : 0.0f;
    settings.playerEyeHeight = std::clamp(pos(t.ptr()).y - floor, 0.8f, 2.3f);
    saveSettings();
}

void ensureDriver() {
    if (driverObject.isAlive()) return;
    auto go = GameObject::New_ctor("CustomAvatarsDriver");
    Object::DontDestroyOnLoad(static_cast<Object*>(go));
    go->AddComponent<CustomAvatars::Driver*>();
    driverObject = go;
    std::error_code ec;
    if (fs::remove(dataDir + "/loading", ec)) {
        PaperLogger.warn("Plantage au dernier chargement : avatar {} désactivé", settings.avatar);
        settings.avatar.clear();
        saveSettings();
    }
    applyAvatar();
}

void update() {
    if (!current.go.isAlive() || !current.root.isAlive()) return;
    auto camera = Camera::get_main();
    if (!camera) return;
    findControllers();

    Transform* cam = camera->get_transform().ptr();
    auto parent = cam->get_parent();
    float floor = parent ? pos(parent.ptr()).y : 0.0f;
    V3 headPos = pos(cam);
    Q headRot = rot(cam);

    float scale = settings.playerEyeHeight / current.eyeHeight * settings.scale;
    Transform* root = current.root.ptr();
    root->set_localScale({current.baseScale.x * scale, current.baseScale.y * scale, current.baseScale.z * scale});

    // Orientation du corps : suit la tête, avec un léger lissage
    V3 f = headRot * V3{0, 0, 1};
    if (std::fabs(f.y) > 0.9f) f = headRot * V3{0, f.y < 0 ? 1.0f : -1.0f, 0};
    float wanted = std::atan2(f.x, f.z);
    if (!current.yawInit) {
        current.yaw = wanted;
        current.yawInit = true;
    }
    float diff = std::remainder(wanted - current.yaw, 6.2831853f);
    current.yaw += diff * std::min(1.0f, Time::get_deltaTime() * 8.0f);
    Q body = angleY(current.yaw);

    V3 under = headPos - body * V3{current.headInRoot.x * scale, 0, current.headInRoot.z * scale};
    setPos(root, {under.x, floor, under.z});
    setRot(root, body);

    bool hasLeft = active(leftController), hasRight = active(rightController);
    V3 lp = hasLeft ? pos(leftController->get_transform().ptr()) : headPos + body * V3{-0.25f, -0.7f, 0};
    V3 rp = hasRight ? pos(rightController->get_transform().ptr()) : headPos + body * V3{0.25f, -0.7f, 0};
    Q lr = hasLeft ? rot(leftController->get_transform().ptr()) : body;
    Q rr = hasRight ? rot(rightController->get_transform().ptr()) : body;

    if (!current.humanoid) {
        // Avatar simple (sans squelette) : on déplace directement les trois objets
        if (current.head.object.isAlive()) { setPos(current.head.object.ptr(), headPos); setRot(current.head.object.ptr(), headRot); }
        if (current.left.object.isAlive()) { setPos(current.left.object.ptr(), lp); setRot(current.left.object.ptr(), lr); }
        if (current.right.object.isAlive()) { setPos(current.right.object.ptr(), rp); setRot(current.right.object.ptr(), rr); }
        return;
    }

    for (auto& b : current.bones) {
        if (!b.isAlive()) return;
    }
    // Retour à la pose de repos avant de résoudre
    for (int i = 0; i < Count; i++) {
        Q q = current.restRot[i];
        current.bones[i]->set_localRotation({q.x, q.y, q.z, q.w});
    }
    V3 h = current.hipsRestLocal;
    current.bones[Hips]->set_localPosition({h.x, h.y, h.z});
    current.bones[HeadB]->set_localScale({1, 1, 1});

    // Bassin : amène l'os de la tête à sa place (accroupissement, penchement)
    V3 headBone = headPos + headRot * (current.head.posOffset * scale);
    Transform* hips = current.bones[Hips].ptr();
    setPos(hips, pos(hips) + (headBone - pos(current.bones[HeadB].ptr())));

    // Jambes : les pieds restent posés au sol
    V3 origin = pos(root);
    V3 forward = body * V3{0, 0, 1};
    limb(LUpLeg, LLoLeg, LFoot, origin + body * (current.leftFoot * scale), forward);
    limb(RUpLeg, RLoLeg, RFoot, origin + body * (current.rightFoot * scale), forward);
    setRot(current.bones[LFoot].ptr(), body * current.leftFootRot);
    setRot(current.bones[RFoot].ptr(), body * current.rightFootRot);

    // Bras : coudes vers le bas, l'extérieur et l'arrière
    limb(LUpArm, LLoArm, LHand, lp + lr * (current.left.posOffset * scale), body * V3{-0.6f, -1.0f, -0.5f});
    limb(RUpArm, RLoArm, RHand, rp + rr * (current.right.posOffset * scale), body * V3{0.6f, -1.0f, -0.5f});
    setRot(current.bones[LHand].ptr(), lr * current.left.rotOffset);
    setRot(current.bones[RHand].ptr(), rr * current.right.rotOffset);
    setRot(current.bones[HeadB].ptr(), headRot * current.head.rotOffset);
    if (settings.hideHead) current.bones[HeadB]->set_localScale({0.001f, 0.001f, 0.001f});
}

}  // namespace ca

void CustomAvatars::Driver::LateUpdate() { ca::update(); }
