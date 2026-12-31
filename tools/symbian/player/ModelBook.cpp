#include "ModelBook.h"

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/EditorTables.h"
#include "data/FileLookup.h"
#include "data/FsimTables.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "data/TimeOfDay.h"
#include "render/classic/Primitives.h"
#include "sim/GameData.h"
#include "sim/Ground.h"

#include <new>
#include <optional>

namespace reborn::player
{

namespace fixed = core::fixed;
using bridge::log;
using bridge::Path;
using fixed::Axes;
using fixed::Vector3s;

namespace
{
constexpr size_t kModelBytes = 4 * 1024 * 1024; // the models' files (SCE 1.5's are about 1 MB)
constexpr uint16_t kSunFlag = 0x2;              // the time of day's: the sun is up, no lamp shines, no shadows
constexpr int16_t kAmbient = 0x2000;            // weaker than a flight's noon, so that a white face keeps its shade
constexpr int16_t kSunLight = 0x2800;           // (render/model's ModelLight)
constexpr float kFills = 0.94f;                 // of the room's smaller side the model's sphere takes
constexpr int32_t kAway = 4;                    // the sphere's radii from its middle to the eye
constexpr int32_t kNearly = 32;                 // the same where a model is measured: from there nearly parallel
constexpr int32_t kMeasure = 128;               // a measured picture's side in pixels
constexpr int32_t kWidest = 1 << 20;            // world units: no model is wider
constexpr int32_t kNarrowest = 8;               // nor any narrower
constexpr int32_t kUnitsInMetre = 32;
constexpr int16_t kCornerDistance = 16000;
// The camera's distance for the level of detail counted so much shorter: the finest from anywhere.
constexpr int16_t kFinest = 14;
constexpr float kSteepest = 89.0f; // looked at from straight above it would have no heading

// No map: the models stand on nothing.
class NoMap final : public sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};

// In the original's units.
int32_t angle(float degrees)
{
    return static_cast<int32_t>(degrees * (static_cast<float>(fixed::kHalfTurn) / 180.0f)) & (2 * fixed::kHalfTurn - 1);
}

int32_t larger(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

int32_t rootOf(int64_t square)
{
    int64_t root = 0;

    for (int64_t bit = int64_t{1} << 30; bit != 0; bit >>= 1)
    {
        if ((root + bit) * (root + bit) <= square)
        {
            root += bit;
        }
    }

    return static_cast<int32_t>(root);
}
} // namespace

template <typename T, typename... Arguments>
T* ModelBook::made(Arguments&&... arguments)
{
    void* const memory = io_.allocate(io_.context, static_cast<unsigned>(sizeof(T)));

    return memory == nullptr ? nullptr : new (memory) T(static_cast<Arguments&&>(arguments)...);
}

ModelBook* ModelBook::read(bridge::Io& io)
{
    void* const memory = io.allocate(io.context, static_cast<unsigned>(sizeof(ModelBook)));
    ModelBook* const book = memory == nullptr ? nullptr : new (memory) ModelBook(io);

    if (book == nullptr || (book->encyclopedia_ = book->made<menu::Encyclopedia>()) == nullptr)
    {
        return nullptr;
    }

    book->problem_ = book->readModels();

    const auto file = [&io](std::string_view name)
    {
        std::span<const uint8_t> bytes;

        return bridge::readFile(io, Path().folder(io.gameFolder).add(name).view(), bytes) ? bytes
                                                                                          : std::span<const uint8_t>();
    };

    data::EditorObjectTable* const names = book->made<data::EditorObjectTable>();

    if (names == nullptr)
    {
        return nullptr;
    }

    if (!data::readEditorObjects(file("SU27.EXE"), *names))
    {
        *names = {};
        log(io, "The encyclopedia has no names of objects: no SU27.EXE, or another one");
    }

    const std::span<const uint8_t> texts = file("TECH.DAT");
    std::array<bool, data::kObjectKinds> seen{};

    for (size_t kind = 1; kind < seen.size() && book->problem_.empty(); ++kind)
    {
        const data::ModelShape* const shape = book->models_->shape(static_cast<uint32_t>(kind));

        seen[kind] = shape != nullptr && shape->faceCount() > 0;
    }

    book->encyclopedia_->make(texts, *names, seen);

    Path line;

    line.add("player.encyclopedia=").number(static_cast<uint32_t>(book->encyclopedia_->entries().size()));
    line.add(" objects, ").number(static_cast<uint32_t>(book->encyclopedia_->texts().count())).add(" texts");
    log(io, line.view());

    if (!book->problem_.empty())
    {
        log(io, book->problem_);
    }

    return book;
}

// The models with what they are drawn in; why they are not, else nothing.
std::string_view ModelBook::readModels()
{
    constexpr std::string_view kNoMemory = "There is no memory for the models";
    bridge::FolderFiles* const files = made<bridge::FolderFiles>(io_, std::string_view(io_.gameFolder));
    sim::GameData* const game = made<sim::GameData>();
    data::TrigTableData* const trig = made<data::TrigTableData>();

    models_ = made<scene::ObjectModels>();

    NoMap* const noMap = made<NoMap>();
    scene::TerrainBlocks* const blocks = noMap == nullptr ? nullptr : made<scene::TerrainBlocks>(*noMap);
    void* const arena = io_.allocate(io_.context, static_cast<unsigned>(kModelBytes));
    void* const target = io_.allocate(io_.context, kScreenWidth * screenHeight());
    void* const pixels = io_.allocate(io_.context, kScreenWidth * screenHeight() * sizeof(unsigned));

    if (files == nullptr || game == nullptr || trig == nullptr || models_ == nullptr || blocks == nullptr ||
        arena == nullptr || target == nullptr || pixels == nullptr)
    {
        return kNoMemory;
    }

    target_ = {static_cast<uint8_t*>(target), static_cast<size_t>(kScreenWidth * screenHeight())};
    pixels_ = {static_cast<unsigned*>(pixels), static_cast<size_t>(kScreenWidth * screenHeight())};

    const std::span<const uint8_t> fsim = files->file("FSIM.LBB");
    const std::optional<data::GamePalette> palette = data::readGamePalette(fsim);
    const std::optional<data::PictureTables> tables = data::readPictureTables(fsim);
    const std::optional<data::TrigTableData> read = data::readTrigTables(fsim);

    if (!palette || !tables || !read)
    {
        return "FSIM.LBB: the models' colours are not where SCE 1.5 has them";
    }

    *trig = *read;
    trig_ = trig;
    game->trig = *read;

    if (game->shapeLibrary.open(files->file(data::kShapeLibraryName)) != data::LibraryError::None)
    {
        return "SHPLIB.LBB cannot be read";
    }

    (void)game->fsLibrary.open(files->file(data::kFsLibraryName)); // a damaged one finds nothing
    readNoon(*palette, game->fsLibrary, fsim);

    if (scene::loadObjectModels(*files, *game, {static_cast<uint8_t*>(arena), kModelBytes}, *models_).error !=
        scene::ObjectModelsError::None)
    {
        return "SHPLIB.LBB: the models cannot be read";
    }

    models_->trig = trig_;
    draw_ = made<render::classic::WorldDraw>(*tables, *blocks, std::span<const uint8_t>(), models_);

    return draw_ == nullptr ? kNoMemory : std::string_view();
}

// The day's colours at noon, from FS.LBB's keys of the day; without them the game's own.
void ModelBook::readNoon(const data::GamePalette& palette, const data::Library& library, std::span<const uint8_t> fsim)
{
    data::GamePalette shown = palette;
    const std::optional<data::TimeOfDayTables> tables = data::readTimeOfDayTables(fsim);
    std::array<data::TimeKeyRecord, data::kTimeKeys> keys{};
    bool whole = tables.has_value();

    for (size_t i = 0; i < keys.size() && whole; ++i)
    {
        const std::optional<data::LibraryEntry> entry = library.find(data::timeKeyName(tables->keys[i]));
        void* const memory = entry ? io_.allocate(io_.context, static_cast<unsigned>(entry->size)) : nullptr;
        const std::span<uint8_t> file(static_cast<uint8_t*>(memory), memory == nullptr ? 0 : entry->size);
        const std::optional<data::TimeKeyRecord> key =
            memory != nullptr && library.read(*entry, file) == data::LibraryRead::Ok ? data::readTimeKey(file)
                                                                                     : std::nullopt;

        whole = key.has_value();

        if (whole)
        {
            keys[i] = *key;
        }
    }

    if (whole)
    {
        shown = sim::paletteAt(palette, *tables, keys.data(), *trig_, sim::kNoonSteps);
    }

    for (size_t i = 0; i < colours_.size(); ++i)
    {
        const data::Rgb colour = shown.frameColour(static_cast<uint8_t>(i));

        colours_[i] = i == kNothing ? 0 : 0xFF000000u | uint32_t{colour.r} << 16 | uint32_t{colour.g} << 8 | colour.b;
    }
}

// The camera's axes looking at the model from there: right, down and ahead.
Axes ModelBook::axesFrom(float heading, float pitch) const
{
    const fixed::TrigTables trig = trig_->tables();
    const float steep = pitch > kSteepest ? kSteepest : pitch < -kSteepest ? -kSteepest : pitch;
    const int32_t h = angle(heading);
    const int32_t p = angle(steep);
    const int32_t level = fixed::cosine(trig, p);
    const auto part = [](int32_t v) { return static_cast<int16_t>(-v); };
    const Vector3s ahead{part((level * fixed::cosine(trig, h)) >> 14), part(fixed::sine(trig, p)),
                         part((level * fixed::sine(trig, h)) >> 14)};

    return fixed::lookAlong(ahead, {0, -0x4000, 0}, 0xFF, {});
}

void ModelBook::drawFrom(uint16_t kind, const Axes& axes, const std::array<int32_t, 3>& middle, int32_t distance,
                         int32_t across, std::span<uint8_t> target, int32_t width, int32_t height)
{
    for (int32_t i = 0; i < width * height; ++i)
    {
        target[static_cast<size_t>(i)] = kNothing;
    }

    raster_.setTarget({target.data(), static_cast<uint32_t>(width * height), static_cast<uint16_t>(width)});
    raster_.setViewCentre(0, 0);
    raster_.setClipRect({0, 0, static_cast<int16_t>(width - 1), static_cast<int16_t>(height - 1)});

    render::classic::WorldView view;
    const auto away = [&](int32_t from, int16_t axis)
    { return from - static_cast<int32_t>((int64_t{distance} * axis) >> 14); };

    view.pose.axes = axes;
    view.pose.position = {away(middle[0], axes.axis[2].x), away(middle[1], axes.axis[2].y),
                          away(middle[2], axes.axis[2].z)};
    view.width = static_cast<int16_t>(width);
    view.height = static_cast<int16_t>(height);
    view.right = static_cast<int16_t>(width - 1);
    view.bottom = static_cast<int16_t>(height - 1);

    const int32_t wide = static_cast<int32_t>(int64_t{across} * kCornerDistance / distance);
    const int32_t high = static_cast<int32_t>(int64_t{wide} * height / width);

    view.cornerLeft = static_cast<int16_t>(-wide);
    view.cornerRight = static_cast<int16_t>(wide);
    view.cornerTop = static_cast<int16_t>(-high);
    view.cornerBottom = static_cast<int16_t>(high);
    view.cornerDistance = kCornerDistance;
    view.cameraFlags = kSunFlag;
    view.ambient = kAmbient;
    view.sunLight = kSunLight;
    view.distanceShift = kFinest;
    view.objectsAlone = true;

    // The light comes over the viewer's left shoulder: the sides seen are shaded, none of them black.
    const auto towards = [](int32_t right, int32_t down, int32_t ahead)
    { return static_cast<int16_t>((-7000 * right - 9550 * down - 10820 * ahead) >> 14); };

    view.sunDirection = {towards(axes.axis[0].x, axes.axis[1].x, axes.axis[2].x),
                         towards(axes.axis[0].y, axes.axis[1].y, axes.axis[2].y),
                         towards(axes.axis[0].z, axes.axis[1].z, axes.axis[2].z)};

    scene::DrawnObject object;

    object.id = 1;
    object.kind = kind;
    object.drawn.axes.axis[0].x = 0x4000;
    object.drawn.axes.axis[1].y = 0x4000;
    object.drawn.axes.axis[2].z = 0x4000;
    view.objects = {&object, 1};

    render::classic::Painter painter(raster_, nullptr);

    draw_->setRandomSeed(draw_->tables().drawSeed); // the same model the same at every look
    draw_->draw(view, painter);
}

// From its nose, its right and above, nearly parallel: what is seen of it is its size.
const ModelBook::Bounds& ModelBook::bounds(uint16_t kind)
{
    static constexpr Bounds kNone{};

    if (draw_ == nullptr || kind >= data::kObjectKinds || models_->shape(kind) == nullptr)
    {
        return kNone;
    }

    Bounds& bounds = bounds_[kind];

    if (measured_[kind])
    {
        return bounds;
    }

    measured_[kind] = true;

    struct Look
    {
        float heading;
        float pitch;
        std::array<size_t, 2> axis; // the world's axes along the picture's rows and down
    };

    constexpr std::array<Look, 3> kLooks{Look{0.0f, 0.0f, {2, 1}}, Look{90.0f, 0.0f, {0, 1}},
                                         Look{0.0f, 90.0f, {2, 0}}};

    // A row's first and last pixel of the model at each look; first > last: none.
    struct Row
    {
        int32_t first;
        int32_t last;
    };

    std::array<std::array<Row, kMeasure>, kLooks.size()> rows;
    std::array<Axes, kLooks.size()> axes;

    // The kind's own radius is what the game looks for hits in; a model may be far larger or smaller: seen wider until
    // all of it is within the picture, or nearer until it fills half of it.
    int32_t across = larger(models_->kinds[kind].radius, 1) * kUnitsInMetre;

    for (bool wider = false;;)
    {
        int32_t reach = 0; // from the picture's middle, in half pixels

        for (size_t look = 0; look < kLooks.size(); ++look)
        {
            axes[look] = axesFrom(kLooks[look].heading, kLooks[look].pitch);
            drawFrom(kind, axes[look], {}, across * kNearly, across, target_, kMeasure, kMeasure);

            for (int32_t y = 0; y < kMeasure; ++y)
            {
                const uint8_t* const line = &target_[static_cast<size_t>(y * kMeasure)];
                Row& row = rows[look][static_cast<size_t>(y)];

                row = {0, kMeasure - 1};

                while (row.first < kMeasure && line[row.first] == kNothing)
                {
                    ++row.first;
                }

                while (row.last >= row.first && line[row.last] == kNothing)
                {
                    --row.last;
                }

                if (row.first <= row.last)
                {
                    const int32_t down = 2 * y + 1 - kMeasure;

                    reach = larger(reach, larger(down, -down));
                    reach = larger(reach, larger(kMeasure - 1 - 2 * row.first, 2 * row.last + 1 - kMeasure));
                }
            }
        }

        if (reach == kMeasure - 1 && across < kWidest)
        {
            across *= 2;
            wider = true;
        }
        else if (reach < kMeasure / 2 - 4 && across > kNarrowest && !wider)
        {
            across /= 2;
        }
        else
        {
            break;
        }
    }

    // Where a pixel's middle lies along the look's two axes.
    const auto place = [&](size_t look, int32_t x, int32_t y)
    {
        const auto along = [&](size_t row, int32_t pixel)
        {
            const Vector3s& v = axes[look].axis[row];
            const size_t axis = kLooks[look].axis[row];
            const int32_t out = (2 * pixel + 1 - kMeasure) * across / kMeasure;

            return (axis == 0 ? v.x : axis == 1 ? v.y : v.z) < 0 ? -out : out;
        };

        return std::array<int32_t, 2>{along(0, x), along(1, y)};
    };

    const auto each = [&](const auto& tell)
    {
        for (size_t look = 0; look < kLooks.size(); ++look)
        {
            for (int32_t y = 0; y < kMeasure; ++y)
            {
                const Row& row = rows[look][static_cast<size_t>(y)];

                if (row.first <= row.last)
                {
                    tell(kLooks[look].axis, place(look, row.first, y));
                    tell(kLooks[look].axis, place(look, row.last, y));
                }
            }
        }
    };

    // First the box, then the sphere around its middle.
    std::array<int32_t, 3> low{};
    std::array<int32_t, 3> high{};
    std::array<bool, 3> known{};

    each(
        [&](const std::array<size_t, 2>& axis, const std::array<int32_t, 2>& at)
        {
            for (size_t i = 0; i < axis.size(); ++i)
            {
                const size_t a = axis[i];
                low[a] = known[a] && low[a] < at[i] ? low[a] : at[i];
                high[a] = known[a] && high[a] > at[i] ? high[a] : at[i];
                known[a] = true;
            }
        });

    for (size_t a = 0; a < bounds.middle.size(); ++a)
    {
        bounds.middle[a] = (low[a] + high[a]) / 2;
    }

    // A corner may lie farther than any one look shows: the squares of its three distances seen are twice its own.
    std::array<int64_t, kLooks.size()> farthest{}; // by the axis the look does not show

    each(
        [&](const std::array<size_t, 2>& axis, const std::array<int32_t, 2>& at)
        {
            const int64_t right = at[0] - bounds.middle[axis[0]];
            const int64_t down = at[1] - bounds.middle[axis[1]];
            const int64_t square = right * right + down * down;
            int64_t& most = farthest[3 - axis[0] - axis[1]];
            most = most > square ? most : square;
        });

    bounds.radius = rootOf((farthest[0] + farthest[1] + farthest[2]) / 2);

    return bounds;
}

void ModelBook::drawKind(uint16_t kind, float heading, float pitch, float radius, std::span<uint8_t> target,
                         int32_t width, int32_t height)
{
    const Bounds& seen = bounds(kind);

    if (seen.radius == 0 || radius < 1.0f)
    {
        return;
    }

    // Half the target's width at the model's middle.
    const int32_t across =
        static_cast<int32_t>(static_cast<float>(seen.radius) * static_cast<float>(width) / (2.0f * radius));

    drawFrom(kind, axesFrom(heading, pitch), seen.middle, seen.radius * kAway, larger(across, 1), target, width,
             height);
}

bool ModelBook::draw(const menu::ModelShown& model, const ui::Ui& ui, PagePicture& picture)
{
    if (model.kind == 0 || draw_ == nullptr || bounds(model.kind).radius == 0)
    {
        return false;
    }

    // In the fit's middle, as large as the cut lets it be around it.
    const auto pixel = [](float v) { return static_cast<int32_t>(v + 0.5f); };
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    ui.toPixels(model.cut.x, model.cut.y, left, top);
    ui.toPixels(model.cut.right(), model.cut.bottom(), right, bottom);

    float x = 0.0f;
    float y = 0.0f;

    ui.toPixels(model.fit.x + model.fit.w / 2.0f, model.fit.y + model.fit.h / 2.0f, x, y);

    const auto least = [](float a, float b) { return a < b ? a : b; };
    const int32_t halfWide = pixel(least(least(x - left, right - x), kScreenWidth / 2.0f));
    const int32_t halfHigh = pixel(least(least(y - top, bottom - y), static_cast<float>(screenHeight()) / 2.0f));

    if (halfWide < 8 || halfHigh < 8)
    {
        return false;
    }

    picture.x = pixel(x) - halfWide;
    picture.y = pixel(y) - halfHigh;
    picture.width = 2 * halfWide;
    picture.height = 2 * halfHigh;
    picture.pixels = pixels_.data();

    const auto same = [](const ui::Box& a, const ui::Box& b)
    { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; };

    picture.fresh = model.kind != last_.kind || model.heading != last_.heading || model.pitch != last_.pitch ||
                    model.nearer != last_.nearer || !same(model.fit, last_.fit) || !same(model.cut, last_.cut);

    if (!picture.fresh)
    {
        return true;
    }

    last_ = model;

    const float room = least(model.fit.w, model.fit.h) * ui.unit() / 2.0f;

    drawKind(model.kind, model.heading, model.pitch, room * kFills * model.nearer, target_, picture.width,
             picture.height);

    for (int32_t i = 0; i < picture.width * picture.height; ++i)
    {
        pixels_[static_cast<size_t>(i)] = colours_[target_[static_cast<size_t>(i)]];
    }

    return true;
}

} // namespace reborn::player
