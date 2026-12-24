#!/usr/bin/env python3
"""Converts a PC .avatar for Quest: Android platform + RGBA32 textures.

pip install UnityPy
python convert_avatar.py MyAvatar.avatar [more.avatar ...]
Writes MyAvatar.pc.avatar (the mod then replaces the PC shaders).
"""
import sys
from pathlib import Path

import UnityPy
from UnityPy.enums import BuildTarget, TextureFormat

MAX_SIZE = 2048


def convert(source: Path) -> Path:
    env = UnityPy.load(str(source))
    patched = 0
    for asset in env.file.files.values():
        if hasattr(asset, "target_platform"):
            asset.target_platform = BuildTarget.Android
            asset._m_target_platform = int(BuildTarget.Android)
            asset.mark_changed()
            patched += 1
    if not patched:
        raise ValueError("this file is not a Unity AssetBundle")

    for obj in env.objects:
        if obj.type.name != "Texture2D":
            continue
        texture = obj.read()
        try:
            image = texture.image
            image.thumbnail((MAX_SIZE, MAX_SIZE))
            mips = 1
            if getattr(texture, "m_MipCount", 1) > 1:
                mips = max(image.size).bit_length()
            texture.set_image(image, target_format=TextureFormat.RGBA32, mipmap_count=mips)
            texture.save()
        except Exception as error:  # one unreadable texture does not stop the rest
            print(f"  texture {texture.m_Name} not converted: {error}")

    output = source.with_name(source.name.removesuffix(".avatar") + ".pc.avatar")
    output.write_bytes(env.file.save(packer="lz4"))
    return output


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    failures = 0
    for name in sys.argv[1:]:
        try:
            print(f"{name} -> {convert(Path(name))}")
        except Exception as error:
            failures += 1
            print(f"{name}: failed ({error})")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
