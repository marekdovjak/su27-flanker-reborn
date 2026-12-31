// Added to every program of this project on Windows (cmake/RebornLibraries.cmake, reborn_compile_options): in a Debug
// build the C runtime's asserts and errors (an index out of range of std::array, a bad iterator) and abort() are
// written to stderr and end the program, never a dialog that waits for a click (.claude/docs/build.md "Traps").
#if defined(_WIN32) && defined(_DEBUG)

#include <crtdbg.h>
#include <stdlib.h>
#include <windows.h>

namespace
{
int quietReports()
{
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

    return 0;
}

// Before main: a static's initialiser of this object file, which the linker always keeps (a source of the program,
// not of a library).
const int g_quietReports = quietReports();
} // namespace

#endif
