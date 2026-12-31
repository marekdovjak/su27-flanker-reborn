// The test macros of the portable libraries' unit tests (core, data, ...): TEST_CASE, CHECK, CHECK_FALSE, REQUIRE,
// INFO, CAPTURE.
// On the desktop they are doctest's; where doctest cannot run (Symbian: compiler A has only a freestanding C++
// library) REBORN_TEST_MINIMAL makes them this project's own small runner (tests/unit/TestRunner.h). A test written
// with these macros uses only the portable libraries' headers (.claude/docs/build.md "The tests").
#pragma once

#if !defined(REBORN_TEST_MINIMAL)

#include <doctest/doctest.h>

#else

namespace reborn::test
{

struct Case
{
    const char* name;
    void (*run)();
    Case* next;
};

// Adds a case to the list the runner runs: one static object per TEST_CASE.
struct Registrar
{
    explicit Registrar(Case& testCase);
};

// Counts a check; a false one is reported with its file, line and text. Returns the condition.
bool check(bool condition, const char* file, int line, const char* expression);

} // namespace reborn::test

#define REBORN_TEST_JOIN2(a, b) a##b
#define REBORN_TEST_JOIN(a, b) REBORN_TEST_JOIN2(a, b)
#define REBORN_TEST_UNIQUE(prefix) REBORN_TEST_JOIN(prefix, __LINE__)

#define REBORN_TEST_CASE(function, testCase, registrar, name)                                                          \
    static void function();                                                                                            \
    static ::reborn::test::Case testCase{name, &function, nullptr};                                                    \
    static const ::reborn::test::Registrar registrar{testCase};                                                        \
    static void function()

#define TEST_CASE(name)                                                                                                \
    REBORN_TEST_CASE(REBORN_TEST_UNIQUE(rebornTestFunction), REBORN_TEST_UNIQUE(rebornTestCase),                       \
                     REBORN_TEST_UNIQUE(rebornTestRegistrar), name)

#define CHECK(...) ::reborn::test::check(static_cast<bool>(__VA_ARGS__), __FILE__, __LINE__, #__VA_ARGS__)
// The context of the checks that follow in doctest's report; not kept here (their arguments not evaluated).
#define INFO(...) static_cast<void>(0)
#define CAPTURE(...) static_cast<void>(0)
#define CHECK_FALSE(...) ::reborn::test::check(!(__VA_ARGS__), __FILE__, __LINE__, "!(" #__VA_ARGS__ ")")
// Ends the test case when false (doctest's REQUIRE ends it by an exception; here by return).
#define REQUIRE(...)                                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!::reborn::test::check(static_cast<bool>(__VA_ARGS__), __FILE__, __LINE__, #__VA_ARGS__))                  \
        {                                                                                                              \
            return;                                                                                                    \
        }                                                                                                              \
    } while (false)

#endif

namespace reborn::test
{

// An object of a case on the heap, deleted at the case's end: for what is larger than a Symbian thread's stack allows
// beside the case (build.md "Traps"). <memory>'s std::make_unique is not in compiler A's library.
template <class T>
class Owned
{
public:
    Owned() : object_(new T()) {}
    ~Owned()
    {
        delete object_;
    }

    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;

    T& operator*() const
    {
        return *object_;
    }

    T* operator->() const
    {
        return object_;
    }

private:
    T* object_;
};

} // namespace reborn::test
