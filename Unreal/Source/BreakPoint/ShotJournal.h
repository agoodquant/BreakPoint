#pragma once
#include "Flight.h"
#include <array>
#include <cstdint>
#include <vector>

namespace Harbour
{
enum class ShotFilter { All, First, Second, Returns, Forehand, Backhand, Volleys, Topspin, Drive, Slice, Count };
enum class ContactType { FirstServe, SecondServe, Forehand, Backhand, Smash, ForehandVolley, BackhandVolley };
enum class Placement { In, Out, Net, Fence };

struct ShotMark
{
    // Centimetres in the hitter's frame. Both plots read from net to baseline.
    int X{},Depth{},Pace{},Hitter{};
    Stroke Shot{};
    ContactType Contact{};
    Placement Result{};
    bool Return=false,Late=false;

    bool Matches(ShotFilter filter) const
    {
        switch (filter)
        {
        case ShotFilter::First: return Contact==ContactType::FirstServe;
        case ShotFilter::Second: return Contact==ContactType::SecondServe;
        case ShotFilter::Returns: return Return;
        case ShotFilter::Forehand: return Contact==ContactType::Forehand || Contact==ContactType::ForehandVolley;
        case ShotFilter::Backhand: return Contact==ContactType::Backhand || Contact==ContactType::BackhandVolley;
        case ShotFilter::Volleys: return Contact==ContactType::ForehandVolley || Contact==ContactType::BackhandVolley;
        case ShotFilter::Drive: return Shot==Stroke::Drive && Contact>=ContactType::Forehand;
        case ShotFilter::Topspin: return Shot==Stroke::Topspin && Contact>=ContactType::Forehand;
        case ShotFilter::Slice: return Shot==Stroke::Slice && Contact>=ContactType::Forehand;
        default: return true;
        }
    }
};

// The journal records physical first bounces, including misses, rather than
// predicted targets. A let or an intercepted volley has no first landing.
class ShotJournal
{
public:
    static constexpr int Capacity=96;
    int Count() const {return used;}
    const ShotMark& operator[](int index) const {return entries[(next+Capacity-used+index)%Capacity];}

    void Launch(int hitter,Stroke stroke,ContactType contact,float kmh,bool returning,bool late)
    {
        pending={0,0,int(kmh+.5f),hitter,stroke,contact,Placement::In,returning,late};
        tracking=true;
    }
    void Cancel() {tracking=false;}
    void Record(float x,float z,Placement result)
    {
        if (!tracking) return;
        const float dir=pending.Hitter ? -100.f : 100.f;
        pending.X=int(std::round(x*dir));
        pending.Depth=int(std::round(z*dir));
        pending.Result=result;
        Push(pending);
        Cancel();
    }

    // Store a count and the populated part of the ring in chronological
    // order. Fixed limits ensure a bad save cannot allocate an unbounded log.
    using Data=std::vector<int>;
    static constexpr int Stride=8;
    void AppendTo(Data& values) const
    {
        values.push_back(used);
        for (int i=0;i<used;++i)
        {
            const auto& e=(*this)[i];
            values.insert(values.end(),{e.X,e.Depth,e.Pace,e.Hitter,int(e.Shot),int(e.Contact),int(e.Result),
                                         int(e.Return)+2*int(e.Late)});
        }
    }
    bool Read(const Data& values,size_t from,size_t end)
    {
        if (from>=end || end>values.size()) return false;
        int count=values[from++];
        if (count<0 || count>Capacity || end-from!=size_t(count*Stride)) return false;
        ShotJournal saved;
        for (int i=0;i<count;++i)
        {
            const int* p=&values[from+i*Stride];
            if (p[0]<-5000 || p[0]>5000 || p[1]<-5000 || p[1]>5000 || p[2]<0 || p[2]>500 ||
                p[3]<0 || p[3]>1 || p[4]<0 || p[4]>int(Stroke::KickSlice) ||
                p[5]<0 || p[5]>int(ContactType::BackhandVolley) || p[6]<0 || p[6]>int(Placement::Fence) ||
                p[7]<0 || p[7]>3) return false;
            saved.Push({p[0],p[1],p[2],p[3],Stroke(p[4]),ContactType(p[5]),Placement(p[6]),
                        (p[7]&1)!=0,(p[7]&2)!=0});
        }
        *this=saved;
        return true;
    }
private:
    std::array<ShotMark,Capacity> entries{};
    ShotMark pending;
    bool tracking=false;
    int next=0,used=0;

    void Push(const ShotMark& mark)
    {
        entries[next]=mark;
        next=(next+1)%Capacity;
        used=std::min(used+1,Capacity);
    }
};
}
