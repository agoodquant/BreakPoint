#pragma once
#include "Scene.h"

namespace TestCourt
{
struct alignas(16) Uniforms
{
    XMMATRIX Camera,Solar;
    XMFLOAT4 Eye,NearFoot,FarFoot,Ball,Mode;
};

struct Graphics
{
    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    ComPtr<IDXGISwapChain> Swap;
    ComPtr<ID3D11Texture2D> Output,Colour;
    ComPtr<ID3D11RenderTargetView> Target;
    ComPtr<ID3D11DepthStencilView> Depth,SunDepth;
    ComPtr<ID3D11ShaderResourceView> Maps[4];
    ComPtr<ID3D11VertexShader> Transform,Cast;
    ComPtr<ID3D11PixelShader> Illuminate;
    ComPtr<ID3D11Buffer> Globals;
    ComPtr<ID3D11RasterizerState> Raster;
    ComPtr<ID3D11InputLayout> Layout;
    ComPtr<ID3D11SamplerState> Samples[2];
    ComPtr<IWICImagingFactory> Factory;
    Scene Court;
    UINT Width=1600,Height=900,ShadowSize=3072;
    Vec Eye{};
    int Angle=-2;

    void Texture(int index,const wchar_t* path)
    {
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> convert;
        Require(Factory->CreateDecoderFromFilename(path,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder));
        Require(decoder->GetFrame(0,&frame));
        Require(Factory->CreateFormatConverter(&convert));
        Require(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        UINT w,h;
        Require(convert->GetSize(&w,&h));
        std::vector<BYTE> pixels(w*h*4);
        Require(convert->CopyPixels(nullptr,4*w,UINT(pixels.size()),pixels.data()));
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=w;desc.Height=h;desc.ArraySize=1;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        desc.SampleDesc.Count=1;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> resource;
        Require(Device->CreateTexture2D(&desc,nullptr,&resource));
        Context->UpdateSubresource(resource.Get(),0,nullptr,pixels.data(),4*w,0);
        Require(Device->CreateShaderResourceView(resource.Get(),nullptr,&Maps[index]));
        Context->GenerateMips(Maps[index].Get());
    }

    static ComPtr<ID3DBlob> Compile(const char* name,const char* profile)
    {
        ComPtr<ID3DBlob> bytes,errors;
        HRESULT result=D3DCompileFromFile(L"Harbour.hlsl",nullptr,nullptr,name,profile,
            D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&bytes,&errors);
        if (FAILED(result)) throw std::runtime_error(errors?static_cast<char*>(errors->GetBufferPointer()):"Cannot load Harbour.hlsl");
        return bytes;
    }
    void Init(HWND window,bool offline)
    {
        DXGI_SWAP_CHAIN_DESC swap{};
        swap.BufferCount=2;
        swap.BufferDesc.Width=Width;swap.BufferDesc.Height=Height;
        swap.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        swap.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swap.OutputWindow=window;
        swap.Windowed=TRUE;
        swap.SampleDesc.Count=1;
        for (auto kind:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP})
        {
            HRESULT result=D3D11CreateDeviceAndSwapChain(nullptr,kind,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                nullptr,0,D3D11_SDK_VERSION,offline?nullptr:&swap,offline?nullptr:Swap.GetAddressOf(),&Device,nullptr,&Context);
            if (SUCCEEDED(result)) break;
            if (kind==D3D_DRIVER_TYPE_WARP) Require(result);
        }
        Require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&Factory)));
        D3D11_TEXTURE2D_DESC d{};
        d.Width=Width;d.Height=Height;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=swap.BufferDesc.Format;
        d.BindFlags=D3D11_BIND_RENDER_TARGET;
        if (offline) Require(Device->CreateTexture2D(&d,nullptr,&Output));
        else
        {
            Require(Swap->GetBuffer(0,IID_PPV_ARGS(&Output)));
            ComPtr<IDXGIFactory> parent;
            Require(Swap->GetParent(IID_PPV_ARGS(&parent)));
            parent->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER);
        }
        UINT quality=0;
        Device->CheckMultisampleQualityLevels(d.Format,4,&quality);
        d.SampleDesc.Count=quality?4:1;
        Require(Device->CreateTexture2D(&d,nullptr,&Colour));
        Require(Device->CreateRenderTargetView(Colour.Get(),nullptr,&Target));
        d.Format=DXGI_FORMAT_D32_FLOAT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> depth;
        Require(Device->CreateTexture2D(&d,nullptr,&depth));
        Require(Device->CreateDepthStencilView(depth.Get(),nullptr,&Depth));
        d.Width=d.Height=ShadowSize;
        d.SampleDesc.Count=1;
        d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
        d.Format=DXGI_FORMAT_R32_TYPELESS;
        ComPtr<ID3D11Texture2D> light;
        Require(Device->CreateTexture2D(&d,nullptr,&light));
        D3D11_DEPTH_STENCIL_VIEW_DESC ds{};
        ds.Format=DXGI_FORMAT_D32_FLOAT;ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        Require(Device->CreateDepthStencilView(light.Get(),&ds,&SunDepth));
        D3D11_SHADER_RESOURCE_VIEW_DESC sr{};
        sr.Format=DXGI_FORMAT_R32_FLOAT;sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sr.Texture2D.MipLevels=1;
        Require(Device->CreateShaderResourceView(light.Get(),&sr,&Maps[0]));
        Texture(1,L"Skin.png");
        Texture(2,L"Felt.png");
        Texture(3,L"Grit.png");
        auto vs=Compile("Transform","vs_5_0"),ss=Compile("Cast","vs_5_0"),ps=Compile("Illuminate","ps_5_0");
        Require(Device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&Transform));
        Require(Device->CreateVertexShader(ss->GetBufferPointer(),ss->GetBufferSize(),nullptr,&Cast));
        Require(Device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&Illuminate));
        const D3D11_INPUT_ELEMENT_DESC attribs[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,40,D3D11_INPUT_PER_VERTEX_DATA,0}};
        static_assert(sizeof(Vertex)==48);
        Require(Device->CreateInputLayout(attribs,4,vs->GetBufferPointer(),vs->GetBufferSize(),&Layout));
        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth=sizeof(Uniforms);
        cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        Require(Device->CreateBuffer(&cb,nullptr,&Globals));
        D3D11_RASTERIZER_DESC draw{};
        draw.FillMode=D3D11_FILL_SOLID;
        draw.CullMode=D3D11_CULL_NONE;
        draw.DepthClipEnable=TRUE;draw.MultisampleEnable=TRUE;
        Require(Device->CreateRasterizerState(&draw,&Raster));
        D3D11_SAMPLER_DESC sd{};
        sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        sd.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        sd.MaxLOD=D3D11_FLOAT32_MAX;
        Require(Device->CreateSamplerState(&sd,&Samples[0]));
        sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        sd.Filter=D3D11_FILTER_ANISOTROPIC;sd.MaxAnisotropy=4;
        sd.ComparisonFunc=D3D11_COMPARISON_NEVER;
        Require(Device->CreateSamplerState(&sd,&Samples[1]));
        Court.Load(Device.Get());
    }

    void Render(const Session& play,float dt,float clock)
    {
        Moment m=play.History.Read(play.Game);
        Court.Update(Context.Get(),m,play.Paused?0:dt*(play.History.Active()?.6f:1.f));
        float x=m.Players[0].X*.58f+.08f*m.Ball.X;
        Vec origin{x,7.4f,-23.4f},focus{.26f*x,.36f,-4.3f};
        float fov=62;
        int angle=play.Lobby ? -1 : play.Camera;
        if (angle==-1)
        {
            origin={-2.8f+.48f*std::sin(.24f*clock),2.13f,-16.8f};
            focus={-.04f,1.18f,-11.9f};
            fov=48;
        }
        if (angle==1) {origin={x,4.65f,-21.1f};focus={x*.26f,.36f,-5.25f};fov=67;}
        if (angle==2) {origin={x*.3f,10.15f,-22.3f};focus={x*.18f,.3f,-5.48f};fov=66.4f;}
        Eye=angle==Angle?Harbour::Mix(Eye,origin,1-std::exp(-4.2f*dt)):origin;
        Angle=angle;
        auto point=[](Vec v){return XMVectorSet(v.x,v.y,v.z,1);};
        auto up=XMVectorSet(0,1,0,0);
        Uniforms u{};
        auto look=XMMatrixLookAtLH(point(Eye),point(focus),up);
        float ratio=float(Width)/Height;
        u.Camera=look*XMMatrixPerspectiveFovLH(2*atanf(tanf(fov*Harbour::Pi/360)/ratio),ratio,.09f,105);
        u.Solar=XMMatrixLookAtLH(point({-15,39,-23.7f}),point({}),up)*XMMatrixOrthographicLH(52,52,1,95);
        u.Eye={Eye.x,Eye.y,Eye.z,1};
        u.NearFoot={m.Players[0].X,0,m.Players[0].Z,1};
        u.FarFoot={m.Players[1].X,0,m.Players[1].Z,1};
        u.Ball={Court.Center.x,Court.Center.y,Court.Center.z,1};
        u.Mode={float(play.Game.Surface),float(Width),float(Height),0};
        auto* c=Context.Get();
        c->UpdateSubresource(Globals.Get(),0,nullptr,&u,0,0);
        c->IASetInputLayout(Layout.Get());
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->RSSetState(Raster.Get());
        c->VSSetConstantBuffers(0,1,Globals.GetAddressOf());
        c->PSSetConstantBuffers(0,1,Globals.GetAddressOf());
        auto viewport=[c](UINT w,UINT h){
            D3D11_VIEWPORT view{0,0,float(w),float(h),0,1};
            c->RSSetViewports(1,&view);
        };
        ID3D11ShaderResourceView* none=nullptr;
        c->PSSetShaderResources(0,1,&none);
        c->OMSetRenderTargets(0,nullptr,SunDepth.Get());
        c->ClearDepthStencilView(SunDepth.Get(),D3D11_CLEAR_DEPTH,1,0);
        viewport(ShadowSize,ShadowSize);
        c->VSSetShader(Cast.Get(),nullptr,0);
        c->PSSetShader(nullptr,nullptr,0);
        Court.Draw(c);
        viewport(Width,Height);
        c->OMSetRenderTargets(1,Target.GetAddressOf(),Depth.Get());
        float sky[]={.57f,.76f,.95f,1.f};
        c->ClearRenderTargetView(Target.Get(),sky);
        c->ClearDepthStencilView(Depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ID3D11ShaderResourceView* maps[]={Maps[0].Get(),Maps[1].Get(),Maps[2].Get(),Maps[3].Get()};
        ID3D11SamplerState* samplers[]={Samples[0].Get(),Samples[1].Get()};
        c->PSSetShaderResources(0,4,maps);
        c->PSSetSamplers(0,2,samplers);
        c->VSSetShader(Transform.Get(),nullptr,0);
        c->PSSetShader(Illuminate.Get(),nullptr,0);
        Court.Draw(c);
        c->OMSetRenderTargets(0,nullptr,nullptr);
        D3D11_TEXTURE2D_DESC desc{};
        Colour->GetDesc(&desc);
        if (desc.SampleDesc.Count>1) c->ResolveSubresource(Output.Get(),0,Colour.Get(),0,desc.Format);
        else c->CopyResource(Output.Get(),Colour.Get());
    }

    void Save(const std::wstring& path)
    {
        D3D11_TEXTURE2D_DESC d{};
        Output->GetDesc(&d);
        d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
        ComPtr<ID3D11Texture2D> staging;
        Require(Device->CreateTexture2D(&d,nullptr,&staging));
        Context->CopyResource(staging.Get(),Output.Get());
        D3D11_MAPPED_SUBRESOURCE bits{};
        Require(Context->Map(staging.Get(),0,D3D11_MAP_READ,0,&bits));
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> encoder;
        ComPtr<IWICBitmapFrameEncode> frame;
        Require(Factory->CreateStream(&stream));
        Require(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
        Require(Factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
        Require(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        Require(encoder->CreateNewFrame(&frame,nullptr));
        Require(frame->Initialize(nullptr));
        Require(frame->SetSize(Width,Height));
        auto format=GUID_WICPixelFormat32bppBGRA;
        Require(frame->SetPixelFormat(&format));
        Require(frame->WritePixels(Height,bits.RowPitch,Height*bits.RowPitch,static_cast<BYTE*>(bits.pData)));
        Require(frame->Commit());
        Require(encoder->Commit());
        Context->Unmap(staging.Get(),0);
    }
};
}
