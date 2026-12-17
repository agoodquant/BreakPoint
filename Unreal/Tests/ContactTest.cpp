#include "ContactChecks.h"

int main(int argc,char**)
{
    const int result=HarbourTest::CheckContacts("Unreal/Content/Match/Player.bin",argc-1);
    if (result==0) std::puts("CONTACT SUITE PASS");
    return result;
}
