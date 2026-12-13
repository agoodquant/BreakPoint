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
        readonly int[] profile={0,1};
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
                m.SetColor("_BaseColor",((Color)color).linear);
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
            for(int k=-99;k<=99;k++) {
                float x=k*.064f,h=.914f+.155f*x*x/40.83f;
                grid.Add(new CombineInstance {mesh=unit,transform=Matrix4x4.TRS(
                    new Vector3(x,h*.5f,0),Quaternion.identity,new Vector3(.006f,h,.006f))});
            }
            for(int k=1;k<=14;k++)
                grid.Add(new CombineInstance {mesh=unit,transform=Matrix4x4.TRS(
                    new Vector3(0,k*.063f,0),Quaternion.identity,new Vector3(12.76f,.006f,.006f))});
            Destroy(cube);
            var gridObject=new GameObject("Woven net");
            var netMesh=new Mesh(); netMesh.CombineMeshes(grid.ToArray());
            gridObject.AddComponent<MeshFilter>().sharedMesh=netMesh;
            gridObject.AddComponent<MeshRenderer>().sharedMaterial=palette[0x112035];
            ball=Prop("Ball",PrimitiveType.Sphere,Vector3.up,Vector3.one*.148f,0xf0ff0d);
            Begin();
        }

        void Begin() {
            game=new Rally(Rally.Player.Parse(ratings[profile[0]]),Rally.Player.Parse(ratings[profile[1]]));
            pending=0;
        }
        void Update() {
            if(Input.GetKeyDown(KeyCode.Escape)) setup=true;
            if(Input.GetKeyDown(KeyCode.B)) viewIndex=(viewIndex+1)%3;
            if(Input.GetKeyDown(KeyCode.Return)) { Begin(); setup=false; }
            float x=(Input.GetKey(KeyCode.RightArrow)?1:0)-(Input.GetKey(KeyCode.LeftArrow)?1:0);
            float z=(Input.GetKey(KeyCode.UpArrow)?1:0)-(Input.GetKey(KeyCode.DownArrow)?1:0);
            var shot=Input.GetKey(KeyCode.V)?Rally.Stroke.Drop:Input.GetKey(KeyCode.C)?Rally.Stroke.Lob:
                Input.GetKey(KeyCode.X)?Rally.Stroke.Slice:Rally.Stroke.Drive;
            bool pressing=Input.GetKey(KeyCode.Space)||shot!=Rally.Stroke.Drive;
            if(!setup) pending+=Mathf.Min(Time.deltaTime,.073f);
            while(pending>=Tick) { game.Step(Tick,x,z,pressing,shot); pending-=Tick; }
            for(int k=0;k<2;k++) avatar[k].Show(game.Players[k]);
            ball.position=new Vector3(game.X,Mathf.Max(.07f,game.Y),game.Z);
            float track=game.Players[0].X*.55f+game.X*.15f;
            var desired=new Vector3(track,viewIndex==0?9.1f:viewIndex==1?5.6f:13.6f,viewIndex==1?-21:-24);
            view.position=Vector3.Lerp(view.position,desired,1-Mathf.Exp(-6*Time.deltaTime));
            view.LookAt(new Vector3(track*.44f,.2f,-4.5f));
        }

        void OnGUI() {
            if(game==null)return;
            GUI.matrix=Matrix4x4.Scale(Vector3.one*(Screen.height/900f));
            var title=new GUIStyle(GUI.skin.label){fontSize=24,fontStyle=FontStyle.Bold};
            var text=new GUIStyle(GUI.skin.label){fontSize=18};
            GUI.Box(new Rect(28,26,422,setup?329:171),"");
            GUI.Label(new Rect(48,42,375,35),"BREAK POINT    /    QUICK 7",title);
            for(int i=0;i<2;i++){
                float y=87+i*46;
                GUI.Label(new Rect(55,y,310,35),game.Players[i].Name,text);
                if(setup) {
                    if(GUI.Button(new Rect(330,y,43,32),"<")){profile[i]=(profile[i]+ratings.Length-1)%ratings.Length;Begin();}
                    if(GUI.Button(new Rect(380,y,43,32),">")){profile[i]=(profile[i]+1)%ratings.Length;Begin();}
                } else GUI.Label(new Rect(375,y,65,35),game.Score[i].ToString(),title);
            }
            if(setup){
                GUI.Label(new Rect(48,185,388,90),"Select skill profiles. Arrows move or aim.\nHold Space to serve or drive.\nX slice     C lob     V drop     B camera",text);
                if(GUI.Button(new Rect(48,281,371,46),"PLAY    /    ENTER")) {Begin();setup=false;}
            } else {
                string status=game.Call!=""?game.Call:game.State==Rally.Phase.Ready?
                    (game.Server==0?"SPACE  /  SERVE":"RIVAL SERVING"):"RALLY   "+game.Hits;
                GUI.Label(new Rect(49,168,398,29),status,text);
            }
        }
    }
}
