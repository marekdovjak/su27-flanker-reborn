#include "data/ProgramSettings.h"

#include <array>
#include <initializer_list>

namespace reborn::data
{

namespace
{

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && isSpace(text.front()))
    {
        text.remove_prefix(1);
    }

    while (!text.empty() && isSpace(text.back()))
    {
        text.remove_suffix(1);
    }

    return text;
}

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// The joystick's four axes as the settings name them, in ProgramSettings::joystickInvert's order.
constexpr std::array<std::string_view, 4> kJoystickAxisWords{"x", "y", "throttle", "rudder"};

bool sameWord(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (lower(a[i]) != lower(b[i]))
        {
            return false;
        }
    }

    return true;
}

bool parseNumber(std::string_view text, uint32_t& value)
{
    if (text.empty() || text.size() > 9)
    {
        return false;
    }

    value = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        value = value * 10 + static_cast<uint32_t>(c - '0');
    }

    return true;
}

bool parseOnOff(std::string_view text, bool& value)
{
    if (sameWord(text, "on") || sameWord(text, "yes") || sameWord(text, "true") || text == "1")
    {
        value = true;
        return true;
    }

    if (sameWord(text, "off") || sameWord(text, "no") || sameWord(text, "false") || text == "0")
    {
        value = false;
        return true;
    }

    return false;
}

// The line `game = <folder>`: its value whole to the line's end (a folder's name may hold a '#').
bool gameLineOf(std::string_view line, std::string_view& folder)
{
    const size_t equals = line.find('=');

    if (equals == std::string_view::npos || !sameWord(trimmed(line.substr(0, equals)), "game"))
    {
        return false;
    }

    folder = trimmed(line.substr(equals + 1));

    return true;
}

struct Text
{
    std::span<char> out;
    size_t length = 0;
    bool ok = true;

    void add(std::string_view text)
    {
        if (!ok || text.size() > out.size() - length)
        {
            ok = false;
            return;
        }

        for (const char c : text)
        {
            out[length++] = c;
        }
    }

    void add(uint32_t value)
    {
        std::array<char, 10> digits{};
        size_t count = 0;

        do
        {
            digits[count++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);

        while (count > 0)
        {
            const char c = digits[--count];

            add(std::string_view(&c, 1));
        }
    }
};

} // namespace

std::string_view ProgramSettings::gameFolder() const
{
    const std::string_view whole(game.data(), game.size());

    return whole.substr(0, whole.find('\0'));
}

std::string_view ProgramSettings::callsignName() const
{
    const std::string_view whole(callsign.data(), callsign.size());

    return whole.substr(0, whole.find('\0'));
}

bool ProgramSettings::setCallsign(std::string_view name)
{
    if (!isCallsign(name))
    {
        return false;
    }

    callsign = {};

    for (size_t i = 0; i < name.size() && i + 1 < callsign.size(); ++i) // no longer than that: isCallsign
    {
        callsign[i] = name[i];
    }

    return true;
}

bool ProgramSettings::setGameFolder(std::string_view folder)
{
    if (folder.size() >= game.size())
    {
        return false;
    }

    game = {};

    for (size_t i = 0; i < folder.size(); ++i)
    {
        game[i] = folder[i];
    }

    return true;
}

std::string_view rendererSettingName(RendererSetting renderer)
{
    return renderer == RendererSetting::Modern    ? "modern"
           : renderer == RendererSetting::Classic ? "classic"
                                                  : "classic-smooth";
}

std::string_view smoothSettingName(SmoothSetting smooth)
{
    switch (smooth)
    {
    case SmoothSetting::Off:
        return "off";
    case SmoothSetting::Interpolate:
        return "interpolate";
    case SmoothSetting::Predict:
        return "predict";
    }

    return "off";
}

std::string_view swapSettingName(SwapSetting swap)
{
    switch (swap)
    {
    case SwapSetting::Off:
        return "off";
    case SwapSetting::Vsync:
        return "vsync";
    case SwapSetting::Adaptive:
        return "adaptive";
    }

    return "adaptive";
}

std::string_view lookSettingName(LookSetting look)
{
    return look == LookSetting::Flat ? "flat" : "smooth";
}

std::string_view invertSettingName(InvertSetting invert)
{
    switch (invert)
    {
    case InvertSetting::None:
        return "none";
    case InvertSetting::Across:
        return "across";
    case InvertSetting::Up:
        return "up";
    case InvertSetting::Both:
        return "both";
    }

    return "none";
}

bool invertSettingOf(std::string_view name, InvertSetting& invert)
{
    for (const InvertSetting value :
         {InvertSetting::None, InvertSetting::Across, InvertSetting::Up, InvertSetting::Both})
    {
        if (sameWord(name, invertSettingName(value)))
        {
            invert = value;
            return true;
        }
    }

    return false;
}

bool lookSettingOf(std::string_view name, LookSetting& look)
{
    for (const LookSetting value : {LookSetting::Smooth, LookSetting::Flat})
    {
        if (sameWord(name, lookSettingName(value)))
        {
            look = value;
            return true;
        }
    }

    return false;
}

bool rendererSettingOf(std::string_view name, RendererSetting& renderer)
{
    for (const RendererSetting value :
         {RendererSetting::Modern, RendererSetting::Classic, RendererSetting::ClassicSmooth})
    {
        if (sameWord(name, rendererSettingName(value)))
        {
            renderer = value;
            return true;
        }
    }

    return false;
}

bool smoothSettingOf(std::string_view name, SmoothSetting& smooth)
{
    for (const SmoothSetting value : {SmoothSetting::Off, SmoothSetting::Interpolate, SmoothSetting::Predict})
    {
        if (sameWord(name, smoothSettingName(value)))
        {
            smooth = value;
            return true;
        }
    }

    return false;
}

bool swapSettingOf(std::string_view name, SwapSetting& swap)
{
    for (const SwapSetting value : {SwapSetting::Off, SwapSetting::Vsync, SwapSetting::Adaptive})
    {
        if (sameWord(name, swapSettingName(value)))
        {
            swap = value;
            return true;
        }
    }

    return false;
}

std::string_view soundSettingName(SoundSetting sound)
{
    switch (sound)
    {
    case SoundSetting::Off:
        return "off";
    case SoundSetting::Original:
        return "original";
    case SoundSetting::Modern:
        return "modern";
    }

    return "modern";
}

std::string_view soundInterpolationName(SoundInterpolation interpolation)
{
    switch (interpolation)
    {
    case SoundInterpolation::Nearest:
        return "nearest";
    case SoundInterpolation::Linear:
        return "linear";
    case SoundInterpolation::Cubic:
        return "cubic";
    }

    return "cubic";
}

bool soundSettingOf(std::string_view name, SoundSetting& sound)
{
    for (const SoundSetting value : {SoundSetting::Off, SoundSetting::Original, SoundSetting::Modern})
    {
        if (sameWord(name, soundSettingName(value)))
        {
            sound = value;
            return true;
        }
    }

    return false;
}

std::string_view joystickSettingName(JoystickSetting joystick)
{
    switch (joystick)
    {
    case JoystickSetting::Off:
        return "off";
    case JoystickSetting::Game:
        return "game";
    case JoystickSetting::On:
        return "on";
    }

    return "on";
}

std::string_view gamepadSettingName(GamepadSetting gamepad)
{
    return gamepad == GamepadSetting::Joystick ? "joystick" : "on";
}

bool gamepadSettingOf(std::string_view name, GamepadSetting& gamepad)
{
    for (const GamepadSetting value : {GamepadSetting::On, GamepadSetting::Joystick})
    {
        if (sameWord(name, gamepadSettingName(value)))
        {
            gamepad = value;
            return true;
        }
    }

    return false;
}

std::string_view touchSettingName(TouchSetting touch)
{
    return touch == TouchSetting::On ? "on" : touch == TouchSetting::Off ? "off" : "auto";
}

bool touchSettingOf(std::string_view name, TouchSetting& touch)
{
    for (const TouchSetting value : {TouchSetting::Auto, TouchSetting::On, TouchSetting::Off})
    {
        if (sameWord(name, touchSettingName(value)))
        {
            touch = value;
            return true;
        }
    }

    return false;
}

std::string_view classicSizeSettingName(ClassicSizeSetting size)
{
    return size == ClassicSizeSetting::Whole ? "whole" : "height";
}

bool classicSizeSettingOf(std::string_view name, ClassicSizeSetting& size)
{
    for (const ClassicSizeSetting value : {ClassicSizeSetting::Height, ClassicSizeSetting::Whole})
    {
        if (sameWord(name, classicSizeSettingName(value)))
        {
            size = value;
            return true;
        }
    }

    return false;
}

std::string_view mirrorsSettingName(MirrorsSetting mirrors)
{
    switch (mirrors)
    {
    case MirrorsSetting::Off:
        return "off";
    case MirrorsSetting::Game:
        return "game";
    case MirrorsSetting::On:
        return "on";
    }

    return "game";
}

bool mirrorsSettingOf(std::string_view name, MirrorsSetting& mirrors)
{
    for (const MirrorsSetting value : {MirrorsSetting::Off, MirrorsSetting::Game, MirrorsSetting::On})
    {
        if (sameWord(name, mirrorsSettingName(value)))
        {
            mirrors = value;
            return true;
        }
    }

    return false;
}

std::string_view sideMarksSettingName(SideMarksSetting marks)
{
    return marks == SideMarksSetting::Colours ? "colours" : "flags";
}

bool sideMarksSettingOf(std::string_view name, SideMarksSetting& marks)
{
    for (const SideMarksSetting value : {SideMarksSetting::Flags, SideMarksSetting::Colours})
    {
        if (sameWord(name, sideMarksSettingName(value)))
        {
            marks = value;
            return true;
        }
    }

    return false;
}

std::string_view hillReliefSettingName(HillReliefSetting relief)
{
    switch (relief)
    {
    case HillReliefSetting::Off:
        return "off";
    case HillReliefSetting::Smooth:
        return "smooth";
    case HillReliefSetting::Fine:
        return "fine";
    case HillReliefSetting::Strong:
        return "strong";
    }

    return "off";
}

bool hillReliefSettingOf(std::string_view name, HillReliefSetting& relief)
{
    for (const HillReliefSetting value :
         {HillReliefSetting::Off, HillReliefSetting::Smooth, HillReliefSetting::Fine, HillReliefSetting::Strong})
    {
        if (sameWord(name, hillReliefSettingName(value)))
        {
            relief = value;
            return true;
        }
    }

    return false;
}

std::string_view seaSettingName(SeaSetting sea)
{
    switch (sea)
    {
    case SeaSetting::Off:
        return "off";
    case SeaSetting::Soft:
        return "soft";
    case SeaSetting::Waves:
        return "waves";
    case SeaSetting::Strong:
        return "strong";
    }

    return "off";
}

bool seaSettingOf(std::string_view name, SeaSetting& sea)
{
    for (const SeaSetting value : {SeaSetting::Off, SeaSetting::Soft, SeaSetting::Waves, SeaSetting::Strong})
    {
        if (sameWord(name, seaSettingName(value)))
        {
            sea = value;
            return true;
        }
    }

    return false;
}

std::string_view smokeSettingName(SmokeSetting smoke)
{
    switch (smoke)
    {
    case SmokeSetting::Off:
        return "off";
    case SmokeSetting::Soft:
        return "soft";
    case SmokeSetting::Strong:
        return "strong";
    }

    return "off";
}

bool smokeSettingOf(std::string_view name, SmokeSetting& smoke)
{
    for (const SmokeSetting value : {SmokeSetting::Off, SmokeSetting::Soft, SmokeSetting::Strong})
    {
        if (sameWord(name, smokeSettingName(value)))
        {
            smoke = value;
            return true;
        }
    }

    return false;
}

std::string_view groundShadowsSettingName(GroundShadowsSetting shadows)
{
    switch (shadows)
    {
    case GroundShadowsSetting::Off:
        return "off";
    case GroundShadowsSetting::Soft:
        return "soft";
    case GroundShadowsSetting::Strong:
        return "strong";
    }

    return "off";
}

bool groundShadowsSettingOf(std::string_view name, GroundShadowsSetting& shadows)
{
    for (const GroundShadowsSetting value :
         {GroundShadowsSetting::Off, GroundShadowsSetting::Soft, GroundShadowsSetting::Strong})
    {
        if (sameWord(name, groundShadowsSettingName(value)))
        {
            shadows = value;
            return true;
        }
    }

    return false;
}

bool joystickSettingOf(std::string_view name, JoystickSetting& joystick)
{
    for (const JoystickSetting value : {JoystickSetting::Off, JoystickSetting::Game, JoystickSetting::On})
    {
        if (sameWord(name, joystickSettingName(value)))
        {
            joystick = value;
            return true;
        }
    }

    return false;
}

bool soundInterpolationOf(std::string_view name, SoundInterpolation& interpolation)
{
    for (const SoundInterpolation value :
         {SoundInterpolation::Nearest, SoundInterpolation::Linear, SoundInterpolation::Cubic})
    {
        if (sameWord(name, soundInterpolationName(value)))
        {
            interpolation = value;
            return true;
        }
    }

    return false;
}

namespace
{

} // namespace

ProgramSettings weakerDeviceSettings()
{
    // The ground's reach and the detail stay: there they cost nearly nothing.
    ProgramSettings settings;

    settings.objectDistance = 2;
    settings.antialiasing = 0;

    return settings;
}

size_t readProgramSettings(std::string_view text, ProgramSettings& settings, std::span<ProgramSettingsProblem> problems)
{
    size_t count = 0;

    const auto problem = [&](uint32_t line, std::string_view reason)
    {
        if (count < problems.size())
        {
            problems[count] = {line, reason};
        }

        ++count;
    };

    uint32_t lineNumber = 0;

    while (!text.empty())
    {
        ++lineNumber;

        const size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);

        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);

        std::string_view folder;

        if (gameLineOf(line, folder))
        {
            if (folder.empty() || !settings.setGameFolder(folder))
            {
                problem(lineNumber, "game takes the folder of Su-27 Flanker SCE 1.5");
            }

            continue;
        }

        const size_t comment = line.find('#');

        if (comment != std::string_view::npos)
        {
            line = line.substr(0, comment);
        }

        line = trimmed(line);

        if (line.empty())
        {
            continue;
        }

        const size_t equals = line.find('=');

        if (equals == std::string_view::npos)
        {
            problem(lineNumber, "not a setting: name = value");
            continue;
        }

        const std::string_view name = trimmed(line.substr(0, equals));
        const std::string_view value = trimmed(line.substr(equals + 1));
        uint32_t number = 0;
        bool ok = true;

        if (sameWord(name, "settings-version"))
        {
            if (!parseNumber(value, number) || number < 1)
            {
                problem(lineNumber, "settings-version takes a number");
            }
        }
        else if (sameWord(name, "renderer"))
        {
            ok = rendererSettingOf(value, settings.renderer);

            if (!ok)
            {
                problem(lineNumber, "renderer takes modern, classic or classic-smooth");
            }
        }
        else if (sameWord(name, "fullscreen"))
        {
            ok = parseOnOff(value, settings.fullscreen);

            if (!ok)
            {
                problem(lineNumber, "fullscreen takes on or off");
            }
        }
        else if (sameWord(name, "night-lights"))
        {
            ok = parseOnOff(value, settings.nightLights);

            if (!ok)
            {
                problem(lineNumber, "night-lights takes on or off");
            }
        }
        else if (sameWord(name, "detail-fade"))
        {
            ok = parseOnOff(value, settings.detailFade);

            if (!ok)
            {
                problem(lineNumber, "detail-fade takes on or off");
            }
        }
        else if (sameWord(name, "hill-relief"))
        {
            if (!hillReliefSettingOf(value, settings.hillRelief))
            {
                problem(lineNumber, "hill-relief takes off, smooth, fine or strong");
            }
        }
        else if (sameWord(name, "sea"))
        {
            if (!seaSettingOf(value, settings.sea))
            {
                problem(lineNumber, "sea takes off, soft, waves or strong");
            }
        }
        else if (sameWord(name, "ground-shadows"))
        {
            if (!groundShadowsSettingOf(value, settings.groundShadows))
            {
                problem(lineNumber, "ground-shadows takes off, soft or strong");
            }
        }
        else if (sameWord(name, "smoke"))
        {
            if (!smokeSettingOf(value, settings.smoke))
            {
                problem(lineNumber, "smoke takes off, soft or strong");
            }
        }
        else if (sameWord(name, "render-scale"))
        {
            if (parseNumber(value, number) && number >= ProgramSettings::kLeastRenderScale && number <= 100)
            {
                settings.renderScale = number;
            }
            else
            {
                problem(lineNumber, "render-scale takes 25 to 100");
            }
        }
        else if (sameWord(name, "antialiasing"))
        {
            ok = parseNumber(value, number) &&
                 (number == 0 || number == 2 || number == 4 || number == 8 || number == 16);

            if (ok)
            {
                settings.antialiasing = number;
            }
            else
            {
                problem(lineNumber, "antialiasing takes 0, 2, 4, 8 or 16 samples");
            }
        }
        else if (sameWord(name, "swap"))
        {
            ok = swapSettingOf(value, settings.swap);

            if (!ok)
            {
                problem(lineNumber, "swap takes vsync, adaptive or off");
            }
        }
        else if (sameWord(name, "frame-limit"))
        {
            if (sameWord(value, "off"))
            {
                settings.frameLimit = 0;
            }
            else if (parseNumber(value, number) && number >= ProgramSettings::kMinFrameLimit &&
                     number <= ProgramSettings::kMaxFrameLimit)
            {
                settings.frameLimit = number;
            }
            else
            {
                problem(lineNumber, "frame-limit takes off or 20 to 1000 pictures a second");
            }
        }
        else if (sameWord(name, "ground-distance") || sameWord(name, "object-distance") || sameWord(name, "detail"))
        {
            ok = parseNumber(value, number) && number >= 1 && number <= ProgramSettings::kMaxMultiplier;

            if (ok)
            {
                (sameWord(name, "ground-distance")   ? settings.groundDistance
                 : sameWord(name, "object-distance") ? settings.objectDistance
                                                     : settings.detail) = number;
            }
            else
            {
                problem(lineNumber, "a multiplier from 1 to 64");
            }
        }
        else if (sameWord(name, "object-detail"))
        {
            if (sameWord(value, "game"))
            {
                settings.objectDetail = ProgramSettings::kObjectDetailGame;
            }
            else
            {
                ok = parseNumber(value, number) && number <= 3;

                if (ok)
                {
                    settings.objectDetail = static_cast<int32_t>(number);
                }
                else
                {
                    problem(lineNumber, "object-detail takes 0 to 3 or game");
                }
            }
        }
        else if (sameWord(name, "smooth"))
        {
            ok = smoothSettingOf(value, settings.smooth);

            if (!ok)
            {
                problem(lineNumber, "smooth takes off, interpolate or predict");
            }
        }
        else if (sameWord(name, "look"))
        {
            ok = lookSettingOf(value, settings.look);

            if (!ok)
            {
                problem(lineNumber, "look takes smooth or flat");
            }
        }
        else if (sameWord(name, "field-of-view"))
        {
            if (sameWord(value, "original"))
            {
                settings.fieldOfView = 0;
            }
            else if (parseNumber(value, number) && number >= ProgramSettings::kMinFieldOfView &&
                     number <= ProgramSettings::kMaxFieldOfView)
            {
                settings.fieldOfView = number;
            }
            else
            {
                problem(lineNumber, "field-of-view takes original or 20 to 120 degrees");
            }
        }
        else if (sameWord(name, "sound"))
        {
            if (!soundSettingOf(value, settings.sound))
            {
                problem(lineNumber, "sound takes off, original or modern");
            }
        }
        else if (sameWord(name, "sound-volume"))
        {
            if (parseNumber(value, number) && number <= 100)
            {
                settings.soundVolume = number;
            }
            else
            {
                problem(lineNumber, "sound-volume takes 0 to 100");
            }
        }
        else if (sameWord(name, "sound-latency"))
        {
            if (parseNumber(value, number) && number >= ProgramSettings::kLeastSoundLatency &&
                number <= ProgramSettings::kMostSoundLatency)
            {
                settings.soundLatency = number;
            }
            else
            {
                problem(lineNumber, "sound-latency takes 10 to 500 ms");
            }
        }
        else if (sameWord(name, "sound-interpolation"))
        {
            if (!soundInterpolationOf(value, settings.soundInterpolation))
            {
                problem(lineNumber, "sound-interpolation takes nearest, linear or cubic");
            }
        }
        else if (sameWord(name, "gamepad"))
        {
            if (!gamepadSettingOf(value, settings.gamepad))
            {
                problem(lineNumber, "gamepad takes on or joystick");
            }
        }
        else if (sameWord(name, "touch"))
        {
            if (!touchSettingOf(value, settings.touch))
            {
                problem(lineNumber, "touch takes auto, on or off");
            }
        }
        else if (sameWord(name, "classic-size"))
        {
            if (!classicSizeSettingOf(value, settings.classicSize))
            {
                problem(lineNumber, "classic-size takes height or whole");
            }
        }
        else if (sameWord(name, "side-marks"))
        {
            if (!sideMarksSettingOf(value, settings.sideMarks))
            {
                problem(lineNumber, "side-marks takes flags or colours");
            }
        }
        else if (sameWord(name, "mirrors"))
        {
            if (!mirrorsSettingOf(value, settings.mirrors))
            {
                problem(lineNumber, "mirrors takes off, game or on");
            }
        }
        else if (sameWord(name, "joystick"))
        {
            if (!joystickSettingOf(value, settings.joystick))
            {
                problem(lineNumber, "joystick takes off, game or on");
            }
        }
        else if (sameWord(name, "joystick-axes"))
        {
            // Four words, each an axis's number or none.
            std::array<int8_t, 4> axes{};
            size_t read = 0;
            size_t at = 0;
            bool good = true;

            while (good && at < value.size())
            {
                size_t end = value.find(' ', at);

                end = end == std::string_view::npos ? value.size() : end;

                const std::string_view word = value.substr(at, end - at);

                at = end + 1;

                if (word.empty())
                {
                    continue;
                }

                uint32_t axis = 0;

                if (read == axes.size())
                {
                    good = false;
                }
                else if (sameWord(word, "none"))
                {
                    axes[read++] = ProgramSettings::kNoAxis;
                }
                else if (parseNumber(word, axis) && axis <= static_cast<uint32_t>(ProgramSettings::kMaxAxis))
                {
                    axes[read++] = static_cast<int8_t>(axis);
                }
                else
                {
                    good = false;
                }
            }

            if (good && read == axes.size())
            {
                settings.joystickAxes = axes;
            }
            else
            {
                problem(lineNumber, "joystick-axes takes four axes' numbers 0 to 7 or none: x, y, throttle, rudder");
            }
        }
        else if (sameWord(name, "record"))
        {
            if (!parseOnOff(value, settings.record))
            {
                problem(lineNumber, "record takes on or off");
            }
        }
        else if (sameWord(name, "sharing"))
        {
            if (!parseOnOff(value, settings.sharing))
            {
                problem(lineNumber, "sharing takes on or off");
            }
        }
        else if (sameWord(name, "corrections"))
        {
            if (!parseOnOff(value, settings.corrections))
            {
                problem(lineNumber, "corrections takes on or off");
            }
        }
        else if (sameWord(name, "callsign"))
        {
            if (!settings.setCallsign(value))
            {
                problem(lineNumber, "callsign takes 1 to 10 plain letters, digits or signs");
            }
        }
        else if (sameWord(name, "joystick-invert"))
        {
            // none, or any of the four axes' words, each once.
            std::array<bool, 4> invert{};
            size_t at = 0;
            size_t words = 0;
            bool good = true;
            bool none = false;

            while (good && at < value.size())
            {
                size_t end = value.find(' ', at);

                end = end == std::string_view::npos ? value.size() : end;

                const std::string_view word = value.substr(at, end - at);

                at = end + 1;

                if (word.empty())
                {
                    continue;
                }

                ++words;

                bool known = false;

                for (size_t i = 0; i < kJoystickAxisWords.size(); ++i)
                {
                    if (sameWord(word, kJoystickAxisWords[i]))
                    {
                        known = !invert[i];
                        invert[i] = true;
                    }
                }

                if (sameWord(word, "none"))
                {
                    known = true;
                    none = true;
                }

                good = known;
            }

            if (good && words != 0 && (!none || words == 1))
            {
                settings.joystickInvert = invert;
            }
            else
            {
                problem(lineNumber, "joystick-invert takes none or any of x, y, throttle, rudder");
            }
        }
        else if (sameWord(name, "editor-map"))
        {
            ok = sameWord(value, "perspective") || sameWord(value, "flat");

            if (ok)
            {
                settings.mapPerspective = sameWord(value, "perspective");
            }
            else
            {
                problem(lineNumber, "editor-map takes perspective or flat");
            }
        }
        else if (sameWord(name, "menu-background"))
        {
            ok = sameWord(value, "live") || sameWord(value, "calm");

            if (ok)
            {
                settings.menuLive = sameWord(value, "live");
            }
            else
            {
                problem(lineNumber, "menu-background takes live or calm");
            }
        }
        else if (sameWord(name, "outside-mouse") || sameWord(name, "outside-mouse-classic"))
        {
            ok = parseOnOff(value,
                            sameWord(name, "outside-mouse") ? settings.outsideMouse : settings.outsideMouseClassic);

            if (!ok)
            {
                problem(lineNumber, "outside-mouse and outside-mouse-classic take on or off");
            }
        }
        else if (sameWord(name, "outside-invert"))
        {
            ok = invertSettingOf(value, settings.outsideInvert);

            if (!ok)
            {
                problem(lineNumber, "outside-invert takes none, across, up or both");
            }
        }
        else if (sameWord(name, "outside-turn") || sameWord(name, "outside-wheel") ||
                 sameWord(name, "outside-nearest") || sameWord(name, "outside-farthest") ||
                 sameWord(name, "outside-ease"))
        {
            struct Range
            {
                std::string_view name;
                uint32_t least;
                uint32_t most;
                uint32_t* value;
                std::string_view reason;
            };

            const Range ranges[] = {
                {"outside-turn", ProgramSettings::kMinTurn, ProgramSettings::kMaxTurn, &settings.outsideTurn,
                 "outside-turn takes 10 to 1440 degrees"},
                {"outside-wheel", 1, ProgramSettings::kMaxWheel, &settings.outsideWheel,
                 "outside-wheel takes 1 to 100 percent"},
                {"outside-nearest", 1, ProgramSettings::kMaxNearest, &settings.outsideNearest,
                 "outside-nearest takes 1 to 100 percent"},
                {"outside-farthest", ProgramSettings::kMinFarthest, ProgramSettings::kMaxFarthest,
                 &settings.outsideFarthest, "outside-farthest takes 100 to 10000 percent"},
                {"outside-ease", 0, ProgramSettings::kMaxEase, &settings.outsideEase,
                 "outside-ease takes 0 to 1000 ms"},
            };

            for (const Range& range : ranges)
            {
                if (sameWord(name, range.name))
                {
                    ok = parseNumber(value, number) && number >= range.least && number <= range.most;

                    if (ok)
                    {
                        *range.value = number;
                    }
                    else
                    {
                        problem(lineNumber, range.reason);
                    }
                }
            }
        }
        else
        {
            problem(lineNumber, "an unknown setting");
        }
    }

    return count;
}

namespace
{

constexpr std::string_view kDefaultsNote = "# A setting in a comment (# name = value) is at its default, which a later "
                                           "version may change: remove the #\n# and set a value to keep one of your "
                                           "own.\n";

// The settings in the file's order, each with the comment before it.
struct SettingLine
{
    std::string_view name;
    std::string_view comment;
};

constexpr std::array<SettingLine, 46> kSettingLines = {{
    {"renderer", "# The picture at the start: modern, classic (classic flat, the original's software picture) or\n"
                 "# classic-smooth (the original's OpenGL picture). F12 cycles them.\n"},
    {"fullscreen", "\n# Borderless fullscreen at the start: on or off (Alt+Enter switches it).\n"},
    {"antialiasing", "\n# Antialiasing: the window's samples, 0 (none), 2, 4, 8 or 16 (fewer where the driver has not "
                     "so many).\n"},
    {"swap", "\n# How a picture waits for the display: vsync, adaptive (a late picture shown at once) or off.\n"},
    {"frame-limit", "\n# The most pictures a second: off, or 20 to 1000 (less heat and noise; a display of a variable "
                    "rate: a few\n# under its highest).\n"},
    {"ground-distance", "\n# The modern picture's reach and detail, times the original's (1: the original's), 1 to "
                        "64.\n"},
    {"object-distance", ""},
    {"detail", ""},
    {"object-detail", "\n# The map's objects (houses, trees) a flight from the menu keeps by their detail level, in "
                      "the simulation and\n# every picture alike: 0 (fewest) to 3 (all), or game (the game's "
                      "su27.ini, as the original).\n"},
    {"smooth", "\n# Smooth motion between the simulation's steps in the modern picture: off, interpolate or "
               "predict.\n"},
    {"look", "\n# The modern picture's look: smooth (the original's OpenGL driver's: gradients, shading) or flat "
             "(the\n# original's flat colours and patterns).\n"},
    {"night-lights", "\n# The modern picture's night in the smooth look: on (small round lamps, seen from far, and "
                     "stars) or off (the\n# original's square dots).\n"},
    {"detail-fade", "\n# The modern picture's detail in the smooth look: on (what comes nearer appears softly, over a "
                    "quarter of a\n# second) or off (at once, as the original's).\n"},
    {"hill-relief", "\n# The light on the modern picture's hills in the smooth look: off (each piece of the map by "
                    "itself, with edges\n# between them), smooth (over their borders), fine (gullies and ridges on the "
                    "slopes too) or strong (deeper ones).\n"},
    {"sea", "\n# The modern picture's sea in the smooth look: off (one colour, as the original's), soft (the sky in it "
            "and the\n# sun's glint), waves (small waves too) or strong (patches of wind and a little foam too).\n"},
    {"smoke", "\n# The modern picture's smoke, trails, explosions, flames and clouds in the smooth look: off (as the "
              "original's),\n# soft (billows) or strong (denser ones, and the fires' light in the air).\n"},
    {"ground-shadows",
     "\n# The modern picture's shadows in the smooth look: off (flat at the height of what throws them, "
     "as the\n# original's), soft (they lie on the ground, its slopes too) or strong (the same, "
     "darker).\n"},
    {"render-scale", "\n# The modern picture's world drawn at so many percent of the window's width and height, 25 to "
                     "100 (less:\n# faster on a weak graphics card, less sharp; the cockpit and the HUD stay "
                     "sharp).\n"},
    {"field-of-view", "\n# The modern picture's vertical field of view: original (about 47 degrees; a wider window "
                      "shows more at the\n# sides) or 20 to 120 degrees.\n"},
    {"classic-size",
     "\n# The classic pictures' size: height (the window's whole height, 4:3) or whole (every pixel of the "
     "original's\n# 640 x 480 as many of the window's; bars above and below).\n"},
    {"mirrors", "\n# The cockpit's rear-view mirrors (the original's, seen with the cockpit turned up or to the sides "
                "by the\n# numpad): off, game (when the game's su27.ini says so, as the original) or on.\n"},
    {"side-marks",
     "\n# The sides' markings on the aircraft and the units: flags (the original's) or colours (the own side "
     "blue, the\n# others red).\n"},
    {"sound", "\n# The sound: off, original (the original's: 11 kHz, 8 bits, its mixer) or modern (the same sounds "
              "smooth at the\n# device's rate). Ctrl+S in a flight cycles it: on with the engine, without it, off.\n"},
    {"sound-volume", "\n# The sound's volume in %, 0 to 100.\n"},
    {"sound-latency", "\n# The modern sound's samples made ahead of the device, 10 to 500 ms (less: sooner; too little "
                      "crackles).\n"},
    {"sound-interpolation", "\n# How the modern sound reads between the game's samples: nearest (the original's), "
                            "linear or cubic.\n"},
    {"outside-mouse",
     "\n# The outside view (F2) turned by a drag of the mouse (or a finger) round its object and brought "
     "nearer or\n# farther by the wheel (or two fingers' pinch), beside the numpad's steps; the "
     "middle button: the\n# numpad's view again. On or off in the modern picture and in the classic "
     "ones (the original's\n# style).\n"},
    {"outside-mouse-classic", ""},
    {"outside-turn", "\n# Degrees a drag across the window's height turns, 10 to 1440.\n"},
    {"outside-invert", "\n# A drag's ways turned round: none, across, up or both.\n"},
    {"outside-wheel", "\n# A notch of the wheel: the distance so many percent nearer or farther, 1 to 100.\n"},
    {"outside-nearest", "\n# The mouse's distance from 1 to 100 percent of the numpad's, to 100 to 10000 percent (the "
                        "original's\n# least and most distance stay).\n"},
    {"outside-farthest", ""},
    {"outside-ease",
     "\n# The modern picture's outside view follows the mouse and the numpad by this time constant in ms, 0 (at "
     "once) to 1000.\n"},
    {"joystick",
     "\n# A joystick flies the aircraft: off, game (when the game's su27.ini says so, as the original) or on "
     "(whenever\n# one is connected). Ctrl+C centres it where it is.\n"},
    {"joystick-axes", "\n# The joystick's axes for the stick across and along, the throttle and the rudder: four "
                      "numbers from 0, or none.\n"},
    {"joystick-invert", "\n# The joystick's axes turned round: none, or any of x, y, throttle, rudder (one that moves "
                        "the wrong\n# way on this device).\n"},
    {"gamepad", "\n# A gamepad (Xbox, PlayStation and the like): on (its sticks, triggers and buttons each have their "
                "work in\n# the flight) or joystick (read as the plain joystick it is too).\n"},
    {"touch", "\n# The controls for fingers over the picture: auto (on an iPad, an iPhone and Android), on or "
              "off.\n"},
    {"menu-background",
     "\n# The menu's background: live (your aircraft on its runway at this hour, drawn by the engine) or "
     "calm (the sky\n# and the ground, for a slow computer).\n"},
    {"editor-map", "\n# The mission editor's map: perspective (hills lean outwards, as seen from above) or flat (every "
                   "place\n# straight from above).\n"},
    {"record", "\n# Each mission flown written as a track (*.TRK, as the original records one) into this folder's "
               "tracks:\n# on or off.\n"},
    {"sharing", "\n# Other devices of your home network may ask to give you a mission or a recording while the menu is "
                "open:\n# on or off. You are asked each time, and nothing is kept without your yes. The system may ask "
                "whether\n# the program may use the network.\n"},
    {"corrections", "\n# The bugs of the original's simulation fixed in the missions you fly from the menu: on, or "
                    "off (as\n# the original has them). A recording keeps how it was flown.\n"},
    {"callsign", "\n# Your callsign, up to 10 letters (no diacritics); none: the one of the game's su27.ini.\n"},
    {"game", "\n# The folder of your own Su-27 Flanker SCE 1.5 (with FSIM.LBB and SU27.EXE), whole to the line's end; "
             "asked at\n# the start and kept here.\n"},
}};

// A setting's value as the file writes it.
void addValue(Text& text, const ProgramSettings& settings, std::string_view name)
{
    if (name == "renderer")
    {
        text.add(rendererSettingName(settings.renderer));
    }
    else if (name == "record")
    {
        text.add(settings.record ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "sharing")
    {
        text.add(settings.sharing ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "corrections")
    {
        text.add(settings.corrections ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "callsign")
    {
        text.add(settings.callsignName());
    }
    else if (name == "night-lights")
    {
        text.add(settings.nightLights ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "detail-fade")
    {
        text.add(settings.detailFade ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "hill-relief")
    {
        text.add(hillReliefSettingName(settings.hillRelief));
    }
    else if (name == "sea")
    {
        text.add(seaSettingName(settings.sea));
    }
    else if (name == "ground-shadows")
    {
        text.add(groundShadowsSettingName(settings.groundShadows));
    }
    else if (name == "smoke")
    {
        text.add(smokeSettingName(settings.smoke));
    }
    else if (name == "render-scale")
    {
        text.add(settings.renderScale);
    }
    else if (name == "fullscreen")
    {
        text.add(settings.fullscreen ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "antialiasing")
    {
        text.add(settings.antialiasing);
    }
    else if (name == "swap")
    {
        text.add(swapSettingName(settings.swap));
    }
    else if (name == "frame-limit")
    {
        if (settings.frameLimit == 0)
        {
            text.add("off");
        }
        else
        {
            text.add(settings.frameLimit);
        }
    }
    else if (name == "ground-distance")
    {
        text.add(settings.groundDistance);
    }
    else if (name == "object-distance")
    {
        text.add(settings.objectDistance);
    }
    else if (name == "detail")
    {
        text.add(settings.detail);
    }
    else if (name == "object-detail")
    {
        if (settings.objectDetail == ProgramSettings::kObjectDetailGame)
        {
            text.add("game");
        }
        else
        {
            text.add(static_cast<uint32_t>(settings.objectDetail));
        }
    }
    else if (name == "smooth")
    {
        text.add(smoothSettingName(settings.smooth));
    }
    else if (name == "look")
    {
        text.add(lookSettingName(settings.look));
    }
    else if (name == "sound")
    {
        text.add(soundSettingName(settings.sound));
    }
    else if (name == "sound-volume")
    {
        text.add(settings.soundVolume);
    }
    else if (name == "sound-latency")
    {
        text.add(settings.soundLatency);
    }
    else if (name == "sound-interpolation")
    {
        text.add(soundInterpolationName(settings.soundInterpolation));
    }
    else if (name == "editor-map")
    {
        text.add(settings.mapPerspective ? std::string_view("perspective") : std::string_view("flat"));
    }
    else if (name == "menu-background")
    {
        text.add(settings.menuLive ? std::string_view("live") : std::string_view("calm"));
    }
    else if (name == "outside-mouse" || name == "outside-mouse-classic")
    {
        const bool on = name == "outside-mouse" ? settings.outsideMouse : settings.outsideMouseClassic;

        text.add(on ? std::string_view("on") : std::string_view("off"));
    }
    else if (name == "outside-invert")
    {
        text.add(invertSettingName(settings.outsideInvert));
    }
    else if (name == "outside-turn")
    {
        text.add(settings.outsideTurn);
    }
    else if (name == "outside-wheel")
    {
        text.add(settings.outsideWheel);
    }
    else if (name == "outside-nearest")
    {
        text.add(settings.outsideNearest);
    }
    else if (name == "outside-farthest")
    {
        text.add(settings.outsideFarthest);
    }
    else if (name == "outside-ease")
    {
        text.add(settings.outsideEase);
    }
    else if (name == "gamepad")
    {
        text.add(gamepadSettingName(settings.gamepad));
    }
    else if (name == "touch")
    {
        text.add(touchSettingName(settings.touch));
    }
    else if (name == "classic-size")
    {
        text.add(classicSizeSettingName(settings.classicSize));
    }
    else if (name == "side-marks")
    {
        text.add(sideMarksSettingName(settings.sideMarks));
    }
    else if (name == "mirrors")
    {
        text.add(mirrorsSettingName(settings.mirrors));
    }
    else if (name == "joystick")
    {
        text.add(joystickSettingName(settings.joystick));
    }
    else if (name == "joystick-axes")
    {
        for (size_t i = 0; i < settings.joystickAxes.size(); ++i)
        {
            text.add(i == 0 ? "" : " ");

            if (settings.joystickAxes[i] == ProgramSettings::kNoAxis)
            {
                text.add("none");
            }
            else
            {
                text.add(static_cast<uint32_t>(settings.joystickAxes[i]));
            }
        }
    }
    else if (name == "joystick-invert")
    {
        bool any = false;

        for (size_t i = 0; i < settings.joystickInvert.size(); ++i)
        {
            if (settings.joystickInvert[i])
            {
                text.add(any ? " " : "");
                text.add(kJoystickAxisWords[i]);
                any = true;
            }
        }

        if (!any)
        {
            text.add("none");
        }
    }
    else if (name == "field-of-view")
    {
        if (settings.fieldOfView == 0)
        {
            text.add("original");
        }
        else
        {
            text.add(settings.fieldOfView);
        }
    }
}

// The setting's line without its end, `# name = default` or `name = value`; whether it is the default's. The game's
// folder and the callsign have no default: the comment without a value.
bool addSetting(Text& text, const ProgramSettings& settings, const ProgramSettings& defaults, std::string_view name)
{
    if (name == "game")
    {
        const std::string_view folder = settings.gameFolder();

        text.add(folder.empty() ? "# game =" : "game = ");
        text.add(folder);

        return folder.empty();
    }

    std::array<char, 32> own{};
    std::array<char, 32> fallback{};
    Text mine{own};
    Text theirs{fallback};

    addValue(mine, settings, name);
    addValue(theirs, defaults, name);

    const std::string_view value(own.data(), mine.length);
    const bool isDefault = value == std::string_view(fallback.data(), theirs.length);

    text.add(isDefault ? "# " : "");
    text.add(name);
    text.add(value.empty() ? " =" : " = ");
    text.add(value);

    return isDefault;
}

// A line of the text and the rest after it (its line break: '\n', a '\r' before it kept in the line).
std::string_view nextLine(std::string_view& text)
{
    const size_t newline = text.find('\n');
    const std::string_view line = text.substr(0, newline);

    text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);

    return line;
}

// A line's setting: its name and value, false for a comment, an empty line or a line without '='.
bool settingOf(std::string_view line, std::string_view& name, std::string_view& value)
{
    const size_t comment = line.find('#');

    if (comment != std::string_view::npos)
    {
        line = line.substr(0, comment);
    }

    line = trimmed(line);

    const size_t equals = line.find('=');

    if (equals == std::string_view::npos)
    {
        return false;
    }

    name = trimmed(line.substr(0, equals));
    value = trimmed(line.substr(equals + 1));

    return true;
}

} // namespace

bool isProgramSetting(std::string_view name)
{
    for (const SettingLine& line : kSettingLines)
    {
        if (sameWord(line.name, name))
        {
            return true;
        }
    }

    return false;
}

size_t writeProgramSettings(const ProgramSettings& settings, const ProgramSettings& defaults, std::span<char> out)
{
    Text text{out};

    text.add(
        "# Su-27 Flanker Reborn's settings (the command line goes above them). Lines: name = value; # a comment.\n");
    text.add(kDefaultsNote);
    text.add("settings-version = ");
    text.add(kProgramSettingsVersion);
    text.add("\n\n");

    for (const SettingLine& line : kSettingLines)
    {
        text.add(line.comment);
        addSetting(text, settings, defaults, line.name);
        text.add("\n");
    }

    return text.ok ? text.length : 0;
}

size_t setProgramSettingLine(std::string_view text, const ProgramSettings& settings, const ProgramSettings& defaults,
                             std::string_view name, std::span<char> out)
{
    if (!isProgramSetting(name))
    {
        return 0;
    }

    std::array<char, ProgramSettings::kMaxGameFolder + 16> own{};
    std::array<char, 64> fallback{};
    Text mine{own};
    Text theirs{fallback};
    const bool isDefault = addSetting(mine, settings, defaults, name);

    addSetting(theirs, defaults, defaults, name);

    const std::string_view written(own.data(), mine.length);
    const std::string_view defaultLine(fallback.data(), theirs.length);

    // Whether a line sets the setting, and where a comment after its value begins (the game's folder has none: its
    // value goes to the line's end).
    const auto sets = [&](std::string_view line)
    {
        std::string_view its;
        std::string_view value;

        return sameWord(name, "game") ? gameLineOf(line, value) : settingOf(line, its, value) && sameWord(its, name);
    };

    const auto noteOf = [&](std::string_view line, size_t from)
    {
        size_t at = sameWord(name, "game") ? std::string_view::npos : line.find('#', from);

        if (at == std::string_view::npos)
        {
            return std::string_view();
        }

        while (at > 0 && isSpace(line[at - 1]))
        {
            --at;
        }

        line = line.substr(at);

        return !line.empty() && line.back() == '\r' ? line.substr(0, line.size() - 1) : line;
    };

    // The comment of the default: `# name = default`, its spaces any, a comment after it allowed.
    const auto commentsDefault = [&](std::string_view line)
    {
        line = trimmed(line);

        if (line.empty() || line.front() != '#' || !sets(line.substr(1)))
        {
            return false;
        }

        const auto valueOf = [&](std::string_view of)
        {
            std::string_view its;
            std::string_view value;

            sameWord(name, "game") ? gameLineOf(of, value) : settingOf(of, its, value);

            return value;
        };

        return sameWord(valueOf(line.substr(1)), valueOf(defaultLine.substr(1)));
    };

    constexpr size_t kNone = static_cast<size_t>(-1);
    size_t value = kNone;   // the last line that sets it
    size_t comment = kNone; // the first comment of its default
    size_t count = 0;
    bool returns = false; // the file's lines end with "\r\n"

    for (std::string_view rest = text; !rest.empty(); ++count)
    {
        const std::string_view line = nextLine(rest);

        returns = returns || (!line.empty() && line.back() == '\r');

        if (sets(line))
        {
            value = count;
        }
        else if (comment == kNone && commentsDefault(line))
        {
            comment = count;
        }
    }

    const size_t place = value != kNone ? value : isDefault ? kNone : comment;
    Text result{out};
    size_t number = 0;
    bool broken = true;

    for (std::string_view rest = text; !rest.empty(); ++number)
    {
        broken = rest.find('\n') != std::string_view::npos;

        const std::string_view line = nextLine(rest);

        // Back at the default no line may set it, or an earlier one would come into force.
        if (number == place || (isDefault && sets(line)))
        {
            result.add(written);
            result.add(noteOf(line, sets(line) ? 0 : line.find('#') + 1));
            result.add(!line.empty() && line.back() == '\r' ? "\r" : "");
        }
        else
        {
            result.add(line);
        }

        result.add(broken ? "\n" : "");
    }

    if (place == kNone && !isDefault)
    {
        const std::string_view end = returns ? "\r\n" : "\n";

        result.add(broken ? "" : end);
        result.add(written);
        result.add(end);
    }

    return result.ok ? result.length : 0;
}

void takeProgramSetting(ProgramSettings& settings, const ProgramSettings& from, std::string_view name)
{
    if (!isProgramSetting(name))
    {
        return;
    }

    std::array<char, ProgramSettings::kMaxGameFolder + 16> bytes{};
    Text text{bytes};

    addSetting(text, from, from, name);

    std::string_view line(bytes.data(), text.length);

    if (!line.empty() && line.front() == '#') // the comment of a default
    {
        line.remove_prefix(1);
    }

    readProgramSettings(line, settings, {});
}

size_t setGameFolderLine(std::string_view text, std::string_view folder, std::span<char> out)
{
    ProgramSettings settings;

    return settings.setGameFolder(folder) ? setProgramSettingLine(text, settings, {}, "game", out) : 0;
}

uint32_t programSettingsVersion(std::string_view text)
{
    uint32_t version = 1;

    while (!text.empty())
    {
        std::string_view name;
        std::string_view value;
        uint32_t number = 0;

        if (settingOf(nextLine(text), name, value) && sameWord(name, "settings-version") &&
            parseNumber(value, number) && number >= 1)
        {
            version = number;
        }
    }

    return version;
}

size_t upgradeProgramSettings(std::string_view text, const ProgramSettings& defaults, std::span<char> out,
                              size_t& changed)
{
    changed = 0;

    Text result{out};

    result.add("settings-version = ");
    result.add(kProgramSettingsVersion);
    result.add("\n");
    result.add(kDefaultsNote);

    // Version 1's defaults, a computer's: today's, and the earlier ones (smooth off; the distances 4 and 4, the detail
    // 2).
    const ProgramSettings today;
    ProgramSettings earlier;

    earlier.smooth = SmoothSetting::Off;
    earlier.groundDistance = 4;
    earlier.objectDistance = 4;
    earlier.detail = 2;

    while (!text.empty())
    {
        const bool broken = text.find('\n') != std::string_view::npos;
        const std::string_view line = nextLine(text);
        std::string_view name;
        std::string_view value;
        bool wasDefault = false;

        if (settingOf(line, name, value) && !sameWord(name, "settings-version"))
        {
            for (const ProgramSettings& base : {today, earlier})
            {
                ProgramSettings read = base;
                std::array<ProgramSettingsProblem, 1> problems{};

                if (readProgramSettings(line, read, problems) == 0 && read == base)
                {
                    wasDefault = true;
                }
            }
        }

        if (wasDefault)
        {
            for (const SettingLine& setting : kSettingLines)
            {
                if (sameWord(setting.name, name))
                {
                    result.add("# ");
                    result.add(setting.name);
                    result.add(" = ");
                    addValue(result, defaults, setting.name);
                    ++changed;
                }
            }

            if (!line.empty() && line.back() == '\r')
            {
                result.add("\r");
            }
        }
        else
        {
            result.add(line);
        }

        if (broken)
        {
            result.add("\n");
        }
    }

    return result.ok ? result.length : 0;
}

} // namespace reborn::data
