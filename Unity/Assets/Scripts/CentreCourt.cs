using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.HighDefinition;

namespace BreakPoint
{
    public sealed class CentreCourt : MonoBehaviour
    {
        public Material lit;
        CourtEnvironment court;
        string[] ratings;
        Rally game;
        Transform view;
        float pending;
        int viewIndex;
        bool setup = true;
        const float Tick = 1f / 120f;
        void Start()
        {
            Application.targetFrameRate = 120;
            ratings = Resources.Load<TextAsset>("Ratings").text.Split(new[] { '\n' }, StringSplitOptions.RemoveEmptyEntries);
            view = Camera.main.transform;
            Camera.main.GetComponent<HDAdditionalCameraData>().antialiasing = HDAdditionalCameraData.AntialiasingMode.SubpixelMorphologicalAntiAliasing;
            view.position = new Vector3(-1.5f, 1.57f, -15.6f);
            court = new CourtEnvironment(lit, view);
            MakeBall();
            InitSession();
            if (!Application.isEditor && Array.IndexOf(Environment.GetCommandLineArgs(), "-courtSmoke") >= 0)
                StartCoroutine(CheckPlayer());
        }

        readonly int[] option =
        {
            0,
            1,
            0,
            0,
            1,
            0
        };
        readonly string[][] choices =
        {
            null,
            null,
            new[]
            {
                "Quick 7",
                "First to 10",
                "Short set",
                "Local 1v1"
            },
            new[]
            {
                "Hard",
                "Clay",
                "Grass"
            },
            new[]
            {
                "Rookie",
                "Club",
                "Pro",
                "Elite"
            },
            new[]
            {
                "Day",
                "Night"
            }
        };
        readonly string[] labels =
        {
            "PLAYER 01",
            "OPPONENT",
            "MATCH",
            "SURFACE",
            "CPU LEVEL",
            "SESSION"
        };
        readonly int[] style =
        {
            0,
            1
        };
        int row, record, wins;
        bool paused, quiet;
        CourtAudio audio;
        Texture2D felt;
        void MakeBall()
        {
            const int n = 64;
            felt = new Texture2D(n, n, TextureFormat.RGBA32, true);
            var pixels = new Color[n * n];
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                {
                    float u = (x - 31.5f) / 32, v = (y - 31.5f) / 32;
                    float r = Mathf.Sqrt(u * u + v * v);
                    float l = Mathf.Clamp01(.66f + v * .42f - u * .22f - r * r * .15f);
                    var c = Color.Lerp(Tint(0x9eaf08), Tint(0xfcff56), l);
                    if (Mathf.Abs(Mathf.Abs(u) - (.32f + .54f * v * v)) < .06f)
                        c = Color.Lerp(c, Color.white, .7f);
                    if (r > .83f)
                        c = new Color(.05f, .12f, .02f, .72f);
                    if (r > 1)
                        c = Color.clear;
                    pixels[y * n + x] = c;
                }

            felt.SetPixels(pixels);
            felt.Apply(true, true);
        }

        void HighlightBall(float scale)
        {
            if (game.State != Rally.Phase.InPlay && game.State != Rally.Phase.Toss)
                return;
            Camera cam = Camera.main;
            Vector3 center = cam.WorldToScreenPoint(court.BallPosition);
            if (center.z <= 0)
                return;
            Vector2 pos = new Vector2(800 + (center.x - Screen.width * .5f) / scale, 450 - (center.y - Screen.height * .5f) / scale);
            float d = Mathf.Clamp(10f + 88f / center.z, 12, 19);
            if (game.State == Rally.Phase.InPlay)
            {
                Vector3 prev = cam.WorldToScreenPoint(court.BallPosition - new Vector3(game.VX, game.VY, game.VZ) * .028f);
                Vector2 step = Vector2.ClampMagnitude(new Vector2(prev.x - center.x, center.y - prev.y) / scale, 38f);
                for (int i = 6; i > 0; i--)
                {
                    float t = i / 6f;
                    GUI.color = new Color(1, 1, .65f, .24f * (1 - t));
                    Vector2 at = pos + step * t;
                    float sz = d * (1 - .5f * t);
                    GUI.DrawTexture(new Rect(at.x - sz / 2, at.y - sz / 2, sz, sz), felt);
                }

                GUI.color = Color.white;
            }

            GUI.DrawTexture(new Rect(pos.x - d / 2, pos.y - d / 2, d, d), felt);
        }

        void InitSession()
        {
            audio = new CourtAudio(view);
            record = PlayerPrefs.GetInt("record");
            wins = PlayerPrefs.GetInt("wins");
            for (int i = 0; i < 6; i++)
                option[i] = Mathf.Clamp(PlayerPrefs.GetInt("slot" + i, option[i]), 0, Count(i) - 1);
            for (int i = 0; i < 2; i++)
                style[i] = Mathf.Clamp(PlayerPrefs.GetInt("style" + i, i), 0, 2);
            quiet = PlayerPrefs.GetInt("muted") == 1;
            viewIndex = Mathf.Clamp(PlayerPrefs.GetInt("camera"), 0, 2);
            Begin();
        }

        int Count(int i)
        {
            return i < 2 ? ratings.Length : choices[i].Length;
        }

        void Save()
        {
            for (int i = 0; i < 6; i++)
                PlayerPrefs.SetInt("slot" + i, option[i]);
            for (int i = 0; i < 2; i++)
                PlayerPrefs.SetInt("style" + i, style[i]);
            PlayerPrefs.SetInt("record", record);
            PlayerPrefs.SetInt("wins", wins);
            PlayerPrefs.SetInt("muted", quiet ? 1 : 0);
            PlayerPrefs.SetInt("camera", viewIndex);
            PlayerPrefs.Save();
        }

        void Change(int i, int dir)
        {
            row = i;
            option[i] = (option[i] + Count(i) + dir) % Count(i);
            Begin();
        }

        void Begin()
        {
            game = new Rally(Player.Parse(ratings[option[0]]), Player.Parse(ratings[option[1]]))
            {
                Local = option[2] == 3,
                ShortSet = option[2] == 2,
                Target = option[2] == 1 ? 10 : 7,
                Surface = option[3],
                Difficulty = option[4]
            };
            PlayingStyles.Apply(game.Players[0], style[0]);
            PlayingStyles.Apply(game.Players[1], style[1]);
            court.SetConditions(option[3], option[5] == 1);
            pending = 0;
            paused = false;
        }

        void CycleStyle(int side)
        {
            style[side] = (style[side] + 1) % 3;
            Begin();
        }

        void Play()
        {
            Begin();
            setup = false;
            Save();
        }

        void OnApplicationFocus(bool focus)
        {
            if (!checking && !focus && !setup && game != null && !game.Over)
                paused = true;
        }

        static bool Tap(KeyCode k)
        {
            return Input.GetKeyDown(k);
        }

        static bool Hold(KeyCode k)
        {
            return Input.GetKey(k);
        }

        static float Axis(KeyCode l, KeyCode r)
        {
            return (Hold(r) ? 1 : 0) - (Hold(l) ? 1 : 0);
        }

        void Update()
        {
            if (Tap(KeyCode.F11))
                Screen.fullScreenMode = Screen.fullScreen ? FullScreenMode.Windowed : FullScreenMode.FullScreenWindow;
            if (Tap(KeyCode.M))
            {
                quiet = !quiet;
                Save();
            }

            if (Tap(KeyCode.B))
            {
                viewIndex = (viewIndex + 1) % 3;
                Save();
            }

            if (setup)
            {
                if (Tap(KeyCode.T))
                    CycleStyle(0);
                if (Tap(KeyCode.Y))
                    CycleStyle(1);
                if (Tap(KeyCode.DownArrow))
                    row = (row + 1) % 6;
                if (Tap(KeyCode.UpArrow))
                    row = (row + 5) % 6;
                if (Tap(KeyCode.LeftArrow) || Tap(KeyCode.RightArrow))
                    Change(row, Tap(KeyCode.RightArrow) ? 1 : -1);
                if (Tap(KeyCode.Return))
                    Play();
                if (Tap(KeyCode.Escape))
                {
                    Save();
                    Application.Quit();
                }
            }
            else if (game.Over)
            {
                if (Tap(KeyCode.Return))
                    Play();
                if (Tap(KeyCode.Escape))
                    setup = true;
            }
            else
            {
                if (Tap(KeyCode.Escape) || Tap(KeyCode.P))
                    paused = !paused;
                if (paused && Tap(KeyCode.Q))
                {
                    setup = true;
                    Begin();
                }

                if (paused && Tap(KeyCode.Return))
                    paused = false;
            }

            if (!checking && !setup && !paused && !game.Over)
            {
                game.SecondX = Axis(KeyCode.A, KeyCode.D);
                game.SecondZ = Axis(KeyCode.S, KeyCode.W);
                game.SecondShot = Hold(KeyCode.J) ? Rally.Stroke.Drop : Hold(KeyCode.H) ? Rally.Stroke.Lob : Hold(KeyCode.G) ? Rally.Stroke.Slice : Rally.Stroke.Drive;
                game.SecondPressed = Hold(KeyCode.F) || game.SecondShot != Rally.Stroke.Drive;
                var shot = Hold(KeyCode.V) ? Rally.Stroke.Drop : Hold(KeyCode.C) ? Rally.Stroke.Lob : Hold(KeyCode.X) ? Rally.Stroke.Slice : Rally.Stroke.Drive;
                pending += Mathf.Min(Time.deltaTime, .1f);
                while (pending >= Tick && !game.Over)
                {
                    int hits = game.Hits, b = game.Bounce;
                    var phase = game.State;
                    game.Step(Tick, Axis(KeyCode.LeftArrow, KeyCode.RightArrow), Axis(KeyCode.DownArrow, KeyCode.UpArrow), Hold(KeyCode.Space) || shot != Rally.Stroke.Drive, shot);
                    pending -= Tick;
                    if (!quiet)
                        audio.AfterStep(game, hits, b, phase);
                    if (game.Over)
                    {
                        if (!game.Local && game.LastWinner == 0)
                            wins++;
                        record = Mathf.Max(record, game.Best);
                        Save();
                    }
                }
            }

            court.Draw(game, setup, viewIndex);
        }

        bool checking;
        System.Collections.IEnumerator CheckPlayer()
        {
            checking = true;
            Application.runInBackground = true;
            for (int i = 0; i < 18; i++)
                yield return null;
            yield return new WaitForEndOfFrame();
            Capture("Exhibition");
            setup = false;
            Begin();
            yield return new WaitForSecondsRealtime(2);
            yield return new WaitForEndOfFrame();
            Capture("Serve");
            for (int i = 0; i < 110; i++)
            {
                game.Step(Tick, 0, 0, i < 55, Rally.Stroke.Drive);
                if (game.Hits == 1 && game.Players[0].MotionTime == 0)
                {
                    yield return null;
                    yield return new WaitForEndOfFrame();
                    Capture("Contact");
                }
            }
            yield return null;
            yield return new WaitForEndOfFrame();
            Capture("Rally");
            int served = game.Hits;
            for (int i = 1; i <= 2; i++)
            {
                option[3] = i;
                option[5] = i % 2;
                Begin();
                for (int k = 0; k < 16; k++)
                    yield return null;
                yield return new WaitForEndOfFrame();
                Capture(i == 1 ? "ClayNight" : "Grass");
            }

            for (int i = 1; i <= 2; i++)
            {
                viewIndex = i;
                yield return new WaitForSecondsRealtime(1);
                yield return new WaitForEndOfFrame();
                Capture("Angle" + i);
            }

            Debug.Log("COURT_CHECK frames captured, hits=" + served + " athletes=" + game.Players.Length);
            Application.Quit(served > 0 ? 0 : 1);
        }

        void Capture(string file)
        {
            var frame = ScreenCapture.CaptureScreenshotAsTexture();
            System.IO.File.WriteAllBytes(System.IO.Path.Combine(Application.dataPath, "..", file + ".png"), frame.EncodeToPNG());
            Destroy(frame);
        }

        const int Navy = 0x071523, Lime = 0xd3fc49, White = 0xf6f9ff, Muted = 0xa4bacd;
        static Color Tint(int rgb)
        {
            return new Color32((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb, 255);
        }

        static void Panel(float x, float y, float w, float h, int c, float alpha = 1)
        {
            var col = Tint(c);
            col.a = alpha;
            GUI.color = col;
            GUI.DrawTexture(new Rect(x, y, w, h), Texture2D.whiteTexture);
            GUI.color = Color.white;
        }

        GUIStyle font;
        void Text(float x, float y, string s, int size, int color = White)
        {
            font.fontSize = size;
            font.normal.textColor = Tint(color);
            GUI.Label(new Rect(x, y, 650, size * 1.6f), s, font);
        }

        bool Button(float x, float y, float w, float h, string label, bool bright = false)
        {
            Rect r = new Rect(x, y, w, h);
            bright |= r.Contains(Event.current.mousePosition);
            Panel(x, y, w, h, bright ? Lime : 0x193049);
            font.fontSize = 19;
            font.normal.textColor = Tint(bright ? Navy : White);
            font.alignment = TextAnchor.MiddleCenter;
            GUI.Label(r, label, font);
            font.alignment = TextAnchor.UpperLeft;
            return GUI.Button(r, GUIContent.none, GUIStyle.none);
        }

        void OnGUI()
        {
            if (game == null)
                return;
            float scale = Mathf.Min(Screen.height / 900f, Screen.width / 1600f);
            GUI.matrix = Matrix4x4.TRS(new Vector3((Screen.width - 1600 * scale) / 2, (Screen.height - 900 * scale) / 2, 0), Quaternion.identity, Vector3.one * scale);
            if (font == null)
                font = new GUIStyle(GUI.skin.label)
                {
                    fontStyle = FontStyle.Bold,
                    wordWrap = false
                };
            if (setup)
            {
                Panel(0, 0, 630, 900, Navy, .96f);
                Panel(52, 53, 6, 22, Lime);
                Text(74, 50, "C E N T R E   C O U R T     /     EXHIBITION", 17);
                Text(46, 89, "BREAK", 64);
                Text(301, 89, "POINT", 64, Lime);
                Text(53, 182, "80 skill profiles     /     Original athletes", 18, Muted);
                for (int i = 0; i < 6; i++)
                {
                    int y = 240 + i * 71;
                    Panel(52, y, 518, 63, row == i ? 0x253e55 : 0x12263a);
                    if (row == i)
                        Panel(52, y, 5, 63, Lime);
                    Text(68, y + 7, i == 1 && option[2] == 3 ? "PLAYER 02" : labels[i], 12, row == i ? Lime : Muted);
                    Text(68, y + 25, i < 2 ? game.Players[i].Name : i == 4 && option[2] == 3 ? "Local" : choices[i][option[i]], 22);
                    if (Button(438, y, 62, 63, "<"))
                        Change(i, -1);
                    if (Button(505, y, 65, 63, ">"))
                        Change(i, 1);
                }

                var p = game.Players[row == 1 ? 1 : 0];
                Text(52, 677, $"SERVE  {p.Serve}      POWER  {p.Power}      SPEED  {p.Speed}      AIM  {p.Control}", 16, Muted);
                if (Button(52, 730, 518, 70, "PLAY MATCH     /     ENTER", true))
                    Play();
                Text(54, 827, "Arrow keys to select and change    •    Esc to quit", 16, Muted);
                if (Button(1280, 45, 265, 52, Screen.fullScreen ? "EXIT FULLSCREEN" : "FULLSCREEN"))
                    Screen.fullScreen = !Screen.fullScreen;
                for (int side = 0; side < 2; side++)
                {
                    if (Button(660 + side * 450, 700, 434, 62, (side == 0 ? "T    P1   /   " : "Y    P2   /   ") + PlayingStyles.Label(style[side])))
                        CycleStyle(side);
                }

                Panel(1130, 783, 415, 66, Navy, .92f);
                Text(1152, 805, $"WINS    {wins}           BEST RALLY    {record}", 18, Lime);
                return;
            }

            HighlightBall(scale);
            Panel(38, 34, 340, 82, Navy, .93f);
            Panel(38, 34, 4, 82, Lime);
            Panel(314, 34, 64, 82, Lime);
            for (int i = 0; i < 2; i++)
            {
                int y = 40 + 39 * i;
                Text(67, y, game.Players[i].Name, 20);
                if (game.Server == i)
                    Panel(51, y + 11, 7, 7, Lime);
                if (game.ShortSet)
                    Text(284, y, game.Games[i].ToString(), 20, Muted);
                Text(330, y, game.DisplayScore(i), 20, Navy);
            }
            if (game.Hits > 0)
            {
                Panel(1324, 34, 238, 40, Navy, .88f);
                Text(1340, 41, $"{game.LastSpeed:0} km/h     /     {game.Hits} {(game.Hits == 1 ? "SHOT" : "SHOTS")}", 17);
            }
            if (paused || game.Over)
            {
                Panel(475, 305, 650, 290, Navy, .97f);
                Text(518, 340, paused ? "PAUSED" : game.Players[game.LastWinner].Name + " wins", 30, Lime);
                Text(518, 409, paused ? "B   Camera       M   Audio       F11   Fullscreen" : $"Aces   {game.Aces[0]} – {game.Aces[1]}       Winners   {game.Winners[0]} – {game.Winners[1]}      Best   {game.Best}", 20);
                if (Button(518, 485, 266, 62, paused ? "RESUME" : "REMATCH", true))
                {
                    if (paused)
                        paused = false;
                    else
                        Play();
                }

                if (Button(807, 485, 270, 62, "MAIN MENU"))
                {
                    setup = true;
                    Begin();
                }

                return;
            }

            if (game.State == Rally.Phase.Toss)
            {
                Panel(580, 766, 440, 22, Navy);
                Panel(580 + 440 * game.IdealRelease - 29, 766, 58, 22, Lime);
                Panel(578 + 440 * game.Toss, 760, 5, 34, White);
            }

            string call = game.Call;
            if (game.State == Rally.Phase.Ready || game.State == Rally.Phase.Toss)
                call = game.Server == 0 ? "HOLD SPACE    /    RELEASE ON GREEN" : game.Local ? "HOLD F    /    RELEASE ON GREEN" : "OPPONENT SERVING";
            if (!string.IsNullOrEmpty(call))
            {
                Panel(554, 797, 492, 56, Navy, .94f);
                Text(582, 810, call, 20, Lime);
            }

            if (game.Hits == 0)
            {
                Text(38, 864, "Arrows   Move      Space   Drive      X   Slice      C   Lob      V   Drop", 15);
                Text(1090, 864, game.Local ? "P2   WASD   /   F   G   H   J" : "B   Camera      M   Audio      Esc   Pause", 16);
            }
        }
    }
}
