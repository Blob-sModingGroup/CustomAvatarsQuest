// À placer dans Assets/Editor du projet Unity (2022.3.33f1 + module Android) qui contient l'avatar.
// Sélectionner la racine de l'avatar dans la scène, puis : Custom Avatars > Exporter pour Quest.
using System.IO;
using UnityEditor;
using UnityEngine;

public static class ExportQuestAvatar
{
    [MenuItem("Custom Avatars/Exporter pour Quest")]
    private static void Export()
    {
        GameObject root = Selection.activeGameObject;
        if (!root || !root.transform.Find("Head") || !root.transform.Find("LeftHand") || !root.transform.Find("RightHand"))
        {
            EditorUtility.DisplayDialog("Export", "Sélectionne la racine de l'avatar (avec Head, LeftHand, RightHand).", "OK");
            return;
        }

        string output = EditorUtility.SaveFilePanel("Exporter", "", root.name, "avatar");
        if (string.IsNullOrEmpty(output)) return;

        const string prefabPath = "Assets/_CustomAvatar.prefab";
        PrefabUtility.SaveAsPrefabAsset(root, prefabPath);

        string folder = "Temp/QuestAvatar";
        Directory.CreateDirectory(folder);
        var build = new AssetBundleBuild { assetBundleName = "avatar", assetNames = new[] { prefabPath } };
        var manifest = BuildPipeline.BuildAssetBundles(folder, new[] { build },
            BuildAssetBundleOptions.ForceRebuildAssetBundle, BuildTarget.Android);
        AssetDatabase.DeleteAsset(prefabPath);

        if (!manifest)
        {
            EditorUtility.DisplayDialog("Export", "Échec : regarde la console Unity.", "OK");
            return;
        }
        File.Copy(Path.Combine(folder, "avatar"), output, true);
        EditorUtility.DisplayDialog("Export", "Avatar exporté.", "OK");
    }
}
