#include "app/ControlKeys.h"

#include <algorithm>

namespace reborn::app
{

namespace
{
constexpr uint16_t kRightShift = 0x36;
// A key nobody has: let go, it is the one the original swallows after the right Shift.
constexpr uint16_t kNobodys = 0x54;

bool usual(uint8_t function, const data::KeyChord& chord)
{
    const data::FunctionKeys& keys = data::controlFunctions()[function].usual;

    return std::find(keys.begin(), keys.end(), chord) != keys.end();
}

bool usualOfAny(const data::KeyChord& chord)
{
    for (size_t i = 0; i < data::kControlFunctions; ++i)
    {
        if (usual(static_cast<uint8_t>(i), chord))
        {
            return true;
        }
    }

    return false;
}
} // namespace

uint8_t ControlKeys::with() const
{
    uint8_t bits = 0;

    for (size_t i = 0; i < physical_.size(); ++i)
    {
        bits = static_cast<uint8_t>(bits | (physical_[i] ? 1u << (i / 2) : 0u));
    }

    return bits;
}

ControlKeys::Held ControlKeys::whatDoes(uint16_t place, bool& shiftToo) const
{
    data::KeyChord chord{place, with()};
    uint8_t function = controls_.keyFunction(chord);
    const bool shifted = (chord.with & data::kWithShift) != 0;
    bool wasUsual = usualOfAny(chord);

    shiftToo = false;

    if (function == data::kNoFunction && shifted && !wasUsual)
    {
        // Shift with a key that has nothing for it is that key alone, the Shift for the game.
        chord.with = static_cast<uint8_t>(chord.with & ~data::kWithShift);
        function = controls_.keyFunction(chord);
        wasUsual = usualOfAny(chord);
        shiftToo = true;
    }

    if (function != data::kNoFunction)
    {
        return {place, usual(function, chord) ? Does::Pass : Does::Function, function};
    }

    return {place, wasUsual ? Does::Nothing : Does::Pass, data::kNoFunction};
}

uint8_t ControlKeys::functionOf(uint16_t place) const
{
    bool shiftToo = false;

    return whatDoes(place, shiftToo).function;
}

void ControlKeys::give(uint16_t place, bool pressed, bool repeat)
{
    give_(place, pressed, repeat);
}

void ControlKeys::modifiers(uint8_t which, uint8_t on)
{
    for (size_t kind = 0; kind < 3; ++kind)
    {
        const uint8_t bit = static_cast<uint8_t>(1u << kind);
        const bool chosen = (which & bit) != 0;
        const size_t left = kind * 2;
        std::array<bool, 2> wanted{physical_[left], physical_[left + 1]};

        if (chosen && (on & bit) == 0)
        {
            wanted = {};
        }
        else if (chosen && !wanted[0] && !wanted[1])
        {
            wanted[0] = true;
        }

        for (size_t i = 0; i < 2; ++i)
        {
            const size_t at = left + i;

            if (wanted[i] == given_[at])
            {
                continue;
            }

            given_[at] = wanted[i];
            give(kModifiers[at], wanted[i]);

            if (kModifiers[at] == kRightShift && !wanted[i])
            {
                give(kNobodys, false);
            }

            withCtrlGiven_ = withCtrlGiven_ && !(kind == 0 && !wanted[i]);
        }
    }
}

void ControlKeys::settle()
{
    if (withCtrlCount_ == 0)
    {
        modifiers(0, 0);
        return;
    }

    modifiers(data::kWithCtrl | data::kWithAlt, data::kWithCtrl);

    if (!withCtrlGiven_)
    {
        for (size_t i = 0; i < withCtrlCount_; ++i)
        {
            give(data::controlFunctions()[withCtrl_[i]].gives.place, true);
        }

        withCtrlGiven_ = true;
    }
}

void ControlKeys::key(uint16_t place, bool pressed, bool repeat)
{
    const auto modifier = std::find(kModifiers.begin(), kModifiers.end(), place);

    if (modifier != kModifiers.end())
    {
        const size_t at = static_cast<size_t>(modifier - kModifiers.begin());

        physical_[at] = pressed;
        given_[at] = pressed;
        give(place, pressed, repeat);
        withCtrlGiven_ = withCtrlGiven_ && !(at < 2 && !pressed);

        if (withCtrlCount_ != 0)
        {
            settle();
        }

        return;
    }

    const auto held = std::find_if(held_.begin(), held_.begin() + static_cast<std::ptrdiff_t>(heldCount_),
                                   [place](const Held& h) { return h.place == place; });
    const bool known = held != held_.begin() + static_cast<std::ptrdiff_t>(heldCount_);

    if (!pressed)
    {
        const Held was = known ? *held : Held{place};

        if (known)
        {
            *held = held_[--heldCount_];
        }

        if (was.does == Does::Function)
        {
            stop(was.function);
        }
        else if (was.does == Does::Pass)
        {
            // Without the Ctrl made for a trim held: under it the game would take the letting go for a command.
            modifiers(0, 0);
            give(place, false);
            settle();
        }

        return;
    }

    if (known)
    {
        if (held->does == Does::Function)
        {
            again(held->function);
        }
        else if (held->does == Does::Pass)
        {
            modifiers(0, 0);
            give(place, true, true);
            settle();
        }

        return;
    }

    bool shiftToo = false;
    const Held does = whatDoes(place, shiftToo);

    if (heldCount_ < held_.size())
    {
        held_[heldCount_++] = does;
    }

    if (does.does == Does::Function)
    {
        start(does.function, shiftToo);
    }
    else if (does.does == Does::Pass)
    {
        modifiers(0, 0);
        give(place, true, repeat);
        settle();
    }
}

void ControlKeys::start(uint8_t function, bool keepShift)
{
    if (function >= data::kControlFunctions || pressed_[function]++ != 0)
    {
        return;
    }

    const data::ControlFunction& what = data::controlFunctions()[function];

    if (what.gives.place == 0)
    {
        return;
    }

    if (what.held && withCtrlCount_ < withCtrl_.size())
    {
        withCtrl_[withCtrlCount_++] = function;
        withCtrlGiven_ = false;
        settle();

        return;
    }

    const uint8_t which = static_cast<uint8_t>(data::kWithCtrl | data::kWithAlt | (keepShift ? 0 : data::kWithShift));

    modifiers(which, what.gives.with);
    give(what.gives.place, true);

    if (what.gives.with != 0)
    {
        give(what.gives.place, false); // done at once: its Ctrl is not kept from the other keys
    }

    settle();
}

void ControlKeys::stop(uint8_t function)
{
    if (function >= data::kControlFunctions || pressed_[function] == 0 || --pressed_[function] != 0)
    {
        return;
    }

    const data::ControlFunction& what = data::controlFunctions()[function];

    if (what.gives.place == 0)
    {
        return;
    }

    if (what.held)
    {
        const auto end = withCtrl_.begin() + static_cast<std::ptrdiff_t>(withCtrlCount_);
        const auto at = std::find(withCtrl_.begin(), end, function);

        if (at != end)
        {
            give(what.gives.place, false);
            *at = withCtrl_[--withCtrlCount_];
            settle();
        }

        return;
    }

    if (what.gives.with == 0)
    {
        // Let go as it was pressed, without Ctrl and Alt: a letting go under Ctrl is a command's to the game, and
        // what the press began (the trigger, a stick's key, the brakes) would go on.
        modifiers(data::kWithCtrl | data::kWithAlt, 0);
        give(what.gives.place, false);
        settle();
    }
}

void ControlKeys::press(uint8_t function)
{
    start(function, false);
}

void ControlKeys::release(uint8_t function)
{
    stop(function);
}

void ControlKeys::again(uint8_t function)
{
    if (function >= data::kControlFunctions || pressed_[function] == 0)
    {
        return;
    }

    const data::ControlFunction& what = data::controlFunctions()[function];

    if (what.gives.place == 0 || what.gives.with != 0)
    {
        return;
    }

    modifiers(data::kWithCtrl | data::kWithAlt, 0);
    give(what.gives.place, true, true);
    settle();
}

void ControlKeys::clear()
{
    physical_ = {};
    given_ = {};
    heldCount_ = 0;
    pressed_ = {};
    withCtrlCount_ = 0;
    withCtrlGiven_ = false;
}

} // namespace reborn::app
