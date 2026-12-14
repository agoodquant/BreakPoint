using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.HighDefinition;

namespace BreakPoint
{
    internal sealed class CourtEnvironment
    {
        readonly Material lit;
        readonly Dictionary<int, Material> palette = new Dictionary<int, Material>();
        readonly ProfessionalRig near;
        readonly ProfessionalRig far;
        readonly GameObject endStand;
        float pan, panSpeed, followThrough;
        Transform Prop(string label, PrimitiveType type, Vector3 point, Vector3 size, int tint)
        {
            var obj = GameObject.CreatePrimitive(type);
            UnityEngine.Object.Destroy(obj.GetComponent<Collider>());
            obj.name = label;
            obj.transform.position = point;
            obj.transform.localScale = size;
            if (!palette.ContainsKey(tint))
            {
                var m = new Material(lit);
                var color = new Color32((byte)(tint >> 16), (byte)(tint >> 8), (byte)tint, 255);
                m.SetColor("_BaseColor", (Color)color);
                m.SetFloat("_Smoothness", .19f);
                palette.Add(tint, m);
            }

            obj.GetComponent<MeshRenderer>().sharedMaterial = palette[tint];
            return obj.transform;
        }

        void Box(string label, float x, float y, float z, float w, float h, float d, int c)
        {
            Prop(label, PrimitiveType.Cube, new Vector3(x, y, z), new Vector3(w, h, d), c);
        }

        Light key, fill;
        Material surface, apron;
        readonly Texture2D[] carpets = new Texture2D[3];
        public bool Inspecting, TrueSize;
        Texture2D CourtTexture(int n)
        {
            if (carpets[n])
                return carpets[n];
            const int w = 512, h = 1024;
            var pixels = new Color32[w * h];
            var rng = new System.Random(990 + n);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    float grain = (float)rng.NextDouble() - .5f;
                    float v = .94f + grain * (n == 0 ? .11f : .24f);
                    if (n == 2)
                    {
                        v -= .098f * ((y / 64) % 2);
                        v -= .05f * Mathf.PerlinNoise(x * .45f, y * .07f);
                        float wear = Mathf.Abs(y - 511) / 512f;
                        if (wear > .91f)
                            v -= .12f * Mathf.PerlinNoise(x * .03f, y * .2f);
                    }

                    if (n == 1)
                        v -= .09f * Mathf.PerlinNoise(x * .04f, y * .04f);
                    byte l = (byte)Mathf.Clamp(v * 255, 0, 255);
                    pixels[y * w + x] = new Color32(l, l, l, 255);
                }

            var t = new Texture2D(w, h, TextureFormat.RGBA32, true, true)
            {
                anisoLevel = 8,
                filterMode = FilterMode.Trilinear
            };
            t.SetPixels32(pixels);
            t.Apply(true, true);
            carpets[n] = t;
            return t;
        }

        GameObject floodlights;
        void RigLights()
        {
            floodlights = new GameObject("Stadium lights");
            var lamp = new Material(lit);
            lamp.SetColor("_BaseColor", Color.white);
            lamp.SetColor("_EmissiveColor", new Color(27500, 30500, 35500));
            lamp.EnableKeyword("_EMISSIVE_COLOR");
            for (int i = -3; i <= 3; i++)
            {
                var rail = Prop("Lighting bar", PrimitiveType.Cube, new Vector3(i * 4.6f, 3.8f, 18.7f), new Vector3(3.85f, .51f, .42f), 0x1a2a40);
                rail.SetParent(floodlights.transform);
                for (int k = -4; k <= 4; k++)
                {
                    var lampUnit = Prop("LED", PrimitiveType.Cube, new Vector3(i * 4.6f + k * .414f, 3.8f, 18.47f), new Vector3(.355f, .32f, .08f), 0xeff4ff);
                    lampUnit.GetComponent<Renderer>().sharedMaterial = lamp;
                    lampUnit.SetParent(floodlights.transform);
                }
            }
        }

        readonly MatchBall ball;
        readonly Transform view;
        public CourtEnvironment(Material lit, Transform view)
        {
            this.lit = lit;
            this.view = view;
            var stands = new CourtMesh("Stands", palette, lit);
            endStand = UnityEngine.Object.Instantiate(stands.Root.gameObject);
            endStand.transform.rotation = Quaternion.Euler(0, 180, 0);
            new CourtMesh("Equipment", palette, lit);
            new CourtMesh("Net", palette, lit);
            near = new ProfessionalRig(lit);
            far = new ProfessionalRig(lit, true);
            Box("Apron", 0, -.051f, 0, 24, .1f, 38, 0x287e81);
            Box("Hardcourt", 0, -.01f, 0, 10.97f, .02f, 23.77f, 0x1956a3);
            foreach (int k in new[]
            {
                -1,
                1
            }

            )
            {
                Box("Baseline", 0, .004f, k * (Rally.Baseline - .0475f), 10.97f, .008f, .095f, 0xffffff);
                Box("Service", 0, .004f, k * (Rally.ServiceLine - .026f), 8.23f, .008f, .052f, 0xffffff);
                foreach (float w in new[]
                {
                    Rally.Singles,
                    5.485f
                }

                )
                    Box("Sideline", k * (w - .026f), .004f, 0, .052f, .008f, 23.77f, 0xffffff);
            }

            Box("Centre", 0, .004f, 0, .052f, .008f, 12.8f, 0xffffff);
            // Single combined mesh keeps net threads out of the per-frame draw loop.
            var grid = new List<CombineInstance>();
            var cube = GameObject.CreatePrimitive(PrimitiveType.Cube);
            var unit = cube.GetComponent<MeshFilter>().sharedMesh;
            for (int k = -66; k <= 66; k++)
            {
                float x = k * .096f, h = .914f + .155f * x * x / 40.83f;
                grid.Add(new CombineInstance { mesh = unit, transform = Matrix4x4.TRS(new Vector3(x, h * .5f, 0), Quaternion.identity, new Vector3(.016f, h, .016f)) });
            }

            for (int k = 1; k <= 10; k++)
                grid.Add(new CombineInstance { mesh = unit, transform = Matrix4x4.TRS(new Vector3(0, k * .09f, 0), Quaternion.identity, new Vector3(12.76f, .016f, .016f)) });
            for (int i = -10; i < 10; i++)
            {
                float x = (i + .5f) * .636f;
                Box("Net tape", x, .914f + .155f * x * x / 40.83f, 0, .639f, .048f, .032f, 0xeaf2f4);
            }

            UnityEngine.Object.Destroy(cube);
            var gridObject = new GameObject("Woven net");
            var netMesh = new Mesh();
            netMesh.CombineMeshes(grid.ToArray());
            gridObject.AddComponent<MeshFilter>().sharedMesh = netMesh;
            gridObject.AddComponent<MeshRenderer>().sharedMaterial = palette[0x112035];
            ball = new MatchBall(lit);
            RigLights();
            key = GameObject.Find("Key").GetComponent<Light>();
            fill = GameObject.Find("Fill").GetComponent<Light>();
            surface = GameObject.Find("Hardcourt").GetComponent<Renderer>().material;
            apron = GameObject.Find("Apron").GetComponent<Renderer>().material;
            var profile = GameObject.Find("Daylight").GetComponent<Volume>().profile;
            depth = profile.Add<DepthOfField>(true);
            depth.focusMode.Override(DepthOfFieldMode.Manual);
            depth.nearFocusStart.Override(.05f);
            depth.nearFocusEnd.Override(.1f);
            depth.farFocusStart.Override(2.7f);
            depth.farFocusEnd.Override(7f);
            var ambient = profile.Add<ScreenSpaceAmbientOcclusion>(true);
            ambient.intensity.Override(1.2f);
            ambient.radius.Override(.45f);
            var vignette = profile.Add<Vignette>(true);
            vignette.intensity.Override(.23f);
            var bloom = profile.Add<Bloom>(true);
            bloom.intensity.Override(.13f);
        }

        readonly DepthOfField depth;
        public void SetConditions(int courtType, bool night)
        {
            floodlights.SetActive(night);
            key.intensity = night ? 37500 : 59800;
            fill.intensity = night ? 15000 : 16400;
            fill.color = night ? new Color(.55f, .7f, 1) : new Color(.72f, .84f, 1);
            key.color = night ? new Color(.8f, .89f, 1) : new Color(1, .91f, .79f);
            key.transform.rotation = Quaternion.Euler(night ? 68 : 41, -132, 0);
            Camera.main.GetComponent<HDAdditionalCameraData>().backgroundColorHDR = night ? new Color(.02f, .03f, .06f) : new Color(.27f, .48f, .74f);
            surface.SetTexture("_BaseColorMap", CourtTexture(courtType));
            surface.SetColor("_BaseColor", Tint(new[] { 0x20569b, 0xc56138, 0x659145 }[courtType]));
            apron.SetColor("_BaseColor", Tint(new[] { 0x216d68, 0x9c432b, 0x316248 }[courtType]));
        }

        public void Draw(Rally game, bool setup, int viewIndex)
        {
            endStand.SetActive(setup);
            var focus = new Vector3(game.X, game.Y, game.Z);
            far.Show(game.Players[1], focus, false);
            near.Show(game.Players[0], focus, setup);
            Camera.main.nearClipPlane = setup || viewIndex != 0 ? .08f : 14;
            depth.active = setup;
            if (setup && Inspecting)
            {
                Camera.main.fieldOfView = 28;
                view.position = new Vector3(2, 1.26f, 4);
                view.LookAt(new Vector3(0, 1.45f, -8));
                ball.Inspect(Camera.main);
                return;
            }
            FrameCourt(game, setup, viewIndex);
            FollowLooseBall(game, setup);
            ball.Draw(game, Camera.main, setup, !TrueSize);
        }

        // Keep the ball within the broadcast frame when it runs beyond the near baseline.
        void FollowLooseBall(Rally game, bool setup)
        {
            if (setup) { followThrough = 0; return; }
            bool loose = game.State == Rally.Phase.Point || game.Over;
            float target = loose ? Mathf.InverseLerp(-11, -18, game.Z) : 0;
            followThrough = Mathf.MoveTowards(followThrough, target, Time.deltaTime * 4);
            if (followThrough <= 0) return;
            view.rotation *= Quaternion.Euler(13 * followThrough,
                Mathf.Clamp(game.X * 1.6f, -16, 16) * followThrough, 0);
            Camera.main.fieldOfView += 8 * followThrough;
        }

        public void PreviewStroke(Player athlete, bool frontView)
        {
            endStand.SetActive(frontView);
            depth.active = false;
            Camera.main.nearClipPlane = .08f;
            Camera.main.fieldOfView = 36;
            var origin = new Vector3(athlete.X, 0, athlete.Z);
            float side = athlete.Hand * (athlete.Motion == 1 ? 1 : -1);
            var contact = origin + new Vector3(side * athlete.HitWidth, athlete.HitHeight, athlete.HitDepth);
            near.Show(athlete, contact, false);
            ball.Preview(contact, athlete.MotionTime, side);
            view.position = origin + (frontView ? new Vector3(-side * 1.35f, 1.72f, 4.15f)
                : new Vector3(-side * (athlete.Motion == 2 ? 1.65f : .55f), 2.02f, -3.92f));
            view.LookAt(origin + new Vector3(side * .08f, 1.07f, 0));
        }

        void FrameCourt(Rally game, bool setup, int viewIndex)
        {
            if (setup)
            {
                float x = game.Players[0].X;
                float z = game.Players[0].Z;
                view.position = new Vector3(x + 1.00f + .18f * Mathf.Sin(Time.time * .29f), 1.52f, z + 2.19f);
                view.LookAt(new Vector3(x + .39f, 1.26f, z - .18f));
                Camera.main.fieldOfView = 32;
                return;
            }

            float track = game.Players[0].X * .42f + game.X * .11f;
            if (viewIndex == 0)
            {
                pan = Mathf.SmoothDamp(pan, track, ref panSpeed, .32f);
                view.position = new Vector3(.42f * pan, 11.8f, -31);
                view.LookAt(new Vector3(pan, .65f, -3.8f));
                Camera.main.fieldOfView = 29.5f;
                return;
            }
            var desired = new Vector3(track, viewIndex == 1 ? 5.6f : 13.6f, viewIndex == 1 ? -21 : -24);
            if (view.position.z > -18 || view.position.z < -26)
                view.position = desired;
            view.position = Vector3.Lerp(view.position, desired, 1 - Mathf.Exp(-6 * Time.deltaTime));
            Camera.main.fieldOfView = 48;
            view.LookAt(new Vector3(track * .44f, .2f, -4.5f));
        }

        static Color Tint(int rgb)
        {
            return new Color32((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb, 255);
        }
    }
}
