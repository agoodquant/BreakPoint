#pragma once
// Measure the actual triangles of the knitted band at each skin vertex.
// Check the outer rows only. The two folded edges should tuck into the arm.
struct WristAudit
{
    float Closest=1.f,NormalError=0.f,Widest=0.f;
    int Sampled=0;
    void Measure(const WristFit& cloth,const BodyPose& body,const BodyMesh& mesh,
                 const std::vector<Vec>& skin)
    {
        using W=WristFit;
        for (int side:{0,1})
        {
            const auto& band=cloth.Bands[side];
            for (int i=0;i<W::Around*(W::Rows+1);++i)
            {
                Vec point,normal;
                band.Sample(i,point,normal);
                NormalError=std::max(NormalError,std::abs(normal.Length()-1.f));
                Widest=std::max(Widest,Vec{point.x,0,point.z}.Length());
            }
            const int joint=11+3*side;
            const auto& frame=body.Parts[joint].Normal;
            const auto origin=body.Parts[joint+1].Origin;
            const auto& points=band.Points;
            for (int index:mesh.Wrist[side])
            {
                const Vec q=skin[index]-origin;
                const Vec p{q.Dot(frame.right),q.Dot(frame.up),q.Dot(frame.front)};
                const float row=(p.y-W::Start)*W::Rows/W::Width;
                if (row<1 || row>=W::Rows-1) continue;
                const int j=int(row);
                const float t=row-j;
                float theta=std::atan2(p.x,p.z);
                if (theta<0) theta+=2*Pi;
                const int i=std::min(W::Around-1,int(theta*W::Around/(2*Pi)));
                const int k=(i+1)%W::Around;
                const Vec a=points[W::Stitch(i,j)],b=points[W::Stitch(k,j)];
                const Vec c=points[W::Stitch(i,j+1)],d=points[W::Stitch(k,j+1)];
                const Vec diag=Mix(b,c,t);
                const bool left=p.x*diag.z<=p.z*diag.x;
                const Vec edge=left ? diag-Mix(a,c,t) : Mix(b,d,t)-diag;
                const Vec out=Vec{-edge.z,0,edge.x}.Unit();
                Closest=std::min(Closest,(diag-p).Dot(out));
                ++Sampled;
            }
        }
    }
};

inline void CheckWristFit(const BodyMesh& mesh,const BodyPose& body,const std::vector<Vec>& points)
{
    WristFit cloth;
    cloth.Measure(body,mesh,[&](int i){return points[i];});
    WristAudit check;
    check.Measure(cloth,body,mesh,points);
    Check(check.Sampled>30 && check.Closest>.0001f,"moving skin stays under the wristband");
    Check(check.Widest<.081f && check.NormalError<.0001f,"wristband fit and knit normals");
}
