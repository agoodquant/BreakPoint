using System.IO;
using UnityEngine;

namespace BreakPoint
{
    // Reader for tools/bake-pro.js. Bind vertices are in model space, in metres.
    internal static class AthleteSkin
    {
        static Vector3 Point(BinaryReader data)
        {
            return new Vector3(data.ReadSingle(), data.ReadSingle(), data.ReadSingle());
        }

        static Texture2D Palette(BinaryReader data, bool opponent)
        {
            int count = data.ReadInt32();
            var map = new Texture2D(128, count, TextureFormat.RGBA32, false);
            map.wrapMode = TextureWrapMode.Clamp;
            for (int y = 0; y < count; ++y)
            {
                int rgb = data.ReadInt32();
                if (opponent)
                {
                    if (rgb == 0x113955) rgb = 0xb72b19;
                    if (rgb == 0x59d4c8) rgb = 0xffb74f;
                    if (rgb == 0xeae9dc) rgb = 0x203040;
                }
                Color tint = new Color32((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb, 255);
                for (int x = 0; x < map.width; ++x)
                {
                    Color color = tint * (1.25f * x / (map.width - 1));
                    color.a = 1;
                    map.SetPixel(x, y, color);
                }
            }
            map.Apply(false, true);
            return map;
        }

        public static void Attach(Transform root, Transform[] bones, Material template, bool opponent)
        {
            using var data = new BinaryReader(new MemoryStream(Resources.Load<TextAsset>("Professional").bytes));
            var map = Palette(data, opponent);
            var bind = new Matrix4x4[bones.Length];
            for (int i = 0; i < bones.Length; i++)
            {
                bones[i] = new GameObject("Joint " + i).transform;
                bones[i].SetParent(root, false);
                bind[i] = Matrix4x4.Translate(-Point(data));
            }

            int count = data.ReadInt32();
            var vertices = new Vector3[count];
            var uv = new Vector2[count];
            var weights = new BoneWeight[count];
            for (int i = 0; i < count; ++i)
            {
                vertices[i] = Point(data);
                float row = data.ReadSingle();
                int a = (int)data.ReadSingle(), b = (int)data.ReadSingle();
                float blend = data.ReadSingle();
                weights[i] = new BoneWeight { boneIndex0 = a, boneIndex1 = b, weight0 = 1 - blend, weight1 = blend };
                uv[i] = new Vector2(data.ReadSingle() / 1.25f, (row + .5f) / map.height);
            }
            var indices = new int[data.ReadInt32()];
            for (int i = 0; i < indices.Length; ++i)
                indices[i] = data.ReadInt32();

            var mesh = new Mesh { name = "Court Pro", vertices = vertices, uv = uv,
                triangles = indices, bindposes = bind, boneWeights = weights };
            mesh.RecalculateNormals();
            mesh.RecalculateTangents();
            var kit = new Material(template);
            kit.SetTexture("_BaseColorMap", map);
            kit.SetColor("_BaseColor", Color.white);
            kit.SetFloat("_Smoothness", .23f);
            var skin = root.gameObject.AddComponent<SkinnedMeshRenderer>();
            skin.sharedMaterial = kit;
            skin.bones = bones;
            skin.rootBone = root;
            skin.sharedMesh = mesh;
            skin.localBounds = new Bounds(Vector3.up * 1.35f, Vector3.one * 5);
            skin.updateWhenOffscreen = true;
        }
    }
}
