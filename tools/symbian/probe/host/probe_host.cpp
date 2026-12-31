// The M0 probe on the development machine: the same portable checks, compiled with MSVC for x64, give the reference
// the phones' reports are compared with. Usage: probe_host <report file>.

#include "../core/probe_core.h"

#include <cstdint>
#include <cstdio>
#include <windows.h>

namespace
{
// The value, or the structured exception that ended the division (x64 faults on both).
void RunFault(probe::Report& report, const char* name, int64_t (*operation)())
{
    int64_t value = 0;
    DWORD code = 0;

    __try
    {
        value = operation();
    }

    __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER)
    {
    }

    char line[96];

    if (code == 0)
    {
        std::snprintf(line, sizeof(line), "value %lld", static_cast<long long>(value));
    }
    else
    {
        std::snprintf(line, sizeof(line), "exception 0x%08lX", static_cast<unsigned long>(code));
    }

    report.text(name, line);
}

volatile int32_t g_zero = 0;
volatile int32_t g_minusOne = -1;
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "usage: probe_host <report file>\n");
        return 2;
    }

    static probe::Report report;

    report.text("probe.tag", "msvc-x64");
    probe::runCore(report);
    RunFault(report, "fault.div32_by_zero", [] { return int64_t{probe::divide32(7, g_zero)}; });
    RunFault(report, "fault.rem32_by_zero", [] { return int64_t{probe::remainder32(7, g_zero)}; });
    RunFault(report, "fault.div32_min_by_minus_one", [] { return int64_t{probe::divide32(INT32_MIN, g_minusOne)}; });
    RunFault(report, "fault.rem32_min_by_minus_one", [] { return int64_t{probe::remainder32(INT32_MIN, g_minusOne)}; });
    RunFault(report, "fault.div64_by_zero", [] { return probe::divide64(7, g_zero); });
    RunFault(report, "fault.div64_min_by_minus_one", [] { return probe::divide64(INT64_MIN, g_minusOne); });
    RunFault(report, "fault.udiv32_by_zero",
             [] { return int64_t{probe::divideUnsigned32(7u, static_cast<uint32_t>(g_zero))}; });
    report.flag("probe.report_overflowed", report.overflowed());
    report.text("probe.end", "ok");

    std::FILE* file = std::fopen(argv[1], "wb");

    if (file == nullptr)
    {
        std::perror(argv[1]);
        return 1;
    }

    const bool written = std::fwrite(report.data(), 1, report.size(), file) == report.size();

    if (std::fclose(file) != 0 || !written)
    {
        std::perror(argv[1]);
        return 1;
    }

    return 0;
}
