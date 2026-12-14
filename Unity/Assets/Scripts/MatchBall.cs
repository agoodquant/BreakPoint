using UnityEngine;

namespace BreakPoint
{
    // The seam is a continuous closed curve on the sphere. Sample the same field
    // for the recessed channel, its cream rubber fill and the felt boundaries.
    internal sealed class MatchBall
    {
        const float Diameter = 2 * Rally.Radius;
        readonly Transform body;
        readonly GameObject nap;
        readonly Material felt;
        float lastTime;

        static Vector3 Direction(float u, float v)
        {
            float a = 2 * Mathf.PI * u, b = Mathf.PI * (v - .5f);
            return new Vector3(Mathf.Cos(b) * Mathf.Sin(a), Mathf.Sin(b), Mathf.Cos(b) * Mathf.Cos(a));
        }

        static float Seam(Vector3 p)
        {
            const float bend = 1.25f;
            float f = p.y - bend * (p.x * p.x - p.z * p.z);
            Vector3 gradient = new Vector3(-2 * bend * p.x, 1, 2 * bend * p.z);
            return Mathf.Abs(f) / Mathf.Max(.4f, Vector3.ProjectOnPlane(gradient, p).magnitude);
        }

        static Mesh Shell()
        {
            const int cols = 224, rows = 128;
            var v = new Vector3[(cols + 1) * (rows + 1)];
            var uv = new Vector2[v.Length];
            var indices = new int[cols * rows * 6];
            int cursor = 0;
            for (int y = 0; y <= rows; y++)
                for (int x = 0; x <= cols; x++)
                {
                    int i = y * (cols + 1) + x;
                    uv[i] = new Vector2((float)x / cols, (float)y / rows);
                    Vector3 p = Direction(uv[i].x, uv[i].y);
                    float rim = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.021f, .06f, Seam(p)));
                    v[i] = p * (.493f + .007f * rim);
                    if (x == cols || y == rows) continue;
                    int j = i + cols + 1;
                    indices[cursor++] = i;
                    indices[cursor++] = i + 1;
                    indices[cursor++] = j;
                    indices[cursor++] = j;
                    indices[cursor++] = i + 1;
                    indices[cursor++] = j + 1;
                }
            var mesh = new Mesh { name = "Felt panels", vertices = v, uv = uv, triangles = indices };
            mesh.RecalculateNormals();
            var normals = mesh.normals;
            for (int i = 0; i < normals.Length; i++)
                if (Seam(v[i].normalized) > .095f)
                    normals[i] = v[i].normalized;
            mesh.normals = normals;
            mesh.RecalculateTangents();
            return mesh;
        }

        static Texture2D Felt()
        {
            const int w = 1024, h = 512;
            var tex = new Texture2D(w, h, TextureFormat.RGBA32, true);
            var pixels = new Color32[w * h];
            var random = new System.Random(242);
            Color wool = new Color32(221, 245, 30, 255);
            Color rubber = new Color32(252, 249, 218, 255);
            Color edge = new Color32(157, 161, 55, 255);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    Vector3 p = Direction((x + .5f) / w, (y + .5f) / h);
                    float grain = (float)random.NextDouble() - .5f;
                    float distance = Seam(p) + .008f * grain;
                    float fleck = Mathf.PerlinNoise(32 * p.x + 8 * p.y, 46 * p.z - 23 * p.y);
                    Color napColor = wool * (.94f + grain * .3f + fleck * .13f);
                    Color col = Color.Lerp(rubber, edge, Mathf.InverseLerp(.028f, .039f, distance));
                    col = Color.Lerp(col, napColor, Mathf.InverseLerp(.039f, .054f, distance));
                    col.a = 1;
                    pixels[y * w + x] = col;
                }
            tex.SetPixels32(pixels);
            tex.Apply(true, true);
            return tex;
        }

        // Tiny, slightly inclined felt fibres are visible only in the equipment view.
        static Mesh Fibres()
        {
            const int count = 21000;
            var verts = new Vector3[count * 3];
            var normals = new Vector3[verts.Length];
            var indices = new int[verts.Length];
            var rng = new System.Random(19);
            for (int i = 0; i < verts.Length; i += 3)
            {
                Vector3 p;
                do
                {
                    p = Direction((float)rng.NextDouble(), .5f + Mathf.Asin((float)rng.NextDouble() * 2 - 1) / Mathf.PI);
                } while (Seam(p) < .05f);
                Vector3 tangent = Quaternion.AngleAxis((float)rng.NextDouble() * 360, p) *
                    Vector3.Cross(p, Vector3.up).normalized;
                verts[i] = p * .499f - tangent * .0017f;
                verts[i + 1] = p * .499f + tangent * .0017f;
                verts[i + 2] = p * (.501f + .005f * (float)rng.NextDouble()) + Vector3.Cross(p, tangent) * .009f;
                for (int k = i; k < i + 3; ++k)
                {
                    normals[k] = p;
                    indices[k] = k;
                }
            }
            return new Mesh { name = "Wool", vertices = verts, normals = normals, triangles = indices };
        }

        public MatchBall(Material lit)
        {
            body = new GameObject("Match ball").transform;
            body.gameObject.AddComponent<MeshFilter>().sharedMesh = Shell();
            felt = new Material(lit);
            felt.SetTexture("_BaseColorMap", Felt());
            felt.SetColor("_BaseColor", Color.white);
            felt.SetFloat("_Smoothness", .095f);
            var renderer = body.gameObject.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = felt;
            renderer.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
            felt.EnableKeyword("_EMISSIVE_COLOR");
            nap = new GameObject("Fuzz");
            nap.transform.SetParent(body, false);
            nap.AddComponent<MeshFilter>().sharedMesh = Fibres();
            var wool = new Material(lit);
            wool.SetColor("_BaseColor", new Color32(227, 244, 51, 255));
            wool.SetFloat("_Smoothness", .08f);
            nap.AddComponent<MeshRenderer>().sharedMaterial = wool;
        }

        public void Inspect(Camera camera)
        {
            body.gameObject.SetActive(true);
            nap.SetActive(true);
            felt.SetColor("_EmissiveColor", Color.black);
            body.localScale = Vector3.one * Diameter;
            body.position = camera.ViewportToWorldPoint(new Vector3(.695f, .555f, .232f));
            body.rotation = Quaternion.Euler(24, Time.time * 18, 36);
        }

        // A repeatable practice feed, evaluated in clip time so stepping backwards
        // keeps the ball aligned with the contact frame.
        public void Preview(Vector3 contact, float phase, float side)
        {
            body.gameObject.SetActive(true);
            nap.SetActive(false);
            felt.SetColor("_EmissiveColor", Color.black);
            body.localScale = Vector3.one * Diameter;
            float t = phase * (phase < 0 ? .56f : .53f);
            Vector3 speed = t < 0 ? new Vector3(-.85f * side, -1.15f, -15) :
                new Vector3(-1.8f * side, 4.1f, 22);
            body.position = contact + speed * t + Vector3.down * (4.905f * t * t);
            body.rotation = Quaternion.Euler((t < 0 ? -5300 : 8900) * t, 0, 30);
        }

        public void Draw(Rally game, Camera camera, bool setup, bool visibilityAid)
        {
            body.gameObject.SetActive(!setup && game.BallVisible);
            nap.SetActive(false);
            // Lift shadow-side contrast against the net without drawing an overlay.
            felt.SetColor("_EmissiveColor", visibilityAid ? new Color(5700, 7200, 125) : Color.black);
            var point = new Vector3(game.X, game.Y, game.Z);
            float z = camera.WorldToViewportPoint(point).z;
            // Optional lower bound in screen space for distant points on the broadcast camera.
            float floor = z * 2 * Mathf.Tan(camera.fieldOfView * .5f * Mathf.Deg2Rad) * .0095f;
            float size = visibilityAid ? Mathf.Max(Diameter, floor) : Diameter;
            body.localScale = Vector3.one * size;
            point.y = Mathf.Max(point.y, size * .5f);
            body.position = point;
            float elapsed = Mathf.Max(0, game.Clock - lastTime);
            lastTime = game.Clock;
            Vector3 rpm = new Vector3(game.TopRpm, game.SideRpm, game.RollRpm);
            if (game.State == Rally.Phase.Toss)
                rpm = new Vector3(-65, 35, 0);
            if (rpm.sqrMagnitude > 0)
                body.Rotate(rpm.normalized, rpm.magnitude * 6 * elapsed, Space.World);
        }
    }
}
