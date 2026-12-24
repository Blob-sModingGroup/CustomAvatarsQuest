// Put this in Assets/Editor of the Unity project (2022.3.33f1 + Android module) containing the avatar.
// Select the avatar root in the scene, then: Custom Avatars > Export for Quest.
using System.IO;
using UnityEditor;
using UnityEngine;

public static class ExportQuestAvatar
{
    [MenuItem("Custom Avatars/Export for Quest")]
    private static void Export()
    {
        GameObject root = Selection.activeGameObject;
        if (!root || !root.transform.Find("Head") || !root.transform.Find("LeftHand") || !root.transform.Find("RightHand"))
        {
            EditorUtility.DisplayDialog("Export", "Select the avatar root (with Head, LeftHand, RightHand).", "OK");
            return;
        }

        string output = EditorUtility.SaveFilePanel("Export", "", root.name, "avatar");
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
            EditorUtility.DisplayDialog("Export", "Failed: check the Unity console.", "OK");
            return;
        }
        File.Copy(Path.Combine(folder, "avatar"), output, true);
        EditorUtility.DisplayDialog("Export", "Avatar exported.", "OK");
    }
}
