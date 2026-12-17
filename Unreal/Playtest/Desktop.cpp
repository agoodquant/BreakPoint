#include "Scoreboard.h"
#include <filesystem>

namespace TestCourt
{
class Sound
{
    std::array<std::vector<uint8_t>,int(Harbour::Effect::Count)> clips;
public:
    Sound()
    {
        for (int i=0;i<int(clips.size());++i)
        {
            auto samples=Harbour::Synthesize(Harbour::Effect(i));
            uint32_t length=uint32_t(samples.size()*2);
            auto& b=clips[i];
            b.resize(44+length);
            auto put=[&b](size_t offset,auto data){std::memcpy(&b[offset],&data,sizeof(data));};
            std::memcpy(&b[0],"RIFF",4);
            put(4,length+36);
            std::memcpy(&b[8],"WAVEfmt ",8);
            put(16,16u);put(20,uint16_t(1));put(22,uint16_t(1));
            put(24,Harbour::SampleRate);put(28,Harbour::SampleRate*2);put(32,uint16_t(2));put(34,uint16_t(16));
            std::memcpy(&b[36],"data",4);put(40,length);
            std::memcpy(&b[44],samples.data(),length);
        }
    }
    void Play(const Harbour::Cues& events,const Session& s)
    {
        using Harbour::Effect;
        if (s.Muted) return;
        Effect which=Effect::Count;
        if (events.Point) which=Effect::Crowd;
        else if (events.Contact) which=s.Game.Hits==1?Effect::Serve:
            s.Game.LastStroke==Harbour::Stroke::Drive?Effect::Drive:Effect::Spin;
        else if (events.Rebound) which=Effect::Bounce;
        else if (events.Squeak && !s.Game.Surface) which=Effect::Brake;
        if (which!=Effect::Count)
            PlaySoundW(reinterpret_cast<LPCWSTR>(clips[int(which)].data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
    }
    ~Sound() {PlaySoundW(nullptr,nullptr,0);}
};

struct Input
{
    bool held[256]{},edge[256]{};
    void Key(UINT code,bool down)
    {
        if (code>=256) return;
        if (!held[code] && down) edge[code]=true;
        held[code]=down;
    }
    Harbour::Controls Read() const
    {
        Harbour::Controls k;
        k.Forward=int(held['W'])-int(held['S']);
        k.Horizontal=int(held['D'])-int(held['A']);
        k.Adjust=int(edge[VK_RIGHT]||edge['D'])-int(edge[VK_LEFT]||edge['A']);
        k.Row=int(edge[VK_DOWN]||edge['S'])-int(edge[VK_UP]||edge['W']);
        k.Flat=held['H']||edge['H'];k.Spin=held['J']||edge['J'];
        k.Slice=held['I']||edge['I'];k.Drop=held['K']||edge['K'];k.Lob=held['L']||edge['L'];
        k.Accept=edge[VK_RETURN];k.Camera=edge['C'];k.Sound=edge['M'];
        k.Pause=edge['P'];k.Review=edge['R'];k.Help=edge[VK_F1];
        k.Back=edge[VK_ESCAPE]||edge[VK_BACK];
        return k;
    }
};

struct GameWindow
{
    Input Keys;
    Session Match;
    RECT Bounds{};
    bool Wide=false;
    void Click(HWND window,LPARAM where)
    {
        RECT rect{};
        GetClientRect(window,&rect);
        if (rect.right<=0 || rect.bottom<=0) return;
        float x=1600.f*short(LOWORD(where))/rect.right;
        float y=900.f*short(HIWORD(where))/rect.bottom;
        if (Match.Help) {Keys.edge[VK_F1]=true;return;}
        if (!Match.Lobby) return;
        if (x<82 || x>564) return;
        if (y>=365 && y<621)
        {
            Match.Setup.Cursor=int((y-365)/64);
            Keys.edge[x<282 ? VK_LEFT : VK_RIGHT]=true;
        }
        if (y>=658 && y<=734) Keys.edge[VK_RETURN]=true;
        if (y>=790 && y<=836)
        {
            if (x<200) Keys.edge['M']=true;
            else if (x<350) Toggle(window);
            else if (x<460) PostMessage(window,WM_CLOSE,0,0);
        }
    }
    void Toggle(HWND window)
    {
        Wide=!Wide;
        if (Wide) GetWindowRect(window,&Bounds);
        MONITORINFO info{};
        info.cbSize=sizeof(info);
        GetMonitorInfo(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info);
        RECT r=Wide?info.rcMonitor:Bounds;
        SetWindowLongPtr(window,GWL_STYLE,Wide?WS_POPUP|WS_VISIBLE:WS_OVERLAPPEDWINDOW|WS_VISIBLE);
        SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_FRAMECHANGED);
    }
    static LRESULT CALLBACK Procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp)
    {
        if (msg==WM_NCCREATE)
        {
            auto* data=reinterpret_cast<CREATESTRUCT*>(lp);
            SetWindowLongPtr(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(data->lpCreateParams));
        }
        auto* state=reinterpret_cast<GameWindow*>(GetWindowLongPtr(w,GWLP_USERDATA));
        if (!state) return DefWindowProc(w,msg,wp,lp);
        switch (msg)
        {
        case WM_SYSKEYDOWN:
            if (wp==VK_RETURN) {if (!(lp&(1<<30))) state->Toggle(w); return 0;}
            break;
        case WM_LBUTTONDOWN:state->Click(w,lp);return 0;
        case WM_KEYDOWN:
            if (wp==VK_F11) {if (!(lp&(1<<30))) state->Toggle(w); return 0;}
            if (wp==VK_ESCAPE && state->Match.Lobby && !state->Match.Help && !(lp&(1<<30)))
            {
                PostMessage(w,WM_CLOSE,0,0);
                return 0;
            }
            state->Keys.Key(UINT(wp),true);
            return 0;
        case WM_KEYUP:state->Keys.Key(UINT(wp),false);return 0;
        case WM_KILLFOCUS:
            state->Keys={};
            if (!state->Match.Lobby && state->Match.Game.State!=Harbour::Phase::Finished)
                state->Match.Paused=true;
            break;
        case WM_DESTROY:PostQuitMessage(0);return 0;
        }
        return DefWindowProc(w,msg,wp,lp);
    }
    HWND Create(HINSTANCE instance)
    {
        WNDCLASS wc{};
        wc.hInstance=instance;wc.lpfnWndProc=Procedure;wc.lpszClassName=L"BreakPointMatch";
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        if (!RegisterClass(&wc)) throw std::runtime_error("Window registration failed");
        RECT desk{};
        SystemParametersInfo(SPI_GETWORKAREA,0,&desk,0);
        int width=std::min({1600,int((desk.bottom-desk.top-108)*16/9),int(desk.right-desk.left-64)});
        RECT r{0,0,width,width*9/16};
        AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
        HWND window=CreateWindow(wc.lpszClassName,L"Break Point  |  Harbour Club  ·  Windows playtest",WS_OVERLAPPEDWINDOW,
            (desk.right+desk.left-r.right+r.left)/2,(desk.bottom+desk.top-r.bottom+r.top)/2,
            r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,this);
        if (!window) throw std::runtime_error("Window creation failed");
        return window;
    }
};

void Capture(Graphics& gfx,Scoreboard& hud,Session& s)
{
    auto frame=[&](const wchar_t* name)
    {
        gfx.Render(s,0,0);
        hud.Show(s);
        gfx.Save(name);
    };
    frame(L"intro.png");
    Harbour::Controls keys;
    keys.Accept=true;
    s.Update(keys,Session::Step);
    frame(L"court.png");
    keys={};
    keys.Flat=true;
    s.Update(keys,Session::Step);
    int shots=0;
    for (int i=0;i<900 && s.Game.Hits<4;++i)
    {
        auto& g=s.Game;
        auto& p=g.Players[0];
        keys={};
        if (g.State==Harbour::Phase::Toss) keys.Flat=g.Toss()<g.IdealRelease();
        if (g.Hits==2)
        {
            float dx=g.TargetX-Harbour::Sign(g.TargetX)*.5f-p.X;
            keys.Flat=g.ball.Z-p.Z<1.5f;
            if (!keys.Flat && std::abs(dx)>.12f) keys.Horizontal=Harbour::Sign(dx);
        }
        s.Update(keys,Session::Step);
        if (i==42) frame(L"toss.png");
        if (shots!=g.Hits)
        {
            shots=g.Hits;
            if (shots==1) frame(L"serve.png");
            if (shots==3) frame(L"block.png");
            if (shots==4) frame(L"attack.png");
        }
    }
    if (shots!=4) throw std::runtime_error("Expected a four-shot rally");
    keys={};keys.Review=true;
    s.Update(keys,Session::Step);
    if (!s.History.Active()) throw std::runtime_error("Replay did not start");
    frame(L"replay.png");
    for (int surface=1;surface<=2;++surface)
    {
        s=Session{};
        s.Setup.Options[Harbour::Settings::Court]=surface;
        s.Setup.Options[Harbour::Settings::Style]=surface;
        s.Camera=surface;
        keys={};keys.Accept=true;
        s.Update(keys,Session::Step);
        frame(surface==1 ? L"clay.png" : L"grass.png");
    }
}

int Run(HINSTANCE instance,bool capture,bool windowTest)
{
    GameWindow app;
    HWND window=capture && !windowTest ? nullptr : app.Create(instance);
    Graphics gfx;
    gfx.Init(window,capture && !windowTest);
    Scoreboard hud;
    hud.Init(gfx.Output.Get());
    if (windowTest)
    {
        gfx.Render(app.Match,.016f,0);
        hud.Show(app.Match);
        Require(gfx.Swap->Present(0,0));
        DestroyWindow(window);
        return 0;
    }
    if (capture) {Capture(gfx,hud,app.Match);return 0;}
    Sound audio;
    ShowWindow(window,SW_SHOWNORMAL);
    using Timer=std::chrono::steady_clock;
    auto last=Timer::now(),start=last;
    for (;;)
    {
        MSG msg{};
        while (PeekMessage(&msg,nullptr,0,0,PM_REMOVE))
        {
            if (msg.message==WM_QUIT) return 0;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (IsIconic(window)) {WaitMessage();last=Timer::now();continue;}
        auto now=Timer::now();
        float dt=std::chrono::duration<float>(now-last).count();
        float t=std::chrono::duration<float>(now-start).count();
        last=now;
        auto cues=app.Match.Update(app.Keys.Read(),dt);
        audio.Play(cues,app.Match);
        std::fill_n(app.Keys.edge,256,false);
        gfx.Render(app.Match,dt,t);
        hud.Show(app.Match);
        Require(gfx.Swap->Present(1,0));
        if (GetForegroundWindow()!=window) Sleep(75);
    }
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int)
{
    bool windowTest=std::wstring(args)==L"--window-test";
    bool capture=windowTest || std::wstring(args)==L"--test";
    SetProcessDPIAware();
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    int result=1;
    try
    {
        wchar_t module[MAX_PATH]{};
        GetModuleFileName(nullptr,module,MAX_PATH);
        std::filesystem::current_path(std::filesystem::path(module).parent_path());
        result=TestCourt::Run(instance,capture,windowTest);
    }
    catch (const std::exception& error)
    {
        std::ofstream("error.log")<<error.what();
        if (!capture) MessageBoxA(nullptr,error.what(),"Break Point",MB_ICONERROR);
    }
    CoUninitialize();
    return result;
}
