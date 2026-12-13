#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include <vector>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>
#include <cmath>
#include <cstdint>
using namespace DirectX;
using namespace Microsoft::WRL;
using std::vector;
using std::string;
#define API extern "C" __declspec(dllexport)
#define CHECK(x) do { HRESULT result=(x); if(FAILED(result)) throw std::runtime_error(string(#x)+" ("+std::to_string(result)+")"); } while(0)
static string error;
API const char* Reason(){return error.c_str();}
static ComPtr<ID3D11Device> device;
static ComPtr<ID3D11DeviceContext> ctx;
static ComPtr<IDXGISwapChain> swapChain;
static ComPtr<ID3D11Texture2D> output,scene,overlay,depth,shadows;
static ComPtr<ID3D11RenderTargetView> back,world;
static ComPtr<ID3D11DepthStencilView> zview,shadowView;
static ComPtr<ID3D11ShaderResourceView> sceneView,hudView,lightView;
static ComPtr<ID3D11VertexShader> vertex,screen;
static ComPtr<ID3D11PixelShader> shade,composite;
static ComPtr<ID3D11InputLayout> layout;
static ComPtr<ID3D11Buffer> constants;
static ComPtr<ID3D11RasterizerState> raster;
static ComPtr<ID3D11BlendState> alpha;
static ComPtr<ID3D11SamplerState> linearSample,pcf;
struct Frame {
    XMFLOAT4X4 camera;
    XMFLOAT4 eye,lighting,details,nearPos,farPos,ball,goal,draw,travel,mark;
} frame;
struct V {float x,y,z,nx,ny,nz; unsigned color;};
struct Sample {short v[6];};
static int width,height;
static ComPtr<ID3D11Buffer> buffer(UINT bytes,UINT flags,const void* data,bool dynamic=false){
    D3D11_BUFFER_DESC d={};d.ByteWidth=bytes;d.BindFlags=flags;
    d.Usage=dynamic?D3D11_USAGE_DYNAMIC:D3D11_USAGE_DEFAULT;
    d.CPUAccessFlags=dynamic?D3D11_CPU_ACCESS_WRITE:0;
    D3D11_SUBRESOURCE_DATA init={data,0,0};
    ComPtr<ID3D11Buffer> b; CHECK(device->CreateBuffer(&d,data?&init:nullptr,&b));return b;
}
struct Mesh {
    vector<V> rest;
    vector<Sample> samples;
    vector<unsigned> ids;
    ComPtr<ID3D11Buffer> vb,ib;
    void finish(){
        vb=buffer(UINT(rest.size()*sizeof(V)),D3D11_BIND_VERTEX_BUFFER,rest.data(),!samples.empty());
        ib=buffer(UINT(ids.size()*4),D3D11_BIND_INDEX_BUFFER,ids.data());
    }
    void read(const char* filename){
        std::ifstream f(filename,std::ios::binary);
        auto get=[&](void* dst,size_t n){if(!f.read((char*)dst,n))throw std::runtime_error(string("Missing or invalid asset: ")+filename);};
        auto number=[&](){unsigned n;get(&n,4);if(n>4000000)throw std::runtime_error("Unexpected mesh size");return n;};
        unsigned n=number();rest.resize(n);
        for(V& v:rest)get(&v,24);
        unsigned groups=number();
        for(unsigned j=0;j<groups;j++){
            unsigned rgb=0xff000000;get(&rgb,3);
            unsigned count=number();size_t begin=ids.size();ids.resize(begin+count);
            get(ids.data()+begin,count*4);
            for(size_t k=begin;k<ids.size();k++)rest.at(ids[k]).color=rgb;
        }
        unsigned poses=number();
        if(poses!=0&&(poses!=226||n>100000)) throw std::runtime_error("Invalid pose library");
        if(poses){samples.resize(size_t(n)*poses);get(samples.data(),samples.size()*sizeof(Sample));}
        finish();
    }
    void pose(float step,float weight,float height,float reach,float hand){
        D3D11_MAPPED_SUBRESOURCE map={};
        CHECK(ctx->Map(vb.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map));
        auto vertices=(V*)map.pData;
        step=std::clamp(step,0.f,225.f);
        int a=int(step),b=std::min(a+1,225);
        float alpha=step-a;
        for(size_t k=0;k<rest.size();k++){
            auto& left=samples[a*rest.size()+k];auto& right=samples[b*rest.size()+k];
            V v=rest[k];
            float p[6]={v.x,v.y,v.z,v.nx,v.ny,v.nz};
            for(int j=0;j<6;j++){
                float q=(left.v[j]+(right.v[j]-left.v[j])*alpha)/(j<3?1000.f:30000.f);
                p[j]+=(q-p[j])*weight;
            }
            // Transfer contact variation down the chain, keeping the planted foot stationary.
            float upper=std::clamp((v.y-.12f)/.81f,0.f,1.f);
            float arm=std::clamp((fabsf(v.x)-.17f)*4.f,0.f,1.f);
            p[1]+=height*upper*(.36f+.64f*arm);
            p[0]+=reach*upper*(.28f+.72f*arm);
            vertices[k]={p[0]*hand,p[1],p[2],p[3]*hand,p[4],p[5],v.color};
        }
        ctx->Unmap(vb.Get(),0);
    }
    void render(int id,bool shadow=false){
        frame.draw={float(id),shadow?1.f:0.f,1.f/width,1.f/height};
        ctx->UpdateSubresource(constants.Get(),0,nullptr,&frame,0,0);
        UINT stride=sizeof(V),offset=0;
        ctx->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);
        ctx->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->DrawIndexed(UINT(ids.size()),0,0);
    }
};
static Mesh court,net,meshNet,stands,venues[3],person[8],sphere;
static void geometry(){
    stands.read("Stands.bytes");for(int i=0;i<3;i++)venues[i].read(("Venue"+std::to_string(i)+".bytes").c_str());net.read("Net.bytes");
    for(int i=0;i<8;i++){auto name="Motion"+std::to_string(i%4)+".bytes";person[i].read(name.c_str());}
    court.rest={{-13,0,-21,0,1,0,0xffffffff},{13,0,-21,0,1,0,0xffffffff},{13,0,21,0,1,0,0xffffffff},{-13,0,21,0,1,0,0xffffffff}};
    court.ids={0,1,2,2,3,0};court.finish();
    for(unsigned i=0;i<=32;i++){
        float x=-6.39f+i*12.78f/32;
        meshNet.rest.push_back({x,.02f,0,0,0,-1,0xff181108});
        meshNet.rest.push_back({x,.914f+.155f*x*x/40.83f,0,0,0,-1,0xff181108});
        unsigned k=i*2;
        if(i>0)meshNet.ids.insert(meshNet.ids.end(),{k-2,k-1,k,k-1,k+1,k});
    }
    meshNet.finish();
    for(unsigned j=0;j<=16;j++)for(unsigned i=0;i<=32;i++){
        float p=XM_PI*j/16,t=XM_2PI*i/32;
        float x=sinf(p)*cosf(t),y=cosf(p),z=sinf(p)*sinf(t);
        sphere.rest.push_back({x,y,z,x,y,z,0xff00faff});
        unsigned k=j*33+i;
        if(i&&j)sphere.ids.insert(sphere.ids.end(),{k,k-1,k-33,k-1,k-34,k-33});
    }
    sphere.finish();
}
static ComPtr<ID3DBlob> compile(const char* entry,const char* target){
    ComPtr<ID3DBlob> blob,log;
    HRESULT hr=D3DCompileFromFile(L"Court.hlsl",nullptr,nullptr,entry,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&log);
    if(FAILED(hr))throw std::runtime_error(log?(char*)log->GetBufferPointer():"Could not load Court.hlsl");
    return blob;
}
static void setupShaders(){
    auto vs=compile("VS","vs_5_0"),quad=compile("Full","vs_5_0"),ps=compile("PS","ps_5_0"),post=compile("Finish","ps_5_0");
    CHECK(device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vertex));
    CHECK(device->CreateVertexShader(quad->GetBufferPointer(),quad->GetBufferSize(),nullptr,&screen));
    CHECK(device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&shade));
    CHECK(device->CreatePixelShader(post->GetBufferPointer(),post->GetBufferSize(),nullptr,&composite));
    D3D11_INPUT_ELEMENT_DESC defs[]={
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
    CHECK(device->CreateInputLayout(defs,3,vs->GetBufferPointer(),vs->GetBufferSize(),&layout));
    constants=buffer(sizeof(Frame),D3D11_BIND_CONSTANT_BUFFER,nullptr);
    D3D11_RASTERIZER_DESC r={};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;
    CHECK(device->CreateRasterizerState(&r,&raster));
    D3D11_BLEND_DESC blend={};
    auto& b=blend.RenderTarget[0];b.BlendEnable=TRUE;b.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    b.SrcBlend=D3D11_BLEND_SRC_ALPHA;b.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;b.BlendOp=D3D11_BLEND_OP_ADD;
    b.SrcBlendAlpha=D3D11_BLEND_ZERO;b.DestBlendAlpha=D3D11_BLEND_ONE;b.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    CHECK(device->CreateBlendState(&blend,&alpha));
    D3D11_SAMPLER_DESC s={};s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.MaxLOD=FLT_MAX;s.ComparisonFunc=D3D11_COMPARISON_NEVER;
    CHECK(device->CreateSamplerState(&s,&linearSample));
    s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
    CHECK(device->CreateSamplerState(&s,&pcf));
}
static void targets(HWND hwnd){
    DXGI_SWAP_CHAIN_DESC d={};
    d.BufferCount=2;d.BufferDesc.Width=width;d.BufferDesc.Height=height;
    d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;
    d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.OutputWindow=hwnd;
    d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    for(auto type:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){
        D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        HRESULT hr=hwnd?D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,0,&level,1,D3D11_SDK_VERSION,&d,&swapChain,&device,nullptr,&ctx):
            D3D11CreateDevice(nullptr,type,nullptr,0,&level,1,D3D11_SDK_VERSION,&device,nullptr,&ctx);
        if(SUCCEEDED(hr))break;
    }
    if(!device)throw std::runtime_error("Direct3D 11 is unavailable.");
    D3D11_TEXTURE2D_DESC t={};t.Width=width;t.Height=height;t.ArraySize=t.MipLevels=t.SampleDesc.Count=1;
    t.Format=DXGI_FORMAT_R8G8B8A8_UNORM;t.BindFlags=D3D11_BIND_RENDER_TARGET;
    if(hwnd){
        ComPtr<IDXGIFactory> factory;
        CHECK(swapChain->GetParent(IID_PPV_ARGS(factory.GetAddressOf())));
        CHECK(factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER));
        CHECK(swapChain->GetBuffer(0,IID_PPV_ARGS(output.GetAddressOf())));
    }
    else {CHECK(device->CreateTexture2D(&t,nullptr,&output));}
    CHECK(device->CreateRenderTargetView(output.Get(),nullptr,&back));
    t.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;t.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    CHECK(device->CreateTexture2D(&t,nullptr,&scene));
    CHECK(device->CreateRenderTargetView(scene.Get(),nullptr,&world));
    CHECK(device->CreateShaderResourceView(scene.Get(),nullptr,&sceneView));
    t.Format=DXGI_FORMAT_D32_FLOAT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    CHECK(device->CreateTexture2D(&t,nullptr,&depth));
    CHECK(device->CreateDepthStencilView(depth.Get(),nullptr,&zview));
    t.Width=2048;t.Height=2048;t.Format=DXGI_FORMAT_R32_TYPELESS;t.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    CHECK(device->CreateTexture2D(&t,nullptr,&shadows));
    D3D11_DEPTH_STENCIL_VIEW_DESC ds={};ds.Format=DXGI_FORMAT_D32_FLOAT;ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
    CHECK(device->CreateDepthStencilView(shadows.Get(),&ds,&shadowView));
    D3D11_SHADER_RESOURCE_VIEW_DESC sr={};sr.Format=DXGI_FORMAT_R32_FLOAT;sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sr.Texture2D.MipLevels=1;
    CHECK(device->CreateShaderResourceView(shadows.Get(),&sr,&lightView));
    t.Width=1600;t.Height=900;t.Format=DXGI_FORMAT_B8G8R8A8_UNORM;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    CHECK(device->CreateTexture2D(&t,nullptr,&overlay));
    CHECK(device->CreateShaderResourceView(overlay.Get(),nullptr,&hudView));
}
API int Init(HWND window,int w,int h){
    try{width=w;height=h;targets(window);setupShaders();geometry();return 1;}
    catch(const std::exception& ex){error=ex.what();return 0;}
}
API void Upload(void* bytes){ctx->UpdateSubresource(overlay.Get(),0,nullptr,bytes,1600*4,0);}
static void viewport(int w,int h){
    D3D11_VIEWPORT vp={0,0,float(w),float(h),0,1};ctx->RSSetViewports(1,&vp);
}
API int PaintFrame(const float* a){
    try{
        frame.eye={a[0],a[1],a[2],a[7]};
        auto view=XMMatrixLookAtLH(XMVectorSet(a[0],a[1],a[2],1),XMVectorSet(a[3],a[4],a[5],1),XMVectorSet(0,1,0,0));
        auto projection=XMMatrixPerspectiveFovLH(a[6]*XM_PI/180,float(width)/height,.075f,128.f);
        XMStoreFloat4x4(&frame.camera,view*projection);
        frame.lighting={a[8],1,a[9],a[10]};
        frame.details={a[11],a[12],a[13],a[14]};
        frame.nearPos={a[15],0,a[16],1};frame.farPos={a[19],0,a[20],-1};
        auto& gear=venues[std::clamp(int(a[12]),0,2)];
        frame.travel={a[39],a[40],a[41],a[42]};frame.mark={a[43],a[44],a[45],a[46]};
        frame.ball={a[23],a[24],a[25],a[26]};
        frame.goal={a[27],a[28],a[29],a[30]};
        auto& first=person[std::clamp(int(a[31]),0,3)];
        auto& second=person[4+std::clamp(int(a[32]),0,3)];
        first.pose(a[17],a[18],a[33],a[34],a[35]);second.pose(a[21],a[22],a[36],a[37],a[38]);
        ID3D11ShaderResourceView* empty[3]={};ctx->PSSetShaderResources(0,3,empty);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(layout.Get());ctx->RSSetState(raster.Get());
        ctx->VSSetShader(vertex.Get(),nullptr,0);ctx->PSSetShader(nullptr,nullptr,0);
        ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());ctx->PSSetConstantBuffers(0,1,constants.GetAddressOf());
        ctx->PSSetSamplers(0,1,linearSample.GetAddressOf());ctx->PSSetSamplers(1,1,pcf.GetAddressOf());
        ctx->OMSetRenderTargets(0,nullptr,shadowView.Get());
        ctx->ClearDepthStencilView(shadowView.Get(),D3D11_CLEAR_DEPTH,1,0);
        viewport(2048,2048);
        gear.render(2,true);net.render(3,true);
        first.render(4,true);second.render(5,true);sphere.render(6,true);
        ctx->OMSetRenderTargets(1,world.GetAddressOf(),zview.Get());viewport(width,height);
        float clear[4]={.31f,.54f,.84f,120};
        if(a[10]>.5f){clear[0]=.015f;clear[1]=.035f;clear[2]=.094f;}
        ctx->ClearRenderTargetView(world.Get(),clear);ctx->ClearDepthStencilView(zview.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->PSSetShaderResources(0,1,lightView.GetAddressOf());ctx->PSSetShader(shade.Get(),nullptr,0);
        court.render(1);stands.render(0);gear.render(2);net.render(3);
        first.render(4);second.render(5);sphere.render(6);
        ctx->OMSetBlendState(alpha.Get(),nullptr,0xffffffff);meshNet.render(7);
        if(frame.travel.w>0)for(int j=0;j<9;j++)sphere.render(8+j);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
        ctx->OMSetRenderTargets(1,back.GetAddressOf(),nullptr);
        ctx->PSSetShaderResources(1,1,sceneView.GetAddressOf());ctx->PSSetShaderResources(2,1,hudView.GetAddressOf());
        ctx->IASetInputLayout(nullptr);ctx->VSSetShader(screen.Get(),nullptr,0);
        ctx->PSSetShader(composite.Get(),nullptr,0);ctx->Draw(3,0);
        if(swapChain){CHECK(swapChain->Present(1,0));}
        return 1;
    }catch(const std::exception& ex){error=ex.what();return 0;}
}
API int ReadFrame(unsigned char* bytes){
    try{
        D3D11_TEXTURE2D_DESC d={};output->GetDesc(&d);
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> local;CHECK(device->CreateTexture2D(&d,nullptr,&local));
        ctx->CopyResource(local.Get(),output.Get());D3D11_MAPPED_SUBRESOURCE m;
        CHECK(ctx->Map(local.Get(),0,D3D11_MAP_READ,0,&m));
        for(int i=0;i<height;i++){
            auto p=(unsigned char*)m.pData+i*m.RowPitch;
            for(int x=0;x<width;x++,p+=4,bytes+=4){bytes[0]=p[2];bytes[1]=p[1];bytes[2]=p[0];bytes[3]=255;}
        }
        ctx->Unmap(local.Get(),0);return 1;
    }catch(const std::exception& ex){error=ex.what();return 0;}
}
