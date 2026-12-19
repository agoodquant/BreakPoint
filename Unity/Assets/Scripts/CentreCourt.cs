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
        static string ShotName(Rally.Stroke shot, bool serve)
        {
            switch (shot)
            {
                case Rally.Stroke.Topspin: return serve ? "KICK" : "TOPSPIN";
                case Rally.Stroke.KickSlice: return "KICK + SLICE";
                case Rally.Stroke.Drop: return "DROP";
                case Rally.Stroke.Lob: return "LOB";
                case Rally.Stroke.Slice: return "SLICE";
                default: return "FLAT";
            }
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
            court.TrueSize = PlayerPrefs.GetInt("trueSize") == 1;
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
            PlayerPrefs.SetInt("trueSize", court.TrueSize ? 1 : 0);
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
            court.Inspecting = false;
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
            if (Tap(KeyCode.N))
            {
                court.TrueSize = !court.TrueSize;
                Save();
            }
            if (setup && preview == null && Tap(KeyCode.F))
                court.Inspecting = !court.Inspecting;
            if (Tap(KeyCode.M))
            {
                quiet = !quiet;
                Save();
            }

            if (preview != null && Tap(KeyCode.B)) frontView = !frontView;
            else if (Tap(KeyCode.B))
            {
                viewIndex = (viewIndex + 1) % 3;
                Save();
            }

            if (setup && preview != null)
            {
                PreviewControls();
                return;
            }
            if (setup)
            {
                if (Tap(KeyCode.G))
                {
                    court.Inspecting = false;
                    court.Draw(game, true, viewIndex);
                    frontView = false;
                    ShowStroke(1, -1);
                    court.PreviewStroke(preview, frontView);
                    return;
                }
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

            if (!checking && !setup && !paused && game.Over)
            {
                pending += Mathf.Min(Time.deltaTime, .1f);
                while (pending >= Tick)
                {
                    game.Step(Tick, 0, 0, false, Rally.Stroke.Drive);
                    pending -= Tick;
                }
            }
            if (!checking && !setup && !paused && !game.Over)
            {
                game.SecondX = Axis(KeyCode.LeftArrow, KeyCode.RightArrow);
                game.SecondZ = Axis(KeyCode.DownArrow, KeyCode.UpArrow);
                var other = new ShotInput(game.Serving(1), Hold(KeyCode.Alpha1), Hold(KeyCode.Alpha2),
                    Hold(KeyCode.Alpha3), Hold(KeyCode.Alpha4), Hold(KeyCode.Alpha5), secondPlayer: true);
                game.SecondShot = other.Shot;
                game.SecondPressed = game.Local && other.Held;
                var primary = new ShotInput(game.Serving(0), Hold(KeyCode.H), Hold(KeyCode.J),
                    Hold(KeyCode.K), Hold(KeyCode.L), Hold(KeyCode.I));
                pending += Mathf.Min(Time.deltaTime, .1f);
                while (pending >= Tick && !game.Over)
                {
                    int hits = game.Hits, b = game.Bounce;
                    var phase = game.State;
                    game.Step(Tick, Axis(KeyCode.A, KeyCode.D), Axis(KeyCode.S, KeyCode.W),
                        primary.Held, primary.Shot);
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

        // This throwaway athlete keeps the preview independent of live match state.
        Player preview;
        bool frozen, frontView;

        void ShowStroke(int motion, float phase)
        {
            preview = Player.Parse(ratings[option[0]]);
            PlayingStyles.Apply(preview, style[0]);
            preview.Z = -11.9f;
            preview.Motion = motion;
            preview.HitWidth = motion == 1 ? .94f : preview.Backhand == 0 ? .87f : .75f;
            preview.HitDepth = motion == 1 ? .56f : .61f;
            preview.MotionTime = phase;
            frozen = false;
        }

        void PreviewControls()
        {
            if (Tap(KeyCode.Escape) || (Tap(KeyCode.G) && preview.Motion == 2))
            {
                preview = null;
                court.Draw(game, true, viewIndex);
                return;
            }
            if (Tap(KeyCode.G)) ShowStroke(2, -1);
            if (Tap(KeyCode.Space)) frozen = !frozen;
            if (Tap(KeyCode.A) || Tap(KeyCode.D))
            {
                frozen = true;
                preview.MotionTime = Mathf.Clamp(preview.MotionTime + (Tap(KeyCode.A) ? -.05f : .05f), -1, 1);
            }
            if (!frozen && !checking)
                preview.MotionTime = Mathf.Repeat(1 + preview.MotionTime + Time.deltaTime * .68f, 2) - 1;
            court.PreviewStroke(preview, frontView);
        }

        // Drive the same controller used in a match. Run to the expected bounce
        // before pressing deliberately late, then let the opponent play the ball.
        System.Collections.IEnumerator CheckReturn()
        {
            game = new Rally(Player.Parse(ratings[0]), Player.Parse(ratings[1])) { Difficulty = 1 };
            PlayingStyles.Apply(game.Players[0], 0);
            PlayingStyles.Apply(game.Players[1], 1);
            bool late = false;
            for (int t = 0; t < 900 && game.Hits < 4; t++)
            {
                int count = game.Hits;
                float move = 0;
                bool press = game.State == Rally.Phase.Ready ||
                    (game.State == Rally.Phase.Toss && game.Toss < game.IdealRelease);
                if (count == 2)
                {
                    var p = game.Players[0];
                    float dx = game.TargetX - Mathf.Sign(game.TargetX)*.5f - p.X;
                    press = game.Z-p.Z < 1.5f;
                    if (!press && Mathf.Abs(dx) > .12f) move = Mathf.Sign(dx);
                }
                game.Step(Tick, move, 0, press, Rally.Stroke.Drive);
                if (game.State == Rally.Phase.Point) break;
                if (t % 7 == 0) yield return null;
                if (game.Hits == 3) late = game.LateReturn;
                string frame = null;
                if (count == 1 && game.Hits == 2) frame = "CpuReturn";
                if (count == 3 && game.Hits == 3 && game.Flight >= .65f && game.Flight < .65f + Tick) frame = "LateBlock";
                if (count == 3 && game.Hits == 4) frame = "OnTheRise";
                if (frame == null) continue;
                for (int f=0; f<5; f++) yield return null;
                yield return new WaitForEndOfFrame();
                Capture(frame);
            }
            Debug.Log($"RETURN_CHECK hits={game.Hits} late={late} rising={game.RisingDrive} z={game.Players[1].Z:F2} speed={game.LastSpeed:F1}");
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
            for (int motion = 1; motion <= 2; ++motion)
            {
                foreach (float phase in new [] { -.5f, 0, .42f, .68f })
                {
                    ShowStroke(motion, phase);
                    for (int f = 0; f < 6; ++f) yield return null;
                    yield return new WaitForEndOfFrame();
                    Capture((motion == 1 ? "Forehand" : "Backhand") +
                        (phase < 0 ? "Coil" : phase > .6f ? "Step" : phase > 0 ? "Finish" : "Impact"));
                }
            }
            frontView = true;
            ShowStroke(2, 0);
            for (int f = 0; f < 6; ++f) yield return null;
            yield return new WaitForEndOfFrame();
            Capture("BackhandFront");
            frontView = false;
            preview = null;
            court.Inspecting = true;
            for (int i = 0; i < 10; ++i)
                yield return null;
            yield return new WaitForEndOfFrame();
            Capture("MatchBall");
            court.Inspecting = false;
            setup = false;
            Begin();
            yield return new WaitForSecondsRealtime(2);
            yield return new WaitForEndOfFrame();
            Capture("Serve");
            game.Local = true;
            float startX = game.Players[0].X;
            for (int i = 0; i < 78; i++) game.Step(Tick, 1, 0, false, Rally.Stroke.Drive);
            for (int i = 0; i < 12; i++) yield return null;
            yield return new WaitForEndOfFrame();
            Capture("WideStance");
            bool moved = game.Players[0].X > startX + 1.5f;
            Debug.Log($"STANCE_CHECK moved={moved} from={startX:F2} to={game.Players[0].X:F2}");
            Begin();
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
            yield return CheckReturn();

            // Early release, aimed beyond the left edge. Keep capturing after the decision.
            Begin();
            game.Local = true;
            for (int t = 0; t < 300 && !game.Fault; t++)
                game.Step(Tick, -1, 0, t == 0, Rally.Stroke.Drive);
            for (int frame = 0; frame < 8; ++frame) yield return null;
            bool called = game.Fault && game.BallVisible && game.Score[1] == 1;
            yield return null;
            yield return new WaitForEndOfFrame();
            Capture("Out");
            float z = game.Z;
            for (int t = 0; t < 42; t++)
            {
                game.Step(Tick, 0, 0, false, Rally.Stroke.Drive);
                if (t % 3 == 0) yield return null;
            }
            yield return new WaitForEndOfFrame();
            Capture("AfterOut");
            bool moving = game.BallVisible && game.Y > .15f && game.Z > z + 1 && game.Score[1] == 1;
            Debug.Log($"OUT_CHECK call={called} continued={moving} landed={game.LandingX:F3},{game.LandingZ:F3} now={game.X:F3},{game.Y:F3},{game.Z:F3}");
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
            Application.Quit(served > 0 && called && moving && moved ? 0 : 1);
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
            if (setup && preview != null)
            {
                Panel(36, 35, 366, 74, Navy, .94f);
                Panel(36, 35, 5, 74, Lime);
                Text(56, 43, preview.Motion == 1 ? "FOREHAND" : preview.Backhand == 1 ? "TWO-HANDED BACKHAND" : "ONE-HANDED BACKHAND", 21, Lime);
                float phase = preview.MotionTime;
                Text(56, 74, phase < -.34f ? "Preparation" : phase < -.06f ? "Uncoil" : phase < .06f ? "Contact" :
                    phase < .5f ? "Follow-through" : "Recovery", 17);
                Panel(0, 841, 1600, 59, Navy, .95f);
                Panel(0, 841, (phase+1)*800, 4, Lime);
                Text(45, 857, frozen ? "Space   Play       A / D   Step" : "Space   Pause       A / D   Step", 18);
                Text(672, 857, "B   Change angle", 18, Lime);
                Text(1130, 857, preview.Motion == 1 ? "G   Backhand        Esc   Return" : "G   Return        Esc   Return", 18);
                return;
            }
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
                Text(54, 855, "G    View strokes in slow motion", 16, Lime);
                Text(54, 820, "Arrow keys to select and change    •    Esc to quit", 16, Muted);
                if (Button(1280, 45, 265, 52, Screen.fullScreen ? "EXIT FULLSCREEN" : "FULLSCREEN"))
                    Screen.fullScreen = !Screen.fullScreen;
                for (int side = 0; side < 2; side++)
                {
                    if (Button(660 + side * 450, 700, 434, 62, (side == 0 ? "T    P1   /   " : "Y    P2   /   ") + PlayingStyles.Label(style[side])))
                        CycleStyle(side);
                }

                if (Button(660, 783, 434, 66, court.Inspecting ? "F    RETURN TO PLAYER" : "F    INSPECT MATCH BALL"))
                    court.Inspecting = !court.Inspecting;
                Panel(1130, 783, 415, 66, Navy, .92f);
                Text(1152, 805, $"WINS    {wins}           BEST RALLY    {record}", 18, Lime);
                return;
            }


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
                Panel(1140, 34, 422, 40, Navy, .88f);
                string result = game.LateReturn ? "LATE BLOCK" : game.RisingDrive ? "ON THE RISE" :
                    ShotName(game.LastStroke, game.IsServe);
                Text(1156, 41, result, 17, Lime);
                Text(1340, 41, $"{game.LastSpeed:0} km/h     /     {game.Hits} {(game.Hits == 1 ? "SHOT" : "SHOTS")}", 17);
            }
            if (game.Fault && !paused)
            {
                Panel(38, 118, 340, 40, Navy, .94f);
                Text(54, 125, "OUT", 17, Lime);
                Text(128, 125, "Point to " + game.Players[game.LastWinner].Name, 16);
            }
            if (paused || game.Over)
            {
                Panel(475, 305, 650, 290, Navy, .97f);
                Text(518, 340, paused ? "PAUSED" : game.Players[game.LastWinner].Name + " wins", 30, Lime);
                Text(518, 409, paused ? "B   Camera       M   Audio       F11   Fullscreen" : $"Aces   {game.Aces[0]} – {game.Aces[1]}       Winners   {game.Winners[0]} – {game.Winners[1]}      Best   {game.Best}", 20);
                if (paused)
                {
                    Text(518, 376, court.TrueSize ? "N    Ball size    /    Actual" : "N    Ball size    /    Visibility assist", 17, Lime);
                    Text(518, 449, "WASD    Move     H    Flat     J    Topspin     K    Drop     L    Lob     I    Slice", 15);
                }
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

            if (game.Serving(0) || game.Local && game.Serving(1))
            {
                string keys = game.Server == 0 ? "A / D" : "Left / Right";
                bool moving = game.State == Rally.Phase.Ready || game.Toss < Rally.PlantTime;
                Panel(42, 792, 425, 48, Navy, .9f);
                Text(60, 804, keys + (moving ? "    Move along baseline" : "    Aim serve"), 18, Lime);
            }
            string call = game.Fault ? "" : game.Call;
            if (game.State == Rally.Phase.Ready || game.State == Rally.Phase.Toss)
            {
                if (game.Server == 1 && !game.Local)
                    call = "OPPONENT SERVING";
                else if (game.State == Rally.Phase.Toss)
                    call = ShotName(game.ServeChoice, true) + (game.Released ? "    /    LOCKED" : "    /    RELEASE ON GREEN");
                else
                    call = game.Server == 0 ? "H  Flat      J  Kick      I  Slice      J+I  Mix" : "1  Flat      2  Kick      5  Slice      2+4  Mix";
            }
            if (!string.IsNullOrEmpty(call))
            {
                Panel(554, 797, 492, 56, Navy, .94f);
                Text(582, 810, call, 20, Lime);
            }

            if (game.Hits == 0)
            {
                Panel(0, 850, 1600, 50, Navy, .88f);
                Text(38, 863, "WASD   Move / Aim     H   Flat     J   Topspin     K   Drop     L   Lob     I   Slice", 16);
                Text(740, 863, court.TrueSize ? "N   Actual size" : "N   Visibility assist", 16, Lime);
                Text(992, 863, game.Local ? "P2   Arrows     1   Flat     2   Topspin     3   Drop     4   Lob     5   Slice" : "B   Camera       M   Audio       Esc   Pause       F11   Fullscreen", 16);
            }
        }
    }
}
