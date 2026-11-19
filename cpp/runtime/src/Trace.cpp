// Debug aid: with BJ_THROW_TRACE=1 in the environment every C# exception the port throws is printed to stderr with
// its type, message and (on Windows, from the PDBs) the native call stack. Handled exceptions show up too; the last
// trace before a crash is the one that escaped. Native crashes print "[crash]" with the stack.
#include "cs/Lang.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <typeinfo>

#if defined(_WIN32)
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif

namespace cs::detail {

namespace {

bool Enabled()
{
    static const bool enabled = [] {
        const char* e = std::getenv("BJ_THROW_TRACE");
        return e != nullptr && *e != 0 && *e != '0';
    }();
    return enabled;
}

#if defined(_WIN32)
void PrintStack(USHORT skip)
{
    HANDLE process = GetCurrentProcess();
    static const bool symbols = [process] {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        return SymInitialize(process, nullptr, TRUE) != FALSE;
    }();
    void* frames[48];
    USHORT count = CaptureStackBackTrace(skip, 48, frames, nullptr);
    alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 512];
    for (USHORT i = 0; i < count; ++i)
    {
        DWORD64 address = reinterpret_cast<DWORD64>(frames[i]);
        const char* name = "?";
        auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 displacement = 0;
        if (symbols && SymFromAddr(process, address, &displacement, symbol)) name = symbol->Name;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisplacement = 0;
        if (symbols && SymGetLineFromAddr64(process, address, &lineDisplacement, &line))
            std::fprintf(stderr, "    %s  (%s:%lu)\n", name, line.FileName, line.LineNumber);
        else
            std::fprintf(stderr, "    %s\n", name);
        if (std::strcmp(name, "main") == 0) break;
    }
    std::fflush(stderr);
}

LONG WINAPI OnCrash(EXCEPTION_POINTERS* info)
{
    std::fprintf(stderr, "[crash] code 0x%08lx at %p\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
    PrintStack(0);
    return EXCEPTION_CONTINUE_SEARCH;
}

// Also report native crashes (access violations and the like) with a stack when tracing.
const bool crashHandler = [] {
    if (Enabled()) SetUnhandledExceptionFilter(&OnCrash);
    return true;
}();
#endif

}  // namespace

void TraceThrow(const Ref<Exception>& ex)
{
    if (!Enabled()) return;
    std::fprintf(stderr, "[throw] %s: %s\n", typeid(*ex.get()).name(), ex->Message().ToUtf8().c_str());
#if defined(_WIN32)
    PrintStack(2);
#endif
    std::fflush(stderr);
}

}  // namespace cs::detail
