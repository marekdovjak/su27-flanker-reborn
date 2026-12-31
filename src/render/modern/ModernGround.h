// The modern picture's ground (.claude/docs/render-modern.md "The ground"): the map's chunks (a region with its
// sub-blocks and cells, scene's GroundChunkBuilder) as GPU meshes kept in a cache of their own, read ahead around the
// camera and built a little at each refresh; drawn in each depth pass: the ground at sea level in its layers' order
// without depth (nothing lies below it), the meshes with depth over it, the dots near the camera between. The reach the
// original's by the altitude times the ground's distance; the look smooth (the meshes shaded by height and lit by the
// sun, the patterns mixed, haze to the horizon's colour, the sea on past the map's last regions) or flat (the
// original's colours, patterns and sets of faces). OpenGL ES 2.0's features only.
#pragma once

#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/gl/Gl.h"
#include "render/modern/GroundCells.h"
#include "render/modern/HillRelief.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/PackedCorners.h"
#include "render/modern/PictureFade.h"
#include "render/modern/SeaLook.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/GroundMeshes.h"
#include "scene/TerrainBlocks.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace reborn::sim
{
class MapFiles;
}

namespace reborn::scene
{
struct FrameSnapshot;
}

namespace reborn::render::modern
{

// What the ground did in the last picture.
struct GroundReport
{
    uint32_t chunksKept = 0;       // the cache's chunks (absent ones included)
    uint32_t chunksWanted = 0;     // around the camera
    uint32_t chunksPending = 0;    // wanted and not built yet
    uint32_t chunksDrawn = 0;      // drawn in some depth pass
    uint32_t stepsBuilt = 0;       // the build's steps in this picture (a region's tile, a sub-block, an upload)
    int64_t buildUs = -1;          // their CPU time by the clock given (setClock), µs; -1 without a clock
    uint32_t chunksMade = 0;       // since the start
    uint32_t contestedOrdered = 0; // the chunks whose contested faces' order changed with the eye
    uint32_t dots = 0;             // the dots near the camera
    uint32_t seaSquares = 0;       // the smooth look's sea past the map's last regions: the regions' squares
    bool farSea = false;           // the sea from the ground's reach to the horizon was drawn
    float reach = 0.0f;            // the sub-blocks' and the meshes' reach (metres): the haze's end in the smooth look
    scene::GroundCounts counts{};  // the chunks made so far, added up
    // The horizon the ground's cut and haze were taken from: the view's camera the picture's camera was placed from
    // (the smooth motion's, as the backdrop's).
    SkyElevation horizon{};
    int32_t viewAltitude = 0;
};

class ModernGround
{
public:
    // The chunks kept (the map of SCE 1.5 has 152 regions; a picture wants at most 17 x 17).
    static constexpr size_t kChunks = 320;
    static constexpr int32_t kMaxRings = scene::GroundSquares::kMaxRings;
    static constexpr size_t kMaxParts = 8;
    static constexpr size_t kMaxLayers = 16; // of a chunk's contested faces (the lowest hold the rest)
    static constexpr size_t kMaxDots = 24 * 64;
    static_assert(kMaxDots >= scene::GroundSquares::kMaxSquares); // the dots' quads' indices serve the sea's too
    // The steps that read a block or upload a chunk at each picture (the others are cheap).
    static constexpr uint32_t kHeavySteps = 1;
    static constexpr uint64_t kBuildBudgetUs = 500; // a picture's building, with a clock: no step begun past it

    ModernGround() = default;
    ModernGround(const ModernGround&) = delete;
    ModernGround& operator=(const ModernGround&) = delete;
    ~ModernGround();

    // `smoothAlone`: without what only the flat look needs.
    bool create(const gl::Functions& functions, char* log, size_t logSize, bool smoothAlone = false);
    void destroy();

    void setTables(const data::PictureTables& tables);

    // The eye's way since the fade's beginning and the picture's time (render-modern.md "The fade"): in the smooth look
    // the tiles and the meshes come and go by it, a region made while one flies comes in; a Fade not on: at once.
    void setFade(const Fade& fade, uint64_t nowUs = 0)
    {
        fade_ = fade;
        fadeNowUs_ = nowUs;
    }

    // The night's points as glowing lamps in the smooth look (render-modern.md "The night's lights").
    void setLamps(bool on)
    {
        lampsOn_ = on;
    }

    // The map's blocks (the flight's map library); null: no ground. Forgets every chunk.
    void setMapFiles(sim::MapFiles* files);
    // The ground's distance: the original's reach times this (1 to 64).
    void setDistance(uint32_t multiplier);
    void setLook(Look look);
    // The relief of the hills in the smooth look (render-modern.md "The hills' relief"; off is the default). Between
    // off and another the chunks are made anew, each drawn as it was until it is. False (`log` filled) when it cannot
    // be drawn: it is off then.
    bool setRelief(Relief relief, char* log = nullptr, size_t logSize = 0);

    Relief relief() const
    {
        return relief_;
    }

    // The sea's look in the smooth look (render-modern.md "The sea"; off is the default). False (`log` filled) when it
    // cannot be drawn: it is off then.
    bool setSea(Sea sea, char* log = nullptr, size_t logSize = 0);

    Sea sea() const
    {
        return seaLook_;
    }

    // The flight's time at the picture's moment (seconds): the waves drift with it.
    void setMoment(double seconds)
    {
        moment_ = seconds;
    }

    // A clock of µs the building is timed by (the report's buildUs); null: not timed.
    void setClock(uint64_t (*clock)())
    {
        timer_ = clock;
    }

    // With a clock: no step of a picture's building begun past so many µs (kBuildBudgetUs unless told otherwise), nor
    // after so many of the heavy ones.
    void setBuildBudget(uint64_t us, uint32_t heavySteps = kHeavySteps)
    {
        buildBudgetUs_ = us;
        heavySteps_ = heavySteps;
    }

    // Before setMapFiles: the regions in cells, a picture sends the chip those its view may show (GroundCells.h); off
    // (the default): whole regions, from the chip's own memory.
    void setCells(bool on)
    {
        inCells_ = on;
    }

    // Before setMapFiles: the regions' corners in the smallest types that hold them (PackedCorners.h; the default), or
    // as they are made: the same picture from twice the chip's memory, for a comparison.
    void setPacked(bool on)
    {
        packs_ = on;
    }

    // Before a picture's depth passes: the chunks around the camera chosen, built a little (`complete`: every one
    // wanted, before the picture), the dots near the camera made, the horizon's cut and haze taken from `view` (the
    // view's camera `camera` was placed from: the smooth motion's at the picture's moment, the backdrop's).
    void prepare(const ModernCamera& camera, const scene::ViewCamera& view, const scene::FrameSnapshot& snapshot,
                 bool complete);
    // In a depth pass (its depth cleared): the ground at sea level, the dots, the meshes; `camera` the one prepared.
    void draw(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
              bool covered = false);

    // The radar screen's look (render-modern.md "The radar screen"): its ground styles, whose colours stand in for
    // the view's in the palette the ground draws through, so the chunks keep the colours they were built with; and its
    // camera's flags, the terrain alone as the original's screen draws it (no dots, no points, no style 1 dots,
    // every style filled), the view's meshes kept (this renderer's more detail). None puts the frame's own palette
    // and the view's flags back.
    void setScreenLook(const std::array<data::GroundStyleRecord, data::kGroundStyles>* styles)
    {
        styleColours_ = styles;
    }

    const GroundReport& report() const
    {
        return report_;
    }

private:
    // The camera's flags the ground reads: the view's, or with the screen's look the screen's (setScreenLook).
    uint16_t cameraFlags(const scene::FrameSnapshot& snapshot) const;

    const std::array<data::GroundStyleRecord, data::kGroundStyles>* styleColours_ = nullptr;

    struct Chunk;

    struct Part
    {
        gl::GLuint vertices = 0;
        PackedLayout layout{};        // how they lie in it
        gl::GLuint indices = 0;       // none: the part is in cells
        GroundCells* cells = nullptr; // none: null
        int32_t count = 0;
        bool mesh = false;
    };

    // Of a pass drawn in cells: a part's indices in the list sent.
    struct Chosen
    {
        const Chunk* chunk = nullptr;
        const Part* part = nullptr;
        size_t first = 0;
        size_t count = 0;
        size_t whole = 0; // the meshes' first ones, neither coming nor going
    };

    // A chunk's contested faces (scene.md "The ground's meshes"): their part of the meshes, its indices put in the
    // order of the faces' layers seen from the picture's eye when it differs from the order they hold.
    struct Contested
    {
        ~Contested();
        size_t faceCount = 0;
        size_t rivalCount = 0;
        size_t indexCount = 0;
        scene::ContestedFace* faces = nullptr;
        scene::FaceRivals* rivals = nullptr;
        uint8_t* layers = nullptr;  // each face's in the order held
        uint16_t* source = nullptr; // the part's indices, a face's together
        gl::GLuint vertices = 0;
        PackedLayout layout{};
        gl::GLuint indices = 0;
        std::array<int32_t, kMaxLayers> ends{}; // the indices up to each layer's end
        size_t layerCount = 0;
        bool fixed = false;     // the order held is the smooth look's, the same from everywhere
        uint32_t orderedAt = 0; // the picture they were last looked at
        Vec3 low;               // their box (metres from the chunk's centre)
        Vec3 high;
    };

    struct Chunk
    {
        bool used = false;
        bool built = false;
        bool again = false; // built for the relief of before: drawn so until it is made anew
        bool present = false;
        uint16_t z = 0;
        uint16_t x = 0;
        uint32_t lastUse = 0;
        bool wanted = false;
        float distance = 0.0f; // from the eye, m: the nearest is built first
        float highest = 0.0f;
        uint64_t madeUs = 0; // when it was made while fading (0: made before a picture)
        std::array<Part, kMaxParts> parts{};
        size_t partCount = 0;
        Contested* contested = nullptr; // none: null
    };

    struct Scratch;
    struct Hills;
    struct Water;

    Chunk* find(uint16_t z, uint16_t x);
    Chunk* take(uint16_t z, uint16_t x);
    void freeChunk(Chunk& chunk);
    void freeParts(Chunk& chunk);
    int32_t buildStep(); // 0 idle, 1 a block absent, 2 a block read or a chunk uploaded
    bool lookBeside(const Chunk& chunk);
    size_t joinHills();
    bool makeHills(char* log, size_t logSize);
    void freeHills(bool all = true);
    bool makeSea(char* log, size_t logSize);
    void freeSea(bool all = true);
    void lookForSea(bool complete);
    uint32_t dotsOnWater(uint16_t flags, int32_t tileZ, int32_t tileX);
    void drawFarSea(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
                    bool covered);
    void drawQuads(size_t count) const;
    void upload(Chunk& chunk);
    // The contested faces' part made; false (nothing made) when it does not fit: they are drawn as the others then.
    bool uploadContested(Chunk& chunk, std::span<const uint32_t> indices, size_t vertexCount);
    void layerContested();
    void orderContested(const Chunk& chunk, const core::fixed::Vector3i& eye);
    bool visible(const ModernCamera& camera, const Chunk& chunk, const DepthPass& pass) const;
    GroundCells* cellsOf(std::span<const scene::GroundVertex> vertices, std::span<const uint16_t> indices, bool meshes);
    GroundView viewOf(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
                      const Chunk& chunk) const;
    core::fixed::Vector3i chunkCentre(const Chunk& chunk) const;
    void makeDots(const ModernCamera& camera, const scene::FrameSnapshot& snapshot);
    // The style of the topmost polygon at a place (the tiles at sea level); -1: none, the ground's band.
    int32_t topmostStyle(uint16_t flags, int32_t z, int32_t x);
    uint8_t underFirstDot(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, int32_t z, int32_t x);
    void takeHorizon(const ModernCamera& camera, const scene::ViewCamera& view, const scene::FrameSnapshot& snapshot);
    // The programs (render-modern.md "The ground's programs"): the flat look's, and the smooth look's, each for a part.
    enum class ProgramKind : uint8_t
    {
        Flat,
        Level,       // the ground at sea level, no points on it
        LevelPoints, // with its points
        LevelLamps,  // with its points glowing
        Meshes,      // those neither coming nor going
        MeshesCome,
        Dots,  // the ones near the camera
        Hills, // the two of the meshes with the hills' relief
        HillsCome,
        Sea, // the three of the level with the sea's look
        SeaPoints,
        SeaLamps,
        FarSea // from the ground's reach to the horizon
    };
    static constexpr size_t kPlainPrograms = 7; // made always
    static constexpr size_t kPrograms = 13;
    struct Uniforms;
    void use(ProgramKind kind, const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass);
    void setUniforms(const Uniforms& u, const ModernCamera& camera, const scene::FrameSnapshot& snapshot);
    // The picture's points are glowing lamps (at night, in the smooth look; never on the radar screen).
    bool glowing(const scene::FrameSnapshot& snapshot) const;
    void attributes(gl::GLuint buffer, const PackedLayout& layout);
    void attributes(const PackedLayout& layout, const gl::StreamBuffer* stream);
    // Corners into the buffer bound, packed over themselves; how they lie in it.
    PackedLayout store(std::span<scene::GroundVertex> corners);

    bool fades() const
    {
        return fade_.on && look_ == Look::Smooth;
    }

    // How much of a chunk shows: less than 1 for a moment after it was made while one flies.
    float shareOf(const Chunk& chunk) const;

    const gl::Functions* gl_ = nullptr;
    bool haveTables_ = false;
    data::PictureTables tables_{};
    scene::GroundLayers layers_{};
    sim::MapFiles* files_ = nullptr;
    std::optional<scene::TerrainBlocks> blocks_;
    uint32_t multiplier_ = 4;
    Look look_ = Look::Smooth;
    bool lampsOn_ = false;
    Fade fade_{};
    uint64_t fadeNowUs_ = 0;
    uint64_t madeUs_ = 0; // what a chunk finished now is given (Chunk::madeUs)
    GroundReport report_{};
    scene::GroundCounts made_{};
    uint64_t buildBudgetUs_ = kBuildBudgetUs;
    uint32_t heavySteps_ = kHeavySteps;
    uint32_t clock_ = 0; // the pictures prepared (a chunk's last use)
    uint64_t (*timer_)() = nullptr;
    uint32_t chunksMade_ = 0;

    std::array<Chunk, kChunks> chunks_;
    Chunk* building_ = nullptr; // the chunk being made, its next step
    int32_t buildStep_ = 0;
    Scratch* scratch_ = nullptr;
    Relief relief_ = Relief::Off;
    Hills* hills_ = nullptr; // with the relief and its programs made; none: null
    gl::GLuint reliefTile_ = 0;
    Sea seaLook_ = Sea::Off;
    Water* water_ = nullptr; // with the sea's look and its programs made; none: null
    double moment_ = 0.0;

    // The cells: the list of indices sent for a pass, room for a chunk's most.
    static constexpr size_t kListIndices = scene::GroundChunkBuilder::kChunkIndices;
    static constexpr size_t kMaxChosen = 256;
    bool inCells_ = false;
    bool packs_ = true;
    uint16_t* list_ = nullptr;
    gl::StreamBuffer listStream_;    // the list
    gl::StreamBuffer ownListStream_; // of a part it had no room for
    std::array<Chosen, kMaxChosen> chosen_{};

    // This picture's numbers.
    scene::GroundReach reach_{};
    float meshReach_ = 0.0f;
    std::array<Chunk*, (2 * kMaxRings + 1) * (2 * kMaxRings + 1)> drawn_{};
    size_t drawnCount_ = 0;
    std::array<bool, (2 * kMaxRings + 1) * (2 * kMaxRings + 1)> shownAny_{};
    std::array<scene::GroundVertex, 4 * kMaxDots> dots_;
    size_t dotVertices_ = 0;
    uint8_t dotColour_ = 0;
    scene::GroundSquares squares_{};
    std::array<Chunk*, scene::GroundSquares::kMaxSquares> squareChunks_{};
    std::array<scene::GroundVertex, 4 * scene::GroundSquares::kMaxSquares> sea_;
    size_t seaVertices_ = 0;
    core::fixed::Vector3i seaEye_{};
    data::Rgb haze_{}; // the smooth look's haze colour (the ground's at the horizon)

    gl::StreamBuffer dotStream_;
    gl::StreamBuffer seaStream_;
    std::array<uint16_t, 6 * kMaxDots> quads_{}; // the corners of both, two triangles a quad
    gl::GLuint quadIndices_ = 0;                 // the same, where a draw reads only buffers
    bool seaSent_ = false;                       // this picture's
    bool dotsSent_ = false;
    bool farSeaPassed_ = false; // its pass, this picture's first

    // The frame's palette in a texture: the view's, and the one with the screen's look (setScreenLook).
    struct PaletteTexture
    {
        gl::GLuint texture = 0;
        bool set = false;
        const std::array<data::GroundStyleRecord, data::kGroundStyles>* styles = nullptr; // whose it holds
        data::FramePalette palette{};
    };

    std::array<PaletteTexture, 2> palettes_{};

    struct Uniforms
    {
        gl::GLint matrix = -1, offset = -1, reach = -1, meshes = -1, flags = -1, farStyles = -1, patternRows = -1,
                  patternShare = -1, shades = -1, shadeBase = -1, sun = -1, light = -1, pixel = -1, horizon = -1,
                  target = -1, hazeColour = -1, palette = -1, under = -1, lamps = -1, before = -1, reachBefore = -1,
                  made = -1, tiled = -1, tile = -1, strength = -1, waterColours = -1, skyLow = -1, skyHigh = -1,
                  seaHaze = -1, glint = -1, waves = -1, waveEye = -1, windEye = -1, mask = -1, maskEye = -1;
    };

    struct Program
    {
        void findUniforms(const gl::Functions& f);
        gl::GLuint id = 0;
        Uniforms u{};
        uint8_t reads = 0;   // the corner's vectors it reads, a bit for each
        uint32_t setFor = 0; // the prepared picture (clock_) whose numbers it has
    };

    std::array<Program, kPrograms> programs_{};
    const Program* used_ = nullptr;
    uint8_t arrays_ = 0; // the arrays on, a bit for each
};

} // namespace reborn::render::modern
