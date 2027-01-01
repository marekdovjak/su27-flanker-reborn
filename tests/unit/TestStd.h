// What the menu's and the elements' tests take of the standard library beyond the portable headers, by names of the
// tests' own: on the desktop the standard's String, Vector, UniquePtr and Function and doctest's Approx, on Symbian
// (REBORN_TEST_MINIMAL: compiler A's library has none of them) small ones with what these tests use. Test code only.
#pragma once

#include "unit/Test.h"

#if !defined(REBORN_TEST_MINIMAL)

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reborn::test
{
using Approx = doctest::Approx;
using String = std::string;
template <typename T>
using Vector = std::vector<T>;
template <typename T>
using UniquePtr = std::unique_ptr<T>;
template <typename Signature>
using Function = std::function<Signature>;
using std::make_unique;
using std::to_string;
} // namespace reborn::test

#else

#include <cstddef>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace reborn::test
{

// Near enough, by doctest's rule: the difference below epsilon times one more than the larger of the two.
struct Approx
{
    explicit Approx(double of) : value(of) {}
    Approx& epsilon(double to)
    {
        epsilon_ = to;
        return *this;
    }

    bool near(double other) const
    {
        const double apart = other < value ? value - other : other - value;
        const double a = other < 0 ? -other : other;
        const double b = value < 0 ? -value : value;

        return apart < epsilon_ * (1.0 + (a < b ? b : a));
    }

    double value;

private:
    double epsilon_ = 1.1920929e-05; // a float's own, a hundred times
};

inline bool operator==(double a, const Approx& b)
{
    return b.near(a);
}

// A row of values that grows.
template <typename T>
class Vector
{
public:
    Vector() = default;

    explicit Vector(size_t size) : Vector(size, T()) {}
    Vector(size_t size, const T& value)
    {
        resize(size, value);
    }

    Vector(std::initializer_list<T> values) : Vector(values.begin(), values.end()) {}
    template <typename From>
        requires requires(From from) { *from; }
    Vector(From from, From to)
    {
        for (; from != to; ++from)
        {
            push_back(static_cast<T>(*from));
        }
    }

    Vector(const Vector& other) : Vector(other.begin(), other.end()) {}
    Vector(Vector&& other) noexcept
    {
        swap(other);
    }

    Vector& operator=(Vector other) noexcept
    {
        swap(other);
        return *this;
    }

    ~Vector()
    {
        delete[] values_;
    }

    void push_back(T value)
    {
        if (size_ == room_)
        {
            reserve(room_ < 8 ? 16 : room_ * 2);
        }

        values_[size_++] = std::move(value);
    }

    template <typename From>
    void emplace_back(const From& from)
    {
        push_back(T(from));
    }

    void resize(size_t size, const T& value = T())
    {
        reserve(size);

        for (size_t i = size_; i < size; ++i)
        {
            values_[i] = value;
        }

        size_ = size;
    }

    void reserve(size_t room)
    {
        if (room <= room_)
        {
            return;
        }

        T* const values = new T[room]();

        for (size_t i = 0; i < size_; ++i)
        {
            values[i] = std::move(values_[i]);
        }

        delete[] values_;
        values_ = values;
        room_ = room;
    }

    void clear()
    {
        size_ = 0;
    }

    size_t size() const
    {
        return size_;
    }

    bool empty() const
    {
        return size_ == 0;
    }

    T* data()
    {
        return values_;
    }

    const T* data() const
    {
        return values_;
    }

    T* begin()
    {
        return values_;
    }

    T* end()
    {
        return values_ + size_;
    }

    const T* begin() const
    {
        return values_;
    }

    const T* end() const
    {
        return values_ + size_;
    }

    T& operator[](size_t at)
    {
        return values_[at];
    }

    const T& operator[](size_t at) const
    {
        return values_[at];
    }

    T& back()
    {
        return values_[size_ - 1];
    }

    bool operator==(const Vector& other) const
    {
        bool same = size_ == other.size_;

        for (size_t i = 0; i < size_ && same; ++i)
        {
            same = values_[i] == other.values_[i];
        }

        return same;
    }

private:
    void swap(Vector& other) noexcept
    {
        std::swap(values_, other.values_);
        std::swap(size_, other.size_);
        std::swap(room_, other.room_);
    }

    T* values_ = nullptr;
    size_t size_ = 0;
    size_t room_ = 0;
};

class String
{
public:
    static constexpr size_t npos = std::string_view::npos;

    String() = default;

    String(const char* text) : String(std::string_view(text)) {}
    explicit String(std::string_view text) : text_(text.begin(), text.end()) {}
    String(const char* text, size_t length) : String(std::string_view(text, length)) {}
    String(size_t length, char letter) : text_(length, letter) {}

    operator std::string_view() const
    {
        return {text_.data(), text_.size()};
    }

    String& operator+=(std::string_view text)
    {
        for (const char letter : text)
        {
            text_.push_back(letter);
        }

        return *this;
    }

    String& operator+=(char letter)
    {
        text_.push_back(letter);
        return *this;
    }

    size_t find(std::string_view text) const
    {
        return std::string_view(*this).find(text);
    }

    size_t size() const
    {
        return text_.size();
    }

    bool empty() const
    {
        return text_.empty();
    }

    void resize(size_t size)
    {
        text_.resize(size);
    }

    char* data()
    {
        return text_.data();
    }

    const char* data() const
    {
        return text_.data();
    }

    const char* begin() const
    {
        return text_.begin();
    }

    const char* end() const
    {
        return text_.end();
    }

    char operator[](size_t at) const
    {
        return text_[at];
    }

private:
    Vector<char> text_;
};

inline bool operator==(const String& a, const String& b)
{
    return std::string_view(a) == std::string_view(b);
}

inline bool operator==(const String& a, const char* b)
{
    return std::string_view(a) == std::string_view(b);
}

inline String operator+(String a, const String& b)
{
    a += std::string_view(b);
    return a;
}

inline String operator+(String a, const char* b)
{
    a += std::string_view(b);
    return a;
}

inline String operator+(String a, char b)
{
    a += b;
    return a;
}

template <typename Number>
String to_string(Number number)
{
    char digits[24];
    size_t at = sizeof digits;
    const bool below = number < Number{};
    unsigned long long rest = static_cast<unsigned long long>(number);

    rest = below ? 0ull - rest : rest;

    do
    {
        digits[--at] = static_cast<char>('0' + rest % 10);
        rest /= 10;
    } while (rest != 0);

    if (below)
    {
        digits[--at] = '-';
    }

    return String(digits + at, sizeof digits - at);
}

template <typename T>
class UniquePtr
{
public:
    UniquePtr() = default;

    explicit UniquePtr(T* object) : object_(object) {}
    UniquePtr(UniquePtr&& other) noexcept : object_(other.object_)
    {
        other.object_ = nullptr;
    }

    UniquePtr& operator=(UniquePtr&& other) noexcept
    {
        std::swap(object_, other.object_);
        return *this;
    }

    ~UniquePtr()
    {
        delete object_;
    }

    T& operator*() const
    {
        return *object_;
    }

    T* operator->() const
    {
        return object_;
    }

    T* get() const
    {
        return object_;
    }

private:
    T* object_ = nullptr;
};

template <typename T, typename... Arguments>
UniquePtr<T> make_unique(Arguments&&... arguments)
{
    return UniquePtr<T>(new T(static_cast<Arguments&&>(arguments)...));
}

template <typename Signature>
class Function;

template <typename Result, typename... Arguments>
class Function<Result(Arguments...)>
{
public:
    template <typename Callable>
        requires(!requires(Callable callable) { callable.isFunction; })
    Function(Callable callable) : held_(new Held<Callable>(static_cast<Callable&&>(callable)))
    {
    }

    Function(Function&& other) noexcept : held_(other.held_)
    {
        other.held_ = nullptr;
    }

    Function(const Function&) = delete;
    Function& operator=(const Function&) = delete;

    Function& operator=(Function&& other) noexcept
    {
        std::swap(held_, other.held_);
        return *this;
    }

    ~Function()
    {
        delete held_;
    }

    Result operator()(Arguments... arguments) const
    {
        return held_->call(static_cast<Arguments&&>(arguments)...);
    }

    static constexpr bool isFunction = true;

private:
    struct Base
    {
        virtual ~Base() = default;
        virtual Result call(Arguments... arguments) = 0;
    };

    template <typename Callable>
    struct Held final : Base
    {
        explicit Held(Callable&& callable) : callable_(static_cast<Callable&&>(callable)) {}
        Result call(Arguments... arguments) override
        {
            return callable_(static_cast<Arguments&&>(arguments)...);
        }

        Callable callable_;
    };

    Base* held_ = nullptr;
};

} // namespace reborn::test

#endif
