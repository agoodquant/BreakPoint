using System.Collections.Generic;
using System.IO;
using UnityEngine;
using UnityEngine.Rendering;

namespace BreakPoint
{
    // Each submesh shares a tint. Dynamic meshes interpolate the original sampled poses.
    public sealed class CourtMesh
    {
        public readonly Transform Root;
        readonly Mesh mesh;
        readonly Vector3[] rest, normals, position, normal;
        readonly Vector3[][] frames, frameNormals;
        readonly Dictionary<int, Material> palette;
        static Vector3 Read(BinaryReader reader, float scale)
        {
            return new Vector3(reader.ReadInt16(), reader.ReadInt16(), reader.ReadInt16()) / scale;
        }

        public CourtMesh(string name, Dictionary<int, Material> materials, Material template)
        {
            palette = materials;
            Root = new GameObject(name).transform;
            mesh = new Mesh
            {
                name = name,
                indexFormat = IndexFormat.UInt32
            };
            Root.gameObject.AddComponent<MeshFilter>().sharedMesh = mesh;
            var renderer = Root.gameObject.AddComponent<MeshRenderer>();
            var asset = Resources.Load<TextAsset>(name);
            using (var r = new BinaryReader(new MemoryStream(asset.bytes)))
            {
                int n = r.ReadInt32();
                rest = new Vector3[n];
                normals = new Vector3[n];
                for (int i = 0; i < n; i++)
                {
                    rest[i] = new Vector3(r.ReadSingle(), r.ReadSingle(), r.ReadSingle());
                    normals[i] = new Vector3(r.ReadSingle(), r.ReadSingle(), r.ReadSingle());
                }

                mesh.vertices = rest;
                mesh.normals = normals;
                mesh.subMeshCount = r.ReadInt32();
                var mats = new Material[mesh.subMeshCount];
                for (int k = 0; k < mats.Length; k++)
                {
                    var c = new Color32(r.ReadByte(), r.ReadByte(), r.ReadByte(), 255);
                    int key = c.r * 65536 + c.g * 256 + c.b;
                    if (!palette.ContainsKey(key))
                    {
                        var mat = new Material(template);
                        mat.SetColor("_BaseColor", (Color)c);
                        mat.SetFloat("_Smoothness", .26f);
                        palette.Add(key, mat);
                    }

                    mats[k] = palette[key];
                    int[] ids = new int[r.ReadInt32()];
                    for (int i = 0; i < ids.Length; i++)
                        ids[i] = r.ReadInt32();
                    // The exporter mirrors Z. Reverse the winding to keep the lit side facing out.
                    for (int t = 0; t < ids.Length; t += 3)
                    {
                        int tmp = ids[t];
                        ids[t] = ids[t + 2];
                        ids[t + 2] = tmp;
                    }

                    mesh.SetTriangles(ids, k, false);
                }

                renderer.sharedMaterials = mats;
                mesh.RecalculateBounds();
                int poses = r.ReadInt32();
                if (poses == 0)
                {
                    mesh.UploadMeshData(true);
                    return;
                }

                if (poses != MotionLibrary.FrameCount)
                    throw new InvalidDataException("Re-export the motion library for " + name);
                mesh.MarkDynamic();
                mesh.bounds = new Bounds(Vector3.up * 1.5f, new Vector3(4, 4, 4));
                position = new Vector3[n];
                normal = new Vector3[n];
                frames = new Vector3[poses][];
                frameNormals = new Vector3[poses][];
                for (int j = 0; j < poses; j++)
                {
                    frames[j] = new Vector3[n];
                    frameNormals[j] = new Vector3[n];
                    for (int i = 0; i < n; i++)
                    {
                        frames[j][i] = Read(r, 1000);
                        frameNormals[j][i] = Read(r, 30000);
                    }
                }
            }
        }

        public void Show(IPlayer player)
        {
            Root.position = new Vector3(player.X, 0, player.Z);
            PlayerPose pose = player.Pose;
            int a = Mathf.FloorToInt(pose.Frame);
            int b = Mathf.Min(frames.Length - 1, a + 1);
            float fraction = pose.Frame - a;
            Vector3 offset = new Vector3(pose.ContactX, pose.ContactY, 0);
            for (int i = 0; i < rest.Length; i++)
            {
                Vector3 vertex = Vector3.Lerp(frames[a][i], frames[b][i], fraction);
                Vector3 axis = Vector3.Lerp(frameNormals[a][i], frameNormals[b][i], fraction);
                // Plant the feet while the torso reaches into the shot.
                vertex += offset * Mathf.SmoothStep(0, 1, (rest[i].y - .35f) / .95f);
                position[i] = Vector3.Lerp(rest[i], vertex, pose.Weight);
                normal[i] = Vector3.Lerp(normals[i], axis, pose.Weight).normalized;
            }

            mesh.vertices = position;
            mesh.normals = normal;
        }
    }
}
