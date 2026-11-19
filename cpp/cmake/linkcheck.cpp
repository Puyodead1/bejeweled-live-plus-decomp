// Links every translated object file into one executable, so unresolved symbols show up at build time.
// With an argument it also runs the static initialisation, which may reach stubs that throw; the exception is
// reported rather than terminating the process.
#include "cs/Lang.h"

#include <cstdio>
#include <typeinfo>

void cs2cpp_StaticInit_sexy();
#ifdef BJ_HAVE_GAME
void cs2cpp_StaticInit_game();
#endif

int main(int argc, char**)
{
    if (argc > 1)
    {
        try
        {
            cs2cpp_StaticInit_sexy();
#ifdef BJ_HAVE_GAME
            cs2cpp_StaticInit_game();
#endif
            std::puts("static init done");
        }
        catch (const cs::Ref<cs::Exception>& e)
        {
            std::printf("static init threw %s: %s\n", typeid(*e.get()).name(), e->Message().ToUtf8().c_str());
            return 1;
        }
    }
    return 0;
}
