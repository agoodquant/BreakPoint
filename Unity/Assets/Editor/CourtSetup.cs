using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.HighDefinition;
using UnityEditor.Build.Reporting;

namespace BreakPoint.Editor
{
    public static class CourtSetup
    {
        const string ScenePath="Assets/CentreCourt.unity";
        [MenuItem("Break Point/Create centre court")]
        public static void CreateCourt()
        {
            if (!Application.isBatchMode && !EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
            if (AssetDatabase.LoadAssetAtPath<SceneAsset>(ScenePath)!=null) {
                EditorSceneManager.OpenScene(ScenePath);
                return;
            }
            PlayerSettings.colorSpace=ColorSpace.Linear;
            var pipeline=GraphicsSettings.defaultRenderPipeline as HDRenderPipelineAsset;
            if (pipeline==null) {
                pipeline=AssetDatabase.LoadAssetAtPath<HDRenderPipelineAsset>("Assets/CourtHDRP.asset");
                if(!pipeline) {
                    pipeline=ScriptableObject.CreateInstance<HDRenderPipelineAsset>();
                    AssetDatabase.CreateAsset(pipeline,"Assets/CourtHDRP.asset");
                }
                GraphicsSettings.defaultRenderPipeline=pipeline;
            }
            var settings=pipeline.currentPlatformRenderPipelineSettings;
            settings.supportWater=false;
            settings.supportVolumetricClouds=false;
            settings.supportVolumetrics=false;
            settings.supportDecals=false;
            settings.supportSSR=false;
            settings.supportSSGI=false;
            settings.supportDistortion=false;
            settings.supportSubsurfaceScattering=false;
            settings.supportedLitShaderMode=RenderPipelineSettings.SupportedLitShaderMode.DeferredOnly;
            pipeline.currentPlatformRenderPipelineSettings=settings;
            EditorUtility.SetDirty(pipeline);
            QualitySettings.renderPipeline=pipeline;
            var scene=EditorSceneManager.NewScene(NewSceneSetup.EmptyScene,NewSceneMode.Single);
            var camera=new GameObject("Broadcast").AddComponent<Camera>();
            camera.tag="MainCamera";
            camera.fieldOfView=48;
            camera.nearClipPlane=.08f;
            camera.transform.position=new Vector3(0,9.1f,-24);
            camera.transform.LookAt(new Vector3(0,0,-4.5f));
            var hd=camera.gameObject.AddComponent<HDAdditionalCameraData>();
            hd.clearColorMode=HDAdditionalCameraData.ClearColorMode.Color;
            hd.backgroundColorHDR=new Color(.27f,.48f,.74f);
            hd.antialiasing=HDAdditionalCameraData.AntialiasingMode.TemporalAntialiasing;
            var volume=new GameObject("Daylight").AddComponent<Volume>();
            volume.isGlobal=true;
            var profile=AssetDatabase.LoadAssetAtPath<VolumeProfile>("Assets/Daylight.asset");
            if (!profile) {
                profile=ScriptableObject.CreateInstance<VolumeProfile>();
                AssetDatabase.CreateAsset(profile,"Assets/Daylight.asset");
                var exposure=profile.Add<Exposure>(true);
                exposure.mode.Override(ExposureMode.Fixed);
                exposure.fixedExposure.Override(12.6f);
                var tone=profile.Add<Tonemapping>(true);
                tone.mode.Override(TonemappingMode.ACES);
                AssetDatabase.AddObjectToAsset(exposure,profile);
                AssetDatabase.AddObjectToAsset(tone,profile);
                EditorUtility.SetDirty(profile);
            }
            volume.sharedProfile=profile;
            Sun("Key",new Vector3(49,-132,0),74000,new Color(1,.91f,.79f),true);
            Sun("Fill",new Vector3(36,58,0),24000,new Color(.72f,.84f,1),false);
            var game=new GameObject("Match").AddComponent<CentreCourt>();
            var lit=AssetDatabase.LoadAssetAtPath<Material>("Assets/Match.mat");
            if (!lit) {
                var shader=Shader.Find("HDRP/Lit");
                if(!shader)throw new System.Exception("Install HDRP and complete the HDRP Wizard first.");
                lit=new Material(shader);
                AssetDatabase.CreateAsset(lit,"Assets/Match.mat");
            }
            game.lit=lit;
            EditorSceneManager.SaveScene(scene,ScenePath);
            EditorBuildSettings.scenes=new[]{new EditorBuildSettingsScene(ScenePath,true)};
            AssetDatabase.SaveAssets();
        }

        static void Sun(string label,Vector3 rotation,float intensity,Color tint,bool shadows) {
            var light=new GameObject(label).AddComponent<Light>();
            light.type=LightType.Directional;
            light.gameObject.AddComponent<HDAdditionalLightData>();
            light.transform.rotation=Quaternion.Euler(rotation);
            light.color=tint;
            light.intensity=intensity;
            light.shadows=shadows?LightShadows.Soft:LightShadows.None;
        }

        [MenuItem("Break Point/Build Windows x64")]
        public static void BuildWindows()
        {
            if(!AssetDatabase.LoadAssetAtPath<SceneAsset>(ScenePath)) CreateCourt();
            if(!AssetDatabase.LoadAssetAtPath<SceneAsset>(ScenePath)) return;
            PlayerSettings.companyName="BreakPoint";
            PlayerSettings.productName="Centre Court";
            PlayerSettings.fullScreenMode=FullScreenMode.FullScreenWindow;
            PlayerSettings.resizableWindow=true;
            PlayerSettings.SetUseDefaultGraphicsAPIs(BuildTarget.StandaloneWindows64,false);
            PlayerSettings.SetGraphicsAPIs(BuildTarget.StandaloneWindows64,new[]{GraphicsDeviceType.Direct3D11});
            AssetDatabase.SaveAssets();
            System.IO.Directory.CreateDirectory("Builds/Windows");
            BuildReport result=BuildPipeline.BuildPlayer(new[]{ScenePath},"Builds/Windows/BreakPoint.exe",
                BuildTarget.StandaloneWindows64,BuildOptions.CompressWithLz4);
            if(result.summary.result!=BuildResult.Succeeded)throw new System.Exception(result.summary.result.ToString());
        }
    }
}
