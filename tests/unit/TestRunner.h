// The small runner of the unit tests written with tests/unit/Test.h under REBORN_TEST_MINIMAL: where doctest cannot
// run (Symbian). Portable code only; the program around it gives it a place for its lines.
#pragma once

namespace reborn::test
{

// One line of the report, without its end: "name=value".
using LineSink = void (*)(const char* line, void* context);

struct Summary
{
    int cases = 0;
    int checks = 0;
    int failures = 0;
};

// Runs every registered case in the order they were registered and reports:
//   unit.fail=<file>:<line> <case>: <expression>   for each false check
//   unit.case=<ok|failed> <case>                   for each case
//   unit.cases=<n>, unit.checks=<n>, unit.failures=<n>
Summary runAll(LineSink sink, void* context);

// Names every registered case ("unit.case=listed <case>") and runs none; then unit.cases.
Summary listAll(LineSink sink, void* context);

} // namespace reborn::test
