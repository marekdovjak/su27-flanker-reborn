// The menu's pages drawn by OpenGL ES 2.0 (.claude/docs/player.md "The menu"): render/ui's painter with the phone's
// functions, for the window's thread (ScreenGl.cpp), which knows neither. Built as the portable libraries are.
#include "LiveScene.h"
#include "PlayerBridge.h"

#include "render/gl/Gl.h"
#include "render/ui/UiPainter.h"
#include "ui/Canvas.h"

#include <new>
#include <span>
#include <string_view>

namespace reborn::player
{

namespace
{
struct PagePainter
{
    render::gl::Functions functions;
    render::ui::UiPainter painter;
};
} // namespace

unsigned pagePainterBytes()
{
    return static_cast<unsigned>(sizeof(PagePainter));
}

bool makePagePainter(void* memory, char* failed, unsigned size)
{
    PagePainter* const pages = new (memory) PagePainter();
    const char* missing = "";

    if (!render::gl::load(pages->functions, &missing))
    {
        unsigned length = 0;

        for (const std::string_view part : {std::string_view("no function "), std::string_view(missing)})
        {
            for (const char c : part)
            {
                if (length + 1 < size)
                {
                    failed[length++] = c;
                }
            }
        }

        failed[length] = '\0';

        return false;
    }

    return pages->painter.create(pages->functions, failed, size);
}

void drawPage(void* painter, const void* shapes, unsigned first, unsigned count)
{
    static_cast<PagePainter*>(painter)->painter.draw(
        std::span<const ui::Shape>(static_cast<const ui::Shape*>(shapes) + first, count), kScreenWidth, screenHeight());
}

bool drawScene(void* painter, void* scene, unsigned long long (*microseconds)(), unsigned depthBits,
               unsigned stencilBits)
{
    return static_cast<LiveScene*>(scene)->draw(static_cast<PagePainter*>(painter)->functions, microseconds, depthBits,
                                                stencilBits);
}

bool sceneMoved(const void* scene)
{
    return static_cast<const LiveScene*>(scene)->moved();
}

void endScene(void* scene)
{
    static_cast<LiveScene*>(scene)->giveBack();
}

} // namespace reborn::player
