// The modern renderer's 2D overlay (.claude/docs/render-modern.md "The overlay"): the scene's overlay list drawn at the
// target's resolution over the 3D world, the 640 x 480 frame scaled to the height and centred (OverlayLayout.h):
// the cockpit's pictures through the frame's palette, their edges smoothed when enlarged (the remastered shim's
// smooth_pixels shader, ported to GLSL ES 1.00), each drawn once into a picture of the target's size kept while its
// inputs stay; in a window wider than 4:3 the cockpit's pictures beside the panel too, composed with it into one
// picture (scene's CockpitSides); the lines as antialiased vectors at sub-pixel places; the texts' characters and the
// symbols as the outlines traced from the original's glyphs (scene's GlyphTrace), drawn once into an atlas at several
// times their size and sampled through its mipmaps; the cockpit's lamps as the outlines of the panel's pixels they
// recolour; the instruments chosen again for the wider window where the sides show; each item within its clip; the
// HUD's world-bound parts made again from the attitude given (scene's drawHudWorld), the HUD moved to its anchor; the
// status line across the width. OpenGL ES 2.0's features only. Holds its buffers (several MB): make it on the heap.
#pragma once

#include "core/Types.h"
#include "data/Palette.h"
#include "render/gl/Gl.h"
#include "render/modern/OverlayLayout.h"
#include "render/modern/PictureTiles.h"
#include "scene/GlyphTrace.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/Views.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
class OverlayData;
}

namespace reborn::render::modern
{

// What the last overlay drew (the tests and the frame times).
struct OverlayReport
{
    size_t items = 0;         // the list's items drawn (the world-bound parts' own items counted instead of theirs)
    size_t draws = 0;         // the lines', the boxes' and the glyphs' draws (neighbours alike in one)
    size_t pictures = 0;      // the pictures drawn
    size_t picturesMade = 0;  // the pictures drawn anew into their kept picture (their inputs changed)
    size_t covering = 0;      // the pictures that hide some of the world under them (prepare)
    size_t glyphsTraced = 0;  // glyphs traced into the atlas
    size_t strokes = 0;       // the symbols' strokes drawn as lines (OverlaySettings::strokesAsLines)
    size_t atlasTexels = 0;   // the texels the atlas' cells take now
    size_t glyphsMissing = 0; // characters or symbols not drawn (not traced, or no room)
    bool hudAnchored = false; // the HUD moved to its anchor
    bool sides = false;       // the cockpit drawn with its sides (a window wider than 4:3)
    size_t sidePictures = 0;  // the cockpit's pictures composed then
    HudShift shift{};
};

// How the cockpit's pictures are enlarged.
enum class PictureScaling : uint8_t
{
    Smooth,  // their edges smoothed (decided 2026-12-20): the default
    Nearest, // their pixels as squares
};

// What a small graphics chip draws the overlay with (the defaults: every other's).
struct OverlaySettings
{
    // The atlas' side (texels) and how many times a glyph's pixel it holds at most (a power of two).
    int32_t atlasSide = 2048;
    int32_t atlasOversample = 8;
    // The program that smooths the edges of enlarged pictures made: larger than some chips take, and of no use where
    // no picture is enlarged (a target of at most 480 rows). Without it their pixels stay squares.
    bool smoothEnlarged = true;
    // A picture made smaller (a target of fewer than 480 rows) the mean of its pixels, not the nearest of them.
    bool averageReduced = false;
    // That mean in two draws, first the picture in its colours: with four pixels and their colours read in one program
    // the graphics chip of a Nokia E7 or X7 reads wrong ones here and there. Only where the driver draws into four bits
    // a channel too (create).
    bool reducedInTwo = false;
    // The atlas sampled through its mipmaps, all of them made again when a glyph comes; false: by the mean of four
    // places, right while the atlas has some 4 to 6 texels a pixel of the target.
    bool atlasMipmaps = true;
    // The texels of a glyph's cell at most (a larger glyph at half as many a pixel, or a quarter): the HUD in every
    // mode and the helmet's sight have room together.
    int32_t largestCell = 512 * 512;
    // A symbol's straight strokes (the HUD's vertical scale, the heading tape's line, the marks below the boresight)
    // drawn as the lines are, not from the atlas: where the largest symbols get few texels a pixel there.
    bool strokesAsLines = false;
};

// A chip of a phone with a small screen: 640 x 360.
inline constexpr OverlaySettings kSmallOverlay{704, 4, false, true, true, false, 32 * 1024, true};

class ModernOverlay
{
public:
    ModernOverlay() = default;
    ModernOverlay(const ModernOverlay&) = delete;
    ModernOverlay& operator=(const ModernOverlay&) = delete;
    ~ModernOverlay();

    // In the current context; false when its programs cannot be made (the driver's log in `log`).
    bool create(const gl::Functions& functions, char* log, size_t logSize,
                const OverlaySettings& settings = OverlaySettings{});
    void destroy();

    void setPictureScaling(PictureScaling scaling)
    {
        scaling_ = scaling;
    }

    // What draws the radar screen's camera picture where the list's marker stands (.claude/docs/render-modern.md
    // "The radar screen") and a rear-view mirror's where its item stands ("The mirrors"): the renderer's own, which
    // puts the state it changes back.
    class SceneDraw
    {
    public:
        // The marker's item and the screen's camera, as the instruments that are drawn placed it.
        virtual void drawScene(const scene::OverlayItem& item, const scene::RadarScreenCamera& camera) = 0;
        virtual void drawMirror(const scene::OverlayItem& item) = 0;

        // Of prepare, for each marker and mirror the list will draw.
        virtual void prepareScene(const scene::OverlayItem& item, const scene::RadarScreenCamera& camera)
        {
            (void)item;
            (void)camera;
        }

        virtual void prepareMirror(const scene::OverlayItem& item)
        {
            (void)item;
        }

    protected:
        ~SceneDraw() = default;
    };

    // Before the picture itself, its framebuffer bound: what the list needs drawn into pictures of its own (the glyphs,
    // the cockpit's pictures, `scene`'s), so that draw changes the framebuffer no more. Not needed: draw makes what is
    // missing.
    void prepare(const scene::OverlayList& list, const scene::OverlayData& data, const data::FramePalette& palette,
                 int32_t width, int32_t height, SceneDraw* scene = nullptr);

    // Between prepare and draw: the pictures prepared hide some of what is under them (render-modern.md "The cockpit's
    // tiles"), and that region at the nearest depth, so that nothing of a world with a depth test is drawn there. Its
    // colours stay as they are; the depth's range is the whole one after it.
    bool covers() const
    {
        return coverCount_ != 0;
    }

    void cover();

    // Within draw (SceneDraw): a picture of one's own (its colours times its alpha) over what is drawn so far, filling
    // the box; only its part `seen`, which lies within the box, is drawn.
    void show(gl::GLuint texture, const TargetBox& box, const TargetBox& seen);
    // Within draw: what the items gave so far drawn, before something is drawn over it that is not this overlay's.
    void send();

    // The list over the bound framebuffer's area of the size given (its viewport set), drawn with the frame's
    // palette; first the frame's part outside the view's rectangle (where the original's world is not drawn) black;
    // the HUD's world-bound parts at the attitude, the HUD moved by `shift` (0: where the list has it). `scene` draws
    // the radar screen's camera picture at the list's marker; none leaves its box as the frame's items left it.
    void draw(const scene::OverlayList& list, const scene::OverlayData& data, const data::FramePalette& palette,
              const scene::ViewRect& view, const scene::HudAttitude& attitude, const HudShift& shift, bool anchored,
              int32_t width, int32_t height, SceneDraw* scene = nullptr);

    // The map's or the clock's kept picture (kOverlayWidth x kOverlayHeight frame indices, render/classic's
    // FlightPictures::background), drawn over the frame's part outside the view and under the list, smoothed as the
    // cockpit's pictures; empty: none. `version` changes whenever its pixels do.
    void setBackground(std::span<const uint8_t> indices, uint32_t version)
    {
        background_ = indices;
        backgroundVersion_ = version;
    }

    const OverlayReport& report() const
    {
        return report_;
    }

private:
    struct Cell
    {
        const uint8_t* source = nullptr; // the font's or the symbol's bytes
        uint32_t code = 0;               // the character (a symbol: 0x100; a lamp: kLampCode and its box's corner)
        bool traced = false;             // false: no outline (nothing drawn)
        int32_t x = 0;                   // the cell in the atlas (texels, its padding included)
        int32_t y = 0;
        int32_t oversample = 1;
        int32_t width = 0; // the glyph's pixels
        int32_t height = 0;
        int32_t hotX = 0;
        int32_t hotY = 0;
        size_t firstStroke = 0; // its strokes drawn as lines, among strokes_
        size_t strokeCount = 0;
    };

    // A picture kept at the target's size.
    struct Kept
    {
        bool used = false;
        uint32_t lastFrame = 0;
        // Its inputs.
        const uint8_t* bytes = nullptr;
        size_t size = 0;
        int32_t light = 0;
        float x = 0.0f; // the picture's top left corner on the overlay
        float y = 0.0f;
        scene::OverlayClip clip{};
        int32_t targetWidth = 0;
        int32_t targetHeight = 0;
        PictureScaling scaling = PictureScaling::Smooth;
        data::FramePalette palette{};
        // What it holds: the region of the target (pixels from the top left) and its picture.
        int32_t left = 0;
        int32_t top = 0;
        int32_t width = 0;
        int32_t height = 0;
        gl::Target target{};
        gl::GLuint indices = 0;              // the picture's indices (red) and where it is drawn (alpha)
        const uint8_t* indexBytes = nullptr; // the bytes, size and light the indices were made from
        size_t indexSize = 0;
        int32_t indexLight = 0;
        std::array<bool, 256> has{}; // which indices are in it
        int32_t pictureWidth = 0;
        int32_t pictureHeight = 0;
        int32_t hotX = 0; // the picture's point drawn at its place (0, 0 for a picture of form 0)
        int32_t hotY = 0;
        // Its region in tiles (PictureTiles.h), for a large one: the corners of those that show anything, as show's,
        // then the places alone of those that hide all under them, from the target's bottom; none: it is drawn whole.
        gl::StreamBuffer tiles{};
        uint32_t tileCorners = 0;
        uint32_t coverCorners = 0;
        PicturePlace tilePlace{};
    };

    // Whether each colour the kept picture is made of is still the frame's (by night others change at every step).
    bool sameColours(const Kept& kept) const;

    // A program that draws a cockpit's picture into its kept picture.
    struct PictureProgram
    {
        gl::GLuint program = 0;
        gl::GLint pictureSize = -1;
        gl::GLint targetSize = -1;
        gl::GLint scale = -1; // not the plain one's
        gl::GLint held = -1;  // of those from the picture in its colours
        gl::GLint along = -1; // the edges' alone, as `over`
        gl::GLint over = -1;
        gl::GLint edgesHeld = -1; // the smooth one's alone
    };

    // What is gathered for one draw: triangles of lines and boxes, or of the atlas' glyphs, or a picture of its own (a
    // strip of four corners).
    enum class BatchKind : uint8_t
    {
        Vectors,
        Glyphs,
        Picture,
    };
    // The numbers of a corner by the kind: its place; the vectors' place from the middle and half sizes, the others'
    // texel; the colour and the glyphs' spread.
    static constexpr std::array<size_t, 3> kNumbers{10, 8, 4};

    struct Batch
    {
        BatchKind kind = BatchKind::Vectors;
        std::array<int32_t, 4> box{}; // glScissor's (not a picture's)
        gl::GLuint texture = 0;
        uint32_t first = 0;          // among the numbers
        uint32_t count = 0;          // corners
        int32_t colour = 0;          // the palette's, or kSeveralColours
        const Kept* tiled = nullptr; // a picture in tiles: its own corners, triangles
    };

    // Numbers of one draw gathered one after another.
    struct Run
    {
        uint32_t batch = 0;
        uint32_t first = 0; // among the numbers
        uint32_t numbers = 0;
    };

    static constexpr int32_t kSeveralColours = -1;
    static constexpr size_t kMaxBatches = 128;
    static constexpr size_t kMaxRuns = 256;
    static constexpr size_t kMaxCells = 1024;
    static constexpr size_t kMaxStrokes = 512;
    static constexpr size_t kMaxKept = 6;
    static constexpr size_t kMaxNumbers = 6 * 256 * kNumbers[0];
    static constexpr size_t kMaxTiles = 384;
    static_assert(kMaxTiles * 6 * (4 + 2) <=
                  kMaxNumbers); // makeTiles puts them together where the numbers are gathered
    static constexpr size_t kMaxPicturePixels = static_cast<size_t>(1024) * 1024;
    static constexpr size_t kMaxPictureBytes = static_cast<size_t>(4) << 20;

    bool makePictureProgram(PictureProgram& made, const char* fragment, char* log, size_t logSize);
    void drawInto(const PictureProgram& program, const Kept& kept, gl::GLuint texture, gl::GLuint second,
                  float targetWidth, float targetHeight, const std::array<float, 16>& corners);
    static std::array<float, 16> wholePicture(const Kept& kept);
    bool makeRoom(gl::Target& target, int32_t width, int32_t height);
    bool colourPicture(const Kept& kept, gl::Filter filter);
    bool findEdges(const Kept& kept);
    void drawItem(const scene::OverlayItem& item, float shiftX, float shiftY);
    bool clipped(const scene::OverlayItem& item);
    float* gather(BatchKind kind, const std::array<int32_t, 4>& box, gl::GLuint texture, size_t count, int32_t colour);
    const float* inOrder();
    float* tint(float* out, const scene::OverlayItem& item, float spread) const;
    void drawLine(const scene::OverlayItem& item, float shiftX, float shiftY);
    void line(const scene::OverlayItem& item, float fromX, float fromY, float toX, float toY, float width);
    void drawPolygon(const scene::OverlayItem& item);
    void drawTrapezoids(const scene::OverlayItem& item);
    void drawText(const scene::OverlayItem& item, float shiftX, float shiftY);
    void drawSymbol(const scene::OverlayItem& item, float shiftX, float shiftY);
    // The list's beginning, the same for prepare and draw; false: nothing of it can be drawn.
    bool begin(const scene::OverlayList& list, const scene::OverlayData& data, const data::FramePalette& palette,
               int32_t width, int32_t height);
    void prepareGlyphs(const scene::OverlayItem& item);
    void prepareItem(const scene::OverlayItem& item);

    // Whether the cockpit's sides stand in place of the list's item.
    static bool besides(const scene::CockpitRecord& cockpit, const scene::OverlayItem& item, size_t at)
    {
        return (item.kind == scene::OverlayKind::Picture && item.state.part == scene::OverlayPart::Cockpit) ||
               (at >= cockpit.instrumentsStart && at < cockpit.instrumentsEnd);
    }

    Kept* keptOf(const scene::OverlayItem& item);
    void drawPicture(const scene::OverlayItem& item);
    void quad(const scene::OverlayItem& item, float left, float top, float right, float bottom, const Cell& cell);
    const Cell* cell(const uint8_t* source, uint32_t code, std::span<const uint8_t> bytes,
                     const scene::OverlayItem* lamp = nullptr);
    const Cell* lampCell(const scene::OverlayItem& item);
    bool lampGlyph(const scene::OverlayItem& item);
    void drawLamp(const scene::OverlayItem& item);
    void makeSideInstruments(const scene::CockpitRecord& record, const scene::OverlayData& data);
    bool place(Cell& c);
    bool makeKept(Kept& kept, const scene::OverlayItem& item);
    void upload(Kept& kept, const uint8_t* indices, const uint8_t* drawn, int32_t width, int32_t height);
    bool render(Kept& kept, float x, float y, const scene::OverlayClip& clip);
    void makeTiles(Kept& kept, const PicturePlace& place, bool moved);
    void covering(const Kept& kept);
    void drawKept(const Kept& kept);
    void drawBackground();
    bool prepareSides(const scene::CockpitRecord& record);
    void restoreTarget();
    void updateMipmaps();
    void clearAtlas();

    const gl::Functions* gl_ = nullptr;
    OverlaySettings settings_{};
    PictureScaling scaling_ = PictureScaling::Smooth;
    bool begun_ = false;         // the list is prepared: draw begins with it
    SceneDraw* scene_ = nullptr; // what draws the radar screen's camera picture at the list's marker
    // The radar screen's camera of the instruments drawn beside the panel's sides, which show the screen where the
    // original's choice (the 4:3 view) leaves it out and its camera stands still.
    scene::RadarScreenCamera sideScreen_{};
    const scene::RadarScreenCamera* screenCamera_ = &sideScreen_; // the picture's
    OverlayReport report_{};
    OverlayMapping mapping_{};
    data::FramePalette palette_{};
    uint32_t frame_ = 0;
    int32_t lightNow_ = 0;      // the list's cockpit light
    gl::GLint framebuffer_ = 0; // the target's framebuffer, bound again after drawing off it

    gl::GLuint vectorProgram_ = 0;
    gl::GLint vectorSize_ = -1;
    gl::GLuint glyphProgram_ = 0;
    gl::GLint glyphSize_ = -1;
    gl::GLuint atlasProgram_ = 0;
    gl::GLint atlasSize_ = -1;
    PictureProgram plain_{};
    PictureProgram reduced_{};
    PictureProgram edges_{};
    PictureProgram smooth_{};
    gl::Target coloured_{};  // the picture being made smaller or enlarged, in its colours
    gl::Target edgesHeld_{}; // the edges of the one being enlarged
    gl::GLuint keptProgram_ = 0;
    gl::GLint keptSize_ = -1;
    gl::GLuint buffer_ = 0;   // of what is drawn off the target
    gl::StreamBuffer stream_; // of what send draws
    gl::GLuint paletteTexture_ = 0;

    // The atlas: a texture with its mipmaps, its framebuffer, the cells each as low as it goes.
    gl::GLuint atlas_ = 0;
    gl::GLuint atlasFramebuffer_ = 0;
    int32_t atlasSide_ = 0;
    uint32_t atlasStarts_ = 0; // how many times it was emptied
    std::array<Cell, kMaxCells> cells_;
    size_t cellCount_ = 0;
    std::array<scene::GlyphTracer::Edge, kMaxStrokes> strokes_; // the cells', in the glyphs' pixels
    size_t strokeCount_ = 0;
    size_t atlasTexels_ = 0;
    static constexpr int32_t kMaxColumns = 2048 / 4;
    std::array<int32_t, kMaxColumns> filled_{}; // to which row each column of blocks is taken
    bool atlasChanged_ = false;
    scene::GlyphTracer* tracer_ = nullptr;
    scene::GlyphBitmap* glyph_ = nullptr;

    std::array<Kept, kMaxKept> kept_{};
    const uint8_t* uploaded_ = nullptr; // where the picture just uploaded is drawn, until it is rendered
    std::array<PictureTile, kMaxTiles> tiles_;
    std::array<const Kept*, kMaxKept + 1> covers_{}; // of this picture's, those that hide something
    size_t coverCount_ = 0;
    // The map's or the clock's picture: given, and kept at the target's size.
    std::span<const uint8_t> background_;
    uint32_t backgroundVersion_ = 0;
    Kept backdrop_{};
    uint32_t backdropVersion_ = 0;
    // The cockpit with its sides: kept while the pictures, their light, place and the target stay.
    Kept sides_{};
    std::array<const uint8_t*, scene::kCockpitPictureCount> sideBytes_{};
    size_t sidePictures_ = 0;
    bool sideCanvas_ = false; // the composed picture is in sides_'s indices
    uint8_t* canvasIndices_ = nullptr;
    uint8_t* canvasDrawn_ = nullptr;
    uint8_t* pictureBytes_ = nullptr; // a picture's copy (its mapping wants its bytes), its pixels expanded
    uint8_t* pictureIndices_ = nullptr;
    uint8_t* pictureDrawn_ = nullptr;
    uint8_t* pictureRgba_ = nullptr;

    std::array<float, kMaxNumbers> vertices_{}; // gathered, not drawn yet
    size_t numberCount_ = 0;
    std::array<Batch, kMaxBatches> batches_{};
    size_t batchCount_ = 0;
    std::array<Run, kMaxRuns> runs_{};
    size_t runCount_ = 0;
    std::array<float, kMaxNumbers> ordered_; // the same with each draw's together (inOrder)
    std::array<int32_t, 4> box_{};           // the item's now drawn
    scene::OverlayList* world_ = nullptr;    // the HUD's world-bound parts made at this refresh
    scene::OverlayList* side_ = nullptr;     // the instruments as a window with the cockpit's sides shows them
    // The cockpit's front picture, whose pixels are the lamps' shapes; whether pictureIndices_ holds it now.
    std::span<const uint8_t> front_;
    bool frontExpanded_ = false;
    int32_t frontWidth_ = 0;
    int32_t frontHeight_ = 0;
    int32_t frontHotX_ = 0;
    int32_t frontHotY_ = 0;
};

} // namespace reborn::render::modern
