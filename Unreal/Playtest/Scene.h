#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include <mmsystem.h>
#include <chrono>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include "../Source/BreakPoint/ClubAssets.h"
#include "../Source/BreakPoint/SoundBank.h"

namespace TestCourt
{
using Microsoft::WRL::ComPtr;
using Harbour::Vec;
using Harbour::Session;
using Harbour::Moment;
using namespace DirectX;

inline void Require(HRESULT hr)
{
    if (FAILED(hr))
    {
        char error[72];
        sprintf_s(error,"Windows graphics error 0x%08X",unsigned(hr));
        throw std::runtime_error(error);
    }
}

struct Vertex
{
    Vec P,N,C;
    float Kind=0,U=0,V=0;
};

struct Batch
{
    std::vector<Vertex> Vertices;
    std::vector<uint32_t> Triangles;
    ComPtr<ID3D11Buffer> Points,Indices;

    void Build(ID3D11Device* device,bool moving)
    {
        D3D11_BUFFER_DESC desc{};
        desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        desc.ByteWidth=UINT(Vertices.size()*sizeof(Vertex));
        desc.Usage=moving ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
        desc.CPUAccessFlags=moving ? D3D11_CPU_ACCESS_WRITE : 0;
        D3D11_SUBRESOURCE_DATA data{Vertices.data(),0,0};
        Require(device->CreateBuffer(&desc,&data,&Points));
        desc.BindFlags=D3D11_BIND_INDEX_BUFFER;
        desc.ByteWidth=UINT(Triangles.size()*4);
        desc.Usage=D3D11_USAGE_IMMUTABLE;
        desc.CPUAccessFlags=0;
        data.pSysMem=Triangles.data();
        Require(device->CreateBuffer(&desc,&data,&Indices));
        if (!moving) std::vector<Vertex>().swap(Vertices);
    }
    void Upload(ID3D11DeviceContext* context)
    {
        D3D11_MAPPED_SUBRESOURCE memory{};
        Require(context->Map(Points.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&memory));
        std::memcpy(memory.pData,Vertices.data(),Vertices.size()*sizeof(Vertex));
        context->Unmap(Points.Get(),0);
    }
    void Draw(ID3D11DeviceContext* context) const
    {
        UINT stride=sizeof(Vertex),offset=0;
        context->IASetVertexBuffers(0,1,Points.GetAddressOf(),&stride,&offset);
        context->IASetIndexBuffer(Indices.Get(),DXGI_FORMAT_R32_UINT,0);
        context->DrawIndexed(UINT(Triangles.size()),0,0);
    }
};

struct Scene
{
    Harbour::Athlete Model;
    Batch Stadium,Players[2],Ball;
    float Rotation=0;
    Vec Center{};
    Harbour::Player Last[2]{};
    bool Posed=false;

    void Load(ID3D11Device* device)
    {
        auto file=[](const char* path)
        {
            std::ifstream f(path,std::ios::binary);
            if (!f) throw std::runtime_error(path);
            return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
        };
        auto bytes=file("Player.bin");
        if (!Model.Load({bytes.data(),bytes.size()})) throw std::runtime_error("Invalid player geometry");
        bytes=file("Club.bin");
        if (!Harbour::LoadClub({bytes.data(),bytes.size()},[this](int part,Vec color,const auto& vs,const auto& ids)
        {
            // Shade the thin strands analytically to avoid subpixel shimmer.
            if (std::abs(color.x-.0091f)<.0005f && std::abs(color.z-.032f)<.001f) return;
            auto& v=Stadium.Vertices;
            uint32_t start=uint32_t(v.size());
            for (Vec p:vs) v.push_back({{p.x,p.z,p.y},{},color,part==0?-2.f:part==1?-1.f:0.f});
            for (size_t i=0;i<ids.size();i+=3)
            {
                uint32_t a=start+ids[i],b=start+ids[i+1],c=start+ids[i+2];
                Vec normal=(v[c].P-v[a].P).Cross(v[b].P-v[a].P);
                for (uint32_t j:{a,b,c}) {v[j].N=v[j].N+normal;Stadium.Triangles.push_back(j);}
            }
        })) throw std::runtime_error("Invalid court geometry");
        for (auto& v:Stadium.Vertices) v.N=v.N.Unit();
        Stadium.Build(device,false);
        for (int i=0;i<2;++i)
        {
            auto& body=Players[i];
            int group=0;
            for (const auto& part:Model.parts)
            {
                uint32_t base=uint32_t(body.Vertices.size());
                for (int id:part.indices) body.Triangles.push_back(base+id);
                Vec tint=part.tint;
                if (group==0) tint=i ? Vec{.72f,.58f,.46f}: Vec{1,1,1};
                if (i && (group==6 || group==11)) tint={.92f,.084f,.023f};
                for (const auto& v:part.vertices)
                    body.Vertices.push_back({{},{},tint,group==0?1.f:0.f,v.u,1-v.v});
                ++group;
            }
            body.Build(device,true);
        }
        for (int y=0;y<=16;++y)
        for (int x=0;x<=32;++x)
        {
            Ball.Vertices.push_back({{},{},{1,1,1},2,x/32.f,y/16.f});
            if (x && y)
            {
                uint32_t j=uint32_t(y*33+x);
                Ball.Triangles.insert(Ball.Triangles.end(),{j-34,j-33,j,j,j-1,j-34});
            }
        }
        Ball.Build(device,true);
    }

    void Update(ID3D11DeviceContext* context,const Moment& moment,float delta)
    {
        for (int i=0;i<2;++i)
        {
            auto& p=moment.Players[i];
            float dir=i?-1.f:1.f;
            if (Posed && p.Motion<0 && Last[i].Motion<0 && !p.Run && !Last[i].Run &&
                p.ServingStance==Last[i].ServingStance && p.X==Last[i].X && p.Z==Last[i].Z) continue;
            Last[i]=p;
            Harbour::Pose pose;
            pose.Sample(Model.rig,p);
            size_t j=0;
            for (const auto& part:Model.parts)
            for (const auto& v:part.vertices)
            {
                Vec pt,n;
                v.Transform(Model.rig,pose,pt,n);
                auto& out=Players[i].Vertices[j++];
                out.P={p.X+dir*pt.x,pt.y,p.Z+dir*pt.z};
                out.N={dir*n.x,n.y,dir*n.z};
            }
            Players[i].Upload(context);
        }
        Posed=true;
        const auto& b=moment.Ball;
        const auto& server=moment.Players[moment.Server];
        float sign=moment.Server?-1.f:1.f;
        Center=moment.Visible ? Vec{b.X,b.Y,b.Z} : Vec{server.X-sign*.24f,1.10f,server.Z+sign*.40f};
        Rotation=std::fmod(Rotation+b.Wx*delta,2*Harbour::Pi);
        float c=std::cos(Rotation),s=std::sin(Rotation);
        for (auto& v:Ball.Vertices)
        {
            float lat=(v.V-.5f)*Harbour::Pi,lon=v.U*2*Harbour::Pi;
            float y=std::sin(lat),z=std::sin(lon)*std::cos(lat);
            v.N={std::cos(lon)*std::cos(lat),c*y-s*z,s*y+c*z};
            v.P=Center+v.N*Harbour::BallMotion::Radius;
        }
        Ball.Upload(context);
    }

    void Draw(ID3D11DeviceContext* context)
    {
        Stadium.Draw(context);
        for (const auto& body:Players) body.Draw(context);
        Ball.Draw(context);
    }
};
}
