#!/usr/bin/env python3
"""Convertit un .avatar PC pour Quest : plateforme Android + textures RGBA32.

pip install UnityPy
python convert_avatar.py MonAvatar.avatar [autres.avatar ...]
Produit MonAvatar.pc.avatar (le mod remplace alors les shaders PC).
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
        raise ValueError("ce fichier n'est pas un AssetBundle Unity")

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
        except Exception as error:  # une texture illisible ne bloque pas le reste
            print(f"  texture {texture.m_Name} non convertie : {error}")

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
            print(f"{name} : échec ({error})")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
