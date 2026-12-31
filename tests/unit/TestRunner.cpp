// The small runner of tests/unit/Test.h (REBORN_TEST_MINIMAL). No standard library beyond the portable headers: the
// lines are built in fixed buffers, a line too long is cut.
#include "unit/TestRunner.h"
#include "unit/Test.h"

namespace reborn::test
{
namespace
{
// constant-initialised: safe from any static constructor's registration, whatever the order.
Case* g_first = nullptr;
Case* g_last = nullptr;

struct Run
{
    LineSink sink = nullptr;
    void* context = nullptr;
    const Case* current = nullptr;
    int checks = 0;
    int failures = 0;
    bool caseFailed = false;
};

Run* g_run = nullptr;

// A line built piece by piece in a fixed buffer.
class Line
{
public:
    Line& text(const char* text)
    {
        while (text != nullptr && *text != '\0' && length_ + 1 < sizeof(buffer_))
        {
            buffer_[length_++] = *text++;
        }

        buffer_[length_] = '\0';

        return *this;
    }

    Line& number(int value)
    {
        char digits[12];
        int count = 0;
        unsigned magnitude = value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);

        do
        {
            digits[count++] = static_cast<char>('0' + magnitude % 10);
            magnitude /= 10;
        } while (magnitude != 0);

        if (value < 0)
        {
            digits[count++] = '-';
        }

        char text[13];

        for (int i = 0; i < count; ++i)
        {
            text[i] = digits[count - 1 - i];
        }

        text[count] = '\0';

        return this->text(text);
    }

    void send(const Run& run) const
    {
        run.sink(buffer_, run.context);
    }

private:
    char buffer_[512] = {};
    unsigned length_ = 0;
};

// The file's name without its folders: the report names it, the build's paths differ by machine.
const char* fileName(const char* path)
{
    const char* name = path;

    for (const char* at = path; *at != '\0'; ++at)
    {
        if (*at == '/' || *at == '\\')
        {
            name = at + 1;
        }
    }

    return name;
}
} // namespace

Registrar::Registrar(Case& testCase)
{
    testCase.next = nullptr;

    if (g_last == nullptr)
    {
        g_first = &testCase;
    }
    else
    {
        g_last->next = &testCase;
    }

    g_last = &testCase;
}

bool check(bool condition, const char* file, int line, const char* expression)
{
    if (g_run == nullptr)
    {
        return condition;
    }

    ++g_run->checks;

    if (!condition)
    {
        ++g_run->failures;
        g_run->caseFailed = true;
        Line()
            .text("unit.fail=")
            .text(fileName(file))
            .text(":")
            .number(line)
            .text(" ")
            .text(g_run->current != nullptr ? g_run->current->name : "?")
            .text(": ")
            .text(expression)
            .send(*g_run);
    }

    return condition;
}

Summary runAll(LineSink sink, void* context)
{
    Run run;

    run.sink = sink;
    run.context = context;
    g_run = &run;

    Summary summary;

    for (const Case* testCase = g_first; testCase != nullptr; testCase = testCase->next)
    {
        run.current = testCase;
        run.caseFailed = false;
        testCase->run();
        ++summary.cases;
        Line().text("unit.case=").text(run.caseFailed ? "failed " : "ok ").text(testCase->name).send(run);
    }

    summary.checks = run.checks;
    summary.failures = run.failures;
    Line().text("unit.cases=").number(summary.cases).send(run);
    Line().text("unit.checks=").number(summary.checks).send(run);
    Line().text("unit.failures=").number(summary.failures).send(run);
    g_run = nullptr;

    return summary;
}

Summary listAll(LineSink sink, void* context)
{
    Run run;

    run.sink = sink;
    run.context = context;

    Summary summary;

    for (const Case* testCase = g_first; testCase != nullptr; testCase = testCase->next)
    {
        ++summary.cases;
        Line().text("unit.case=listed ").text(testCase->name).send(run);
    }

    Line().text("unit.cases=").number(summary.cases).send(run);

    return summary;
}

} // namespace reborn::test
