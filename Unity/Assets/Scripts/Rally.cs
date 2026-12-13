using System;

namespace BreakPoint
{
    // Metres and seconds. +Z points from the human baseline toward the CPU.
    // This assembly-free simulation is also exercised by tests/SimulationTest.cs.
    public sealed class Rally
    {
        public enum Phase { Ready, Toss, InPlay, Point, Finished }
        public enum Stroke { Drive, Slice, Lob, Drop }
        public sealed class Player
        {
            public string Name;
            public int Serve, Power, Speed, Control, Net;
            public float X, Z, MotionTime, Stride, Run;
            public int Motion = -1;
            public static Player Parse(string line)
            {
                string[] v = line.Trim().Split('|');
                return new Player {
                    Name = v[0], Serve = int.Parse(v[1]), Power = int.Parse(v[2]),
                    Speed = int.Parse(v[3]), Control = int.Parse(v[4]), Net = int.Parse(v[5])
                };
            }
        }

        public readonly Player[] Players;
        public readonly int[] Score = new int[2];
        public Phase State { get; private set; }
        public int Server { get; private set; }
        public int Receiver { get; private set; }
        public int Hits { get; private set; }
        public float X, Y, Z;
        public float Clock { get; private set; }
        public string Call = "";
        readonly Random random = new Random(391);
        int side, bounces;
        float vx, vy, vz, gravity, depth, reaction, aim, tossQuality, age;
        bool released, service, drop;
        public Rally(Player near, Player far)
        {
            Players = new [] { near, far };
            ResetPoint();
        }
        static float Limit(float value, float low, float high)
        {
            return Math.Max(low, Math.Min(high, value));
        }
        void Change(Phase phase) { State = phase; Clock = 0; }
        void ResetPoint()
        {
            int total = Score[0] + Score[1];
            Server = ((total + 1) / 2) % 2;
            side = total % 2 == 0 ? 1 : -1;
            Hits = 0;
            Call = "";
            for (int i = 0; i < 2; i++) {
                Player p = Players[i];
                int s = i == 0 ? 1 : -1;
                p.X = s * side * (i == Server ? 1.16f : 2.1f);
                p.Z = -s * (i == Server ? 12.21f : 11.6f);
                p.Motion = -1; p.Run = 0; p.Stride = 0;
            }
            X = Players[Server].X; Z = Players[Server].Z; Y = 1.14f;
            released = false; tossQuality = .68f;
            Change(Phase.Ready);
        }
        void Point(int winner)
        {
            Score[winner]++;
            bool done = Score[winner] >= 7 && Score[winner] - Score[1-winner] >= 2;
            Call = Players[winner].Name + (done ? " wins the match" : " wins the point");
            Change(done ? Phase.Finished : Phase.Point);
        }
        void Hit(int i, float steer, Stroke stroke, bool serve)
        {
            int dir = i == 0 ? 1 : -1;
            Player p = Players[i];
            p.Motion = serve ? 0 : (X-p.X) * dir >= 0 ? 1 : 2;
            p.MotionTime = 0;
            service = serve;
            if (serve) {
                Y=2.64f; X=p.X+dir*.17f; Z=p.Z+dir*.255f;
            }
            float quality = i==0 ? tossQuality : .81f;
            float target = serve ? -dir*side*2.1f + steer*1.65f :
                steer*(3.32f + (p.Control-80)*.025f);
            drop = stroke == Stroke.Drop;
            depth = dir * (serve ? 5.8f : drop ? 2.9f : stroke==Stroke.Slice ? 8.1f : 10.24f);
            float speed = serve ? 21 + .228f*(p.Serve-80) + quality*4 :
                16.2f + .19f*(p.Power-80) + (Math.Abs(p.Z)<7 ? (p.Net-80)*.16f : 2.1f);
            float duration = Math.Max(.4f, Math.Abs(depth-Z)/speed);
            duration *= stroke==Stroke.Lob ? 1.68f : drop ? 1.41f : stroke==Stroke.Slice ? 1.19f : 1;
            float t = Limit(Math.Abs(Z/(depth-Z)),.01f,.99f);
            gravity = Math.Max(stroke==Stroke.Lob ? 17f : 22f,
                2*(1.13f-Y*(1-t))/(duration*duration*t*(1-t)));
            vx=(target-X)/duration; vz=(depth-Z)/duration;
            vy=gravity*duration*.5f-Y/duration;
            age=0; bounces=0; Receiver=1-i; Hits++;
            reaction=.225f+(float)random.NextDouble()*.19f;
            aim=(float)(random.NextDouble()<.55 ? -Math.Sign(Players[0].X) : random.NextDouble()*2-1);
            Change(Phase.InPlay);
        }
        static void Move(Player p, float dx, float dz, float dt, float factor)
        {
            float distance=(float)Math.Sqrt(dx*dx+dz*dz);
            float advance=Math.Min(distance,dt*(5.4f+.102f*(p.Speed-75))*factor);
            float k=advance/Math.Max(.0001f,distance);
            p.X=Limit(p.X+dx*k,-6.65f,6.65f);
            p.Z=Math.Sign(p.Z)*Limit(Math.Abs(p.Z+dz*k),1.4f,13.4f);
            p.Run=Limit(advance/(5*dt),0,1);
            p.Stride=(p.Stride+advance*.39f)%1;
        }
        public void Step(float dt, float horizontal, float forward, bool pressing, Stroke shot)
        {
            if (dt<=0 || State==Phase.Finished) return;
            Clock+=dt;
            for (int i=0;i<2;i++) {
                var p=Players[i];
                if (p.Motion>=0) {
                    p.MotionTime+=dt/.53f;
                    if (p.MotionTime>1) p.Motion=-1;
                }
            }
            if (State==Phase.Point) { if(Clock>1.3f) ResetPoint(); return; }
            if (State==Phase.Ready) {
                if (Server==1 ? Clock>.85f : pressing) Change(Phase.Toss);
                return;
            }
            if (State==Phase.Toss) {
                var p=Players[Server];
                float u=Limit(Clock/(Server==0?.71f:.54f),0,1);
                p.Motion=0; p.MotionTime=u-1;
                Y=1.1f+1.54f*u+(float)Math.Sin(Math.PI*u)*.92f;
                X=p.X+(Server==0?1:-1)*(-.24f+.41f*u);
                if (!pressing && !released) { released=true; tossQuality=Limit(1-Math.Abs(u-.65f),.4f,1); }
                if (u>=1) Hit(Server,Server==0?horizontal:0,Stroke.Drive,true);
                return;
            }
            age+=dt;
            X+=vx*dt; Z+=vz*dt; Y+=vy*dt-gravity*dt*dt*.5f; vy-=gravity*dt;
            if (Y<=0) {
                if (++bounces>1) { Point(1-Receiver); return; }
                Y=0; vy=Limit(-vy*.625f,4.8f,7.15f); gravity=19;
                vx*=drop?.31f:.67f; vz*=drop?.31f:.67f;
            }
            if (Math.Abs(Z)>16 || Math.Abs(X)>9) { Point(1-Receiver); return; }
            for(int i=0;i<2;i++){
                Player p=Players[i];
                int dir=i==0?1:-1;
                bool assist=Receiver==i && (i==0?pressing:age>=reaction);
                if(assist) {
                    float z=-dir*Math.Min(12.75f,Math.Abs(depth)+(drop?1.2f:service?4.9f:1.7f));
                    if(!service && Math.Abs(p.Z)<6.2f && Math.Abs(depth)>7) z=p.Z;
                    float x=X+vx*(z-Z)/vz;
                    Move(p,x-p.X-Math.Sign(x-p.X)*Math.Min(Math.Abs(x-p.X),.72f),z-p.Z,dt,
                        (i==0?1.05f:.79f)*Limit(1-Hits*.019f,.6f,1));
                } else if(i==1 || pressing) Move(p,-p.X,-dir*10.7f-p.Z,dt,.47f);
                else Move(p,horizontal*6,forward*6,dt,1);
                if(!assist || (service && bounces==0)) continue;
                float before=(Z-p.Z)*dir;
                if(before>0 && before<6.2f) {
                    p.Motion=(X-p.X)*dir>=0?1:2;
                    p.MotionTime=-Limit((before-.45f)/5,0,1);
                }
                if(before<-.57f || before>.47f || Y<.34f || Y>2.56f) continue;
                if(Math.Abs(X-p.X)>(i==0?1.39f:1.15f)) continue;
                if(i==1 && random.NextDouble()<.055+Hits*.003){Point(0);return;}
                Hit(i,i==0?horizontal:aim,i==0?shot:random.NextDouble()<.14?Stroke.Drop:Stroke.Drive,false);
                break;
            }
        }
    }
}
