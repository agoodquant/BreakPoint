#pragma once
#include <cstdio>
#include <string>

namespace HarbourTest
{
// A terminal runner may print directly. The Unreal automation test also
// needs the same numeric trace in the test folder, without redirecting the
// editor's own output or changing a user's profile.
class NumericReport
{
    inline static thread_local std::string* Buffer=nullptr;
    std::string* Previous;
public:
    explicit NumericReport(std::string& output) : Previous(Buffer) {Buffer=&output;}
    ~NumericReport() {Buffer=Previous;}
    NumericReport(const NumericReport&)=delete;
    NumericReport& operator=(const NumericReport&)=delete;
    template<class... T>
    static void Write(const char* format,T... values)
    {
        if (!Buffer)
        {
            std::printf(format,values...);
            return;
        }
        const int length=std::snprintf(nullptr,0,format,values...);
        if (length<=0) return;
        const size_t start=Buffer->size();
        Buffer->resize(start+size_t(length)+1);
        std::snprintf(Buffer->data()+start,size_t(length)+1,format,values...);
        Buffer->pop_back();
    }
    static void Line(const char* text) {Write("%s\n",text);}
};
}
