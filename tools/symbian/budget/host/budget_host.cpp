// The M0 budget's workload on the PC (MSVC x64): the same steps as on the phones, timed, as the reference for the
// checksums and the scale. Writes name=value lines into the file given as its argument.

#include "../core/budget_core.h"

#include <windows.h>

#include <cstdio>

namespace
{
double Seconds()
{
    static LARGE_INTEGER frequency = {};
    LARGE_INTEGER now;

    if (frequency.QuadPart == 0)
    {
        QueryPerformanceFrequency(&frequency);
    }

    QueryPerformanceCounter(&now);

    return static_cast<double>(now.QuadPart) / static_cast<double>(frequency.QuadPart);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: budget_host <report>\n");
        return 2;
    }

    FILE* file = std::fopen(argv[1], "wb");

    if (file == nullptr)
    {
        std::perror(argv[1]);
        return 1;
    }

    std::fprintf(file, "budget.tag=msvc-x64\n");

    const size_t sizes[] = {64, 256, 1024};

    for (size_t bodies : sizes)
    {
        budget::World world;

        if (!world.create(bodies))
        {
            std::fprintf(file, "cpu.%zu.error=no memory\n", bodies);
            continue;
        }

        // The checksum after 160 steps (10 s of simulated time), the same on every compiler.
        uint32_t checksum = 0;

        for (int i = 0; i < 160; ++i)
        {
            checksum = world.step();
        }

        std::fprintf(file, "cpu.%zu.checksum_160=0x%08X\n", bodies, checksum);

        // Timing: as many steps as fit in 2 s.
        const double start = Seconds();
        int steps = 0;

        do
        {
            world.step();
            ++steps;
        } while (Seconds() - start < 2.0);

        const double us = (Seconds() - start) * 1e6 / steps;

        std::fprintf(file, "cpu.%zu.us_per_step=%.0f\n", bodies, us);
        std::fprintf(file, "cpu.%zu.ns_per_body=%.0f\n", bodies, us * 1000.0 / static_cast<double>(bodies));
        world.destroy();
    }

    std::fprintf(file, "budget.end=ok\n");

    const bool closed = std::fclose(file) == 0;

    return closed ? 0 : 1;
}
