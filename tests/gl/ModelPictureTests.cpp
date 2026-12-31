// One object's model to look at (render/model's ModelPicture, .claude/docs/encyclopedia.md "The picture"): one written
// here is turned the right way, fits its room and is cut at it. With REBORN_GAME_DIR every kind's model of the
// player's game is drawn: none empty, none cut off at any angle, none outside its room. With REBORN_MODEL_SHEETS (a
// folder) the pictures of them all are written there.
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS // std::getenv, as the other platforms have it
#endif

#include <doctest/doctest.h>

#include "app/Files.h"
#include "app/GameModels.h"
#include "data/Model.h"
#include "data/Png.h"
#include "gl/GlTestContext.h"
#include "render/model/ModelPicture.h"
#include "scene/ObjectModels.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace gl = reborn::render::gl;
using namespace reborn;
using render::model::ModelBounds;
using render::model::ModelLook;
using render::model::ModelPicture;
using render::model::ModelRoom;

namespace
{
constexpr int kWide = 480;
constexpr int kHigh = 320;
constexpr std::array<int, 3> kBehind{255, 0, 255};

// What of the target is not as it was before the model.
struct Seen
{
    int left = kWide;
    int top = kHigh;
    int right = -1;
    int bottom = -1;
    int count = 0;
};

struct Paper
{
    const gl::Functions& f = *glTestContext();
    gl::Target target{};
    std::vector<uint8_t> rgba = std::vector<uint8_t>(static_cast<size_t>(kWide) * kHigh * 4);
    ModelPicture picture;

    Paper()
    {
        while (f.getError() != gl::kNoError)
        {
        }

        REQUIRE(gl::makeTarget(f, target, kWide, kHigh, 0, true));
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
    }

    ~Paper()
    {
        picture.destroy();
        gl::deleteTarget(f, target);
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    }

    ModelRoom room(float left, float top, float right, float bottom) const
    {
        const render::model::PixelBox box{left, top, right, bottom};

        return {kWide, kHigh, box, box, target.stencilBits};
    }

    bool draw(size_t kind, const ModelLook& look, const ModelRoom& room)
    {
        f.disable(gl::kScissorTest);
        f.clearColor(1.0f, 0.0f, 1.0f, 1.0f);
        f.clear(gl::kColorBufferBit);

        const bool drawn = picture.draw(kind, look, room);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, kWide, kHigh, gl::kRgba, gl::kUnsignedByte, rgba.data());
        CHECK(f.getError() == gl::kNoError);

        return drawn;
    }

    std::array<int, 3> at(int x, int y) const
    {
        const uint8_t* p = &rgba[(static_cast<size_t>(kHigh - 1 - y) * kWide + static_cast<size_t>(x)) * 4];

        return {p[0], p[1], p[2]};
    }

    Seen seen() const
    {
        Seen seen;

        for (int y = 0; y < kHigh; ++y)
        {
            for (int x = 0; x < kWide; ++x)
            {
                if (at(x, y) != kBehind)
                {
                    seen.left = std::min(seen.left, x);
                    seen.top = std::min(seen.top, y);
                    seen.right = std::max(seen.right, x);
                    seen.bottom = std::max(seen.bottom, y);
                    ++seen.count;
                }
            }
        }

        return seen;
    }
};

// A model of three square plates, each of its own brightness on both sides: across the nose, at the right wing, on top.
struct Plates
{
    static constexpr size_t kKind = 7;
    std::vector<uint8_t> bytes;
    std::unique_ptr<scene::ObjectModels> models = std::make_unique<scene::ObjectModels>();
    data::TrigTableData trig{};

    void u16(uint32_t v)
    {
        bytes.push_back(static_cast<uint8_t>(v));
        bytes.push_back(static_cast<uint8_t>(v >> 8));
    }

    void set16(size_t at, uint32_t v)
    {
        bytes[at] = static_cast<uint8_t>(v);
        bytes[at + 1] = static_cast<uint8_t>(v >> 8);
    }

    uint32_t here() const
    {
        return static_cast<uint32_t>(bytes.size() + data::kModelOffsetBase);
    }

    Plates()
    {
        constexpr int kFar = 100;
        constexpr int kHalf = 40;
        constexpr int kPlates[3][4][3] = {
            {{kFar, -kHalf, -kHalf}, {kFar, -kHalf, kHalf}, {kFar, kHalf, kHalf}, {kFar, kHalf, -kHalf}},
            {{-kHalf, -kHalf, kFar}, {kHalf, -kHalf, kFar}, {kHalf, kHalf, kFar}, {-kHalf, kHalf, kFar}},
            {{-kHalf, kFar, -kHalf}, {kHalf, kFar, -kHalf}, {kHalf, kFar, kHalf}, {-kHalf, kFar, kHalf}}};
        constexpr int kNormals[3][3] = {{0x4000, 0, 0}, {0, 0, 0x4000}, {0, 0x4000, 0}};

        bytes.assign(sizeof(data::ModelHeadRecord), 0);
        bytes[0] = 0x2E;
        set16(offsetof(data::ModelHeadRecord, size), 400);
        set16(offsetof(data::ModelHeadRecord, vertices), here());
        u16(12);

        for (const auto& plate : kPlates)
        {
            for (const auto& corner : plate)
            {
                for (const int v : corner)
                {
                    u16(static_cast<uint32_t>(v));
                }
            }
        }

        std::array<uint32_t, 3> corners{};

        for (uint32_t plate = 0; plate < 3; ++plate)
        {
            corners[plate] = here();

            for (uint32_t i = 0; i < 4; ++i)
            {
                u16(plate * 4 + i);
            }
        }

        std::array<uint32_t, 3> faces{};

        for (size_t plate = 0; plate < 3; ++plate)
        {
            faces[plate] = here();
            bytes.push_back(2);
            u16(4);
            u16(corners[plate]);
            u16(colour(plate));
            u16(colour(plate));

            for (const int v : kNormals[plate])
            {
                u16(static_cast<uint32_t>(v));
            }
        }

        set16(offsetof(data::ModelHeadRecord, faces), here());
        u16(3);

        for (const uint32_t face : faces)
        {
            u16(face);
        }

        REQUIRE(models->models[kKind].open(bytes) == data::ModelError::None);
        models->present[kKind] = true;
        models->trig = &trig;

        data::ObjectKind& kind = models->kinds[kKind];

        kind.hasShape = true;
        kind.radius = 5;
        kind.drawDistance = 3000;
    }

    static uint32_t colour(size_t plate)
    {
        return 0x0F03U - 0x500U * static_cast<uint32_t>(plate);
    }
};
} // namespace

TEST_CASE("model's picture: nothing without the models or a room")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Paper paper;
    std::array<char, 1024> log{};

    CHECK_FALSE(paper.picture.create(paper.f, log.data(), log.size()));
    CHECK_FALSE(paper.draw(Plates::kKind, {}, paper.room(0, 0, kWide, kHigh)));

    Plates plates;

    paper.picture.setModels(*plates.models, {}, {});
    REQUIRE_MESSAGE(paper.picture.create(paper.f, log.data(), log.size()), log.data());
    CHECK_FALSE(paper.draw(Plates::kKind, {}, paper.room(100, 100, 100, 200)));
    CHECK_FALSE(paper.draw(Plates::kKind + 1, {}, paper.room(0, 0, kWide, kHigh)));
    CHECK_FALSE(paper.draw(100000, {}, paper.room(0, 0, kWide, kHigh)));
    CHECK(paper.seen().count == 0);
}

TEST_CASE("model's picture: turned the right way, in the middle of its room, cut at it when it is nearer")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Plates plates;
    data::FramePalette palette{}; // a shade is told by its red

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = {static_cast<uint8_t>(i), 100, 20};
    }

    constexpr std::array<int, 3> kReds{40, 35, 30}; // of the ramp from 26 up at this light
    Paper paper;
    std::array<char, 1024> log{};

    paper.picture.setModels(*plates.models, {}, palette, {0x2000, 0});
    REQUIRE_MESSAGE(paper.picture.create(paper.f, log.data(), log.size()), log.data());

    const ModelBounds& bounds = paper.picture.bounds(Plates::kKind);

    for (const float size : {bounds.size.x, bounds.size.y, bounds.size.z})
    {
        CHECK(size == doctest::Approx(140.0f));
    }

    for (const float middle : {bounds.middle.x, bounds.middle.y, bounds.middle.z})
    {
        CHECK(middle == doctest::Approx(30.0f));
    }

    CHECK(bounds.radius == doctest::Approx(122.1f).epsilon(0.01)); // to a corner of a plate

    const ModelRoom room = paper.room(200, 20, 460, 300);

    // The middle and the count of a plate's pixels.
    struct Plate
    {
        double x = 0.0;
        double y = 0.0;
        int count = 0;
    };

    const auto look = [&](float heading, float pitch)
    {
        REQUIRE(paper.draw(Plates::kKind, {heading, pitch, 1.0f}, room));

        const Seen seen = paper.seen();

        CHECK(seen.left > 200);
        CHECK(seen.right < 459);
        CHECK(seen.top > 20);
        CHECK(seen.bottom < 299);

        std::array<Plate, 3> found{};

        for (int y = seen.top; y <= seen.bottom; ++y)
        {
            for (int x = seen.left; x <= seen.right; ++x)
            {
                for (size_t i = 0; i < found.size(); ++i)
                {
                    if (std::abs(paper.at(x, y)[0] - kReds[i]) <= 1)
                    {
                        found[i].x += x;
                        found[i].y += y;
                        ++found[i].count;
                    }
                }
            }
        }

        for (Plate& plate : found)
        {
            plate.x /= std::max(plate.count, 1);
            plate.y /= std::max(plate.count, 1);
        }

        return found;
    };

    // From before the nose: its plate the largest, below and right of the middle; the right wing on the left.
    std::array<Plate, 3> seen = look(0.0f, 0.0f);

    CHECK(seen[0].count > seen[1].count);
    CHECK(seen[0].count > seen[2].count);
    CHECK(seen[0].x > 330.0);
    CHECK(seen[0].y > 160.0);
    CHECK(seen[1].x < 330.0);
    CHECK(seen[2].y < 160.0);

    // From the right: the wing's plate the largest, the nose on the right.
    seen = look(90.0f, 0.0f);
    CHECK(seen[1].count > seen[0].count);
    CHECK(seen[0].x > 330.0);
    CHECK(seen[1].x < 330.0);

    // From above, before the nose: the top's plate the largest, the nose nearer to the viewer.
    seen = look(0.0f, 80.0f);
    CHECK(seen[2].count > seen[0].count);
    CHECK(seen[0].y > seen[2].y);

    // Nearer: larger, and nothing of it beside the room.
    REQUIRE(paper.draw(Plates::kKind, {0.0f, 80.0f, 2.5f}, room));

    const Seen near = paper.seen();

    CHECK(near.left >= 200);
    CHECK(near.right <= 459);
    CHECK(near.top >= 20);
    CHECK(near.bottom <= 299);
    CHECK(near.count > 2 * (seen[0].count + seen[1].count + seen[2].count));
}

#if defined(REBORN_GAME_DIR_STRING)
namespace
{
class GameFolder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        const auto [found, added] = files_.try_emplace(std::string(name));
        std::string error;

        if (added && !app::readWholeFile(app::pathIn(REBORN_GAME_DIR_STRING, name), found->second, error))
        {
            found->second.clear();
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};
} // namespace

TEST_CASE("model's picture (game): every object's model is there, whole, at every angle")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    GameFolder files;
    std::string problem;
    const std::unique_ptr<app::GameModels> game = app::readGameModels(files, problem);

    REQUIRE_MESSAGE(game != nullptr, problem);

    Paper paper;

    paper.picture.setModels(game->models, game->tables, game->noon.palette.framePalette());

    std::array<char, 1024> log{};

    REQUIRE_MESSAGE(paper.picture.create(paper.f, log.data(), log.size()), log.data());

    const char* const sheets = std::getenv("REBORN_MODEL_SHEETS");
    const ModelRoom room = paper.room(80, 10, 400, 310);

    // Nothing to look at, and none of them in the encyclopedia: a flare, a star, chaff and the explosions, which take
    // their size from a flight, the runway without a face (the map's own is seen), a model with no distance to be
    // drawn from.
    constexpr std::array<size_t, 13> kNotSeen{20, 123, 127, 259, 261, 262, 263, 268, 269, 273, 274, 328, 334};
    size_t notSeen = 0;
    size_t drawn = 0;
    size_t none = 0;

    for (size_t kind = 1; kind < data::kObjectKinds; ++kind)
    {
        CAPTURE(kind);

        if (game->models.shape(static_cast<uint32_t>(kind)) == nullptr)
        {
            ++none;
            continue;
        }

        const ModelBounds& bounds = paper.picture.bounds(kind);

        if (std::find(kNotSeen.begin(), kNotSeen.end(), kind) != kNotSeen.end())
        {
            CHECK_FALSE(paper.draw(kind, {35.0f, 18.0f, 1.0f}, room));
            ++notSeen;

            continue;
        }

        CHECK(bounds.radius > 0.0f);

        int most = 0;

        for (const ModelLook& look :
             {ModelLook{35.0f, 18.0f, 1.0f}, ModelLook{0.0f, 0.0f, 1.0f}, ModelLook{90.0f, 0.0f, 1.0f},
              ModelLook{215.0f, -40.0f, 1.0f}, ModelLook{120.0f, 89.0f, 1.0f}})
        {
            CAPTURE(look.heading);
            CHECK(paper.draw(kind, look, room));

            const Seen seen = paper.seen();

            most = std::max(most, seen.count);
            CHECK((seen.count == 0 || (seen.left > 80 && seen.right < 399 && seen.top > 10 && seen.bottom < 309)));

            if (sheets != nullptr && look.pitch == 18.0f)
            {
                std::vector<uint8_t> rgb;

                for (int i = 0; i < kWide * kHigh; ++i)
                {
                    const std::array<int, 3> pixel = paper.at(i % kWide, i / kWide);

                    rgb.insert(rgb.end(), {static_cast<uint8_t>(pixel[0]), static_cast<uint8_t>(pixel[1]),
                                           static_cast<uint8_t>(pixel[2])});
                }

                std::vector<uint8_t> png(data::pngSize(kWide, kHigh));
                std::string error;

                CHECK(data::writePng(rgb, kWide, kHigh, png) == png.size());
                CHECK(app::writeWholeFile(app::pathIn(sheets, std::to_string(kind) + ".png"), png, error));
            }
        }

        CHECK(most > 300);
        ++drawn;
    }

    CHECK(drawn == 348);
    CHECK(none == 1); // 299
    CHECK(notSeen == kNotSeen.size());
}
#endif
