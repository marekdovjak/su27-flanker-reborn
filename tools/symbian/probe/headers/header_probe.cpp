// One standard header of the M0 probe's list, selected by -DPROBE_H_<name>: included and used, so that compiling
// shows whether the header works and linking whether its library parts exist. The build loops over headers.txt.

// Inputs and calls the optimiser cannot see through, so that a library function really has to be linked.
volatile int g_input = 3;

#if defined(PROBE_H_cstdint)
#include <cstdint>
static int probeUse()
{
    return static_cast<int>(INT32_MAX & 0x7F);
}
#elif defined(PROBE_H_cstddef)
#include <cstddef>
static int probeUse()
{
    return static_cast<int>(sizeof(std::max_align_t));
}
#elif defined(PROBE_H_cstring)
#include <cstring>
static int probeUse()
{
    char a[8] = {'a', 'b', 'c', static_cast<char>(g_input), 0};
    char b[8];

    void* (*volatile copy)(void*, const void*, std::size_t) = std::memcpy;
    std::size_t (*volatile length)(const char*) = std::strlen;
    copy(b, a, 5);

    return static_cast<int>(length(b));
}
#elif defined(PROBE_H_cmath)
#include <cmath>
static int probeUse()
{
    volatile double x = 2.0;

    return static_cast<int>(std::sqrt(x) * std::sin(x) * 100);
}
#elif defined(PROBE_H_type_traits)
#include <type_traits>
static int probeUse()
{
    return std::is_signed_v<int> ? 1 : 0;
}
#elif defined(PROBE_H_limits)
#include <limits>
static int probeUse()
{
    return std::numeric_limits<short>::max();
}
#elif defined(PROBE_H_bit)
#include <bit>
static int probeUse()
{
    volatile unsigned x = 0xF0;

    return std::popcount(static_cast<unsigned>(x));
}
#elif defined(PROBE_H_new)
#include <new>
static int probeUse()
{
    void* p = ::operator new(sizeof(int) * g_input, std::nothrow);
    int v = p ? 5 : 0;
    ::operator delete(p);

    return v;
}
#elif defined(PROBE_H_utility)
#include <utility>
static int probeUse()
{
    auto p = std::make_pair(1, 2);

    return p.first + p.second;
}
#elif defined(PROBE_H_array)
#include <array>
static int probeUse()
{
    std::array<int, 3> a{1, 2, 3};

    return a[2];
}
#elif defined(PROBE_H_initializer_list)
#include <initializer_list>
static int probeUse()
{
    std::initializer_list<int> l{1, 2};

    return static_cast<int>(l.size());
}
#elif defined(PROBE_H_climits)
#include <climits>
static int probeUse()
{
    return CHAR_BIT;
}
#elif defined(PROBE_H_cfloat)
#include <cfloat>
static int probeUse()
{
    return DBL_MANT_DIG;
}
#elif defined(PROBE_H_cstdarg)
#include <cstdarg>
static int sum(int count, ...)
{
    va_list args;

    va_start(args, count);

    int s = 0;

    for (int i = 0; i < count; ++i)
        s += va_arg(args, int);

    va_end(args);

    return s;
}

static int probeUse()
{
    return sum(3, 1, 2, 3);
}
#elif defined(PROBE_H_cstdio)
#include <cstdio>
static int probeUse()
{
    char text[16];

    return std::snprintf(text, sizeof(text), "%d", 42);
}
#elif defined(PROBE_H_cstdlib)
#include <cstdlib>
static int probeUse()
{
    void* (*volatile allocate)(std::size_t) = std::malloc;
    void (*volatile release)(void*) = std::free;

    void* p = allocate(16 * g_input);

    release(p);

    return p ? 1 : 0;
}
#elif defined(PROBE_H_algorithm)
#include <algorithm>
static int probeUse()
{
    int a[] = {3, 1, 2};

    std::sort(a, a + 3);

    return a[0];
}
#elif defined(PROBE_H_numeric)
#include <numeric>
static int probeUse()
{
    int a[] = {1, 2, 3};

    return std::accumulate(a, a + 3, 0);
}
#elif defined(PROBE_H_iterator)
#include <iterator>
static int probeUse()
{
    int a[] = {1, 2, 3};

    return static_cast<int>(std::distance(std::begin(a), std::end(a)));
}
#elif defined(PROBE_H_tuple)
#include <tuple>
static int probeUse()
{
    auto t = std::make_tuple(1, 2);

    return std::get<1>(t);
}
#elif defined(PROBE_H_compare)
#include <compare>
static int probeUse()
{
    return (1 <=> 2) < 0 ? 1 : 0;
}
#elif defined(PROBE_H_concepts)
#include <concepts>
template <std::integral T>
static T twice(T v)
{
    return v + v;
}

static int probeUse()
{
    return twice(21);
}
#elif defined(PROBE_H_optional)
#include <optional>
static int probeUse()
{
    std::optional<int> o = 4;

    return o.value_or(0);
}
#elif defined(PROBE_H_variant)
#include <variant>
static int probeUse()
{
    std::variant<int, float> v = 3;

    return std::get<int>(v);
}
#elif defined(PROBE_H_span)
#include <span>
static int probeUse()
{
    int a[] = {1, 2, 3};
    std::span<int> s(a);

    return static_cast<int>(s.size());
}
#elif defined(PROBE_H_string_view)
#include <string_view>
static int probeUse()
{
    std::string_view s = "flanker";

    return static_cast<int>(s.find('k'));
}
#elif defined(PROBE_H_bitset)
#include <bitset>
static int probeUse()
{
    std::bitset<8> b(0x0F);

    return static_cast<int>(b.count());
}
#elif defined(PROBE_H_functional)
#include <functional>
static int probeUse()
{
    std::function<int(int)> f = [](int x) { return x * 2; };

    return f(21);
}
#elif defined(PROBE_H_memory)
#include <memory>
static int probeUse()
{
    auto p = std::make_unique<int>(7);
    auto s = std::make_shared<int>(8);

    return *p + *s;
}
#elif defined(PROBE_H_vector)
#include <vector>
static int probeUse()
{
    std::vector<int> v{1, 2, 3};

    v.push_back(4);

    return static_cast<int>(v.size());
}
#elif defined(PROBE_H_string)
#include <string>
static int probeUse()
{
    std::string s = "su";

    s += "-27";

    return static_cast<int>(s.size());
}
#elif defined(PROBE_H_charconv)
#include <charconv>
static int probeUse()
{
    char text[8];
    auto r = std::to_chars(text, text + 8, 1234);

    return static_cast<int>(r.ptr - text);
}
#elif defined(PROBE_H_random)
#include <random>
static int probeUse()
{
    std::mt19937 g(5489u);

    return static_cast<int>(g() & 0xFF);
}
#elif defined(PROBE_H_ranges)
#include <ranges>
static int probeUse()
{
    int a[] = {1, 2, 3, 4};
    int n = 0;

    for (int x : a | std::views::filter([](int v) { return v % 2 == 0; }))
        n += x;

    return n;
}
#elif defined(PROBE_H_source_location)
#include <source_location>
static int probeUse()
{
    return static_cast<int>(std::source_location::current().line());
}
#elif defined(PROBE_H_atomic)
#include <atomic>
static int probeUse()
{
    std::atomic<int> a{1};

    a.fetch_add(2);

    std::atomic<long long> b{1};

    b.fetch_add(2);

    return a.load() + static_cast<int>(b.load());
}
#elif defined(PROBE_H_chrono)
#include <chrono>
static int probeUse()
{
    auto t = std::chrono::steady_clock::now();

    return static_cast<int>(t.time_since_epoch().count() & 1);
}
#elif defined(PROBE_H_mutex)
#include <mutex>
static int probeUse()
{
    std::mutex m;
    std::lock_guard<std::mutex> lock(m);

    return 1;
}
#elif defined(PROBE_H_thread)
#include <thread>
static int probeUse()
{
    int x = 0;
    std::thread t([&x] { x = 5; });

    t.join();

    return x;
}
#else
#error "PROBE_H_<header> not defined"
#endif

#if defined(PROBE_ENTRY_MAIN)
int main()
{
    return probeUse();
}
#else
int E32Main()
{
    return probeUse();
}
#endif
