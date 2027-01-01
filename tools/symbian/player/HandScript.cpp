#include "HandScript.h"

#include <new>

namespace reborn::player
{

namespace
{
constexpr uint32_t kTapMs = 80;
constexpr uint32_t kMoveMs = 15; // from a drag's move to the next
constexpr size_t kMostWords = 9;

struct Line
{
    std::array<std::string_view, kMostWords> words{};
    size_t count = 0;

    explicit Line(std::string_view text)
    {
        size_t i = 0;

        while (i < text.size() && count < kMostWords)
        {
            while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r'))
            {
                ++i;
            }

            const size_t from = i;

            while (i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\r')
            {
                ++i;
            }

            if (i > from)
            {
                words[count++] = text.substr(from, i - from);
            }
        }
    }

    // The word's number, decimal or 0x..., or a letter's own code ('u').
    bool number(size_t word, uint32_t& value) const
    {
        const std::string_view text = word < count ? words[word] : std::string_view();

        if (text.size() == 3 && text.front() == '\'' && text.back() == '\'')
        {
            value = static_cast<uint8_t>(text[1]);
            return true;
        }

        const bool hex = text.size() > 2 && text[0] == '0' && text[1] == 'x';

        if (text.empty() || text.size() > 9)
        {
            return false;
        }

        value = 0;

        for (const char c : hex ? text.substr(2) : text)
        {
            const uint32_t digit = c >= '0' && c <= '9'          ? static_cast<uint32_t>(c - '0')
                                   : hex && c >= 'a' && c <= 'f' ? static_cast<uint32_t>(c - 'a' + 10)
                                   : hex && c >= 'A' && c <= 'F' ? static_cast<uint32_t>(c - 'A' + 10)
                                                                 : 99u;

            if (digit == 99)
            {
                return false;
            }

            value = value * (hex ? 16u : 10u) + digit;
        }

        return true;
    }

    bool number(size_t word, int& value) const
    {
        uint32_t read = 0;

        if (!number(word, read))
        {
            return false;
        }

        value = static_cast<int>(read);

        return true;
    }
};
} // namespace

uint32_t HandScript::open(std::string_view text)
{
    *this = HandScript();

    for (uint32_t line = 1; !text.empty(); ++line)
    {
        const size_t end = text.find('\n');
        std::string_view one = text.substr(0, end);

        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        one = one.substr(0, one.find('#'));

        if (!read(one))
        {
            count_ = 0;
            return line;
        }
    }

    return 0;
}

//   menu | flight                                 the times after it count from the menu, or a flight, being there
//   MS tap X Y                                    MS finger N X Y TOX TOY FOR
//   MS key SCAN CODE [MODIFIERS [FOR]]            MS picture NAME
//   MS leave
bool HandScript::read(std::string_view text)
{
    const Line line(text);

    if (line.count == 0)
    {
        return true;
    }

    if (count_ == kMost)
    {
        return false;
    }

    using Kind = Command::Kind;
    Command c;

    if (line.count == 1 && (line.words[0] == "menu" || line.words[0] == "flight"))
    {
        c.kind = line.words[0] == "menu" ? Kind::Menu : Kind::Flight;
        commands_[count_++] = c;

        return true;
    }

    // Something must say what the times count from.
    if (count_ == 0 || line.count < 2 || !line.number(0, c.at))
    {
        return false;
    }

    const std::string_view what = line.words[1];
    bool good = false;

    if (what == "tap")
    {
        good = line.count == 4 && line.number(2, c.x) && line.number(3, c.y);
        c.toX = c.x;
        c.toY = c.y;
        c.during = kTapMs;
    }
    else if (what == "finger")
    {
        good = line.count == 8 && line.number(2, c.finger) && line.number(3, c.x) && line.number(4, c.y) &&
               line.number(5, c.toX) && line.number(6, c.toY) && line.number(7, c.during);
    }
    else if (what == "key")
    {
        c.kind = Kind::Key;
        c.during = kTapMs;
        good = line.count >= 4 && line.count <= 6 && line.number(2, c.scan) && line.number(3, c.code) &&
               (line.count < 5 || line.number(4, c.modifiers)) && (line.count < 6 || line.number(5, c.during));
    }
    else if (what == "picture")
    {
        c.kind = Kind::Picture;
        good = line.count == 3 && line.words[2].size() <= kMostName;
        c.name = line.words[2];
    }
    else if (what == "leave")
    {
        c.kind = Kind::Leave;
        good = line.count == 2;
    }
    else if (what == "away")
    {
        c.kind = Kind::Away;
        good = line.count == 3 && line.number(2, c.during);
    }

    if (good)
    {
        commands_[count_++] = c;
    }

    return good;
}

HandScript::Given HandScript::next(Hands hands, uint32_t ms, Input& input)
{
    using Kind = Command::Kind;
    const auto mark = [](const Command& c) { return c.kind == Kind::Menu || c.kind == Kind::Flight; };

    for (;;)
    {
        if (!started_)
        {
            const bool there = from_ < count_ &&
                               (commands_[from_].kind == Kind::Menu ? hands == Hands::Menu
                                                                    : hands == Hands::Flight || hands == Hands::Watch);

            if (!there)
            {
                return Given::Nothing;
            }

            started_ = true;
            startMs_ = ms;
            ++from_;
        }

        bool waits = false;
        size_t i = from_;

        for (; i < count_ && !mark(commands_[i]); ++i)
        {
            Command& c = commands_[i];
            const uint32_t since = ms - startMs_;

            if (c.done != 0xFF && since >= c.at)
            {
                const Given given = give(c, since, input);

                if (given != Given::Nothing)
                {
                    return given;
                }
            }

            waits = waits || c.done != 0xFF;
        }

        if (waits)
        {
            return Given::Nothing;
        }

        from_ = i;
        started_ = false;
    }
}

HandScript::Given HandScript::give(Command& c, uint32_t since, Input& input)
{
    constexpr uint8_t kAll = 0xFF;

    input = Input{};
    input.finger = c.finger;
    input.scan = c.scan;
    input.modifiers = c.modifiers;

    const uint32_t gone = since - c.at;

    switch (c.kind)
    {
    case Command::Kind::Finger:
    {
        const bool over = gone >= c.during;
        const int part = static_cast<int>(over ? c.during : gone);
        const int whole = c.during == 0 ? 1 : static_cast<int>(c.during);

        input.x = c.done == 0 ? c.x : over ? c.toX : c.x + (c.toX - c.x) * part / whole;
        input.y = c.done == 0 ? c.y : over ? c.toY : c.y + (c.toY - c.y) * part / whole;

        if (c.done == 0)
        {
            input.kind = Input::Kind::FingerDown;
            c.done = 1;
            c.last = since;

            return Given::Event;
        }

        if (over)
        {
            input.kind = Input::Kind::FingerUp;
            c.done = kAll;

            return Given::Event;
        }

        if (since - c.last < kMoveMs || (c.x == c.toX && c.y == c.toY))
        {
            return Given::Nothing;
        }

        input.kind = Input::Kind::FingerMove;
        c.last = since;

        return Given::Event;
    }

    case Command::Kind::Key:
        input.code = c.code;

        if (c.done == 0)
        {
            input.kind = Input::Kind::KeyDown;
            c.done = 1;

            return Given::Event;
        }

        if (c.done == 1)
        {
            input.kind = Input::Kind::KeyCharacter;
            c.done = 2;

            return Given::Event;
        }

        if (gone < c.during)
        {
            return Given::Nothing;
        }

        input.kind = Input::Kind::KeyUp;
        c.done = kAll;

        return Given::Event;

    case Command::Kind::Picture:
        name_ = c.name;
        c.done = kAll;

        return Given::Picture;

    case Command::Kind::Leave:
        input.kind = Input::Kind::Leave;
        c.done = kAll;

        return Given::Event;

    case Command::Kind::Away:
        input.code = c.during;
        c.done = kAll;

        return Given::Away;

    default:
        c.done = kAll;
        return Given::Nothing;
    }
}

unsigned handBytes()
{
    return static_cast<unsigned>(sizeof(HandScript));
}

unsigned makeHand(void* memory, const char* text, unsigned length, unsigned& count)
{
    HandScript* const hand = ::new (memory) HandScript;
    const uint32_t wrong = hand->open({text, length});

    count = static_cast<unsigned>(hand->count());

    return static_cast<unsigned>(wrong);
}

HandGives handNext(void* hand, Hands hands, unsigned ms, Input* input, char (&name)[kHandName])
{
    static_assert(kHandName == HandScript::kMostName + 1);
    HandScript& script = *static_cast<HandScript*>(hand);
    const HandScript::Given given = script.next(hands, ms, *input);

    if (given != HandScript::Given::Picture)
    {
        return given == HandScript::Given::Event  ? HandGives::Event
               : given == HandScript::Given::Away ? HandGives::Away
                                                  : HandGives::Nothing;
    }

    const std::string_view called = script.name();
    size_t length = 0;

    for (; length < called.size() && length < HandScript::kMostName; ++length)
    {
        name[length] = called[length];
    }

    name[length] = 0;

    return HandGives::Picture;
}

} // namespace reborn::player
