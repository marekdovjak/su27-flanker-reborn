// The player's picture shown by the phone's graphics chip (EGL and OpenGL ES 2.0: architecture.md "A window with EGL
// and OpenGL ES 2.0"): the 480 x 360 picture as a texture of palette indices, its palette as another, the controls'
// layer as a third, two rectangles on the window's surface. The processor copies the picture's bytes and the tiles of
// the layer that changed, nothing pixel by pixel (player.md "The picture"). The menu's page is drawn into a texture of
// the landscape screen's size, which is shown as the picture is (player.md "The menu"). The window's thread only; no
// leaves of its own.
#pragma once

#include "PlayerBridge.h"

#include <e32std.h>
#include <w32std.h>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

namespace reborn::player
{

class ScreenGl
{
public:
    ScreenGl() = default;

    ~ScreenGl()
    {
        Close();
    }

    ScreenGl(const ScreenGl&) = delete;
    ScreenGl& operator=(const ScreenGl&) = delete;

    // The surface on the window, the context, the shaders and the textures: EFalse with what failed in `failed` (a
    // short text) and everything given back, so that the window can be drawn another way.
    TBool Open(RWindow& window, const char*& failed);
    // The window has another size (the screen turned): a new surface on it.
    TBool Follow(RWindow& window);
    void Close();

    TBool Ready() const
    {
        return ready_;
    }

    // A picture's data handed to the chip: copied before it returns. `changed`: the layer's tiles drawn again since
    // the last call (a word for each row of tiles, a bit for each column), cleared here.
    void Take(const unsigned char* picture, const unsigned char* palette, const unsigned* layer,
              unsigned short* changed);
    // The latest picture, turned, with the controls over it: drawn and shown. EFalse: the chip lost it.
    TBool Show(Turn turn, TBool controls);

    // The menu's page drawn (ui's shapes) for ShowPage. `memory`: pagePainterBytes of it, the caller's as long as this
    // is open, taken at the first page. `scene`: drawn under it (Screen::page). EFalse with what failed in `failed`.
    TBool DrawPage(TAny* memory, const void* shapes, unsigned count, const PagePicture* picture, TAny* scene,
                   const char*& failed);
    // A flight's picture (a ModernFlight's) drawn, straight into the window where that lies as the picture does, else
    // into the scene's texture for ShowPage: the chip has its orders when it returns. ShowFlight
    // shows it, now and then waiting for the chip to measure its work.
    TBool DrawFlight(TAny* flight, Turn turn, const char*& failed);
    TBool ShowFlight(Turn turn);

    // The flight's picture drawn last went straight into the window: ShowPage has none to show again.
    TBool Straight() const
    {
        return straight_;
    }

    // The page or the flight's picture drawn last, turned, shown. EFalse: the chip lost it.
    TBool ShowPage(Turn turn);

private:
    void Between(const PagePicture& picture);
    TBool MakeScene();
    TBool Swap();
    void MakeDepth();
    TBool DrawScene(TAny* scene);
    TBool OpenPicture();
    TBool OpenShown(const char*& failed);
    TBool OpenTarget(const char*& failed);
    void CloseTarget();
    TBool OpenPage(TAny* memory, const char*& failed);
    void OwnState();
    TBool MakeSurface(RWindow& window);
    GLuint Program(const char* fragment);
    void Rectangle(Turn turn, GLfloat halfWide, GLfloat halfHigh, TBool upsideDown = EFalse);
    static void Strip(const GLfloat (&corners)[4][4]);

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = 0; // a number or a pointer, by the headers
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
    GLuint pictureProgram_ = 0;
    GLuint layerProgram_ = 0;
    GLuint textures_[3] = {}; // the picture, its palette, the controls' layer: made for the first picture
    GLuint pageProgram_ = 0;
    GLuint between_ = 0; // the picture between a page's shapes
    GLuint page_ = 0;    // the menu's page: a texture and what draws into it, not while a flight is drawn
    GLuint pageTarget_ = 0;
    GLuint onScreen_ = 0; // which of the two ShowPage shows
    GLuint scene_ = 0;    // the scene under the page, or a flight's picture: the same, with a depth
    GLuint sceneTarget_ = 0;
    GLuint depth_ = 0;
    TAny* sceneDrawn_ = nullptr; // whose picture it holds
    TUint depthBits_ = 0;
    TUint stencilBits_ = 0;
    TUint windowDepth_ = 0; // the window's own
    TUint windowStencil_ = 0;
    TBool straight_ = EFalse;
    FlightShown flightShown_ = {}; // of the flight's picture shown last
    TUint flightPictures_ = 0;
    TAny* painter_ = nullptr; // render/ui's, in the caller's memory
    char pageFailed_[160] = {};
    EGLint width_ = 0;
    EGLint height_ = 0;
    TUint32* tiles_ = nullptr; // a row of the layer's tiles side by side, on its way to the chip
    TUint8 palette_[768] = {}; // the palette the chip has
    TBool paletteKnown_ = EFalse;
    TBool ready_ = EFalse;
};

} // namespace reborn::player
