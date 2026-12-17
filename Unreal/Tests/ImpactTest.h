#pragma once

void CheckImpact()
{
    float maxError=0,previous=0;
    int cases=0;
    for (float normal:{1.f,4.f,7.f,14.f})
    {
        BallMotion incident{0,BallMotion::Radius,0,0,-normal,19};
        auto rebound=incident;
        rebound.Bounce(0);
        auto sheet=ImpactPrint::From(incident,rebound);
        Check(sheet.Dwell>.003f && sheet.Dwell<.006f,"finite impact duration");
        const auto peak=sheet.At(.5f);
        Check(peak.Radius>previous && peak.Radius<BallMotion::Radius,"faster downward motion broadens contact");
        previous=peak.Radius;
        Check(sheet.At(.01f).Radius<peak.Radius && sheet.At(.9f).Radius<peak.Radius,"print opens and releases");
        Check(peak.Z>0 && sheet.At(1).Z>peak.Z,"contact progresses down court");
        if (normal==7.f)
        {
            Check(sheet.Judge(0,LineReview::Baseline+.024f,1,false,1).Margin<0,
                "ball already beyond baseline travels away from it");
            Check(sheet.Judge(0,-.039f,1,false,1).Margin>=0,"crosses boundary during dwell");
        }
    }
    for (int recipient:{0,1})
    for (int side:{-1,1})
    for (bool service:{false,true})
    for (int surface=0;surface<3;++surface)
    for (int i=0;i<40;++i)
    {
        auto limits=LineReview::Bounds(recipient,service,side);
        float angle=i*2.59f;
        BallMotion v{0,BallMotion::Radius,0,18*std::cos(angle),-1.f-i*.395f,22*std::sin(angle),120.f,40.f,-81.f};
        auto leave=v;
        leave.Bounce(surface);
        const auto print=ImpactPrint::From(v,leave);
        const float offset=float((i*43)%100-50)*.001f;
        const float x=(i%2 ? limits.Right : limits.Left)+offset;
        const float z=limits.End+float((i*19)%80-40)*.001f;
        float exact=-10.f;
        for (int j=0;j<=1024;++j)
        {
            auto disk=print.At(j/1024.f);
            exact=std::max(exact,LineReview::Mark(x+disk.X,z+disk.Z,recipient,service,side,disk.Radius).Margin);
        }
        auto result=print.Judge(x,z,recipient,service,side);
        maxError=std::max(maxError,std::abs(exact-result.Margin));
        if (std::abs(exact)>.0001f) Check((exact>=0)==(result.Margin>=0),"contact footprint verdict");
        ++cases;
    }
    std::printf("Swept footprint %d corner and service cases, max numeric error %.4f mm\n",cases,maxError*1000);
    Check(maxError<.0001f,"submillimetre contact interpolation on reference cases");
}
