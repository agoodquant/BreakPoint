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
        readonly Dictionary<int,Material> palette = new Dictionary<int,Material>();
        readonly CourtMesh[] avatar = new CourtMesh[2];

        string[] ratings;
        Rally game;
        Transform ball, view;
        float pending;
        int viewIndex;
        bool setup=true;
        const float Tick = 1f/120f;

        Transform Prop(string label, PrimitiveType type, Vector3 point, Vector3 size, int tint) {
            var obj=GameObject.CreatePrimitive(type);
            Destroy(obj.GetComponent<Collider>());
            obj.name=label; obj.transform.position=point; obj.transform.localScale=size;
            if(!palette.ContainsKey(tint)){
                var m=new Material(lit);
                var color=new Color32((byte)(tint>>16),(byte)(tint>>8),(byte)tint,255);
                m.SetColor("_BaseColor",(Color)color);
                m.SetFloat("_Smoothness",.19f);
                palette.Add(tint,m);
            }
            obj.GetComponent<MeshRenderer>().sharedMaterial=palette[tint];
            return obj.transform;
        }
        void Box(string label,float x,float y,float z,float w,float h,float d,int c){
            Prop(label,PrimitiveType.Cube,new Vector3(x,y,z),new Vector3(w,h,d),c);
        }

        void Start() {
            Application.targetFrameRate=120;
            ratings=Resources.Load<TextAsset>("Ratings").text.Split(new[]{'\n'},StringSplitOptions.RemoveEmptyEntries);
            view=Camera.main.transform;
            Camera.main.GetComponent<HDAdditionalCameraData>().antialiasing=HDAdditionalCameraData.AntialiasingMode.SubpixelMorphologicalAntiAliasing;
            view.position=new Vector3(-1.5f,1.57f,-15.6f);
            foreach(string key in new[]{"Stands","Equipment","Net"}) new CourtMesh(key,palette,lit);
            for(int i=0;i<2;i++) avatar[i]=new CourtMesh("Athlete"+i,palette,lit);
            avatar[1].Root.rotation=Quaternion.Euler(0,180,0);
            Box("Apron",0,-.065f,0,24,.1f,38,0x287e81);
            Box("Hardcourt",0,-.01f,0,10.97f,.02f,23.77f,0x1956a3);
            foreach(int k in new[]{-1,1}) {
                Box("Baseline",0,.004f,k*11.885f,11,.008f,.095f,0xffffff);
                Box("Service",0,.004f,k*6.4f,8.23f,.008f,.052f,0xffffff);
                foreach(float w in new[]{4.115f,5.485f})
                    Box("Sideline",k*w,.004f,0,.052f,.008f,23.77f,0xffffff);
            }
            Box("Centre",0,.004f,0,.052f,.008f,12.8f,0xffffff);
            // Single combined mesh keeps net threads out of the per-frame draw loop.
            var grid=new List<CombineInstance>();
            var cube=GameObject.CreatePrimitive(PrimitiveType.Cube);
            var unit=cube.GetComponent<MeshFilter>().sharedMesh;
            for(int k=-66;k<=66;k++) {
                float x=k*.096f,h=.914f+.155f*x*x/40.83f;
                grid.Add(new CombineInstance {mesh=unit,transform=Matrix4x4.TRS(
                    new Vector3(x,h*.5f,0),Quaternion.identity,new Vector3(.016f,h,.016f))});
            }
            for(int k=1;k<=10;k++)
                grid.Add(new CombineInstance {mesh=unit,transform=Matrix4x4.TRS(
                    new Vector3(0,k*.09f,0),Quaternion.identity,new Vector3(12.76f,.016f,.016f))});
            for(int i=-10;i<10;i++){
                float x=(i+.5f)*.636f;
                Box("Net tape",x,.914f+.155f*x*x/40.83f,0,.639f,.048f,.032f,0xeaf2f4);
            }
            Destroy(cube);
            var gridObject=new GameObject("Woven net");
            var netMesh=new Mesh(); netMesh.CombineMeshes(grid.ToArray());
            gridObject.AddComponent<MeshFilter>().sharedMesh=netMesh;
            gridObject.AddComponent<MeshRenderer>().sharedMaterial=palette[0x112035];
            ball=Prop("Ball",PrimitiveType.Sphere,Vector3.up,Vector3.one*.148f,0xf0ff0d);
            MakeBall();
            InitSession();
            if(!Application.isEditor && Array.IndexOf(Environment.GetCommandLineArgs(),"-courtSmoke")>=0)StartCoroutine(CheckPlayer());
        }
        readonly int[] option={0,1,0,0,1,0};
        readonly string[][] choices={null,null,new[]{"Quick 7","First to 10","Short set","Local 1v1"},new[]{"Hard","Clay","Grass"},new[]{"Rookie","Club","Pro","Elite"},new[]{"Day","Night"}};
        readonly string[] labels={"PLAYER 01","OPPONENT","MATCH","SURFACE","CPU LEVEL","SESSION"};
        int row, record, wins;
        bool paused,quiet;
        Light key,fill;
        Material surface,apron;
        AudioSource sound;
        AudioClip strike,bounce,cheer;
        AudioClip Tone(float hz,float seconds,float decay,float noise){
            var samples=new float[(int)(24000*seconds)];
            var rng=new System.Random(12);
            float smooth=0;
            for(int i=0;i<samples.Length;i++){
                float t=i/24000f;
                smooth=.79f*smooth+.21f*((float)rng.NextDouble()*2-1);
                samples[i]=(noise*smooth+.43f*Mathf.Sin(6.283f*t*hz*(1-.55f*t)))*Mathf.Exp(-t*decay)*Mathf.Min(1,t*500);
            }
            var clip=AudioClip.Create("Court",samples.Length,1,24000,false);
            clip.SetData(samples,0);return clip;
        }
        readonly Texture2D[] carpets=new Texture2D[3];
        Transform contact;
        Texture2D CourtTexture(int n){
            if(carpets[n])return carpets[n];
            const int w=512,h=1024;
            var pixels=new Color32[w*h];
            var rng=new System.Random(990+n);
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                float grain=(float)rng.NextDouble()-.5f;
                float v=.94f+grain*(n==0?.11f:.24f);
                if(n==2){
                    v-=.098f*((y/64)%2);
                    v-=.05f*Mathf.PerlinNoise(x*.45f,y*.07f);
                    float wear=Mathf.Abs(y-511)/512f;
                    if(wear>.91f)v-=.12f*Mathf.PerlinNoise(x*.03f,y*.2f);
                }
                if(n==1)v-=.09f*Mathf.PerlinNoise(x*.04f,y*.04f);
                byte l=(byte)Mathf.Clamp(v*255,0,255);
                pixels[y*w+x]=new Color32(l,l,l,255);
            }
            var t=new Texture2D(w,h,TextureFormat.RGBA32,true,true){anisoLevel=8,filterMode=FilterMode.Trilinear};
            t.SetPixels32(pixels);t.Apply(true,true);carpets[n]=t;return t;
        }
        Texture2D felt;
        void MakeBall(){
            const int n=64;
            felt=new Texture2D(n,n,TextureFormat.RGBA32,true);
            var pixels=new Color[n*n];
            for(int y=0;y<n;y++)for(int x=0;x<n;x++){
                float u=(x-31.5f)/32,v=(y-31.5f)/32;
                float r=Mathf.Sqrt(u*u+v*v);
                float l=Mathf.Clamp01(.66f+v*.42f-u*.22f-r*r*.15f);
                var c=Color.Lerp(Tint(0x9eaf08),Tint(0xfcff56),l);
                if(Mathf.Abs(Mathf.Abs(u)-(.32f+.54f*v*v))<.06f)c=Color.Lerp(c,Color.white,.7f);
                if(r>.83f)c=new Color(.05f,.12f,.02f,.72f);
                if(r>1)c=Color.clear;
                pixels[y*n+x]=c;
            }
            felt.SetPixels(pixels);felt.Apply(true,true);
        }
        void HighlightBall(float scale){
            if(game.State!=Rally.Phase.InPlay&&game.State!=Rally.Phase.Toss)return;
            Camera cam=Camera.main;
            Vector3 center=cam.WorldToScreenPoint(ball.position);
            if(center.z<=0)return;
            Vector2 pos=new Vector2(800+(center.x-Screen.width*.5f)/scale,450-(center.y-Screen.height*.5f)/scale);
            float d=Mathf.Clamp(10f+88f/center.z,12,19);
            if(game.State==Rally.Phase.InPlay){
                Vector3 prev=cam.WorldToScreenPoint(ball.position-new Vector3(game.VX,game.VY,game.VZ)*.028f);
                Vector2 step=Vector2.ClampMagnitude(new Vector2(prev.x-center.x,center.y-prev.y)/scale,38f);
                for(int i=6;i>0;i--){
                    float t=i/6f;
                    GUI.color=new Color(1,1,.65f,.24f*(1-t));
                    Vector2 at=pos+step*t;
                    float sz=d*(1-.5f*t);
                    GUI.DrawTexture(new Rect(at.x-sz/2,at.y-sz/2,sz,sz),felt);
                }
                GUI.color=Color.white;
            }
            GUI.DrawTexture(new Rect(pos.x-d/2,pos.y-d/2,d,d),felt);
        }
        void TrackBall(){
            float height=Mathf.Max(.01f,ball.position.y);
            contact.position=new Vector3(game.X,.014f,game.Z);
            float width=.135f+.055f*Mathf.Min(4,height);
            contact.localScale=new Vector3(width,.004f,width*.85f);
            contact.gameObject.SetActive(!setup&&Mathf.Abs(game.X)<5.48f&&Mathf.Abs(game.Z)<11.87f);
            ball.localScale=Vector3.one*Mathf.Clamp(Vector3.Distance(view.position,ball.position)*.0062f,.112f,.23f);
        }
        GameObject floodlights;
        void RigLights(){
            floodlights=new GameObject("Stadium lights");
            var lamp=new Material(lit);
            lamp.SetColor("_BaseColor",Color.white);
            lamp.SetColor("_EmissiveColor",new Color(27500,30500,35500));
            lamp.EnableKeyword("_EMISSIVE_COLOR");
            for(int i=-3;i<=3;i++){
                var rail=Prop("Lighting bar",PrimitiveType.Cube,new Vector3(i*4.6f,3.8f,18.7f),new Vector3(3.85f,.51f,.42f),0x1a2a40);
                rail.SetParent(floodlights.transform);
                for(int k=-4;k<=4;k++){
                    var lampUnit=Prop("LED",PrimitiveType.Cube,new Vector3(i*4.6f+k*.414f,3.8f,18.47f),new Vector3(.355f,.32f,.08f),0xeff4ff);
                    lampUnit.GetComponent<Renderer>().sharedMaterial=lamp;
                    lampUnit.SetParent(floodlights.transform);
                }
            }
        }
        void InitSession(){
            RigLights();
            contact=Prop("Bounce shadow",PrimitiveType.Sphere,Vector3.zero,Vector3.one,0x141e29);
            key=GameObject.Find("Key").GetComponent<Light>();
            fill=GameObject.Find("Fill").GetComponent<Light>();
            surface=GameObject.Find("Hardcourt").GetComponent<Renderer>().material;
            apron=GameObject.Find("Apron").GetComponent<Renderer>().material;
            if(!view.GetComponent<AudioListener>())view.gameObject.AddComponent<AudioListener>();
            sound=view.gameObject.AddComponent<AudioSource>();
            strike=Tone(172,.21f,27,1.2f);bounce=Tone(97,.17f,36,.38f);cheer=Tone(0,1.5f,2,1);
            record=PlayerPrefs.GetInt("record");wins=PlayerPrefs.GetInt("wins");
            for(int i=0;i<6;i++)option[i]=Mathf.Clamp(PlayerPrefs.GetInt("slot"+i,option[i]),0,Count(i)-1);
            quiet=PlayerPrefs.GetInt("muted")==1;
            viewIndex=Mathf.Clamp(PlayerPrefs.GetInt("camera"),0,2);
            Begin();
        }
        int Count(int i){return i<2?ratings.Length:choices[i].Length;}
        void Save(){
            for(int i=0;i<6;i++)PlayerPrefs.SetInt("slot"+i,option[i]);
            PlayerPrefs.SetInt("record",record);PlayerPrefs.SetInt("wins",wins);
            PlayerPrefs.SetInt("muted",quiet?1:0);PlayerPrefs.SetInt("camera",viewIndex);PlayerPrefs.Save();
        }
        void Change(int i,int dir){row=i;option[i]=(option[i]+Count(i)+dir)%Count(i);Begin();}
        void Begin(){
            game=new Rally(Rally.Player.Parse(ratings[option[0]]),Rally.Player.Parse(ratings[option[1]])){
                Local=option[2]==3,ShortSet=option[2]==2,Target=option[2]==1?10:7,Surface=option[3],Difficulty=option[4]};
            bool night=option[5]==1;
            floodlights.SetActive(night);
            key.intensity=night?36000:74000;fill.intensity=night?18500:24000;
            fill.color=night?new Color(.55f,.7f,1):new Color(.72f,.84f,1);
            key.color=night?new Color(.8f,.89f,1):new Color(1,.91f,.79f);
            key.transform.rotation=Quaternion.Euler(night?68:49,-132,0);
            Camera.main.GetComponent<HDAdditionalCameraData>().backgroundColorHDR=night?new Color(.02f,.03f,.06f):new Color(.27f,.48f,.74f);
            surface.SetTexture("_BaseColorMap",CourtTexture(option[3]));
            surface.SetColor("_BaseColor",Tint(new[]{0x2266b4,0xc56138,0x659145}[option[3]]));
            apron.SetColor("_BaseColor",Tint(new[]{0x258984,0x9c432b,0x316248}[option[3]]));
            pending=0;paused=false;
        }
        void Play(){Begin();setup=false;Save();}
        void OnApplicationFocus(bool focus){if(!checking&&!focus&&!setup&&game!=null&&!game.Over)paused=true;}
        static bool Tap(KeyCode k){return Input.GetKeyDown(k);}
        static bool Hold(KeyCode k){return Input.GetKey(k);}
        static float Axis(KeyCode l,KeyCode r){return (Hold(r)?1:0)-(Hold(l)?1:0);}
        void Update(){
            if(Tap(KeyCode.F11))Screen.fullScreenMode=Screen.fullScreen?FullScreenMode.Windowed:FullScreenMode.FullScreenWindow;
            if(Tap(KeyCode.M)){quiet=!quiet;Save();}
            if(Tap(KeyCode.B)){viewIndex=(viewIndex+1)%3;Save();}
            if(setup){
                if(Tap(KeyCode.DownArrow))row=(row+1)%6;
                if(Tap(KeyCode.UpArrow))row=(row+5)%6;
                if(Tap(KeyCode.LeftArrow)||Tap(KeyCode.RightArrow))Change(row,Tap(KeyCode.RightArrow)?1:-1);
                if(Tap(KeyCode.Return))Play();
                if(Tap(KeyCode.Escape)){Save();Application.Quit();}
            }else if(game.Over){
                if(Tap(KeyCode.Return))Play();
                if(Tap(KeyCode.Escape))setup=true;
            }else{
                if(Tap(KeyCode.Escape)||Tap(KeyCode.P))paused=!paused;
                if(paused&&Tap(KeyCode.Q)){setup=true;Begin();}
                if(paused&&Tap(KeyCode.Return))paused=false;
            }
            if(!checking&&!setup&&!paused&&!game.Over){
                game.SecondX=Axis(KeyCode.A,KeyCode.D);game.SecondZ=Axis(KeyCode.S,KeyCode.W);
                game.SecondShot=Hold(KeyCode.J)?Rally.Stroke.Drop:Hold(KeyCode.H)?Rally.Stroke.Lob:Hold(KeyCode.G)?Rally.Stroke.Slice:Rally.Stroke.Drive;
                game.SecondPressed=Hold(KeyCode.F)||game.SecondShot!=Rally.Stroke.Drive;
                var shot=Hold(KeyCode.V)?Rally.Stroke.Drop:Hold(KeyCode.C)?Rally.Stroke.Lob:Hold(KeyCode.X)?Rally.Stroke.Slice:Rally.Stroke.Drive;
                pending+=Mathf.Min(Time.deltaTime,.1f);
                while(pending>=Tick&&!game.Over){
                    int hits=game.Hits,b=game.Bounce;var phase=game.State;
                    game.Step(Tick,Axis(KeyCode.LeftArrow,KeyCode.RightArrow),Axis(KeyCode.DownArrow,KeyCode.UpArrow),Hold(KeyCode.Space)||shot!=Rally.Stroke.Drive,shot);
                    pending-=Tick;
                    if(!quiet){
                        if(game.Hits>hits||phase==Rally.Phase.Toss&&game.State==Rally.Phase.InPlay)sound.PlayOneShot(strike,.82f);
                        if(game.Bounce>b)sound.PlayOneShot(bounce,.56f);
                        if(phase!=game.State&&(game.Over||game.State==Rally.Phase.Point))sound.PlayOneShot(cheer,.6f);
                    }
                    if(game.Over){if(!game.Local&&game.LastWinner==0)wins++;record=Mathf.Max(record,game.Best);Save();}
                }
            }
            for(int k=0;k<2;k++) avatar[k].Show(game.Players[k]);
            ball.position=new Vector3(game.X,Mathf.Max(.07f,game.Y),game.Z);
            TrackBall();
            float track=game.Players[0].X*.42f+game.X*.11f;
            var desired=setup?new Vector3(-1.5f+Mathf.Sin(Time.time*.16f)*.6f,1.57f,-15.6f):
                new Vector3(track,viewIndex==0?9.1f:viewIndex==1?5.6f:13.6f,viewIndex==1?-21:-24);
            view.position=Vector3.Lerp(view.position,desired,1-Mathf.Exp(-6*Time.deltaTime));
            Camera.main.fieldOfView=setup?44:viewIndex==0?41:48;
            view.LookAt(setup?new Vector3(game.Players[0].X-1.63f,1.04f,game.Players[0].Z):new Vector3(track*.44f,.2f,-4.5f));
        }
        bool checking;
        System.Collections.IEnumerator CheckPlayer(){
            checking=true;
            Application.runInBackground=true;
            for(int i=0;i<18;i++)yield return null;
            yield return new WaitForEndOfFrame();
            Capture("Exhibition");
            setup=false;Begin();
            yield return new WaitForSecondsRealtime(2);
            yield return new WaitForEndOfFrame();
            Capture("Serve");
            for(int i=0;i<110;i++)game.Step(Tick,0,0,i<55,Rally.Stroke.Drive);
            yield return null;
            yield return new WaitForEndOfFrame();
            Capture("Rally");
            int served=game.Hits;
            for(int i=1;i<=2;i++){
                option[3]=i;option[5]=i%2;Begin();
                for(int k=0;k<16;k++)yield return null;
                yield return new WaitForEndOfFrame();
                Capture(i==1?"ClayNight":"Grass");
            }
            for(int i=1;i<=2;i++){
                viewIndex=i;
                yield return new WaitForSecondsRealtime(1);
                yield return new WaitForEndOfFrame();
                Capture("Angle"+i);
            }
            Debug.Log("COURT_CHECK frames captured, hits="+served+" athletes="+avatar.Length);
            Application.Quit(served>0?0:1);
        }
        void Capture(string file){
            var frame=ScreenCapture.CaptureScreenshotAsTexture();
            System.IO.File.WriteAllBytes(System.IO.Path.Combine(Application.dataPath,"..",file+".png"),frame.EncodeToPNG());
            Destroy(frame);
        }
        const int Navy=0x071523,Lime=0xd3fc49,White=0xf6f9ff,Muted=0xa4bacd;
        static Color Tint(int rgb){return new Color32((byte)(rgb>>16),(byte)(rgb>>8),(byte)rgb,255);}
        static void Panel(float x,float y,float w,float h,int c,float alpha=1){
            var col=Tint(c);col.a=alpha;GUI.color=col;GUI.DrawTexture(new Rect(x,y,w,h),Texture2D.whiteTexture);GUI.color=Color.white;
        }
        GUIStyle font;
        void Text(float x,float y,string s,int size,int color=White){
            font.fontSize=size;font.normal.textColor=Tint(color);GUI.Label(new Rect(x,y,650,size*1.6f),s,font);
        }
        bool Button(float x,float y,float w,float h,string label,bool bright=false){
            Rect r=new Rect(x,y,w,h);
            bright|=r.Contains(Event.current.mousePosition);
            Panel(x,y,w,h,bright?Lime:0x193049);
            font.fontSize=19;font.normal.textColor=Tint(bright?Navy:White);
            font.alignment=TextAnchor.MiddleCenter;GUI.Label(r,label,font);font.alignment=TextAnchor.UpperLeft;
            return GUI.Button(r,GUIContent.none,GUIStyle.none);
        }
        void OnGUI(){
            if(game==null)return;
            float scale=Mathf.Min(Screen.height/900f,Screen.width/1600f);
            GUI.matrix=Matrix4x4.TRS(new Vector3((Screen.width-1600*scale)/2,(Screen.height-900*scale)/2,0),Quaternion.identity,Vector3.one*scale);
            if(font==null)font=new GUIStyle(GUI.skin.label){fontStyle=FontStyle.Bold,wordWrap=false};
            if(setup){
                Panel(0,0,630,900,Navy,.96f);Panel(52,53,6,22,Lime);
                Text(74,50,"C E N T R E   C O U R T     /     EXHIBITION",17);
                Text(46,89,"BREAK",64);Text(301,89,"POINT",64,Lime);
                Text(53,182,"80 skill profiles     /     Original athletes",18,Muted);
                for(int i=0;i<6;i++){
                    int y=240+i*71;
                    Panel(52,y,518,63,row==i?0x253e55:0x12263a);
                    if(row==i)Panel(52,y,5,63,Lime);
                    Text(68,y+7,i==1&&option[2]==3?"PLAYER 02":labels[i],12,row==i?Lime:Muted);
                    Text(68,y+25,i<2?game.Players[i].Name:i==4&&option[2]==3?"Local":choices[i][option[i]],22);
                    if(Button(438,y,62,63,"<"))Change(i,-1);
                    if(Button(505,y,65,63,">"))Change(i,1);
                }
                var p=game.Players[row==1?1:0];
                Text(52,677,$"SERVE  {p.Serve}      POWER  {p.Power}      SPEED  {p.Speed}      AIM  {p.Control}",16,Muted);
                if(Button(52,730,518,70,"PLAY MATCH     /     ENTER",true))Play();
                Text(54,827,"Arrow keys to select and change    •    Esc to quit",16,Muted);
                if(Button(1280,45,265,52,Screen.fullScreen?"EXIT FULLSCREEN":"FULLSCREEN"))Screen.fullScreen=!Screen.fullScreen;
                Panel(1130,783,415,66,Navy,.92f);
                Text(1152,805,$"WINS    {wins}           BEST RALLY    {record}",18,Lime);
                return;
            }
            HighlightBall(scale);
            Panel(40,35,405,156,Navy,.94f);Panel(40,35,5,156,Lime);
            Text(60,46,choices[2][option[2]].ToUpperInvariant()+"    /    "+choices[3][option[3]].ToUpperInvariant(),15,Lime);
            for(int i=0;i<2;i++){
                int y=80+45*i;Text(63,y,game.Players[i].Name,22);
                if(game.Server==i)Panel(50,y+10,6,6,Lime);
                if(game.ShortSet)Text(330,y,game.Games[i].ToString(),22,Muted);
                Text(380,y,game.DisplayScore(i),22,Lime);
            }
            Panel(1250,35,302,57,Navy,.9f);
            Text(1269,50,$"{game.LastSpeed:0} km/h     /     {game.Hits} {(game.Hits==1?"SHOT":"SHOTS")}",19);
            if(paused||game.Over){
                Panel(475,305,650,290,Navy,.97f);
                Text(518,340,paused?"PAUSED":game.Players[game.LastWinner].Name+" wins",30,Lime);
                Text(518,409,paused?"B   Camera       M   Audio       F11   Fullscreen":$"Aces   {game.Aces[0]} – {game.Aces[1]}       Winners   {game.Winners[0]} – {game.Winners[1]}      Best   {game.Best}",20);
                if(Button(518,485,266,62,paused?"RESUME":"REMATCH",true)){if(paused)paused=false;else Play();}
                if(Button(807,485,270,62,"MAIN MENU")){setup=true;Begin();}
                return;
            }
            if(game.State==Rally.Phase.Toss){
                Panel(580,766,440,22,Navy);Panel(580+440*game.IdealRelease-29,766,58,22,Lime);Panel(578+440*game.Toss,760,5,34,White);
            }
            string call=game.Call;
            if(game.State==Rally.Phase.Ready||game.State==Rally.Phase.Toss)call=game.Server==0?"HOLD SPACE    /    RELEASE ON GREEN":game.Local?"HOLD F    /    RELEASE ON GREEN":"OPPONENT SERVING";
            if(!string.IsNullOrEmpty(call)){Panel(554,797,492,56,Navy,.94f);Text(582,810,call,20,Lime);}
            Text(38,864,"Arrows   Move      Space   Drive      X   Slice      C   Lob      V   Drop",15);
            Text(1090,864,game.Local?"P2   WASD   /   F   G   H   J":"B   Camera      M   Audio      Esc   Pause",16);
        }
    }
}
