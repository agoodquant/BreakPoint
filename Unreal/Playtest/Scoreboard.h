#pragma once
#include "Graphics.h"

namespace TestCourt
{
class Scoreboard
{
    ComPtr<ID2D1Factory> Factory;
    ComPtr<IDWriteFactory> Type;
    ComPtr<ID2D1RenderTarget> Canvas;
    ComPtr<ID2D1SolidColorBrush> Ink;
    ComPtr<ID2D1LinearGradientBrush> Shade;
    ComPtr<IDWriteTextFormat> Fonts[6];
    static constexpr unsigned Mint=0x73f5c5,White=0xf6f9ff,Navy=0x071929,Dim=0xb7ccde,Gold=0xe4fd55;

    void Rect(float x,float y,float w,float h,unsigned color,float alpha=1)
    {
        Ink->SetColor(D2D1::ColorF(color,alpha));
        Canvas->FillRectangle(D2D1::RectF(x,y,x+w,y+h),Ink.Get());
    }
    void Text(const std::wstring& line,float x,float y,int style=1,unsigned color=White)
    {
        Ink->SetColor(D2D1::ColorF(color));
        Canvas->DrawText(line.c_str(),UINT(line.size()),Fonts[style].Get(),D2D1::RectF(x,y,x+1480,y+112),Ink.Get());
    }
    void Dot(float x,float y,float radius,unsigned color)
    {
        Ink->SetColor(D2D1::ColorF(color));
        Canvas->FillEllipse(D2D1::Ellipse({x,y},radius,radius),Ink.Get());
    }
    void Setup(const Session& s)
    {
        Canvas->FillRectangle(D2D1::RectF(0,0,970,900),Shade.Get());
        Rect(82,71,44,6,Mint);
        Text(L"H A R B O U R   C L U B      /      S I N G L E S",82,93,0,Mint);
        Text(L"BREAK",76,137,5);
        Text(L"POINT",76,209,5);
        Dot(369,280,10,Gold);
        const wchar_t* names[]={L"Playing style",L"Surface",L"Opponent",L"Format"};
        const wchar_t* options[][4]={
            {L"One-handed",L"Counterpuncher",L"Power server"},
            {L"Hard court",L"Clay",L"Grass"},
            {L"Club",L"Tour",L"Pro",L"Elite"},
            {L"Tiebreak to 7",L"First to 3 games"}};
        for (int i=0;i<4;++i)
        {
            bool on=s.Setup.Cursor==i;
            float y=365+i*64.f;
            Rect(82,y,482,60,on?Mint:Navy,on?.98f:.77f);
            Text(names[i],102,y+16,1,on?Navy:Dim);
            if (on) {Text(L"‹",264,y+6,3,Navy);Text(L"›",527,y+6,3,Navy);}
            Text(options[i][s.Setup.Options[i]],299,y+14,2,on?Navy:White);
        }
        Rect(82,658,482,76,White);
        Text(L"PLAY MATCH",107,676,3,Navy);
        Rect(443,678,95,36,Navy);
        Text(L"ENTER",462,684,0,Mint);
        Text(L"W S   Select       A D   Change       F1   Controls",82,758,1,White);
        Text(s.Muted?L"M   Sound off      F11   Fullscreen      Esc   Exit":L"M   Sound on      F11   Fullscreen      Esc   Exit",82,797,0,Dim);
        Rect(1269,809,271,43,Navy,.86f);
        Dot(1292,830,5,Gold);
        Text(L"COURT 01    /    AFTERNOON",1307,819,0);
    }

    void Help()
    {
        Rect(0,0,1600,900,0x03101b,.48f);
        Rect(406,143,788,614,Navy,.98f);
        Rect(406,143,788,5,Mint);
        Text(L"ON COURT",451,182,4);
        const wchar_t* keys[]={L"W  A  S  D",L"H    /    J",L"I   /   K   /   L",L"SERVE",L"J + L",L"C    /    R",L"P    /    Esc",L"F11   /   M"};
        const wchar_t* notes[]={L"Run early. Hold a shot, then aim with A / D.",
            L"Flat drive    /    Topspin",L"Slice    /    Drop shot    /    Lob",L"Hold H, J or I. Release in the green zone.",
            L"Kick with sidespin on serve",L"Change camera    /    Replay the last eight seconds",
            L"Pause    /    Back to setup while paused",L"Fullscreen    /    Sound"};
        for (int i=0;i<8;++i)
        {
            Text(keys[i],451,275+49.f*i,1,Mint);
            Text(notes[i],650,275+49.f*i,1);
        }
        Text(L"F1     CLOSE",451,686,1,Dim);
    }

    void Score(const Session& s)
    {
        using namespace Harbour;
        const auto& g=s.Game;
        Rect(44,39,281,126,Navy,.95f);
        Rect(44,39,5,126,Mint);
        Text(g.ShortSet?L"HARBOUR    /    SHORT SET":L"HARBOUR    /    TIEBREAK",63,48,0,Mint);
        Rect(63,78,239,1,Dim,.3f);
        for (int i=0;i<2;++i)
        {
            float y=82+37.f*i;
            if (g.Server==i) Dot(70,y+19,5,Gold);
            Text(i?L"VISITOR":L"HOME",90,y+4,1);
            Text(i?L"CPU":L"YOU",191,y+7,0,Dim);
            std::wstring value=std::to_wstring(g.Score[i]);
            if (g.ShortSet)
            {
                Text(std::to_wstring(g.Games[i]),240,y+2,2,Mint);
                if (g.State==Phase::Finished) value=L"";
                else if (!g.Breaker())
                {
                    const wchar_t* normal[]={L"0",L"15",L"30",L"40"};
                    value=g.Score[i]>3 && g.Score[i]>g.Score[1-i]?L"AD":normal[std::min(3,g.Score[i])];
                }
            }
            Text(value,277,y+2,2);
        }
        if (g.Hits)
        {
            Rect(1324,39,232,89,Navy,.94f);
            Text(std::to_wstring(int(g.LastSpeed+.5f))+L" km/h",1343,47,3);
            Text(L"#"+std::to_wstring(g.Hits),1504,56,1,Mint);
            const wchar_t* shots[]={L"FLAT DRIVE",L"SLICE",L"LOB",L"DROP SHOT",L"TOPSPIN",L"KICK + SLICE"};
            const wchar_t* serves[]={L"FLAT SERVE",L"SLICE SERVE",L"",L"",L"KICK SERVE",L"KICK + SLICE"};
            Text(g.Hits==1?serves[int(g.LastStroke)]:g.LateReturn?L"LATE BLOCK":g.RisingDrive?L"ON THE RISE":shots[int(g.LastStroke)],1344,95,0,Mint);
        }
        if (s.Paused || g.State==Phase::Finished || g.State==Phase::Point)
        {
            Rect(537,79,526,110,Navy,.97f);
            Rect(537,79,6,110,Mint);
            std::wstring title;
            if (s.Paused) title=L"PAUSED";
            else if (g.State==Phase::Finished) title=g.LastWinner?L"VISITOR WINS":L"MATCH WON";
            else
            {
                title=g.Fault?L"FAULT":g.Hits==1?L"ACE":L"POINT";
                title+=g.LastWinner?L"    /    VISITOR":L"    /    HOME";
            }
            Text(title,568,92,3);
            Text(s.Paused?L"P   Resume      Esc   Match setup      F1   Controls":
                g.State==Phase::Finished?L"Enter   Rematch       Esc   Setup       R   Replay":
                L"R   Slow-motion replay",569,143,1,Mint);
        }
        else if (g.State==Phase::Ready || g.State==Phase::Toss)
        {
            Rect(44,736,494,123,Navy,.95f);
            Text(g.Server?L"RETURN     /     HOLD TO PREPARE":L"SERVE     /     RELEASE ON GREEN",65,750,1,Mint);
            Text(g.Server?L"WASD   Move       H   Flat       J   Topspin":L"A D   Move         H   Flat         J   Kick",65,789,0);
            if (g.Server) Text(L"I   Slice        K   Drop        L   Lob",65,819,0);
            else
            {
                Text(L"I   Slice        J + L   Kick with slice",65,810,0);
                Rect(66,843,447,5,0x37546b);
                Rect(66+447*g.IdealRelease()-26,843,52,5,Mint);
                Rect(64+447*(g.State==Phase::Toss?g.Toss():0.f),837,4,16,White);
            }
            Rect(1189,813,367,46,Navy,.94f);
            Text(L"C   Camera       P   Pause       F1   Controls",1209,825,0);
        }
    }

public:
    void Init(ID3D11Texture2D* output)
    {
        Require(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,Factory.GetAddressOf()));
        Require(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(Type.GetAddressOf())));
        ComPtr<IDXGISurface> surface;
        Require(output->QueryInterface(IID_PPV_ARGS(&surface)));
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        Require(Factory->CreateDxgiSurfaceRenderTarget(surface.Get(),&props,&Canvas));
        Require(Canvas->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&Ink));
        const float sizes[]={16,19,22,29,42,84};
        for (int i=0;i<6;++i)
        {
            Require(Type->CreateTextFormat(L"Segoe UI",nullptr,i>=3?DWRITE_FONT_WEIGHT_BLACK:DWRITE_FONT_WEIGHT_SEMI_BOLD,
                i==5?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,sizes[i],L"en-US",&Fonts[i]));
            Fonts[i]->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(Navy,.99f)},{.5f,D2D1::ColorF(Navy,.86f)},{1,D2D1::ColorF(Navy,0.f)}};
        ComPtr<ID2D1GradientStopCollection> colors;
        Require(Canvas->CreateGradientStopCollection(stops,3,&colors));
        Require(Canvas->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0,0},{970,0}),colors.Get(),&Shade));
        Canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    void Show(const Session& s)
    {
        Canvas->BeginDraw();
        if (s.Help) Help();
        else if (s.Lobby) Setup(s);
        else if (s.History.Active())
        {
            Rect(44,39,364,55,Navy,.95f);
            Dot(69,67,6,Mint);
            Text(L"REPLAY     0.6x       R   Back to live",89,52,1);
        }
        else Score(s);
        Require(Canvas->EndDraw());
    }
};
}
