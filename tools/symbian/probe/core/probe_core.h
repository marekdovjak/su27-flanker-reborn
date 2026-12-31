// The M0 probe's portable part: the checks every compiler of the core must pass, written with only the standard
// headers of the core's allow list (.claude/docs/architecture.md "The language and the rules of the code"). The
// platform part (Symbian, or the host for the reference) runs them and writes the report to a file.

#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_MSC_VER)
#define PROBE_NOINLINE __declspec(noinline)
#else
#define PROBE_NOINLINE __attribute__((noinline))
#endif

namespace probe
{
// "name=value" lines in a fixed buffer: no allocation and no stdio, so it works before anything else is known.
class Report
{
public:
    void text(const char* name, const char* value);
    void i64(const char* name, int64_t value);
    void u64(const char* name, uint64_t value);
    void hex(const char* name, uint64_t value, int digits);
    void flag(const char* name, bool value);

    const char* data() const
    {
        return buffer_;
    }

    size_t size() const
    {
        return used_;
    }

    bool overflowed() const
    {
        return overflow_;
    }

private:
    void begin(const char* name);
    void put(const char* text);
    void putChar(char c);
    void putDecimal(uint64_t value);

    char buffer_[16384] = {};
    size_t used_ = 0;
    bool overflow_ = false;
};

// Every check that cannot fault, appended to the report.
void runCore(Report& report);

// The operations that fault on some machines (division by zero, INT_MIN / -1). The platform part calls them where a
// fault cannot end the probe and reports what happened. Not inlined, so the compiler cannot fold them away.
PROBE_NOINLINE int32_t divide32(int32_t a, int32_t b);
PROBE_NOINLINE int32_t remainder32(int32_t a, int32_t b);
PROBE_NOINLINE int64_t divide64(int64_t a, int64_t b);
PROBE_NOINLINE uint32_t divideUnsigned32(uint32_t a, uint32_t b);
} // namespace probe
