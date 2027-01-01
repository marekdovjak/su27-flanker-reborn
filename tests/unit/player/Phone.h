// The phone for the player's portable part on the desktop: its memory and files, its clock and screen, the fingers and
// keys of a script (PlayerFlightGameTests.cpp, PlayerMenuGameTests.cpp). Test code only.
#pragma once

#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "LiveScene.h"
#include "PlayerBridge.h"
#include "TouchLayer.h"

#include "scene/TouchControls.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reborn::test
{
using player::Input;

#if defined(REBORN_GAME_DIR_STRING)
inline const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
inline const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

inline bool gameThere()
{
    if (kGameDir != nullptr && std::filesystem::is_directory(kGameDir))
    {
        return true;
    }

    MESSAGE("no game folder (REBORN_GAME_DIR): the flight not run");

    return false;
}

inline std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

// Its clock goes on by what is waited and by 20 ms a picture, the script's events come when it is their time. What it
// writes stays in `written`; files of the player's own folder ("user\\") are read and listed from there.
struct Phone
{
    uint32_t now = 1000;
    std::vector<std::pair<uint32_t, Input>> script; // by the ms since the start
    size_t given = 0;
    std::vector<std::unique_ptr<uint8_t[]>> blocks;
    std::map<std::string, std::vector<uint8_t>> written;
    std::vector<std::string> read;                 // the files' paths in their order
    std::vector<std::unique_ptr<uint8_t[]>> stays; // the menu's memory
    size_t pages = 0;
    uint32_t stopAt = 0;                              // the program ends then; 0: never
    std::vector<std::pair<uint32_t, uint32_t>> aways; // another program in front, from and to by the ms since the start
    std::vector<uint32_t> restedAt;                   // the clock at each rest
    bool restedSounding = false;                      // the sound's stream open in one
    size_t pagePictures = 0;                          // the pages with another picture of a model
    std::vector<size_t> staysAfter;                   // the blocks of it after each of the menu's flights
    std::vector<uint8_t> trace;                       // the file openTrace made last
    std::string traceName;
    std::vector<std::string> lines;
    std::vector<uint32_t> layer = std::vector<uint32_t>(player::kLayerPixels);
    size_t pictures = 0;
    size_t tilesUsed = 0;
    bool allDrawnFirst = false;
    bool byHand = false;
    int locked = 0;
    bool modern = false;     // the flights in the modern look: their pictures only counted, no graphics chip
    size_t chipPictures = 0; // those
    size_t chipFlights = 0;  // of so many flights given back
    // The live scene's thread: its work done at once, its memory in a phone of its own (null: no scene). The pages
    // drawn with it, the times it was begun, and whether one can be.
    std::unique_ptr<Phone> scene;
    std::string sceneFolder;
    bridge::Io sceneIo{};
    size_t scenePages = 0;
    size_t scenesBegun = 0;
    bool scenes = false;
    uint32_t dayMs = 12 * 60 * 60 * 1000; // at the clock's 0
    uint32_t startedAt = 1798761600;      // the seconds since 1970 at the clock's 0
    uint32_t clockSetAt = 0;              // the day's time an hour later from then; 0: never
    std::vector<int64_t> sceneTimes;      // of each scene, at its first page
    std::string sceneError;
    // The sound's stream (off: the phone has none): what was put, played by the clock, and the times it ran dry.
    bool sounds = false;
    bool soundOpen = false;
    uint32_t soundRate = 0;
    uint32_t soundsOpened = 0;
    std::vector<int16_t> samples;
    size_t soundPlayed = 0;
    uint32_t soundSince = 0; // the clock when soundPlayed was right
    unsigned soundGaps = 0;
    std::vector<std::pair<uint32_t, int>> volumeKeys; // by the ms since the start: 1 up, -1 down
    size_t volumeGiven = 0;

    void playSound()
    {
        const size_t due = static_cast<size_t>(now - soundSince) * soundRate / 1000;
        const size_t waiting = samples.size() - soundPlayed;

        soundGaps += due > waiting && waiting > 0 ? 1 : 0;
        soundPlayed += std::min(due, waiting);
        soundSince = now;
    }

    static Phone& of(void* context)
    {
        return *static_cast<Phone*>(context);
    }

    bridge::Io io(const std::string& gameFolder)
    {
        bridge::Io io{};

        io.context = this;
        io.log = [](void* c, const char* text, unsigned length) { of(c).lines.emplace_back(text, length); };

        io.allocate = [](void* c, unsigned size) -> void*
        {
            of(c).blocks.push_back(std::make_unique<uint8_t[]>(size));
            return of(c).blocks.back().get();
        };

        io.readFile = [](void* c, const char* path, unsigned length, const unsigned char** bytes, unsigned* size)
        {
            std::string name(path, length);

            std::replace(name.begin(), name.end(), '\\', '/');
            of(c).read.push_back(name);

            const auto own = of(c).written.find(std::string(path, length));
            const std::optional<std::vector<uint8_t>> all =
                own != of(c).written.end() ? std::optional<std::vector<uint8_t>>(own->second) : test::readFile(name);

            if (!all)
            {
                return false;
            }

            of(c).blocks.push_back(std::make_unique<uint8_t[]>(all->size() + 1));
            std::copy(all->begin(), all->end(), of(c).blocks.back().get());
            *bytes = of(c).blocks.back().get();
            *size = static_cast<unsigned>(all->size());

            return true;
        };

        io.openTrace = [](void* c, const char* path, unsigned length)
        {
            of(c).traceName.assign(path, length);
            of(c).trace.clear();

            return true;
        };

        io.writeTrace = [](void* c, const unsigned char* bytes, unsigned size)
        {
            of(c).trace.insert(of(c).trace.end(), bytes, bytes + size);
            return true;
        };

        io.closeTrace = [](void* c)
        {
            of(c).written[of(c).traceName] = of(c).trace;
            return true;
        };

        io.writeFile = [](void* c, const char* path, unsigned length, const unsigned char* bytes, unsigned size)
        {
            of(c).written[std::string(path, length)] = std::vector<uint8_t>(bytes, bytes + size);
            return true;
        };

        io.ticks = [](void* c) { return static_cast<unsigned long long>(of(c).now); };
        io.ticksPerSecond = 1000;
        io.gameFolder = gameFolder.c_str();
        io.testFolder = "";
        io.release = [](void* c) { of(c).blocks.clear(); };

        io.listFolder = [](void* c, const char* path, unsigned length, void* user,
                           void (*found)(void*, const char*, unsigned, bool))
        {
            std::string name(path, length);

            if (name.compare(0, 5, "user\\") == 0)
            {
                bool any = false;

                for (const auto& [file, bytes] : of(c).written)
                {
                    if (file.compare(0, name.size() + 1, name + "\\") == 0)
                    {
                        const std::string rest = file.substr(name.size() + 1);

                        found(user, rest.data(), static_cast<unsigned>(rest.size()), false);
                        any = true;
                    }
                }

                return any;
            }

            std::replace(name.begin(), name.end(), '\\', '/');

            std::error_code error;

            for (const auto& entry : std::filesystem::directory_iterator(
                     std::filesystem::path(std::u8string(name.begin(), name.end())), error))
            {
                const auto text = entry.path().filename().u8string();

                found(user, reinterpret_cast<const char*>(text.data()), static_cast<unsigned>(text.size()),
                      entry.is_directory());
            }

            return !error;
        };

        io.removeFile = [](void* c, const char* path, unsigned length)
        { return of(c).written.erase(std::string(path, length)) == 1; };

        io.lastLine = [](void* c, char* text, unsigned size)
        {
            const std::string line = of(c).lines.empty() ? std::string() : of(c).lines.back();
            const size_t length = line.size() < size ? line.size() : size;

            std::copy_n(line.data(), length, text);

            return static_cast<unsigned>(length);
        };

        return io;
    }

    player::Screen screen()
    {
        player::Screen screen{};

        screen.context = this;

        screen.show = [](void* c, const unsigned char*, const unsigned char*, unsigned, const unsigned char* used,
                         const unsigned short* drawn)
        {
            ++of(c).pictures;
            of(c).now += 20;
            of(c).tilesUsed =
                used == nullptr ? 0 : static_cast<size_t>(std::count(used, used + player::kLayerTiles, uint8_t{1}));

            // The first picture of a flight with controls hands every tile over; without controls there are none.
            if (drawn != nullptr && of(c).pictures == 1)
            {
                of(c).allDrawnFirst =
                    std::count(drawn, drawn + player::kLayerTileRows, 0xFFFF) == player::kLayerTileRows;
            }
        };

        screen.stopping = [](void* c) { return of(c).stopAt != 0 && of(c).now > of(c).stopAt; };
        screen.milliseconds = [](void* c) { return of(c).now; };
        screen.sleep = [](void* c, unsigned ms) { of(c).now += ms; };

        screen.away = [](void* c) { return of(c).awayUntil() != 0; };

        screen.rest = [](void* c)
        {
            Phone& p = of(c);

            p.restedAt.push_back(p.now);
            p.restedSounding = p.restedSounding || p.soundOpen;
            p.now = std::max(p.now, p.awayUntil());
        };

        screen.hands = [](void* c, player::Hands whose) { of(c).byHand = whose == player::Hands::Flight; };

        screen.input = [](void* c, Input* input)
        {
            Phone& p = of(c);

            if (p.given >= p.script.size() || p.script[p.given].first + 1000 > p.now)
            {
                return false;
            }

            *input = p.script[p.given++].second;

            return true;
        };

        screen.layer = reinterpret_cast<unsigned*>(layer.data());
        screen.lock = [](void* c) { ++of(c).locked; };
        screen.unlock = [](void* c) { --of(c).locked; };

        screen.page = [](void* c, const void*, unsigned count, const player::PagePicture* picture, void* scene)
        {
            if (scene != nullptr)
            {
                player::LiveScene& live = *static_cast<player::LiveScene*>(scene);

                if (of(c).sceneTimes.size() < of(c).scenesBegun)
                {
                    of(c).sceneTimes.push_back(live.timeMs());
                }

                of(c).sceneError = live.error();
                ++of(c).scenePages;
            }

            ++of(c).pages;
            of(c).pagePictures += picture != nullptr && picture->fresh ? 1 : 0;
            of(c).now += 5;

            return count > 0;
        };

        screen.keep = [](void* c, unsigned size) -> void*
        {
            of(c).stays.push_back(std::make_unique<uint8_t[]>(size));
            return of(c).stays.back().get();
        };

        screen.flightOver = [](void* c, player::Ending)
        {
            of(c).blocks.clear();
            of(c).staysAfter.push_back(of(c).stays.size());
        };

        screen.userFolder = "user\\";
        screen.letters = true;

        screen.dayMs = [](void* c)
        {
            const Phone& phone = of(c);
            const bool set = phone.clockSetAt != 0 && phone.now >= phone.clockSetAt;

            return phone.dayMs + phone.now + (set ? 60u * 60u * 1000u : 0u);
        };

        screen.seconds = [](void* c) { return of(c).startedAt + of(c).now / 1000; };

        screen.sceneBegin = [](void* c, void (*work)(void*, bridge::Io&), void* user)
        {
            if (!of(c).scenes)
            {
                return false;
            }

            of(c).scene = std::make_unique<Phone>();
            of(c).sceneFolder = std::string(kGameDir) + "\\";
            of(c).sceneIo = of(c).scene->io(of(c).sceneFolder);
            ++of(c).scenesBegun;
            work(user, of(c).sceneIo);

            return true;
        };

        screen.sceneReady = [](void* c) { return of(c).scene != nullptr; };
        screen.sceneEnd = [](void* c, void*) { of(c).scene.reset(); };

        if (sounds)
        {
            screen.soundOpen = [](void* c, unsigned rate)
            {
                Phone& p = of(c);

                p.soundOpen = true;
                p.soundRate = rate;
                p.soundSince = p.now;
                ++p.soundsOpened;

                return true;
            };

            screen.soundClose = [](void* c) { of(c).soundOpen = false; };

            screen.soundPut = [](void* c, const short* samples, unsigned count)
            {
                of(c).playSound();
                of(c).samples.insert(of(c).samples.end(), samples, samples + count);
            };

            screen.soundQueued = [](void* c)
            {
                of(c).playSound();
                return static_cast<unsigned>(of(c).samples.size() - of(c).soundPlayed);
            };

            screen.soundClear = [](void* c) { of(c).soundPlayed = of(c).samples.size(); };
            screen.soundGaps = [](void* c) { return of(c).soundGaps; };

            screen.soundSteps = [](void* c)
            {
                Phone& p = of(c);
                int steps = 0;

                for (; p.volumeGiven < p.volumeKeys.size() && p.volumeKeys[p.volumeGiven].first + 1000 <= p.now;
                     ++p.volumeGiven)
                {
                    steps += p.volumeKeys[p.volumeGiven].second;
                }

                return steps;
            };
        }

        if (modern)
        {
            screen.flight = [](void* c, void* flight)
            {
                ++of(c).chipPictures;
                of(c).now += 20;

                return flight != nullptr;
            };

            screen.flightDrawn = [](void* c, void*) { ++of(c).chipFlights; };
        }

        return screen;
    }

    // When the program now in front goes; 0: none is.
    uint32_t awayUntil() const
    {
        for (const auto& [from, to] : aways)
        {
            if (now >= from + 1000 && now < to + 1000 && (stopAt == 0 || now <= stopAt))
            {
                return to + 1000;
            }
        }

        return 0;
    }

    player::Ending fly(const std::string& line)
    {
        std::stable_sort(script.begin(), script.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

        const std::string folder = std::string(kGameDir) + "\\";
        bridge::Io bridge = io(folder);
        player::Screen window = screen();

        return player::playFlight(bridge, window, line.data(), static_cast<unsigned>(line.size()));
    }

    player::MenuEnding menu(const std::string& words)
    {
        std::stable_sort(script.begin(), script.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

        const std::string folder = std::string(kGameDir) + "\\";
        bridge::Io bridge = io(folder);
        player::Screen window = screen();

        // A script that does not find the way out ends all the same.
        stopAt = script.empty() ? 1 : script.back().first + 120000;

        return player::runMenu(bridge, window, words.data(), static_cast<unsigned>(words.size()));
    }

    // The script's fingers and keys.
    void finger(uint32_t at, Input::Kind kind, int finger, double x, double y)
    {
        Input input{};

        input.kind = kind;
        input.finger = finger;
        input.x = static_cast<int>(x);
        input.y = static_cast<int>(y);
        script.emplace_back(at, input);
    }

    void drag(uint32_t from, uint32_t to, int number, double x, double y, double toX, double toY)
    {
        for (uint32_t at = from; at <= to; at += 40)
        {
            const double part = static_cast<double>(at - from) / static_cast<double>(to - from);

            finger(at, Input::Kind::FingerMove, number, x + (toX - x) * part, y + (toY - y) * part);
        }

        finger(to, Input::Kind::FingerMove, number, toX, toY);
    }

    void tap(uint32_t at, double x, double y)
    {
        finger(at, Input::Kind::FingerDown, 0, x, y);
        finger(at + 80, Input::Kind::FingerUp, 0, x, y);
    }

    void tap(uint32_t at, int number, const scene::TouchBox& box, uint32_t held = 120)
    {
        finger(at, Input::Kind::FingerDown, number, box.x, box.y);
        finger(at + held, Input::Kind::FingerUp, number, box.x, box.y);
    }

    void key(uint32_t from, uint32_t to, int scan, unsigned code = 0, unsigned modifiers = 0)
    {
        Input input{};

        input.kind = Input::Kind::KeyDown;
        input.scan = scan;
        input.modifiers = modifiers;
        script.emplace_back(from, input);
        input.kind = Input::Kind::KeyCharacter;
        input.code = code;
        script.emplace_back(from, input);
        input.kind = Input::Kind::KeyUp;
        script.emplace_back(to, input);
    }

    std::string log() const
    {
        std::string all;

        for (const std::string& line : lines)
        {
            all += line + "\n";
        }

        return all;
    }
};

} // namespace reborn::test
