// The modern renderer (.claude/docs/render-modern.md): a picture at the target's resolution from the latest frame
// snapshot and the time since its step. So far: the camera from the view's (any aspect, the field of view's setting,
// the depth's passes), the sky's and the ground's bands as a backdrop by each pixel's elevation (smooth or flat), the
// sun's picture, the map's ground (ModernGround), the 2D overlay (the cockpit, the HUD as vectors, the status line).
// OpenGL ES 2.0's features only; it reads only the snapshot and writes nothing the simulation reads.
#pragma once

#include "core/Types.h"
#include "data/MirrorFile.h"
#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/gl/Gl.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernGround.h"
#include "render/modern/ModernObjects.h"
#include "render/modern/ModernOverlay.h"
#include "render/modern/ObjectPainter.h"
#include "render/modern/PictureFade.h"
#include "render/modern/SkyBackdrop.h"
#include "render/modern/SmoothMotion.h"
#include "render/modern/Stars.h"
#include "scene/InstrumentInputs.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
class OverlayData;
class OverlayList;
} // namespace reborn::scene

namespace reborn::render::modern
{

// What the last picture drew (the tests and the frame times).
struct DrawReport
{
    bool placed = false;         // the camera placed (false: the target cleared black)
    size_t backdropVertices = 0; // the backdrop's triangles' corners
    bool sunDrawn = false;       // the sun's picture drawn (some of it on the target)
    ObjectsReport objects{};     // the objects (M5 step 6)
    size_t objectDraws = 0;      // the draws they took, in all of the depth's passes (setGathering)
    size_t modelsWaiting = 0;    // built as needed (setModelsAsNeeded): the models wanted, not built yet
    size_t depthPasses = 0;      // the depth's passes, far to near
    std::array<DepthPass, 4> passes{};
    GroundReport ground{}; // the ground's chunks and building
    // The CPU's time of the picture's parts by the clock given (setClock; -1 without one), µs: the ground chosen and
    // built (its building alone in ground.buildUs), the objects decided, the depth's passes drawn, the overlay drawn.
    int64_t groundUs = -1;
    int64_t objectsUs = -1;
    int64_t passesUs = -1;
    int64_t overlayUs = -1;
};

class ModernRenderer
{
public:
    // The nearest and the farthest the 3D world is drawn from the camera (world units, 1/32 m) until the ground's and
    // the objects' distances set them (M5 steps 5 and 6).
    static constexpr float kNear = 8.0f;
    static constexpr float kFar = 400000.0f * 32.0f;

    ModernRenderer() = default;
    ModernRenderer(const ModernRenderer&) = delete;
    ModernRenderer& operator=(const ModernRenderer&) = delete;

    // What it draws: all, or the smooth look alone (a flight on a phone), whose programs a small graphics chip takes:
    // the shaders without the flat look's part; or that look's world without the overlay (the menu's scene there).
    enum class Parts : uint8_t
    {
        All,
        Smooth,
        SmoothWorld
    };
    // In the current context; false when its programs cannot be made (the driver's log in `log`).
    bool create(const gl::Functions& functions, char* log = nullptr, size_t logSize = 0, Parts parts = Parts::All);
    // Frees what it made; the context must still be current.
    void destroy();

    // A clock of µs (the platform's) the report's times are taken by; null: none taken.
    using Clock = uint64_t (*)();

    void setClock(Clock clock)
    {
        clock_ = clock;
        ground_.setClock(clock);
    }

    // The picture's tables (FSIM.LBB's): the bands, the patterns.
    void setTables(const data::PictureTables& tables);
    // The sun's picture (copied into a texture; an empty one: no sun).
    void setSunPicture(const SunPicture& picture);

    // The sun's checkerboard mixed into one colour in the smooth look (render-modern.md "The sun"); off (the default):
    // the original's pixels in every look.
    void setSunMixed(bool on)
    {
        sunMixed_ = on;
    }

    void setLook(Look look)
    {
        look_ = look;
        ground_.setLook(look);
    }

    // The map's blocks the ground is made of (the flight's map library; null: no ground) and the ground's distance
    // (the original's reach times 1 to 64).
    void setMapFiles(sim::MapFiles* files)
    {
        ground_.setMapFiles(files);
    }

    void setGroundDistance(uint32_t multiplier)
    {
        ground_.setDistance(multiplier);
    }

    // The vertical field of view in degrees (kFieldOfViewMin..Max), or kFieldOfViewOriginal.
    void setFieldOfView(uint32_t degrees)
    {
        fieldOfView_ = degrees;
    }

    // The world drawn at a share of the target's width and height (percent, 25 to 100) and brought to its size
    // smoothed, the overlay over it at the target's own pixels (render-modern.md "The render scale"); 100 (the
    // default): straight into the target.
    void setRenderScale(uint32_t percent)
    {
        renderScale_ = percent < kRenderScaleLeast ? kRenderScaleLeast : (percent > 100 ? 100 : percent);
    }

    static constexpr uint32_t kRenderScaleLeast = 25;

    // The world drawn with so many samples whatever the window has (0: none), for a change in a flight: the window's
    // are settled when it opens. Through a picture of its own where the two differ and the driver has multisampled
    // framebuffers; the overlay over it with the window's.
    void setWorldSamples(int32_t samples)
    {
        worldSamples_ = samples;
    }

    static constexpr int32_t kWindowSamples = -1; // as many as the window (the default)

    // How far right of its own place the view's axis lies, in the target's pixels (the menu's background: the aircraft
    // beside the buttons); 0 in a flight.
    void setAxis(float pixels)
    {
        axis_ = pixels;
    }

    // The ground wanted made whole before a picture is drawn, not a part a picture (a picture that is kept).
    void setGroundWhole(bool whole)
    {
        completeGround_ = whole;
    }

    // The objects' kinds and models (built into meshes here, in the current context) and the map's files of the
    // cells' objects and the ground under the shadows; null: none. They must live while it draws.
    void setObjectModels(const scene::ObjectModels* models, sim::MapFiles* map);

    // Before setObjectModels: the models built when a picture first wants them, one a picture, not all of them at once
    // (seconds on a slow device); until then an object is not drawn (the report's modelsWaiting).
    void setModelsAsNeeded(bool on)
    {
        modelsAsNeeded_ = on;
    }

    // The µs of a picture given to the ground's building and the most of its heavy steps
    // (ModernGround::setBuildBudget).
    void setGroundBudget(uint64_t us, uint32_t heavySteps = ModernGround::kHeavySteps)
    {
        ground_.setBuildBudget(us, heavySteps);
    }

    // Before the picture itself, whatever is drawn into a picture of its own: the mirrors, the radar screen's camera
    // picture (kept for the step, setScreenSteps, in a picture without samples; with them drawn at every picture), the
    // cockpit's pictures, the glyphs; and nothing of the world where the cockpit hides it. Every driver is quicker
    // so (a chip that draws in tiles puts the picture away and takes it back for each otherwise). Off, for a
    // comparison: each where the list has it, the screen's straight into the picture, the whole world. The same
    // pixels, but for some at the edges of what the screen's camera sees.
    void setApartFirst(bool on)
    {
        apartFirst_ = on;

        // In every picture, not only in the screen's, whose alpha is read: a chip whose shaders hold the blending has
        // one shader for all of them then (a Nokia 808's driver keeps four of a program and makes a fifth anew each
        // time, 45 ms).
        painter_.setCovering(on);
    }

    // The mirrors drawn anew in turn, one a picture, the others seen as they were a picture or two ago, for a slow
    // chip; off (the default): every one at every picture.
    void setMirrorsInTurn(bool on)
    {
        mirrorsInTurn_ = on;
    }

    // With setApartFirst: the radar screen's camera picture stays for so many steps of the simulation, for a slow chip;
    // 1 (the default): it is drawn at every step in which it is another one.
    void setScreenSteps(int32_t steps)
    {
        screenSteps_ = steps;
    }

    // Before setMapFiles: of the ground's regions a picture sends the chip only the cells its view may show, for a chip
    // slow over corners (GroundCells.h); off (the default): the whole regions. A few pixels are a shade apart.
    void setGroundCells(bool on)
    {
        ground_.setCells(on);
    }

    // Before setMapFiles: false: the ground's corners not packed (ModernGround::setPacked), for a comparison.
    void setGroundPacked(bool on)
    {
        ground_.setPacked(on);
    }

    // What setGathering takes for `moving` where a driver takes its time over every draw (Symbian's phones, Android):
    // the corners the processor counts sooner than the driver takes a draw of them.
    static constexpr uint32_t kSmallDraw = 300;

    // Before setObjectModels: the map's objects drawn together while the camera stands still (GatheredObjects.h); off
    // (the default): each by itself. `moving`: also while it moves, every object of at most so many corners a draw,
    // put together anew for each picture.
    void setGathering(bool on, uint32_t moving = 0)
    {
        painter_.setGathering(on, moving);
    }

    // The nearest and the farthest the 3D world is drawn from the camera, where a picture's own are known (the menu's
    // scene): the fewer passes of the depth. kNear and kFar by default.
    void setRange(float nearest, float farthest)
    {
        near_ = nearest;
        far_ = farthest;
    }

    void setObjectSettings(const ObjectSettings& settings)
    {
        objects_.setSettings(settings);
    }

    // The night's lights (render-modern.md "The night's lights"), in the smooth look: the light points as glowing ones
    // and the stars; off (the default): the original's square dots and no stars.
    void setNightLights(bool on)
    {
        nightLights_ = on;
        objects_.setLamps(on);
        ground_.setLamps(on);
    }

    // The change of detail over a quarter of a second in the smooth look (render-modern.md "The fade"); off (the
    // default): at once. Only pictures given the window's time fade (setPictureTime, before each).
    void setFade(bool on)
    {
        fades_ = on;
        eyes_.clear();
    }

    // The relief of the hills in the smooth look (render-modern.md "The hills' relief"); off (the default): each piece
    // of the map lit by itself. False (`log` filled) when it cannot be drawn: it is off then.
    bool setRelief(Relief relief, char* log = nullptr, size_t logSize = 0)
    {
        return ground_.setRelief(relief, log, logSize);
    }

    // The sea's look in the smooth look (render-modern.md "The sea"); off (the default): one colour, as the original's.
    // False (`log` filled) when it cannot be drawn: it is off then.
    bool setSea(Sea sea, char* log = nullptr, size_t logSize = 0)
    {
        return ground_.setSea(sea, log, logSize);
    }

    // The smoke, the trails and the explosions in the smooth look (render-modern.md "The soft smoke"); off (the
    // default): discs, ribbons and faces. False (`log` filled) when it cannot be drawn: it is off then.
    bool setSmoke(Smoke smoke, char* log = nullptr, size_t logSize = 0)
    {
        const bool made = painter_.setSmoke(smoke, log, logSize);

        objects_.setSmoke(painter_.smoke());

        return made;
    }

    // The shadows laid on the ground's shape in the smooth look (render-modern.md "The shadows on the ground's shape");
    // off (the default): flat. False (`log` filled) when they cannot be drawn: they are off then.
    bool setGroundShadows(GroundShadows shadows, char* log = nullptr, size_t logSize = 0)
    {
        const bool made = painter_.setGroundShadows(shadows, log, logSize);

        objects_.setGroundShadows(painter_.groundShadows() != GroundShadows::Off);

        return made;
    }

    void setPictureTime(uint64_t us)
    {
        pictureUs_ = us;
        pictureTimed_ = true;
    }

    const ModernObjects& objects() const
    {
        return objects_;
    }

    const ModelMeshes& meshes() const
    {
        return painter_.meshes();
    }

    // The 2D overlay drawn over the world (render-modern.md "The overlay"): the scene's list as each picture makes it
    // and its data (both the caller's, kept while drawn); null: none.
    void setOverlay(const scene::OverlayList* list, const scene::OverlayData* data)
    {
        overlayList_ = list;
        overlayData_ = data;
    }

    // Before create: what the overlay is drawn with (a small graphics chip's kSmallOverlay).
    void setOverlaySettings(const OverlaySettings& settings)
    {
        overlaySettings_ = settings;
    }

    void setPictureScaling(PictureScaling scaling)
    {
        overlay_.setPictureScaling(scaling);
    }

    const OverlayReport& overlayReport() const
    {
        return overlay_.report();
    }

    // The bits of the window's depth buffer (the depth's passes by them); a picture captured off the window has 16.
    void setDepthBits(int32_t bits)
    {
        depthBits_ = bits;
    }

    // The bits of the window's stencil buffer (with some the shadows darken each pixel once, render-modern.md "The
    // objects"); a picture captured off the window has its target's.
    void setStencilBits(int32_t bits)
    {
        stencilBits_ = bits;
    }

    // The smooth motion's way (render-modern.md "Smooth motion"; off by default: the snapshot drawn as it is).
    void setSmooth(SmoothWay way)
    {
        motion_.setWay(way);
    }

    // The window's hand-over: each simulation frame's snapshot as it ran, whatever is shown (the smooth motion keeps
    // the two latest steps').
    void takeFrame(const scene::FrameSnapshot& snapshot)
    {
        motion_.takeFrame(snapshot);
    }

    // The map's or the clock's kept picture (render/classic's FlightPictures::background, 640 x 480 frame indices) and
    // its version: only those views show it, under their overlay (render-modern.md "The map and the clock").
    void setBackground(std::span<const uint8_t> indices, uint32_t version)
    {
        background_ = indices;
        backgroundVersion_ = version;
    }

    // The look over the outside view shown from the next picture on (the mouse's and touch's, eased by the window) and
    // the numpad's steps followed (SmoothMotion::setOutsideLook).
    void setOutsideLook(const scene::OutsideLook& look, const scene::OutsideLag& lag = scene::OutsideLag{})
    {
        motion_.setOutsideLook(look, lag);
    }

    // The last picture's poses, camera and moment.
    const SmoothMotion& motion() const
    {
        return motion_;
    }

    // The clear colour of a snapshot: the sky's band above the horizon through the frame's palette; black when the
    // view draws nothing (no subject) or without the tables.
    data::Rgb skyColour(const scene::FrameSnapshot& snapshot) const;

    // A refresh's picture of the latest snapshot, `sinceStepUs` of the loop's clock after its frame's moment (the
    // smooth motion's), into the bound framebuffer's area of the size given.
    void draw(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height);

    // The same picture drawn off the window at the size given (a 16-bit depth; the edges by `samples`, none by
    // default, fewer where the driver has not so many) and read back:
    // width x height pixels of R, G, B, A, the bottom row first. false when `rgba` is too small or the driver cannot
    // draw off the window.
    bool capture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height,
                 std::span<uint8_t> rgba, int32_t samples = 0);

    const DrawReport& report() const
    {
        return report_;
    }

private:
    void drawPicture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height);
    // The world of a picture through its camera into the bound framebuffer, whose depth and stencil have so many bits.
    void drawWorld(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, int32_t depthBits,
                   int32_t stencilBits, bool covered = false);
    // The smaller picture of the render scale bound for the world; false (nothing bound) when the driver cannot make
    // it.
    bool startScaled(int32_t width, int32_t height);
    // It brought to the whole of the target, the framebuffer bound before.
    void showScaled(gl::GLuint framebuffer, int32_t width, int32_t height);
    // The samples the world is drawn with into a framebuffer bound with `bound` of them.
    gl::GLint samplesFor(gl::GLint bound) const;

    int32_t scaledSide(int32_t pixels) const
    {
        const int32_t side = (pixels * static_cast<int32_t>(renderScale_) + 50) / 100;

        return side < 1 ? 1 : side;
    }

    // The picture's fade from its eye and its time, given to the ground and the objects.
    void takeFade(const scene::FrameSnapshot& snapshot, const ModernCamera& camera);
    void drawBackdrop(const ModernCamera& camera, const scene::ViewCamera& view, const scene::FrameSnapshot& snapshot);
    void drawStars(const ModernCamera& camera, const scene::FrameSnapshot& snapshot);
    void mixSun(const data::FramePalette& palette);
    void drawSun(const ModernCamera& camera, const scene::FrameSnapshot& snapshot);
    bool overlayReady() const;
    void drawOverlay(const ModernCamera* camera, const scene::FrameSnapshot& snapshot, int32_t width, int32_t height);
    // The rear-view mirrors (render-modern.md "The overlay"): before the overlay, none drawn yet and the samples of
    // the picture they are shown in. A mirror's picture is made when its item is first drawn (drawMirror): the world
    // through its own camera (moved with the player's pose of the moment) into a picture of its own at the target's
    // scale; the bound framebuffer, the viewport and the overlay's state put back.
    void startMirrors();
    bool drawMirror(const scene::FrameSnapshot& snapshot, size_t index, int32_t width, int32_t height);
    void drawMirrorWorld(const scene::FrameSnapshot& snapshot, size_t index, gl::Target& target);
    // A mirror's picture through its spans where its item stands, over the whole box (in a wide window the cockpit's
    // sides too).
    void showMirror(const scene::FrameSnapshot& snapshot, const scene::OverlayItem& item, int32_t width,
                    int32_t height);

    // The radar screen's camera picture, drawn where the overlay's marker stands (render-modern.md "The radar
    // screen"): the ground through the screen's own camera into its box, at this renderer's own detail; and the
    // mirrors' pictures where their items stand.
    class ScreenScene final : public ModernOverlay::SceneDraw
    {
    public:
        ScreenScene(ModernRenderer& owner, const scene::FrameSnapshot& snapshot, int32_t width, int32_t height)
            : owner_(owner), snapshot_(snapshot), width_(width), height_(height)
        {
        }

        void drawScene(const scene::OverlayItem& item, const scene::RadarScreenCamera& camera) override;

        void prepareScene(const scene::OverlayItem& item, const scene::RadarScreenCamera& camera) override
        {
            owner_.keepScreen(snapshot_, camera, screenPlace(overlayMapping(width_, height_), item), width_, height_);
        }

        void prepareMirror(const scene::OverlayItem& item) override
        {
            const size_t index = static_cast<size_t>(item.count);

            if (index < owner_.mirrorsDrawn_.size() && !owner_.mirrorsDrawn_[index])
            {
                owner_.drawMirror(snapshot_, index, width_, height_);
            }
        }

        void drawMirror(const scene::OverlayItem& item) override
        {
            owner_.showMirror(snapshot_, item, width_, height_);
        }

    private:
        ModernRenderer& owner_;
        const scene::FrameSnapshot& snapshot_;
        int32_t width_;
        int32_t height_;
    };

    friend class ScreenScene;
    void clearTarget(int32_t stencilBits);
    bool marks_ = true; // the picture before had marks in a stencil
    // The farthest depth over the whole viewport, for the next, nearer depth pass.
    void forgetDepth();
    // The screen's world into its box on the bound framebuffer, so many rows high, whose depth has so many bits; what
    // is outside `seen` stays as it is.
    void drawScreenWorld(const scene::FrameSnapshot& snapshot, const scene::RadarScreenCamera& screen,
                         const ScreenPlace& place, int32_t rows, int32_t depthBits);
    // It drawn into its own picture (the alpha: how much of a pixel it covers) unless that is this step's; the overlay
    // shows it at its box over what is there.
    void keepScreen(const scene::FrameSnapshot& snapshot, const scene::RadarScreenCamera& screen,
                    const ScreenPlace& place, int32_t width, int32_t height);
    void setPalette(const data::FramePalette& palette);

    const gl::Functions* gl_ = nullptr;
    bool haveTables_ = false;
    data::PictureTables tables_{};
    // The radar screen's camera's tables (the radar's colour ramps in force, remapped) and its scene (ModernObjects).
    data::PictureTables screenTables_{};
    RadarScreenScene screenScene_{};
    Look look_ = Look::Smooth;
    uint32_t fieldOfView_ = kFieldOfViewOriginal;
    int32_t depthBits_ = 24;
    int32_t stencilBits_ = 0;
    DrawReport report_{};
    SmoothMotion motion_{};

    gl::GLuint backdropProgram_ = 0;
    gl::GLint backdropSize_ = -1;
    gl::GLuint smoothBackdropProgram_ = 0; // the smooth look's, without a pattern
    gl::GLint smoothBackdropSize_ = -1;
    gl::StreamBuffer backdropStream_;
    gl::GLuint wholeBuffer_ = 0; // a viewport's four corners
    std::array<BackdropVertex, kMaxBackdropVertices> backdrop_;

    bool fades_ = false;
    bool pictureTimed_ = false;
    uint64_t pictureUs_ = 0;
    EyeHistory eyes_{};
    Fade fade_{}; // the picture's

    bool modelsAsNeeded_ = false;
    bool nightLights_ = false;
    gl::GLuint starProgram_ = 0;
    gl::GLint starProjection_ = -1;
    gl::GLint starLook_ = -1;
    gl::GLuint starBuffer_ = 0;

    // The mirrors' pictures and the program that shows them (a texture's rectangles in the target's pixels).
    std::array<gl::Target, scene::kCockpitMirrors> mirrorTargets_{};
    std::array<gl::GLint, scene::kCockpitMirrors> mirrorSamples_{}; // what each target was asked for
    gl::GLint samples_ = 0;                                         // the picture's the mirrors are shown in
    std::array<bool, scene::kCockpitMirrors> mirrorsDrawn_{};
    bool mirrorsInTurn_ = false;
    bool apartFirst_ = true;

    // The radar screen's camera picture kept, and what it was drawn for.
    struct KeptScreen
    {
        gl::Target target{};
        bool shown = false; // in the picture being drawn
        bool drawn = false;
        int32_t step = 0;
        core::fixed::Vector3i at{};
        data::FramePalette palette{};
    };

    KeptScreen screen_{};
    int32_t screenSteps_ = 1;
    uint32_t mirrorPicture_ = 0;                              // the pictures so far
    std::array<uint32_t, scene::kCockpitMirrors> mirrorAt_{}; // the one each mirror was drawn at
    gl::GLuint mirrorProgram_ = 0;
    gl::GLint mirrorSize_ = -1;
    gl::StreamBuffer mirrorStream_;
    std::array<gl::GLfloat, data::kMirrorSpansMax * 6 * 4> mirrorQuads_{};

    gl::GLuint sunProgram_ = 0;
    gl::GLint sunSize_ = -1;
    gl::StreamBuffer sunStream_;
    gl::GLuint sunTexture_ = 0;
    // The smooth look's sun: its patterns mixed in the palette's colours, made again when one of those changes.
    gl::GLuint mixedSunProgram_ = 0;
    gl::GLint mixedSunSize_ = -1;
    gl::GLuint mixedSunTexture_ = 0;
    bool sunMixed_ = false;
    bool mixedSunMade_ = false;
    std::array<uint8_t, static_cast<size_t>(kMaxSunSide) * kMaxSunSide> sunIndices_;
    std::array<uint8_t, static_cast<size_t>(kMaxSunSide) * kMaxSunSide> sunDrawn_;
    std::array<bool, 256> sunColours_{}; // the palette's entries it shows
    data::FramePalette mixedSunPalette_{};
    gl::GLuint paletteTexture_ = 0;
    int32_t sunWidth_ = 0;
    int32_t sunHeight_ = 0;
    int32_t sunHotX_ = 0;
    int32_t sunHotY_ = 0;
    data::FramePalette palette_{};
    bool paletteSet_ = false;

    // The objects (M5 step 6).
    ObjectPainter painter_;
    ModernObjects objects_;

    ModernGround ground_;
    float axis_ = 0.0f;
    float near_ = kNear;
    float far_ = kFar;
    uint32_t renderScale_ = 100;
    gl::Target scaled_{};
    gl::GLint scaledSamples_ = 0; // what it was asked for
    int32_t worldSamples_ = kWindowSamples;
    bool completeGround_ = false; // a captured picture: the ground wanted made before it is drawn
    Clock clock_ = nullptr;
    ModernOverlay overlay_;
    OverlaySettings overlaySettings_{};
    std::span<const uint8_t> background_; // the map's or the clock's kept picture (setBackground)
    uint32_t backgroundVersion_ = 0;
    const scene::OverlayList* overlayList_ = nullptr;
    const scene::OverlayData* overlayData_ = nullptr;
};

} // namespace reborn::render::modern
