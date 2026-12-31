// scene's padlock against the original's own cockpit view, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): runs of the view's keys (numpad *
// among them) and of pictures over random aircraft, airfields and modes, the state carried from one to the next on both
// sides and compared after each: the look, the pan, the padlock's target, point and hold, the camera
// (.claude/docs/scene.md "Tests"). The 3D world's drawing does nothing here and the cockpit has no items.
#include "core/Pose.h"
#include "scene/Views.h"
#include "sim/GameData.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core;
using namespace reborn::core::fixed;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kDrawCockpitView = 0x425534;    // thiscall
constexpr uint32_t kCockpitViewCommand = 0x425AA1; // thiscall (the key)
constexpr uint32_t kDrawScene = 0x4504D7;
constexpr uint32_t kCockpitView = 0x51AE94;
constexpr uint32_t kViewSubject = 0x51AE7C;
constexpr uint32_t kViewCamera = 0x51AED0;
constexpr uint32_t kViewCameraBottom = kViewCamera + 0x4 + 0xE;
constexpr uint32_t kViewCameraPose = kViewCamera + 0xA1;
constexpr uint32_t kPictureX = 0x463190;
constexpr uint32_t kPictureY = 0x463192;
constexpr uint32_t kLookX = 0x4631A0;
constexpr uint32_t kLookY = 0x4631A4;
constexpr uint32_t kLookHeading = 0x4631A8;
constexpr uint32_t kLookPitch = 0x4631AC;
constexpr uint32_t kCockpitState = 0x4631B4;
constexpr uint32_t kCockpitItems = 0x4631F0;
constexpr uint32_t kCockpitItemBuffer = 0x47E998; // its memory (asked for when there is none)
constexpr uint32_t kCockpitFlags = 0x463820;
constexpr uint32_t kHudY = 0x481498 + 6;
constexpr uint32_t kFireControl = 0x481B80;
constexpr uint32_t kPadlockTarget = 0x481420;
constexpr uint32_t kGroundPointMade = 0x482318;
constexpr uint32_t kPadlockPoint = 0x48231C;
constexpr uint32_t kGroundPoint = 0x482320;
constexpr uint32_t kPadlockHold = 0x482334;
constexpr uint32_t kDriver = 0x482D68;
constexpr uint32_t kNavMode = 0x481D28;
constexpr uint32_t kMasterMode = 0x481D2C;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kObjectList = 0x482450;
constexpr uint32_t kKindHalfLength = 0x480330;
constexpr uint32_t kAirfields = 0x463708; // six addresses; the place at +0xA
constexpr uint32_t kPlayer = 0x481D50;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// An object's fields.
constexpr uint32_t kHolds = 0x4;
constexpr uint32_t kNext = 0x8;
constexpr uint32_t kDrawnAxes = 0x31;
constexpr uint32_t kDrawnPosition = 0x43;
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kFlags = 0x87;
constexpr size_t kObjectSize = 0x200;

constexpr size_t kOthers = 7;

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        const auto found = files_.find(std::string(name));

        if (found != files_.end())
        {
            return found->second;
        }

        std::vector<uint8_t> bytes;
        std::FILE* file = nullptr;

        if (fopen_s(&file, (reborn::test::gameFolder() + "/" + std::string(name)).c_str(), "rb") == 0 &&
            file != nullptr)
        {
            uint8_t buffer[65536];
            size_t got = 0;

            while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
            {
                bytes.insert(bytes.end(), buffer, buffer + got);
            }

            std::fclose(file);
        }

        return files_.emplace(std::string(name), std::move(bytes)).first->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

    int16_t range16(int32_t from, int32_t to)
    {
        return static_cast<int16_t>(range(from, to));
    }

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

private:
    uint32_t state_ = 0x5041444Cu;
};

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

void __cdecl hookNothing() {}

class Other final : public sim::SimObject
{
};

// Both sides' world and view, changed together.
struct Sides
{
    OriginalImage image;
    sim::GameData game;
    std::unique_ptr<sim::World> world;
    scene::Views views;
    std::array<Other, kOthers> others;
    std::array<std::array<uint8_t, kObjectSize>, kOthers> blocks{};
    std::vector<sim::SimObject*> list; // in the list's order
    std::array<uint8_t, 1000> itemBuffer{};
    std::array<uint32_t, 8> viewRoutines{}; // the cockpit view's virtual routines: its command, the fifth
    std::string error;

    template <typename T>
    void put(uint32_t place, T value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof value);
    }

    template <typename T>
    T get(uint32_t place)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(place), sizeof value);

        return value;
    }

    bool load()
    {
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            error = "no game folder (REBORN_GAME_DIR)";
            return false;
        }

        if (!image.load(folder + "/FSIM.LBB"))
        {
            error = image.error();
            return false;
        }

        Folder files;
        std::vector<uint8_t> scratch(2 * 0x10000);
        const sim::GameDataResult read = sim::loadGameData(files, game, scratch);

        if (read.error != sim::GameDataError::None)
        {
            error = "the game's data: " + std::string(read.file);
            return false;
        }

        world = std::make_unique<sim::World>(game);
        world->airfields.reset(game.tables);

        for (Other& other : others)
        {
            other.flags = sim::kObjectSteps;
            world->objects.add(other);
        }

        world->player.flags = sim::kObjectSteps;
        world->objects.add(world->player);

        for (sim::SimObject* object = world->objects.first(); object != nullptr; object = object->next())
        {
            list.push_back(object);
        }

        for (uint32_t kind = 0; kind < game.kinds.size(); ++kind)
        {
            put(kKindHalfLength + 2 * kind, game.kinds[kind].halfLength);
        }

        uint8_t* scene = image.bytesAt(kDrawScene);
        const uint32_t distance = addressOf(reinterpret_cast<const void*>(&hookNothing)) - (addressOf(scene) + 5);

        scene[0] = 0xE9;
        std::memcpy(scene + 1, &distance, 4);

        for (uint32_t slot = 0; slot < 24; ++slot)
        {
            put(kDriver + 4 * slot, addressOf(reinterpret_cast<const void*>(&hookNothing)));
        }

        viewRoutines[4] = addressOf(image.bytesAt(kCockpitViewCommand));
        put(kCockpitView, addressOf(viewRoutines.data()));
        put(kCockpitItemBuffer, addressOf(itemBuffer.data()));
        put(kCockpitItems, uint32_t{0});
        put(kCockpitItems + 4, uint32_t{0});
        put(kGroundPointMade, uint8_t{1});
        put(kPadlockTarget, uint32_t{0});
        put(kHudY, scene::kHudCentreY);
        views.followedPlayer = true;
        views.current = scene::ViewKind::Cockpit;
        views.wanted = scene::ViewKind::Cockpit;
        views.camera.rect.set(0, 0, 640, 480);
        put(kViewCameraBottom, views.camera.rect.bottom);
        putLook();
        put(kPadlockHold, views.padlock.hold);
        put(kPadlockPoint, addressOf(image.bytesAt(kGroundPoint)));
        put(kGroundPoint, views.padlock.ground);
        put(kViewCameraPose, views.camera.pose.axes);
        put(kViewCameraPose + 0x12, views.camera.pose.position);

        return true;
    }

    uint8_t* block(const sim::SimObject* object)
    {
        if (object == &world->player)
        {
            return image.bytesAt(kPlayer);
        }

        for (size_t i = 0; i < kOthers; ++i)
        {
            if (object == &others[i])
            {
                return blocks[i].data();
            }
        }

        return nullptr;
    }

    void putLook()
    {
        const scene::CockpitViewState& c = views.cockpit;

        put(kLookX, c.lookX);
        put(kLookY, c.lookY);
        put(kLookHeading, c.lookHeading);
        put(kLookPitch, c.lookPitch);
        put(kPictureX, c.pictureX);
        put(kPictureY, c.pictureY);
        put(kCockpitState, c.state);
    }

    // The objects, the modes and the fire control's angles as ours are.
    void putWorld()
    {
        uint32_t next = 0;

        for (size_t i = list.size(); i-- > 0;)
        {
            const sim::SimObject& object = *list[i];
            uint8_t* b = block(&object);
            const auto field = [b](uint32_t at, const auto& value) { std::memcpy(b + at, &value, sizeof value); };

            field(kHolds, uint16_t{0x100});
            field(kNext, next);
            field(kDrawnAxes, object.drawn.axes);
            field(kDrawnPosition, object.drawn.position);
            field(kKind, object.kind);
            field(kFlags, object.flags);
            next = addressOf(b);
        }

        put(kObjectList, next);
        put(kViewSubject, addressOf(block(world->objects.find(views.subject.id()))));

        const sim::PlayerAircraft& p = world->player;

        put(kMasterMode, int32_t{world->keys.masterMode});
        put(kNavMode, int32_t{p.navigation.mode});
        put(kFormatVersion, kVersions[static_cast<size_t>(world->version)]);
        put(kCockpitFlags, p.cockpit);
        put(kFireControl + 0x80, p.fireControl.markAzimuth);
        put(kFireControl + 0x82, p.fireControl.markElevation);
        put(kFireControl + 0xD5, p.fireControl.aimMode);
        put(kFireControl + 0x84, world->input.lookAzimuth);
        put(kFireControl + 0x86, world->input.lookElevation);
    }
};

// Something of both sides differs: what, as text; empty when they are the same.
std::string difference(Sides& s, bool picture)
{
    std::string text;

    const auto same = [&text](const char* what, int64_t theirs, int64_t ours)
    {
        if (theirs != ours && text.empty())
        {
            text = std::string(what) + ": original " + std::to_string(theirs) + ", ours " + std::to_string(ours);
        }
    };

    const scene::CockpitViewState& c = s.views.cockpit;

    same("state", s.get<uint8_t>(kCockpitState), c.state);
    same("look x", s.get<int16_t>(kLookX), c.lookX);
    same("look y", s.get<int16_t>(kLookY), c.lookY);
    same("look heading", s.get<int16_t>(kLookHeading), c.lookHeading);
    same("look pitch", s.get<int16_t>(kLookPitch), c.lookPitch);
    same("picture x", s.get<int16_t>(kPictureX), c.pictureX);
    same("picture y", s.get<int16_t>(kPictureY), c.pictureY);
    same("view bottom", s.get<int16_t>(kViewCameraBottom), s.views.camera.rect.bottom);
    same("fire control azimuth", s.get<int16_t>(kFireControl + 0x84), s.world->input.lookAzimuth);
    same("fire control elevation", s.get<int16_t>(kFireControl + 0x86), s.world->input.lookElevation);

    const sim::SimObject* target = s.views.padlock.target.get();

    same("target", s.get<uint32_t>(kPadlockTarget), target == nullptr ? 0 : addressOf(s.block(target)));
    same("hold", s.get<int32_t>(kPadlockHold), s.views.padlock.hold);

    const Vector3i ground = s.get<Vector3i>(kGroundPoint);

    same("ground x", ground.x, s.views.padlock.ground.x);
    same("ground y", ground.y, s.views.padlock.ground.y);
    same("ground z", ground.z, s.views.padlock.ground.z);

    const int32_t slot = s.views.padlock.airfield;

    same("point", s.get<uint32_t>(kPadlockPoint),
         slot < 0 ? addressOf(s.image.bytesAt(kGroundPoint))
                  : s.get<uint32_t>(kAirfields + 4 * static_cast<uint32_t>(slot)) + 0xA);

    if (picture)
    {
        const Pose pose{s.get<Axes>(kViewCameraPose), s.get<Vector3i>(kViewCameraPose + 0x12)}; // (no gap there)
        const Pose& ours = s.views.camera.pose;

        for (size_t a = 0; a < 3; ++a)
        {
            same("camera axis x", pose.axes.axis[a].x, ours.axes.axis[a].x);
            same("camera axis y", pose.axes.axis[a].y, ours.axes.axis[a].y);
            same("camera axis z", pose.axes.axis[a].z, ours.axes.axis[a].z);
        }

        same("camera x", pose.position.x, ours.position.x);
        same("camera y", pose.position.y, ours.position.y);
        same("camera z", pose.position.z, ours.position.z);
    }

    return text;
}

Vector3i around(Random& random, const Vector3i& at, int32_t reach)
{
    return {x86::add(at.x, random.range(-reach, reach)), x86::add(at.y, random.range(-reach / 4, reach / 4)),
            x86::add(at.z, random.range(-reach, reach))};
}

void randomPose(Random& random, const TrigTables& trig, Pose& pose, bool level)
{
    const int32_t pitch = level ? random.range(-0x300, 0x300) : random.range(-0x1000, 0x1000);
    const int32_t bank = level ? random.range(-0x200, 0x200) : random.range(-0x2000, 0x2000);

    pose.axes = axesFromAngles(trig, random.range(0, 0x3FFF), pitch, bank);
}

// Another state of the world: the player often near an airfield or the ground, the others round it.
void scatter(Sides& s, Random& random)
{
    sim::World& w = *s.world;
    const TrigTables trig = s.game.trigTables();

    w.version = static_cast<data::MissionVersion>(random.range(0, 3));

    const int32_t mode = random.range(0, 9);

    w.keys.masterMode = static_cast<int16_t>(mode < 3   ? sim::kMasterNavigation
                                             : mode < 6 ? sim::kMasterGround
                                                        : mode - 5);

    sim::PlayerAircraft& p = w.player;

    p.navigation.mode = static_cast<uint8_t>(random.range(0, 3));
    p.cockpit = static_cast<uint16_t>(random.chance(5) ? sim::kCockpitEjected : 0);
    p.fireControl.aimMode = static_cast<uint8_t>(random.range(0, 11));
    p.fireControl.markAzimuth = random.range16(-0x200, 0x200);
    p.fireControl.markElevation = random.range16(-0x600, 0x100);

    const Vector3i& airfield = w.airfields.slot(static_cast<size_t>(random.range(0, 5))).position;

    p.drawn.position = around(random, airfield, random.chance(60) ? 400000 : 3000000);
    p.drawn.position.y = random.range(0x100, random.chance(50) ? 0x8000 : 0x60000);
    randomPose(random, trig, p.drawn, random.chance(70));

    for (Other& other : s.others)
    {
        other.drawn.position = around(random, p.drawn.position, random.chance(70) ? 150000 : 500000);
        randomPose(random, trig, other.drawn, true);
        other.kind = static_cast<uint32_t>(random.range(0, data::kObjectKinds - 1));
        other.flags = sim::kObjectSteps | (random.chance(85) ? sim::kObjectAlive : 0u) |
                      (random.chance(80) ? sim::kObjectAircraft : 0u) | (random.chance(80) ? sim::kObjectTarget : 0u);
    }

    p.flags = sim::kObjectSteps | sim::kObjectAlive | sim::kObjectAircraft | sim::kObjectTarget;
    s.views.subject.set(&p);

    if (random.chance(10))
    {
        Other& other = s.others[static_cast<size_t>(random.range(0, kOthers - 1))];

        other.flags |= sim::kObjectAlive;
        s.views.subject.set(&other);
    }
}

// The world a picture later: everything moved a little, now and then the padlocked one gone from the world.
void moveOn(Sides& s, Random& random)
{
    const TrigTables trig = s.game.trigTables();
    sim::PlayerAircraft& p = s.world->player;

    turnHeading(trig, p.drawn.axes, random.range(-0x80, 0x80));
    turnPitch(trig, p.drawn.axes, random.range(-0x40, 0x40));
    orthonormalize(p.drawn.axes);
    p.drawn.position = around(random, p.drawn.position, 600);

    for (Other& other : s.others)
    {
        other.drawn.position = around(random, other.drawn.position, 1500);

        if (random.chance(1) && other.id != s.views.subject.id())
        {
            other.flags &= ~sim::kObjectAlive;
        }
    }
}
} // namespace

TEST_CASE("padlock original: runs of keys and pictures, random aircraft, airfields and modes")
{
    const auto sides = std::make_unique<Sides>();
    Sides& s = *sides;

    if (!s.load())
    {
        MESSAGE("skipped: ", s.error);
        return;
    }

    const uint8_t keys[] = {scene::kCommandEnter, scene::kCommandLetGo, sim::kKeyNum7,   sim::kKeyNum8,
                            sim::kKeyNum9,        sim::kKeyNum4,        sim::kKeyNum5,   sim::kKeyNum6,
                            sim::kKeyNum1,        sim::kKeyNum2,        sim::kKeyNum3,   sim::kKeyNum0,
                            sim::kKeyNumPeriod,   sim::kKeyNumSlash,    sim::kKeyNumLock};
    Random random;
    size_t pictures = 0;
    size_t commands = 0;
    std::array<size_t, 3> chosen{}; // an aircraft, an airfield, the ground's point
    size_t followed = 0;            // pictures with a padlock on after them
    size_t letGo = 0;               // pictures that ended one
    size_t differences = 0;
    std::string first;

    for (int run = 0; run < 12000; ++run)
    {
        scatter(s, random);

        for (int step = 0; step < 120; ++step)
        {
            moveOn(s, random);
            s.putWorld();

            const uint8_t before = s.views.cockpit.state;
            const int32_t pick = random.range(0, 99);
            const bool picture = step == 0 || pick < 88;
            reborn::test::OriginalResult result{};
            std::string what = "a picture";

            if (picture)
            {
                ++pictures;
                result = s.image.callThis(kDrawCockpitView, addressOf(s.image.bytesAt(kCockpitView)));
                s.views.frame(*s.world);

                if ((s.world->player.cockpit & sim::kCockpitEjected) == 0)
                {
                    // The overlay's choice of the items takes the bits (Overlay2D.cpp).
                    s.views.cockpit.state = static_cast<uint8_t>(
                        s.views.cockpit.state & ~(scene::kCockpitChooseItems | scene::kCockpitChooseItems2));
                }

                followed += (s.views.cockpit.state & scene::kCockpitPadlockAny) != 0 ? 1u : 0u;
                letGo += (before & scene::kCockpitPadlockAny) != 0 &&
                                 (s.views.cockpit.state & scene::kCockpitPadlockAny) == 0
                             ? 1u
                             : 0u;
            }
            else
            {
                ++commands;

                const uint8_t key = pick < 97 ? sim::kKeyNumStar : keys[random.next() % sizeof keys];

                what = "key " + std::to_string(key);

                const uint32_t args[1] = {key};

                result = s.image.callThis(kCockpitViewCommand, addressOf(s.image.bytesAt(kCockpitView)), args, 1);
                s.views.viewCommand(*s.world, key);

                const uint8_t added = static_cast<uint8_t>(s.views.cockpit.state & ~before);

                for (size_t bit = 0; bit < chosen.size(); ++bit)
                {
                    chosen[bit] += (added >> bit & 1) != 0 ? 1u : 0u;
                }
            }

            std::string different = difference(s, picture);

            if (result.exception != 0)
            {
                different = "a fault in the original " + std::to_string(result.exception);
            }

            if (!different.empty())
            {
                if (++differences == 1)
                {
                    first = "run " + std::to_string(run) + " step " + std::to_string(step) + ", " + what +
                            ", state before " + std::to_string(before) + ": " + different;
                }

                break;
            }
        }

        if (differences > 20)
        {
            break;
        }
    }

    MESSAGE(pictures, " pictures and ", commands, " keys; padlocks set on an aircraft ", chosen[0], ", an airfield ",
            chosen[1], ", the ground ", chosen[2], "; pictures with one ", followed, ", that ended one ", letGo, "; ",
            differences, " runs differ");
    CHECK(chosen[0] > 1000);
    CHECK(chosen[1] > 1000);
    CHECK(chosen[2] > 1000);
    CHECK(letGo > 1000);
    CHECK_MESSAGE(differences == 0, first);
}
