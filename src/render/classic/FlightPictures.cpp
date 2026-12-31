#include "render/classic/FlightPictures.h"

#include "core/Bytes.h"
#include "data/FrameManifest.h"
#include "data/Library.h"
#include "data/Map.h"
#include "data/Mission.h"
#include "data/Picture.h"
#include "data/PictureTables.h"
#include "data/Settings.h"
#include "data/Sha256.h"
#include "render/classic/OverlayDraw.h"
#include "render/classic/Primitives.h"
#include "render/classic/SmallOverlay.h"
#include "render/classic/SmoothPicture.h"
#include "render/classic/SpanCopy.h"
#include "render/classic/WorldDraw.h"
#include "scene/FrameSnapshot.h"
#include "scene/Overlay.h"
#include "scene/Overlay2D.h"
#include "scene/OverlayData.h"
#include "scene/Scene.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/Hits.h"
#include "sim/World.h"

#include <new>
#include <optional>

namespace reborn::render::classic
{

namespace
{
// The pictures drawn before one that is written, in steps: what they leave shows where its world draws nothing.
constexpr uint32_t kLead = 16;
constexpr std::string_view kFsimName = "FSIM.LBB";
constexpr std::string_view kSunPictureName = "sun.img";
constexpr size_t kFrameBytes = 4 * 1024 * 1024; // a frame's file: its two pictures and its primitives' items
constexpr size_t kManifestBytes = 64 * 1024;    // manifest.txt and digests.txt written
constexpr size_t kMaxMapBlocks = 2048;
constexpr size_t kModelArena = 4 * 1024 * 1024; // the objects' models' files (SCE 1.5's are about 1 MB)
// The smooth driver's room: a picture's vertices and draws, the pictures of runs made into points and the frame they
// are drawn in first (the sun's is 2,500 pixels).
constexpr size_t kSmoothVertices = 1u << 19;
constexpr size_t kSmoothCommands = 1u << 16;
constexpr size_t kSmoothPicturePoints = 1u << 16;
constexpr size_t kSmoothPictureFrame = 1u << 16;
// The map's tiles cut convex for classic smooth: their bytes and how many tiles are kept (a power of two).
constexpr size_t kSmoothConvexBytes = size_t{1} << 20;
constexpr size_t kSmoothConvexTiles = size_t{1} << 13;

// The drawing state a picture's world leaves for its 2D overlay: the last polygon's second colour, fill mode and
// pattern, the last symbol's or text's bitmap mode.
void noteDrawingState(scene::OverlayState& end, const Primitive& primitive)
{
    if (primitive.kind == PrimitiveKind::Polygon || primitive.kind == PrimitiveKind::SmoothPolygon ||
        primitive.kind == PrimitiveKind::SmokePolygon)
    {
        end.colour2 = primitive.colour2;
        end.fill = primitive.fill;

        for (size_t i = 0; i < 8; ++i)
        {
            end.pattern[i] = static_cast<uint8_t>(primitive.pattern >> (8 * i));
        }
    }
    else if (primitive.kind == PrimitiveKind::Symbol || primitive.kind == PrimitiveKind::Text ||
             primitive.kind == PrimitiveKind::Point)
    {
        end.bitmapMode = primitive.bitmapMode;
    }
}

// The smooth driver's calls of a world handed to its picture (none in the software fallback), the drawing state they
// leave kept.
class SmoothSink final : public PrimitiveSink
{
public:
    explicit SmoothSink(SmoothPicture* picture) : picture_(picture) {}
    scene::OverlayState end{};

    void add(const Primitive& primitive) override
    {
        noteDrawingState(end, primitive);

        if (picture_ != nullptr)
        {
            picture_->add(primitive);
        }
    }

private:
    SmoothPicture* picture_;
};

// The drawing state a mirror's world leaves noted, its primitives handed on (classic flat's recorder) or not.
class NoteSink final : public PrimitiveSink
{
public:
    NoteSink(PrimitiveSink* next, const scene::OverlayState& start) : end(start), next_(next)
    {
        keeps = next != nullptr && next->keeps;
    }

    scene::OverlayState end;

    void add(const Primitive& primitive) override
    {
        noteDrawingState(end, primitive);

        if (keeps)
        {
            next_->add(primitive);
        }
    }

private:
    PrimitiveSink* next_;
};

// An overlay item with the fields it inherits from a mirror's drawing taken from what that drawing left (`carried`);
// `copy` holds it when it inherits any.
const scene::OverlayItem& inheriting(const scene::OverlayItem& item, const scene::OverlayState& carried,
                                     scene::OverlayItem& copy)
{
    const uint8_t inherited = item.state.inherited;

    if (inherited == 0)
    {
        return item;
    }

    copy = item;

    if ((inherited & scene::kInheritedColour2) != 0)
    {
        copy.state.colour2 = carried.colour2;
    }

    if ((inherited & scene::kInheritedFill) != 0)
    {
        copy.state.fill = carried.fill;
    }

    if ((inherited & scene::kInheritedPattern) != 0)
    {
        copy.state.pattern = carried.pattern;
    }

    if ((inherited & scene::kInheritedBitmapMode) != 0)
    {
        copy.state.bitmapMode = carried.bitmapMode;
    }

    return copy;
}

// A line of text built in place.
class Text
{
public:
    Text& operator<<(std::string_view text)
    {
        for (const char c : text)
        {
            if (length_ < text_.size())
            {
                text_[length_++] = c;
            }
        }

        return *this;
    }

    Text& operator<<(uint64_t number)
    {
        std::array<char, 20> digits{};
        size_t count = 0;

        do
        {
            digits[count++] = static_cast<char>('0' + number % 10);
            number /= 10;
        } while (number != 0);

        while (count > 0)
        {
            *this << std::string_view(&digits[--count], 1);
        }

        return *this;
    }

    // Thousandths as a decimal with three places ("1.234").
    Text& thousandths(uint64_t value)
    {
        *this << value / 1000 << std::string_view(".");

        const uint64_t part = value % 1000;

        if (part < 100)
        {
            *this << std::string_view("0");
        }

        if (part < 10)
        {
            *this << std::string_view("0");
        }

        return *this << part;
    }

    std::string_view view() const
    {
        return std::string_view(text_.data(), length_);
    }

private:
    std::array<char, 512> text_{};
    size_t length_ = 0;
};

// A frame's bytes made in a buffer of the host's memory.
class BufferSink final : public data::TraceSink
{
public:
    explicit BufferSink(std::span<uint8_t> buffer) : buffer_(buffer) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > buffer_.size() - length_)
        {
            return false;
        }

        for (const uint8_t b : bytes)
        {
            buffer_[length_++] = b;
        }

        return true;
    }

    std::span<const uint8_t> bytes() const
    {
        return buffer_.first(length_);
    }

private:
    std::span<uint8_t> buffer_;
    size_t length_ = 0;
};

// The map's and the clock's face (the original's stamp: a BMP's rows bottom-up, its index 0xFF not drawn) at x, y.
constexpr int32_t kMapStampX = 534;
constexpr int32_t kMapStampY = 408;
constexpr int32_t kClockStampX = 269;
constexpr int32_t kClockStampY = 204;

void stampFace(std::span<uint8_t> target, uint16_t width, int32_t x, int32_t y, const data::MapTables& map)
{
    const int32_t w = map.stampWidth;
    const int32_t h = map.stampHeight;
    const int32_t rows = static_cast<int32_t>(target.size() / width);

    for (int32_t r = 0; r < h; ++r)
    {
        const int32_t ty = y + r;

        if (ty < 0 || ty >= rows)
        {
            continue;
        }

        for (int32_t c = 0; c < w; ++c)
        {
            const int32_t tx = x + c;
            const uint8_t v = map.stampPixels[static_cast<size_t>((h - 1 - r) * w + c)];

            if (v != data::kStampTransparent && tx >= 0 && tx < width)
            {
                target[static_cast<size_t>(ty) * width + static_cast<size_t>(tx)] = v;
            }
        }
    }
}

template <typename T>
void destroyObject(void* object)
{
    static_cast<T*>(object)->~T();
}

// How many pictures the original had drawn by a step, by the manifest's `pictures`: straight between its frames (from
// step 0 and none), one a step after the last; none of them: one a step.
int64_t picturesBy(const data::FrameManifest& manifest, int64_t step)
{
    int64_t beforeStep = 0;
    int64_t beforePictures = 0;

    for (size_t i = 0; i < manifest.count(); ++i)
    {
        const data::FrameManifestEntry& entry = manifest.entry(i);

        if (!entry.pictures || entry.step <= beforeStep)
        {
            continue;
        }

        const int64_t at = entry.step;
        const int64_t pictures = *entry.pictures;

        if (step <= at)
        {
            return beforePictures + (pictures - beforePictures) * (step - beforeStep) / (at - beforeStep);
        }

        beforeStep = at;
        beforePictures = pictures;
    }

    return beforePictures + step - beforeStep;
}
} // namespace

// The primitives of a picture kept as they are handed over (their corners and texts copied), laid out as the frame's
// records only when the frame is written, so the drawing's time holds little of the recording; the drawing state the
// world's last ones leave (what the 2D overlay starts from: the last polygon's second colour, fill mode and pattern,
// the last symbol's bitmap mode).
class FlightPictures::Recorder final : public PrimitiveSink
{
public:
    Recorder(std::span<Primitive> primitives, std::span<Corner> corners, std::span<uint8_t> text)
        : primitives_(primitives), corners_(corners), text_(text)
    {
    }

    scene::OverlayState end{};
    bool full = false;

    void reset()
    {
        end = scene::OverlayState{};
        count_ = 0;
        cornerCount_ = 0;
        textCount_ = 0;
        full = false;
    }

    void add(const Primitive& primitive) override
    {
        noteDrawingState(end, primitive);

        if (!keeps)
        {
            return; // a picture only shown: the state the world leaves is all that is needed of it
        }

        if (count_ == primitives_.size() || primitive.points.size() > corners_.size() - cornerCount_ ||
            primitive.text.size() > text_.size() - textCount_)
        {
            full = true;
            return;
        }

        Primitive& kept = primitives_[count_++];

        kept = primitive;

        for (size_t i = 0; i < primitive.points.size(); ++i)
        {
            corners_[cornerCount_ + i] = primitive.points[i];
        }

        kept.points = corners_.subspan(cornerCount_, primitive.points.size());
        cornerCount_ += primitive.points.size();

        for (size_t i = 0; i < primitive.text.size(); ++i)
        {
            text_[textCount_ + i] = primitive.text[i];
        }

        kept.text = text_.subspan(textCount_, primitive.text.size());
        textCount_ += primitive.text.size();
        kept.bytes = {};
    }

    std::span<const Primitive> primitives() const
    {
        return primitives_.first(count_);
    }

private:
    std::span<Primitive> primitives_;
    std::span<Corner> corners_;
    std::span<uint8_t> text_;
    size_t count_ = 0;
    size_t cornerCount_ = 0;
    size_t textCount_ = 0;
};

// The map's blocks of the flight's map library, each read once into the host's memory and kept while the flight runs.
class FlightPictures::MapFiles final : public sim::MapFiles
{
public:
    MapFiles(const data::Library& library, sim::FlightHost& host) : library_(library), host_(host) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        for (size_t i = 0; i < count_; ++i)
        {
            if (blocks_[i].name.view() == name)
            {
                return blocks_[i].bytes;
            }
        }

        std::span<const uint8_t> bytes;

        if (const std::optional<data::LibraryEntry> entry = library_.find(name))
        {
            const std::span<uint8_t> memory = host_.memory(entry->size);

            if (memory.size() >= entry->size && library_.read(*entry, memory) == data::LibraryRead::Ok)
            {
                bytes = memory.first(entry->size);
            }
        }

        if (count_ < blocks_.size() && name.size() <= blocks_[0].name.text.size())
        {
            Block& block = blocks_[count_++];

            for (size_t i = 0; i < name.size(); ++i)
            {
                block.name.text[i] = name[i];
            }

            block.name.length = static_cast<uint8_t>(name.size());
            block.bytes = bytes;
        }

        return bytes;
    }

private:
    struct Block
    {
        data::MapFileName name;
        std::span<const uint8_t> bytes;
    };

    const data::Library& library_;
    sim::FlightHost& host_;
    std::array<Block, kMaxMapBlocks> blocks_;
    size_t count_ = 0;
};

sim::MapFiles* FlightPictures::mapFiles() const
{
    return mapFiles_;
}

void FlightPictures::setOutsideLook(const scene::OutsideLook& look)
{
    if (scene_ == nullptr)
    {
        return;
    }

    if (!look.none() && lookGround_ == nullptr && mapFiles_ != nullptr)
    {
        lookGround_ = make<sim::Ground>(*mapFiles_);
    }

    scene_->views.outsideLook = look;
    scene_->views.lookGround = lookGround_;
}

void FlightPictures::setMapPointer(int32_t x, int32_t y, bool click)
{
    if (scene_ == nullptr)
    {
        return;
    }

    scene_->views.cursorX = x;
    scene_->views.cursorY = y;

    if (click)
    {
        scene_->views.mapClick(x, y);
    }
}

scene::OutsideLook FlightPictures::outsideLook() const
{
    return scene_ != nullptr ? scene_->views.outsideLook : scene::OutsideLook{};
}

template <typename T, typename... Arguments>
T* FlightPictures::make(Arguments&&... arguments)
{
    if (madeCount_ == made_.size())
    {
        return nullptr;
    }

    const std::span<uint8_t> memory = host_.memory(sizeof(T));

    if (memory.size() < sizeof(T) || reinterpret_cast<uintptr_t>(memory.data()) % alignof(T) != 0)
    {
        return nullptr;
    }

    T* object = new (memory.data()) T(static_cast<Arguments&&>(arguments)...);

    made_[madeCount_] = object;
    destroy_[madeCount_++] = &destroyObject<T>;

    return object;
}

template <typename T>
std::span<T> FlightPictures::array(size_t count)
{
    const std::span<uint8_t> memory = host_.memory(count * sizeof(T));

    if (memory.size() < count * sizeof(T) || reinterpret_cast<uintptr_t>(memory.data()) % alignof(T) != 0)
    {
        return {};
    }

    T* first = reinterpret_cast<T*>(memory.data());

    for (size_t i = 0; i < count; ++i)
    {
        new (first + i) T();
    }

    return std::span<T>(first, count);
}

FlightPictures::FlightPictures(sim::GameFiles& files, sim::FlightHost& host, PictureSize size)
    : files_(files), host_(host), size_(size), width_(size == PictureSize::Small ? kSmallWidth : kWidth),
      height_(size == PictureSize::Small ? kSmallHeight : kHeight)
{
    scene_ = make<scene::Scene>();
    snapshot_ = make<scene::FrameSnapshot>();
    overlayData_ = make<scene::OverlayData>();
    overlay_ = make<scene::OverlayList>();
    target_ = array<uint8_t>(static_cast<size_t>(width_) * height_);
    world_ = array<uint8_t>(static_cast<size_t>(width_) * height_);
    background_ = array<uint8_t>(static_cast<size_t>(width_) * height_);

    const std::span<Primitive> primitives = array<Primitive>(kMaxPrimitives);
    const std::span<Corner> corners = array<Corner>(kMaxCorners);
    const std::span<uint8_t> text = array<uint8_t>(kMaxTextBytes);

    if (scene_ == nullptr || snapshot_ == nullptr || overlayData_ == nullptr || overlay_ == nullptr ||
        target_.empty() || world_.empty() || background_.empty() || primitives.empty() || corners.empty() ||
        text.empty())
    {
        fail("the pictures have no memory");
        return;
    }

    recorder_ = make<Recorder>(primitives, corners, text);

    if (recorder_ == nullptr)
    {
        fail("the pictures have no memory");
    }
}

FlightPictures::~FlightPictures()
{
    while (madeCount_ > 0)
    {
        --madeCount_;
        destroy_[madeCount_](made_[madeCount_]);
    }
}

void FlightPictures::setProperties(std::string_view writer, std::string_view flightFile)
{
    writer_ = writer;
    flightFile_ = flightFile;
}

const data::FramePalette& FlightPictures::palette() const
{
    return snapshot_->palette;
}

const data::PictureTables* FlightPictures::tables() const
{
    return draw_ != nullptr ? &draw_->tables() : nullptr;
}

uint32_t FlightPictures::step() const
{
    return snapshot_->step;
}

void FlightPictures::fail(std::string_view a, std::string_view b, std::string_view c)
{
    if (errorLength_ != 0)
    {
        return; // the first error stays
    }

    for (const std::string_view part : {a, b, c})
    {
        for (const char ch : part)
        {
            if (errorLength_ < error_.size())
            {
                error_[errorLength_++] = ch;
            }
        }
    }
}

bool FlightPictures::append(std::span<char> buffer, size_t& length, std::string_view text)
{
    if (text.size() > buffer.size() - length)
    {
        return false;
    }

    for (const char c : text)
    {
        buffer[length++] = c;
    }

    return true;
}

bool FlightPictures::setSteps(std::string_view manifestText, PictureFiles& files)
{
    output_ = &files;

    const std::span<char> text = array<char>(manifestText.size());

    manifest_ = make<data::FrameManifest>();
    manifestOut_ = array<char>(kManifestBytes);
    digests_ = array<char>(kManifestBytes);
    frameBytes_ = array<uint8_t>(kFrameBytes);

    if ((text.empty() && !manifestText.empty()) || manifest_ == nullptr || manifestOut_.empty() || digests_.empty() ||
        frameBytes_.empty())
    {
        fail("the pictures have no memory");
        manifest_ = nullptr;

        return false;
    }

    for (size_t i = 0; i < manifestText.size(); ++i)
    {
        text[i] = manifestText[i];
    }

    if (manifest_->parse(std::string_view(text.data(), text.size())) != data::FrameManifestError::None)
    {
        Text line;

        line << static_cast<uint64_t>(manifest_->errorLine());
        fail("the manifest cannot be read (line ", line.view(), ")");
        manifest_ = nullptr;

        return false;
    }

    done_ = array<bool>(manifest_->count());

    if (done_.size() != manifest_->count())
    {
        fail("the pictures have no memory");
        manifest_ = nullptr;

        return false;
    }

    append(manifestOut_, manifestLength_, "# The frames of reborn's pictures (the classic renderer's world)\n");

    return true;
}

void FlightPictures::log(void* context, std::string_view message)
{
    FlightPictures& self = *static_cast<FlightPictures*>(context);
    Text line;

    line << std::string_view("The world's picture: ") << message;
    self.host_.log(line.view());
}

void FlightPictures::firstPicture(sim::World& world)
{
    if (recorder_ == nullptr)
    {
        return; // no memory: already failed
    }

    // The overlay's data (its cockpit pictures added to the scene's) before the scene's first picture.
    const scene::OverlayDataError overlayError =
        overlayData_->load(files_, world.game, host_, scene_->cockpitPictures, world.mirrors);

    if (overlayError != scene::OverlayDataError::None)
    {
        fail(scene::overlayDataErrorText(overlayError), ": ", overlayData_->file());
    }

    if (size_ == PictureSize::Small)
    {
        small_ = overlayData_->loaded ? make<SmallOverlay>() : nullptr;

        if (small_ == nullptr || !small_->make(*overlayData_, scene_->cockpitPictures, world.game.palette,
                                               world.game.fsLibrary, world.game.map, host_))
        {
            fail("the small pictures cannot be made");
            return;
        }
    }

    scene_->attach(world, snapshot_);
    scene_->firstPicture(world);

    // The renderer's data: FSIM.LBB's tables, the flight's map, the sun's picture mapped to the game's colours.
    const std::optional<data::PictureTables> tables = data::readPictureTables(files_.file(kFsimName));

    if (!tables)
    {
        fail("FSIM.LBB holds not the picture's tables");
        return;
    }

    mapFiles_ = make<MapFiles>(world.demoMap ? world.game.demoMapLibrary : world.game.mapLibrary, host_);

    if (const std::optional<data::LibraryEntry> entry = world.game.fsLibrary.find(kSunPictureName))
    {
        sun_ = array<uint8_t>(entry->size);

        data::Picture picture;

        if (sun_.size() != entry->size || world.game.fsLibrary.read(*entry, sun_) != data::LibraryRead::Ok ||
            picture.open(sun_) != data::PictureError::None)
        {
            sun_ = {};
        }
        else
        {
            picture.remap(world.game.palette, data::PictureLight{});

            if (small_ != nullptr)
            {
                sun_ = small_->smallCopy(sun_, world.game.palette, 0, host_);
            }
        }
    }

    // The objects' kinds and models (SHPLIB.LBB's), as the original's start-up loads them.
    const std::span<uint8_t> modelBytes = array<uint8_t>(kModelArena);
    scene::ObjectModels* models = make<scene::ObjectModels>();

    models_ = models;
    blocks_ = mapFiles_ != nullptr ? make<scene::TerrainBlocks>(*mapFiles_) : nullptr;

    if (modelBytes.empty() || models == nullptr || blocks_ == nullptr)
    {
        fail("the pictures have no memory");
        return;
    }

    const scene::ObjectModelsResult loaded = scene::loadObjectModels(files_, world.game, modelBytes, *models);

    if (loaded.error != scene::ObjectModelsError::None)
    {
        fail("the objects' models cannot be read (SHPLIB.LBB)");
        return;
    }

    if (loaded.refused != 0)
    {
        Text line;

        line << std::string_view("The world's picture: ") << static_cast<uint64_t>(loaded.refused)
             << std::string_view(" objects' models are damaged, the first of kind ")
             << static_cast<uint64_t>(loaded.firstRefused);
        host_.log(line.view());
    }

    if (world.sideColours)
    {
        scene::paintSideMarks(modelBytes, world.game.tables, world.playerSide, *models);
    }

    draw_ = make<WorldDraw>(*tables, *blocks_, std::span<const uint8_t>(sun_), models);

    if (draw_ == nullptr)
    {
        fail("the pictures have no memory");
        return;
    }

    // The mirrors' own pictures, with the option (their buffers, as Mirror_load makes them).
    for (size_t i = 0; i < mirrorPictures_.size(); ++i)
    {
        const std::optional<data::MirrorFile>& file = world.game.mirrors[i];

        if (world.mirrors && file)
        {
            mirrorPictures_[i] =
                array<uint8_t>(static_cast<size_t>(file->stride()) * static_cast<size_t>(file->head.height));

            if (mirrorPictures_[i].empty())
            {
                fail("the pictures have no memory");
                return;
            }
        }
    }

    // The cells' objects kept: the flight's object detail, the simulation's own (the game's su27.ini unless the
    // flight was given another).
    objectDetail_ = world.objectDetail;
    draw_->setLog(&FlightPictures::log, this);
}

void FlightPictures::picture(sim::World& world)
{
    if (recorder_ == nullptr)
    {
        return;
    }

    // A frame flight paced as its recording (the manifest's `pictures` and `time`, frames.md "The manifest"): the slip
    // balls moved on by the pictures the original drew beside this one in the step, and the time the frame showed.
    const uint32_t nextStep = scene_->nextStep(world);
    const uint32_t steps = world.frameClock.steps;

    if (manifest_ != nullptr)
    {
        const int64_t beside = picturesBy(*manifest_, nextStep) - picturesBy(*manifest_, int64_t{nextStep} - 1) - 1;

        scene_->cockpitShown.slipPicturesBeside = beside > 0 ? static_cast<uint32_t>(beside) : 0u;

        for (size_t i = 0; i < manifest_->count(); ++i)
        {
            if (manifest_->entry(i).step == nextStep && manifest_->entry(i).time)
            {
                world.frameClock.steps = *manifest_->entry(i).time;
            }
        }
    }

    // The scene's picture without its overlay: the overlay starts from the state the 3D world leaves, so it is made
    // here after the world (at every picture: the cockpit's shown items go on from picture to picture).
    scene_->picture(world);

    bool wanted = false;
    bool leads = false; // the next step's: what this one leaves shows where that one draws nothing
    std::optional<uint32_t> random;

    if (draw_ != nullptr && manifest_ != nullptr && snapshot_->viewDrawn)
    {
        for (size_t i = 0; i < manifest_->count(); ++i)
        {
            const uint32_t step = manifest_->entry(i).step;

            leads = leads || (step > snapshot_->step && step - snapshot_->step <= kLead);

            if (!done_[i] && step == snapshot_->step)
            {
                done_[i] = true;
                wanted = true;
                view_ = manifest_->entry(i).view; // the frame named by the manifest's view
                random = manifest_->entry(i).random;

                if (const std::optional<uint32_t> refreshed = manifest_->entry(i).refreshed)
                {
                    sim::TimeOfDay then = world.timeOfDay;

                    then.refresh(*refreshed);
                    snapshot_->timeOfDay = then.state;
                }
            }
        }
    }

    if (manifest_ != nullptr)
    {
        const std::span<const int16_t> headings = manifest_->craterHeadings();

        for (size_t i = 0; i < headings.size(); ++i)
        {
            turnCrater(world, i, headings[i]);
        }
    }

    if (randomSearch_ != nullptr && draw_ != nullptr && snapshot_->viewDrawn)
    {
        worldWith(world, 0);
        randomSearch_->drawn(draw_->randomCount());
    }

    if (wanted && randomSearch_ != nullptr)
    {
        random = randomSearch_->find(*this, world, snapshot_->step, view_, random);
    }

    if (random)
    {
        draw_->setRandomCount(*random);
    }

    // The clock's picture made when it is entered; the map's world drawn whenever the map draws it again (its picture
    // is kept and copied until the next).
    const bool shown = draw_ != nullptr && snapshot_->viewDrawn;

    if (shown && snapshot_->view == scene::ViewKind::Clock && backgroundView_ != scene::ViewKind::Clock)
    {
        for (uint8_t& pixel : background_)
        {
            pixel = 0;
        }

        stampInto(background_, kClockStampX, kClockStampY, world.game.map);
        backgroundView_ = scene::ViewKind::Clock;
        ++backgroundVersion_;
    }
    else if (shown && snapshot_->view != scene::ViewKind::Clock && snapshot_->view != scene::ViewKind::Map)
    {
        backgroundView_ = scene::ViewKind::None;
    }

    const bool mapRedrawn = shown && snapshot_->view == scene::ViewKind::Map && snapshot_->worldDrawn;

    // The map and the clock are the software driver's under the smooth one too: classic flat's picture.
    const bool classicView = snapshot_->view == scene::ViewKind::Map || snapshot_->view == scene::ViewKind::Clock;

    // A window's flight draws every picture while it is shown; only those the manifest names are written.
    const bool drawn = wanted || leads || (everyPicture_ && draw_ != nullptr) || mapRedrawn ||
                       (smoothEvery_ && draw_ != nullptr && classicView);

    // The smooth driver's picture: every picture while classic smooth is shown, else the manifest's with
    // --pictures' smooth pictures.
    const bool smoothNow = draw_ != nullptr && smoothPicture_ != nullptr && (smoothEvery_ || (smoothSteps_ && wanted));
    const bool smoothWorld = smoothNow && snapshot_->viewDrawn && !classicView;
    const bool timed = wanted && timing_ && host_.ticksPerSecond() != 0;

    worldTicks_ = 0;
    overlayTicks_ = 0;
    smoothLatest_ = false;

    scene::OverlayState start{};
    Rasteriser raster; // the world's, then the overlay's

    aim(raster, target_);
    recorder_->reset();
    recorder_->keeps = keepEvery_ || wanted;

    const uint32_t seedBefore = draw_ != nullptr ? draw_->randomSeed() : 0;

    if (drawn)
    {
        start = drawPicture(world, raster, timed);
    }
    else if (snapshot_->viewDrawn)
    {
        keepMirrorPoses();
    }

    Rasteriser smoothRaster; // the smooth driver's 8-bit frame

    if (smoothWorld)
    {
        // From the random numbers classic flat's drawing of the picture began with, which then goes on as it left
        // them (its frames stay as they are); the overlay's list from the smooth world's state when only it draws.
        const uint32_t seedAfter = draw_->randomSeed();

        if (drawn)
        {
            draw_->setRandomSeed(seedBefore);
        }

        const scene::OverlayState smoothStart = drawSmoothWorld(world, smoothRaster);

        if (drawn)
        {
            draw_->setRandomSeed(seedAfter);
        }
        else
        {
            start = smoothStart;
        }
    }

    if (overlayData_->loaded)
    {
        const uint64_t before = timed ? host_.ticks() : 0;

        scene::buildOverlay(*overlay_, start, *overlayData_, scene_->cockpitPictures, scene_->views,
                            scene_->cockpitShown, world);

        // The radar screen's camera as this picture's overlay placed it (before, the snapshot held the last one's).
        scene_->takeScreenCamera();

        if (drawn)
        {
            drawOverlay(raster);
        }

        overlayTicks_ = timed ? host_.ticks() - before : 0;
    }

    if (smoothWorld)
    {
        drawSmoothOverlay(smoothRaster);
    }
    else if (smoothNow)
    {
        smoothFromFrame(drawn);
    }

    lastDrawn_ = drawn;
    pictured_ = true;

    if (timed)
    {
        const uint32_t step = snapshot_->step;

        if (times_.pictures == 0 || worldTicks_ > times_.worldSlowest)
        {
            times_.worldSlowest = worldTicks_;
            times_.worldSlowestStep = step;
        }

        if (times_.pictures == 0 || overlayTicks_ > times_.overlaySlowest)
        {
            times_.overlaySlowest = overlayTicks_;
            times_.overlaySlowestStep = step;
        }

        times_.worldAll += worldTicks_;
        times_.overlayAll += overlayTicks_;
        ++times_.pictures;
    }

    pending_ = wanted;
    world.frameClock.steps = steps;
}

void FlightPictures::turnCrater(const sim::World& world, size_t crater, int16_t heading)
{
    if (world.hitStore == nullptr || crater >= world.hitStore->craterCount)
    {
        return;
    }

    // Its entry in its cell: the same kind at the same place; of several the as many-th.
    const std::span<const sim::Crater> craters(world.hitStore->craters.data(), world.hitStore->craterCount);

    const auto placeOf = [](const sim::Crater& c)
    {
        constexpr int32_t kCellHalf = 0x10000;
        constexpr int32_t kCellMask = 0x1FFFF;

        return std::array<int32_t, 4>{(c.position.z >> 17) & 0xFFFF, (c.position.x >> 17) & 0xFFFF,
                                      ((c.position.z & kCellMask) - kCellHalf) >> 3,
                                      ((c.position.x & kCellMask) - kCellHalf) >> 3};
    };

    const std::array<int32_t, 4> place = placeOf(craters[crater]);
    size_t before = 0;

    for (size_t i = 0; i < crater; ++i)
    {
        before += craters[i].kind == craters[crater].kind && placeOf(craters[i]) == place ? 1u : 0u;
    }

    for (size_t c = 0; c < snapshot_->cellCount; ++c)
    {
        const scene::DrawnCell& cell = snapshot_->cells[c];

        if (static_cast<uint16_t>(cell.z) != place[0] || static_cast<uint16_t>(cell.x) != place[1])
        {
            continue;
        }

        for (uint32_t i = 0; i < cell.count; ++i)
        {
            scene::DrawnCellEntry& entry = snapshot_->cellEntries[cell.first + i];

            if ((entry.kind & 0x1FF) == craters[crater].kind && entry.z == place[2] && entry.x == place[3] &&
                before-- == 0)
            {
                entry.heading = heading;
                return;
            }
        }
    }
}

void FlightPictures::aim(Rasteriser& raster, std::span<uint8_t> target) const
{
    raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), width_});
    raster.setClipRect(ClipRect{0, 0, static_cast<int16_t>(width_ - 1), static_cast<int16_t>(height_ - 1)});
}

void FlightPictures::placeView(WorldView& view, const scene::ViewCamera& camera) const
{
    const scene::ViewRect rect = small_ != nullptr ? smallRect(camera.rect) : camera.rect;

    view.left = rect.left;
    view.top = rect.top;
    view.width = rect.width;
    view.height = rect.height;
    view.right = rect.right;
    view.bottom = rect.bottom;
}

void FlightPictures::stampInto(std::span<uint8_t> target, int32_t x, int32_t y, const data::MapTables& map) const
{
    if (small_ == nullptr)
    {
        stampFace(target, width_, x, y, map);
        return;
    }

    Rasteriser raster;

    aim(raster, target);
    small_->stamp(raster, x, y);
}

scene::OverlayState FlightPictures::drawPicture(const sim::World& world, Rasteriser& raster, bool timed)
{
    const bool kept = snapshot_->viewDrawn && !snapshot_->worldDrawn &&
                      (snapshot_->view == scene::ViewKind::Map || snapshot_->view == scene::ViewKind::Clock);

    if (kept)
    {
        // The map's kept picture, the clock's: copied over the frame.
        worldItems_ = 0;

        const bool have = backgroundView_ == snapshot_->view;

        if (have)
        {
            core::copyBytes(target_.data(), background_.data(), target_.size());
        }
        else
        {
            core::setBytes(target_.data(), 0, target_.size());
        }

        Primitive restore;

        restore.kind = PrimitiveKind::Restore;
        restore.clip = ClipRect{0, 0, static_cast<int16_t>(width_ - 1), static_cast<int16_t>(height_ - 1)};
        restore.hash = recorder_->keeps ? primitiveHash(target_) : 0u;
        recorder_->add(restore);

        return scene::OverlayState{};
    }

    const scene::OverlayState start = drawWorld(world, raster, timed);

    if (snapshot_->viewDrawn && snapshot_->view == scene::ViewKind::Map)
    {
        // The map's world drawn again: its face stamped, the picture kept.
        stampInto(target_, kMapStampX, kMapStampY, world.game.map);

        Primitive stamp;

        stamp.kind = PrimitiveKind::Stamp;
        stamp.clip = ClipRect{0, 0, static_cast<int16_t>(width_ - 1), static_cast<int16_t>(height_ - 1)};
        stamp.x = kMapStampX;
        stamp.y = kMapStampY;
        recorder_->add(stamp);
        core::copyBytes(background_.data(), target_.data(), background_.size());
        backgroundView_ = scene::ViewKind::Map;
        ++backgroundVersion_;
    }

    return start;
}

std::span<const Primitive> FlightPictures::worldWith(const sim::World& world, uint32_t count)
{
    Rasteriser raster;

    aim(raster, target_);
    recorder_->reset();
    recorder_->keeps = true;
    draw_->setRandomCount(count);
    drawWorld(world, raster, false);

    return recorder_->primitives();
}

scene::OverlayState FlightPictures::drawWorld(const sim::World& world, Rasteriser& raster, bool timed)
{
    if (!snapshot_->viewDrawn)
    {
        core::setBytes(target_.data(), 0, target_.size()); // without a subject nothing of the world
        return scene::OverlayState{};
    }

    drawWorldInto(world, raster, target_, recorder_, PaintDriver::Software, timed);
    worldItems_ = static_cast<int32_t>(recorder_->primitives().size());

    const Camera& camera = draw_->camera();

    worldCamera_ = {camera.view.originX, camera.view.originY, camera.scale, camera.halfWidth, camera.halfHeight};

    if (recorder_->keeps)
    {
        core::copyBytes(world_.data(), target_.data(), world_.size());
    }

    return recorder_->end;
}

void FlightPictures::drawWorldInto(const sim::World& world, Rasteriser& raster, std::span<uint8_t> target,
                                   PrimitiveSink* sink, PaintDriver driver, bool timed)
{
    const scene::ViewCamera& c = snapshot_->camera;
    WorldView view;

    placeView(view, c);

    // The world's rectangle is not cleared: where the world draws nothing, a part of the top row, the original's
    // pictures before stay, as here (verification.md "The pictures' ratchet"). Below it only the overlay draws.
    for (int32_t y = view.bottom + 1; y >= 0 && y < static_cast<int32_t>(height_); ++y)
    {
        core::setBytes(target.data() + static_cast<size_t>(y) * width_, 0, width_);
    }

    aim(raster, target);

    // The world drawn as the original's DrawScene draws it into the 3D world's frame.
    const sim::TimeOfDayState& t = snapshot_->timeOfDay;

    view.pose = c.pose;
    view.cornerLeft = c.corners.left;
    view.cornerTop = c.corners.top;
    view.cornerRight = c.corners.right;
    view.cornerBottom = c.corners.bottom;
    view.cornerDistance = c.corners.distance;
    view.cameraFlags = t.cameraFlags;
    view.sunDirection = t.sunDirection;
    view.sunLight = t.sunLight;
    view.ambient = t.ambient;
    view.sunHeight = t.sunHeight;
    view.cloudLayer = world.cloudLayer;
    view.cloudHeight = world.atmosphere.cloudHeight;
    view.clouds = snapshot_->clouds;
    view.objects = std::span<const scene::DrawnObject>(snapshot_->objects.data(), snapshot_->objectCount);
    view.trails = std::span<const scene::DrawnTrail>(snapshot_->trails.data(), snapshot_->trailCount);
    view.plumes = std::span<const scene::DrawnPlume>(snapshot_->plumes.data(), snapshot_->plumeCount);
    view.cells = std::span<const scene::DrawnCell>(snapshot_->cells.data(), snapshot_->cellCount);
    view.cellEntries = std::span<const scene::DrawnCellEntry>(snapshot_->cellEntries.data(), snapshot_->cellEntryCount);
    view.unitWords = std::span<const int16_t>(snapshot_->unitWords.data(), snapshot_->unitWordCount);
    view.hiddenId = snapshot_->view == scene::ViewKind::Cockpit ? scene_->views.subject.id() : uint16_t{0};
    view.clock = world.clock;
    view.objectDetail = objectDetail_;

    // Under the smooth driver the map's tiles are those the original reads under its OpenGL driver, their polygons cut
    // convex, the cockpit's software picture's too (render-classic.md "Classic smooth: the map's polygons cut convex").
    draw_->setConvexTiles(driver != PaintDriver::Software && smoothDriver_ != nullptr ? &smoothDriver_->convexTiles()
                                                                                      : nullptr);

    Painter painter(raster, sink, driver);

    // The smooth driver's smoke flag outlives a picture (render-classic.md "Classic smooth").
    painter.setSmokeMarked(driver != PaintDriver::Software && smokeMarked_);

    const uint64_t before = timed ? host_.ticks() : 0;

    draw_->draw(view, painter);
    worldTicks_ = timed ? host_.ticks() - before : 0;

    if (driver != PaintDriver::Software)
    {
        smokeMarked_ = painter.smokeMarked();
    }
}

bool FlightPictures::makeSmooth()
{
    if (smoothPicture_ != nullptr)
    {
        return true;
    }

    if (recorder_ == nullptr || size_ == PictureSize::Small)
    {
        return false;
    }

    const std::span<SmoothVertex> vertices = array<SmoothVertex>(kSmoothVertices);
    const std::span<SmoothCommand> commands = array<SmoothCommand>(kSmoothCommands);
    const std::span<SmoothDriver::PicturePoint> points = array<SmoothDriver::PicturePoint>(kSmoothPicturePoints);
    const std::span<uint8_t> scratch = array<uint8_t>(kSmoothPictureFrame);
    const std::span<uint8_t> convexBytes = array<uint8_t>(kSmoothConvexBytes);
    const std::span<ConvexTiles::Entry> convexTable = array<ConvexTiles::Entry>(kSmoothConvexTiles);

    smoothFrame_ = array<uint8_t>(static_cast<size_t>(kWidth) * kHeight);

    SmoothPicture* picture = make<SmoothPicture>();
    SmoothDriver* driver = make<SmoothDriver>();

    if (vertices.empty() || commands.empty() || points.empty() || scratch.empty() || convexBytes.empty() ||
        convexTable.empty() || smoothFrame_.empty() || picture == nullptr || driver == nullptr)
    {
        fail("the smooth pictures have no memory");
        return false;
    }

    picture->setStorage(vertices, commands);
    driver->setStorage(points, scratch);
    driver->convexTiles().setStorage(convexBytes, convexTable);
    smoothDriver_ = driver;
    smoothPicture_ = picture;

    return true;
}

bool FlightPictures::drawSmooth(bool every)
{
    if (every && !makeSmooth())
    {
        return false;
    }

    smoothEvery_ = every;

    return true;
}

bool FlightPictures::drawSmoothAtSteps(bool steps)
{
    if (steps && !makeSmooth())
    {
        return false;
    }

    smoothSteps_ = steps;

    return true;
}

scene::OverlayState FlightPictures::drawSmoothWorld(const sim::World& world, Rasteriser& raster)
{
    // The cockpit view sets the software flag: every routine the software one's, the scene's choices the smooth
    // driver's, the 8-bit frame shown. Every other view drawn by the smooth driver's routines.
    smoothGl_ = snapshot_->view != scene::ViewKind::Cockpit;

    if (smoothGl_)
    {
        smoothPicture_->begin(snapshot_->palette, static_cast<uint16_t>(snapshot_->timeOfDay.cameraFlags),
                              *smoothDriver_);
    }

    SmoothSink sink(smoothGl_ ? smoothPicture_ : nullptr);

    drawWorldInto(world, raster, smoothFrame_, &sink, smoothGl_ ? PaintDriver::Smooth : PaintDriver::SmoothSoftware,
                  false);

    return sink.end;
}

void FlightPictures::drawSmoothOverlay(Rasteriser& raster)
{
    if (overlayData_->loaded)
    {
        scene::OverlayState carried{};
        scene::OverlayItem copy;

        for (size_t i = 0; i < overlay_->count(); ++i)
        {
            const scene::OverlayItem& item = inheriting(overlay_->item(i), carried, copy);

            if (item.kind == scene::OverlayKind::Scene)
            {
                // The radar screen's camera in the cockpit view, its software flag set (the GL path has no cockpit).
                if (!smoothGl_)
                {
                    drawScreenCamera(raster, PaintDriver::SmoothSoftware);
                }
            }
            else if (item.kind == scene::OverlayKind::Mirror)
            {
                // The mirrors too (only the cockpit view has them).
                if (!smoothGl_)
                {
                    carried = drawMirror(raster, item, PaintDriver::SmoothSoftware, nullptr);
                }
            }
            else if (smoothGl_)
            {
                smoothPicture_->overlayItem(item);
            }
            else
            {
                drawOverlayItem(raster, item);
            }
        }
    }

    if (!smoothGl_)
    {
        smoothShown_ = SmoothShown::Frame;
    }
    else
    {
        // Gl_present: nothing drawn shows the 8-bit frame, fewer than 6 calls keep the picture before.
        const uint32_t drawn = smoothPicture_->drawn();

        smoothShown_ = drawn == 0 ? SmoothShown::Frame : drawn < 6 ? SmoothShown::Kept : SmoothShown::Gl;

        if (smoothPicture_->full() && !smoothFullLogged_)
        {
            smoothFullLogged_ = true;
            host_.log("The smooth picture: more vertices than kept, the rest left out");
        }
    }

    smoothLatest_ = true;
    ++smoothVersion_;
}

void FlightPictures::smoothFromFrame(bool fromTarget)
{
    // The map's and the clock's are the software driver's (classic flat's picture); a view without a subject draws
    // nothing.
    for (size_t i = 0; i < smoothFrame_.size(); ++i)
    {
        smoothFrame_[i] = fromTarget ? target_[i] : uint8_t{0};
    }

    smoothGl_ = false;
    smoothShown_ = SmoothShown::Frame;
    smoothLatest_ = true;
    ++smoothVersion_;
}

bool FlightPictures::drawLatestSmooth(const sim::World& world)
{
    if (recorder_ == nullptr || draw_ == nullptr || !pictured_ || smoothPicture_ == nullptr)
    {
        return false;
    }

    if (smoothLatest_)
    {
        return true;
    }

    const bool classicView = snapshot_->view == scene::ViewKind::Map || snapshot_->view == scene::ViewKind::Clock;

    if (!snapshot_->viewDrawn)
    {
        smoothFromFrame(false);
    }
    else if (classicView)
    {
        smoothFromFrame(drawLatest(world));
    }
    else
    {
        Rasteriser raster;

        drawSmoothWorld(world, raster);
        drawSmoothOverlay(raster);
    }

    return true;
}

void FlightPictures::drawOverlay(Rasteriser& raster)
{
    // The overlay over the world: each item recorded as its call, then drawn; at the radar screen's marker its
    // camera's world instead, into the clip the items left (scene.md "The radar screen").
    // The items after a mirror inherit what its world's drawing left of the drawing state.
    std::array<Corner, scene::OverlayItem::kMaxCorners> corners{};
    scene::OverlayState carried{};
    scene::OverlayItem copy;

    if (small_ != nullptr)
    {
        small_->takeLight();
    }

    for (size_t i = 0; i < overlay_->count(); ++i)
    {
        const scene::OverlayItem& item = inheriting(overlay_->item(i), carried, copy);

        if (item.kind == scene::OverlayKind::Scene)
        {
            drawScreenCamera(raster, PaintDriver::Software);
            continue;
        }

        if (item.kind == scene::OverlayKind::Mirror)
        {
            carried = drawMirror(raster, item, PaintDriver::Software, recorder_);
            continue;
        }

        if (small_ != nullptr)
        {
            small_->draw(raster, item);
            continue;
        }

        if (recorder_->keeps)
        {
            recorder_->add(overlayPrimitive(item, corners));
        }

        drawOverlayItem(raster, item);
    }
}

// The fields of a world view that come from the snapshot alone (the cells, their objects and the units' words, the
// clock and the object detail), which both the view's camera and the radar screen's draw with.
void FlightPictures::worldViewOf(WorldView& view) const
{
    view.cells = std::span<const scene::DrawnCell>(snapshot_->cells.data(), snapshot_->cellCount);
    view.cellEntries = std::span<const scene::DrawnCellEntry>(snapshot_->cellEntries.data(), snapshot_->cellEntryCount);
    view.unitWords = std::span<const int16_t>(snapshot_->unitWords.data(), snapshot_->unitWordCount);
    view.cloudLayer = snapshot_->cloudLayer;
    view.cloudHeight = snapshot_->cloudHeight;
    view.clouds = snapshot_->clouds;
    view.clock = snapshot_->stepClock;
    view.objectDetail = objectDetail_;
}

// The radar screen's camera picture: the terrain through the screen's own camera, with the look's ground styles and
// the radar's colour ramps (the original's RadarScreen::drawCamera), into the screen's box. Under the smooth driver
// (its software flag set) with the map's tiles that driver reads, their polygons cut convex, as the cockpit's world;
// its primitives recorded only for classic flat's frame.
void FlightPictures::drawScreenCamera(Rasteriser& raster, PaintDriver driver)
{
    if (draw_ == nullptr || snapshot_ == nullptr || !snapshot_->screenDrawn)
    {
        return;
    }

    const scene::ViewCamera& c = snapshot_->screenCamera;
    WorldView view;

    worldViewOf(view);
    view.pose = c.pose;
    placeView(view, c);
    view.cornerLeft = c.corners.left;
    view.cornerTop = c.corners.top;
    view.cornerRight = c.corners.right;
    view.cornerBottom = c.corners.bottom;
    view.cornerDistance = c.corners.distance;

    // The radar camera's own scene: the terrain alone, its light and its sun the same at every picture.
    view.cameraFlags = kScreenCameraFlags;
    view.sunDirection = kScreenSunDirection;
    view.sunLight = kScreenSunLight;
    view.ambient = kScreenAmbient;
    view.radarCentre = snapshot_->screenCentre;
    view.radarScope = snapshot_->screenScope;
    view.distanceShift = snapshot_->screenDistanceShift;

    const bool smooth = driver != PaintDriver::Software && smoothDriver_ != nullptr;

    draw_->setConvexTiles(smooth ? &smoothDriver_->convexTiles() : nullptr);

    Painter painter(raster, smooth ? nullptr : recorder_, smooth ? driver : PaintDriver::Software);

    draw_->draw(view, painter);
}

void FlightPictures::drawMirrorWorld(Rasteriser& raster, size_t index, PaintDriver driver, PrimitiveSink* sink)
{
    const scene::MirrorCamera& m = snapshot_->mirrors[index];
    const scene::ViewCamera& c = m.camera;
    WorldView view;

    worldViewOf(view);
    view.pose = c.pose;
    placeView(view, c);
    view.cornerLeft = c.corners.left;
    view.cornerTop = c.corners.top;
    view.cornerRight = c.corners.right;
    view.cornerBottom = c.corners.bottom;
    view.cornerDistance = c.corners.distance;

    // Its camera's light, sun and flags as its choice synced them; the objects as the view's, the player's own
    // aircraft drawn only where its file says so, its model in the pose of the mirror's first drawing of it.
    view.cameraFlags = m.cameraFlags;
    view.sunDirection = m.sunDirection;
    view.sunLight = m.sunLight;
    view.ambient = m.ambient;
    view.sunHeight = snapshot_->timeOfDay.sunHeight;
    view.objects = std::span<const scene::DrawnObject>(snapshot_->objects.data(), snapshot_->objectCount);
    view.trails = std::span<const scene::DrawnTrail>(snapshot_->trails.data(), snapshot_->trailCount);
    view.plumes = std::span<const scene::DrawnPlume>(snapshot_->plumes.data(), snapshot_->plumeCount);
    view.hiddenId = m.showsPlayer ? uint16_t{0} : m.playerId;
    view.keptId = m.playerId;
    view.kept = &mirrorPlayerPose_[index];
    view.poseKept = &mirrorPoseKept_[index];
    view.firstStyleCleared = m.firstStyleCleared;

    const bool smooth = driver != PaintDriver::Software && smoothDriver_ != nullptr;

    draw_->setConvexTiles(smooth ? &smoothDriver_->convexTiles() : nullptr);

    Painter painter(raster, sink, smooth ? driver : PaintDriver::Software);

    painter.setOffscreen(true);
    draw_->draw(view, painter);
}

// Mirror_draw: the software target switched to the mirror's own picture with the view centre at 0 and the clip moved
// with it, its scene drawn, the target put back; then its picture copied into the frame through its spans, clipped
// by the clip in the mirror's own place. The original's slip kept: the copy goes on to the next row by one whenever
// the next span's row is past the one it is at, whatever that row is.
scene::OverlayState FlightPictures::drawMirror(Rasteriser& raster, const scene::OverlayItem& item, PaintDriver driver,
                                               PrimitiveSink* sink)
{
    const size_t index = static_cast<size_t>(item.count);

    if (draw_ == nullptr || snapshot_ == nullptr || index >= snapshot_->mirrors.size())
    {
        return item.state;
    }

    const scene::MirrorCamera& m = snapshot_->mirrors[index];
    const std::span<uint8_t> picture = mirrorPictures_[index];

    if (!m.drawn || m.file == nullptr || picture.empty())
    {
        return item.state;
    }

    const data::MirrorFile& file = *m.file;

    // ViewBox_push: the item's centre and clip; in a small picture at their small places, the mirror's own picture and
    // its spans made small with them.
    std::span<const data::MirrorSpan> spans(file.spans.data(), file.spanCount);
    std::array<data::MirrorSpan, data::kMirrorSpansMax> small;
    int16_t centreX = item.state.centreX;
    int16_t centreY = item.state.centreY;
    int32_t stride = m.stride;
    ClipRect frameClip{item.state.clip.x1, item.state.clip.y1, item.state.clip.x2, item.state.clip.y2};

    if (small_ != nullptr)
    {
        spans = smallSpans(spans, centreX, centreY, small);
        centreX = static_cast<int16_t>(smallPlace(centreX));
        centreY = static_cast<int16_t>(smallPlace(centreY));
        stride = (smallPlace(stride) + 3) & ~3;
        frameClip = smallClip(frameClip);
    }

    const Target frame = raster.target();

    raster.setTarget({picture.data(), static_cast<uint32_t>(picture.size()), static_cast<uint16_t>(stride)});
    raster.setViewCentre(0, 0);
    raster.setClipRect({core::x86::sub(frameClip.x1, centreX), core::x86::sub(frameClip.y1, centreY),
                        core::x86::sub(frameClip.x2, centreX), core::x86::sub(frameClip.y2, centreY)});

    NoteSink noted(sink, item.state);

    drawMirrorWorld(raster, index, driver, &noted);

    const ClipRect local = raster.clipRect();

    raster.setTarget(frame);
    raster.setViewCentre(centreX, centreY);
    raster.setClipRect(frameClip);

    // The copy, as the original's: from the mirror's row at the clip's top, into the frame's row at its own clip's top.
    copySpans(spans, picture, stride, frame, frameClip.y1, centreX, local);

    return noted.end;
}

void FlightPictures::keepMirrorPoses()
{
    if (draw_ == nullptr || snapshot_ == nullptr)
    {
        return;
    }

    for (size_t i = 0; i < snapshot_->mirrors.size(); ++i)
    {
        const scene::MirrorCamera& m = snapshot_->mirrors[i];

        if (!m.drawn || !m.showsPlayer || mirrorPoseKept_[i] || mirrorPictures_[i].empty())
        {
            continue;
        }

        Rasteriser raster;

        raster.setTarget({mirrorPictures_[i].data(), static_cast<uint32_t>(mirrorPictures_[i].size()),
                          static_cast<uint16_t>(m.stride)});
        raster.setClipRect({0, 0, static_cast<int16_t>(m.file->head.width), static_cast<int16_t>(m.file->head.height)});

        const uint32_t seed = draw_->randomSeed();

        drawMirrorWorld(raster, i, PaintDriver::Software, nullptr);
        draw_->setRandomSeed(seed);
    }
}

bool FlightPictures::drawLatest(const sim::World& world)
{
    if (recorder_ == nullptr || draw_ == nullptr || !pictured_)
    {
        return false;
    }

    if (lastDrawn_ && recorder_->keeps)
    {
        return true;
    }

    // The world now; the overlay as the picture made it (from an empty start: no world was drawn then).
    Rasteriser raster;

    aim(raster, target_);
    recorder_->reset();
    recorder_->keeps = true;
    drawPicture(world, raster, false);

    if (overlayData_->loaded)
    {
        drawOverlay(raster);
    }

    lastDrawn_ = true;

    return true;
}

void FlightPictures::pictureEnd(sim::World& world, bool coloursChanged)
{
    if (recorder_ == nullptr)
    {
        return;
    }

    scene_->pictureEnd(world, coloursChanged);

    if (pending_)
    {
        pending_ = false;
        writeFrame(world);
    }
}

bool FlightPictures::frameHead(const sim::World& world, data::FrameWriter& writer, bool withCamera)
{
    using data::TraceType;
    data::FrameInputs inputs;

    scene::addFrameInputs(*snapshot_, inputs);

    if (withCamera)
    {
        // The renderer's camera of the 3D world: its scale, half sizes and view centre; the world's primitives.
        const WorldCamera& camera = worldCamera_;

        inputs.add("view.centre.x", TraceType::I16, camera.originX);
        inputs.add("view.centre.y", TraceType::I16, camera.originY);
        inputs.add("camera.scale.x", TraceType::I16, camera.scale.x);
        inputs.add("camera.scale.y", TraceType::I16, camera.scale.y);
        inputs.add("camera.scale.z", TraceType::I16, camera.scale.z);
        inputs.add("camera.half.width", TraceType::I16, camera.halfWidth);
        inputs.add("camera.half.height", TraceType::I16, camera.halfHeight);
        inputs.add("world.items", TraceType::U32, worldItems_);
    }

    const data::TraceProperty properties[] = {{"writer", writer_},
                                              {"flight", world.playing ? "track" : "mission"},
                                              {"flight.file", flightFile_},
                                              {"mode", data::missionVersionText(world.version)}};
    const data::FrameHeadSpec head{width_, height_, target_, &snapshot_->palette, properties, &inputs};

    return writer.begin(head) == data::FrameWriteError::None;
}

void FlightPictures::writeFrame(const sim::World& world)
{
    std::array<char, 64> name{};
    const size_t length = data::frameFileName(snapshot_->step, view_, name);
    const std::string_view fileName(name.data(), length);

    if (recorder_->full)
    {
        fail(fileName, ": more primitives than the pictures keep");
        return;
    }

    BufferSink sink(frameBytes_);
    data::FrameWriter writer(sink);
    const data::FrameWriteError result = wholeFrame(world, writer);

    if (result != data::FrameWriteError::None)
    {
        fail(fileName, ": the frame cannot be made: ", data::frameWriteErrorText(result));
        return;
    }

    if (!output_->write(fileName, sink.bytes()))
    {
        fail(fileName, ": cannot be written");
        return;
    }

    // Its digest, as sha256sum writes it.
    const data::Sha256Digest digest = data::Sha256::of(sink.bytes());
    std::array<char, 64> hex{};

    for (size_t i = 0; i < digest.size(); ++i)
    {
        hex[2 * i] = "0123456789abcdef"[digest[i] >> 4];
        hex[2 * i + 1] = "0123456789abcdef"[digest[i] & 15];
    }

    Text line;

    line << std::string_view("step ") << static_cast<uint64_t>(snapshot_->step);

    if (!view_.empty())
    {
        line << std::string_view(" view ") << view_;
    }

    line << std::string_view("\n");

    if (!append(manifestOut_, manifestLength_, line.view()) ||
        !append(digests_, digestsLength_, std::string_view(hex.data(), hex.size())) ||
        !append(digests_, digestsLength_, "  ") || !append(digests_, digestsLength_, fileName) ||
        !append(digests_, digestsLength_, "\n"))
    {
        fail("more frames than the manifest's list keeps");
        return;
    }

    ++written_;
}

data::FrameWriteError FlightPictures::wholeFrame(const sim::World& world, data::FrameWriter& writer)
{
    // Without the 3D world (the map's kept picture, the clock) no camera and no world's picture, as the recorder.
    // A small one: the picture alone (the overlay's calls are the original size's).
    frameHead(world, writer, snapshot_->worldDrawn);

    if (small_ != nullptr)
    {
        return writer.finish();
    }

    if (snapshot_->worldDrawn)
    {
        writer.writeWorld(world_);
    }

    writer.writeKinds(framePrimitiveKinds());

    std::array<uint8_t, 4 * kFramePrimitiveMaxPoints> points{};

    for (const Primitive& primitive : recorder_->primitives())
    {
        data::FrameValues values;
        size_t pointBytes = 0;

        if (framePrimitiveRecord(primitive, values, points, pointBytes))
        {
            writer.writeItem(static_cast<uint16_t>(primitive.kind), values.bytes(),
                             std::span<const uint8_t>(points.data(), pointBytes));
        }
    }

    return writer.finish();
}

bool FlightPictures::writeLatestFrame(const sim::World& world, data::TraceSink& sink, std::string_view& why)
{
    if (!drawLatest(world))
    {
        why = "no picture to draw yet";
        return false;
    }

    if (recorder_->full)
    {
        why = "more primitives than the pictures keep";
        return false;
    }

    data::FrameWriter writer(sink);
    const data::FrameWriteError result = wholeFrame(world, writer);

    if (result != data::FrameWriteError::None)
    {
        why = data::frameWriteErrorText(result);
        return false;
    }

    return true;
}

bool FlightPictures::writeShownFrame(const sim::World& world, data::TraceSink& sink)
{
    data::FrameWriter writer(sink);

    frameHead(world, writer, false);

    const data::FrameWriteError result = writer.finish();

    if (result != data::FrameWriteError::None)
    {
        fail("the frame cannot be made: ", data::frameWriteErrorText(result));
        return false;
    }

    return true;
}

void FlightPictures::logTimes()
{
    const uint64_t perSecond = host_.ticksPerSecond();

    if (!timing_ || perSecond == 0 || times_.pictures == 0)
    {
        return;
    }

    // In microseconds, written as milliseconds with three places.
    Text line;

    line << std::string_view("Pictures timed: ") << static_cast<uint64_t>(times_.pictures)
         << std::string_view(", the world the slowest ");
    line.thousandths(times_.worldSlowest * 1000000 / perSecond);
    line << std::string_view(" ms (step ") << static_cast<uint64_t>(times_.worldSlowestStep)
         << std::string_view("), on average ");
    line.thousandths(times_.worldAll * 1000000 / perSecond / times_.pictures);
    line << std::string_view(" ms; the overlay the slowest ");
    line.thousandths(times_.overlaySlowest * 1000000 / perSecond);
    line << std::string_view(" ms (step ") << static_cast<uint64_t>(times_.overlaySlowestStep)
         << std::string_view("), on average ");
    line.thousandths(times_.overlayAll * 1000000 / perSecond / times_.pictures);
    line << std::string_view(" ms");
    host_.log(line.view());
}

bool FlightPictures::finish()
{
    logTimes();

    if (errorLength_ != 0)
    {
        return false;
    }

    if (manifest_ == nullptr)
    {
        return true;
    }

    const auto bytes = [](std::span<char> text, size_t length)
    { return std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), length); };

    if (!output_->write("manifest.txt", bytes(manifestOut_, manifestLength_)))
    {
        fail("manifest.txt: cannot be written");
        return false;
    }

    if (!output_->write("digests.txt", bytes(digests_, digestsLength_)))
    {
        fail("digests.txt: cannot be written");
        return false;
    }

    return true;
}

} // namespace reborn::render::classic
