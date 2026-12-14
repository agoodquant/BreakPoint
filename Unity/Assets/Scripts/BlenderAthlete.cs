using System;
using System.IO;
using UnityEngine;
using UnityEngine.Rendering;

namespace BreakPoint
{
    // The Blender exporter stores evaluated vertices in the same bind space as ProfessionalRig.
    internal static class BlenderAthlete
    {
        static Vector3 ReadPoint(BinaryReader r)
        {
            return new Vector3(r.ReadSingle(), r.ReadSingle(), r.ReadSingle());
        }

        static Texture2D ReadMap(BinaryReader r, bool linear)
        {
            int size = r.ReadInt32();
            if (size == 0) return null;
            var map = new Texture2D(2, 2, TextureFormat.RGBA32, true, linear);
            if (!map.LoadImage(r.ReadBytes(size), true))
                throw new InvalidDataException("Could not decode the packed athlete map");
            map.anisoLevel = 4;
            return map;
        }

        static Texture2D Knit()
        {
            const int n = 512;
            var yarn = new Texture2D(n, n, TextureFormat.RGBA32, true);
            var pixels = new Color32[n*n];
            var rng = new System.Random(411);
            for (int i = 0; i < pixels.Length; i++)
            {
                int x = i % n, y = i / n;
                int stitch = ((x + ((y >> 2) & 1) * 2) % 4 == 0 && (y & 3) < 3) ? 22 : 0;
                byte value = (byte)(255 - stitch - rng.Next(12));
                pixels[i] = new Color32(value, value, value, 255);
            }
            yarn.SetPixels32(pixels);
            yarn.Apply(true, true);
            return yarn;
        }

        static Material ReadMaterial(BinaryReader r, Material template, Texture2D knit)
        {
            var rgb = ReadPoint(r);
            var m = new Material(template);
            m.SetColor("_BaseColor", new Color(rgb.x, rgb.y, rgb.z).gamma);
            m.SetFloat("_Smoothness", r.ReadSingle());
            Texture2D albedo = ReadMap(r, false);
            Texture2D normal = ReadMap(r, true);
            if (albedo)
            {
                m.SetColor("_BaseColor", new Color(.93f,.97f,1));
                m.SetTexture("_BaseColorMap", albedo);
            }
            else if (m.GetFloat("_Smoothness") < .32f)
            {
                m.SetTexture("_BaseColorMap", knit);
            }
            if (normal)
            {
                m.EnableKeyword("_NORMALMAP");
                m.EnableKeyword("_NORMALMAP_TANGENT_SPACE");
                m.SetTexture("_NormalMap", normal);
                m.SetFloat("_NormalScale", .34f);
            }
            return m;
        }

        // Local landmark falloff is specific to Court One's neutral eye sockets.
        static void BuildBlink(Mesh mesh, Vector3[] vertices)
        {
            var delta = new Vector3[vertices.Length];
            for (int i = 0; i < vertices.Length; ++i)
            {
                Vector3 v = vertices[i];
                float dx = Mathf.Abs(Mathf.Abs(v.x) - .0314f);
                if (dx > .018f || v.z < .118f || v.y < .724f || v.y > .755f) continue;
                float dy = v.y - .7388f;
                float falloff = (1 - Mathf.SmoothStep(0, 1, dx / .018f)) *
                    (1 - Mathf.Clamp01((Mathf.Abs(dy) - .005f) / .011f));
                delta[i] = new Vector3(0, -dy, v.z < .1433f ? -.0035f : .0012f) * falloff;
            }
            mesh.AddBlendShapeFrame("Blink", 100, delta, null, null);
        }

        // Court One's shorts were authored as rigid cuffs. Blend the top seam
        // into the waistband while keeping each hem on its own thigh.
        static void FitKit(Vector3[] vertices, BoneWeight[] weights, bool[] skin)
        {
            for (int i = 0; i < vertices.Length; i++)
            {
                var w = weights[i];
                Vector3 v = vertices[i];
                int bone = w.boneIndex0;
                if (!skin[i] && (bone == 4 || bone == 7))
                {
                    float seam = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(-.236f, -.112f, v.y));
                    w.boneIndex1 = 0;
                    w.weight1 = seam;
                    w.weight0 = 1 - seam;
                    weights[i] = w;
                    v.x *= 1 - .15f * seam;
                    v.z *= 1 - .18f * seam;
                    v.y += .045f * seam;
                }
                if (skin[i] && (bone == 4 || bone == 7) && v.y > -.255f)
                {
                    float covered = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(-.255f, -.16f, v.y));
                    float centre = bone == 4 ? -.104f : .104f;
                    v.x = Mathf.Lerp(v.x, centre, .45f * covered);
                    v.z *= 1 - .64f * covered;
                    // Follow the same seam as the fabric above the moving knee.
                    w.weight1 = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(-.236f, -.112f, v.y));
                    w.weight0 = 1 - w.weight1;
                    w.boneIndex1 = 0;
                    weights[i] = w;
                }
                // Keep the covered part of the calf inside the rigid sock.
                if (skin[i] && (bone == 5 || bone == 8) && v.y < -.59f)
                {
                    float centre = bone == 5 ? -.104f : .104f;
                    var radius = new Vector2(v.x - centre, v.z);
                    float cover = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(-.59f, -.649f, v.y));
                    radius = Vector2.Lerp(radius, Vector2.ClampMagnitude(radius, .047f), cover);
                    v.x = radius.x + centre;
                    v.z = radius.y;
                }
                vertices[i] = v;
            }
        }

        public static bool Attach(Transform root, Transform[] bones, Material template)
        {
            string path = Path.Combine(Application.streamingAssetsPath, "CourtOne", "player.bpa");
            if (!File.Exists(path)) return false;
            using var r = new BinaryReader(File.OpenRead(path));
            if (r.ReadUInt32() != 0x31415042)
                throw new InvalidDataException("Re-export Court One with tools/blender/export.py");
            var bind = new Matrix4x4[bones.Length];
            for (int i = 0; i < bind.Length; ++i)
            {
                bones[i] = new GameObject("Joint " + i).transform;
                bones[i].SetParent(root, false);
                bind[i] = Matrix4x4.Translate(-ReadPoint(r));
            }

            int count = r.ReadInt32();
            var position = new Vector3[count];
            var normal = new Vector3[count];
            var uv = new Vector2[count];
            var weights = new BoneWeight[count];
            for (int i = 0; i < count; i++)
            {
                position[i] = ReadPoint(r);
                normal[i] = ReadPoint(r);
                uv[i] = new Vector2(r.ReadSingle(), r.ReadSingle());
                int first = r.ReadByte(), second = r.ReadByte();
                float blend = r.ReadSingle();
                weights[i] = new BoneWeight {boneIndex0 = first, boneIndex1 = second,
                    weight0 = 1 - blend, weight1 = blend};
            }

            var materials = new Material[r.ReadInt32()];
            var mesh = new Mesh { name = "Court One", indexFormat = IndexFormat.UInt32,
                vertices = position, normals = normal, uv = uv, bindposes = bind,
                boneWeights = weights, subMeshCount = materials.Length };
            var knit = Knit();
            var skin = new bool[count];
            for (int i = 0; i < materials.Length; ++i)
            {
                materials[i] = ReadMaterial(r, template, knit);
                int[] tris = new int[r.ReadInt32()];
                for (int j = 0; j < tris.Length; ++j) tris[j] = r.ReadInt32();
                if (materials[i].GetTexture("_BaseColorMap") != knit)
                    foreach (int vertex in tris) skin[vertex] = true;
                mesh.SetTriangles(tris, i, false);
            }
            FitKit(position, weights, skin);
            mesh.vertices = position;
            mesh.boneWeights = weights;
            BuildBlink(mesh, position);
            mesh.RecalculateBounds();
            mesh.RecalculateTangents();
            var renderer = root.gameObject.AddComponent<SkinnedMeshRenderer>();
            renderer.sharedMaterials = materials;
            renderer.bones = bones;
            renderer.rootBone = root;
            renderer.sharedMesh = mesh;
            renderer.localBounds = new Bounds(Vector3.up * 1.35f, Vector3.one * 5);
            renderer.updateWhenOffscreen = true;
            Debug.Log("COURT_ONE loaded " + count + " vertices and " + materials.Length + " materials");
            return true;
        }
    }
}
