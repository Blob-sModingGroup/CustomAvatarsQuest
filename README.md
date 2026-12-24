# 🎭 Custom Avatars (Quest)

Unofficial Quest port of Beat Saber Custom Avatars.

![Platform](https://img.shields.io/badge/platform-Meta_Quest-black?style=for-the-badge)

![Modloader](https://img.shields.io/badge/modloader-Scotland2-yellow?style=for-the-badge)

![Language](https://img.shields.io/badge/language-C%2B%2B-purple?style=for-the-badge)

![Status](https://img.shields.io/badge/status-Tested%20but%20Incomplete-orange?style=for-the-badge)


*Bring custom avatars to Beat Saber on Meta Quest.*

### Quest Port: Lars27110

---

### 📋 Project Information

| Property         | Value                     |
| ---------------- | ------------------------- |
| Project          | Custom Avatars (Quest)    |
| Platform         | Meta Quest                |
| Beat Saber       | 1.40.8 (`1.40.8_7379`)    |
| Modloader        | Scotland2                 |
| Original Mod     | Beat Saber Custom Avatars |
| Original Creator | nicoco007                 |
| Quest Port       | Lars27110                 |
| License          | MIT LICENSE               |

---

## ✨ Features

### 🎭 Avatar System

- Load `.avatar` files.
- Select avatars directly in-game.
- Support for humanoid avatars.
- Support for simple avatars without skeletons.
- Automatic avatar conversion on Quest.
- Converted avatar caching.

### 🦴 Avatar Tracking

- Head tracking.
- Hand tracking.
- Humanoid arm IK.
- Humanoid leg IK.
- Avatar height adjustment.
- Avatar calibration.
- Head visibility settings.

### ⚙️ Settings

- In-game avatar selection.
- Adjustable avatar size.
- Calibration settings.
- Persistent settings.

---

## 🔨 Build

### Requirements

- Windows
- QPM CLI
- Android NDK 27
- Quest modding environment

### Build Commands

| Command       | Description                   |
| ------------- | ----------------------------- |
| `qpm restore` | Restores project dependencies |
| `qpm s qmod`  | Builds the Quest QMOD package |

### Installation

Install the generated `.qmod` file using:

- ModsBeforeFriday (MBF)
- QuestPatcher

---

## 📂 Project Structure

| File / Directory             | Description                        |
| ---------------------------- | ---------------------------------- |
| `src/`                       | Main mod implementation            |
| `src/lzma/`                  | LZMA decompression implementation  |
| `tools/convert_avatar.py`    | External avatar conversion utility |
| `unity/ExportQuestAvatar.cs` | Unity Quest avatar exporter        |
| `LICENSE.txt`                | License information                |

---

## 📥 Installation & Usage

1. Install the `.qmod` using ModsBeforeFriday or QuestPatcher.
2. Launch Beat Saber once.
3. Import your `.avatar` files through MBF while the mod is enabled, or copy them manually.

Avatar directory:

```text
/sdcard/ModData/com.beatgames.beatsaber/Mods/CustomAvatars/Avatars/
```

4. Open Beat Saber.
5. Navigate to:

```text
Mod Settings → Custom Avatars
```

6. Select your desired avatar.

---

## 🔄 PC Avatar Compatibility

Existing PC `.avatar` files can be converted directly on the headset.

### Automatic Conversion

- PC avatars are converted when first selected.
- Converted files are cached in `Converted/`.
- Cached avatars can be reused without repeating the conversion.

### Shader Compatibility

PC shaders are replaced during conversion.

**Important:** Original shader effects are not preserved during the Quest conversion process.

### Manual Conversion

If a texture does not display correctly, the included conversion utility can be used as a fallback:

```text
tools/convert_avatar.py
```

---

## 🛠️ Creating Quest-Compatible Avatars

For the best rendering results, avatars should be exported specifically for Quest.

A PC `.avatar` file cannot be loaded directly as a Quest-compatible avatar without conversion.

### Requirements

| Requirement           | Version / Description                                |
| --------------------- | ---------------------------------------------------- |
| Unity                 | 2022.3.33f1                                          |
| Android Build Support | Required                                             |
| Export Script         | `unity/ExportQuestAvatar.cs`                         |
| Rendering             | Single Pass Instanced / Multiview compatible shaders |

### Export Process

1. Open your avatar's Unity project.
2. Use Unity 2022.3.33f1.
3. Install the Android Build Support module.
4. Place `ExportQuestAvatar.cs` inside `Assets/Editor`.
5. Make sure your shaders support Single Pass Instanced / Multiview.
6. Export your avatar for Quest.

Exporting specifically for Quest provides better rendering compatibility than converting an existing PC avatar.

---

## 🚫 Not Ported

The following original PC features are not included in this Quest port:

- Full Body Tracking.
- Finger tracking.
- Avatar mirror.
- Camera settings.
- Avatar events (combos, etc.).
- TwistRelaxer.
- Custom poses.
- Avatar cover images.
- Author names.
- Per-avatar settings.

---

## 💾 Data & Storage

Avatar files are stored in:

```text
/sdcard/ModData/com.beatgames.beatsaber/Mods/CustomAvatars/Avatars/
```

Converted avatars are cached in:

```text
Converted/
```

This allows the mod to reuse previously converted avatars.

---

## 📜 License & Third-Party Code

This project is based on [Beat Saber Custom Avatars](https://github.com/nicoco007/BeatSaberCustomAvatars) by **nicoco007**.

Original project license: **GNU Lesser General Public License v3.0 (LGPL-3.0)**.

The `src/lzma/` directory contains the LZMA decoder from the 7-Zip SDK by Igor Pavlov, released into the public domain.

---

## ⚠️ Important Information

- This is an unofficial Quest port.
- Original PC avatar shaders are not fully preserved.
- PC avatars require conversion before they can be used on Quest.
- Quest-specific avatar exports are recommended for the best results.
- Please report bugs and compatibility issues in the repository's Issues section.

---

## 💖 Credits

Original Mod: [nicoco007 – Beat Saber Custom Avatars](https://github.com/nicoco007/BeatSaberCustomAvatars)

Quest Port: Lars27110

LZMA SDK: Igor Pavlov

---

**Custom Avatars (Quest) — Bring your avatars into Beat Saber on Meta Quest.**
