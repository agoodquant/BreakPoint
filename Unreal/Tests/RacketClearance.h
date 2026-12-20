#pragma once

// Conservative distance to the strings, frame, both struts and
// gripping hand, measured in metres on the unscaled athlete.
inline float RacketClearance(const Pose& pose,Vec point)
{
    using FrameSize=RacketGeometry;
    constexpr float width=FrameSize::HalfWidth,height=FrameSize::HalfLength;
    float margin=1.f;
    const auto& racket=pose.bone[16];
    const Vec grip=pose.joint[15];
    const Vec delta=point-grip;
    // Test the oval perimeter and strings in racket coordinates.
    // Chords every 11.25 degrees approximate the rim to within 1 mm.
    const float x=delta.Dot(racket.right),y=delta.Dot(racket.up)-FrameSize::Centre;
    float hoop=1.f;
    if (x*x/(width*width)+y*y/(height*height)<=1.f)
        hoop=std::abs(delta.Dot(racket.front));
    else
    {
        const Vec centre=pose.StringCentre();
        Vec a=centre+racket.right*width;
        for (int k=1;k<=32;++k)
        {
            const float phase=k*Pi/16.f;
            const Vec b=centre+racket.right*(width*std::cos(phase))+racket.up*(height*std::sin(phase));
            const Vec edge=b-a;
            const Vec nearest=a+edge*std::clamp((point-a).Dot(edge)/edge.Dot(edge),0.f,1.f);
            hoop=std::min(hoop,(point-nearest).Length());
            a=b;
        }
    }
    // Both struts of the yoke carry up from the top of the handle.
    for (int side : {-1,1})
    {
        const Vec a=grip+racket.up*.115f;
        const Vec edge=racket.up*.217f+racket.right*(side*.093f);
        const Vec nearPoint=a+edge*std::clamp((point-a).Dot(edge)/edge.Dot(edge),0.f,1.f);
        margin=std::min(margin,(point-nearPoint).Length()-FrameSize::Rim);
    }
    const Vec handle=grip+racket.up*std::clamp(delta.Dot(racket.up),FrameSize::Butt,.135f);
    margin=std::min({margin,hoop-FrameSize::Rim-.001f,(point-handle).Length()-FrameSize::Radius,
                     (point-grip).Length()-.054f});
    return margin;
}
