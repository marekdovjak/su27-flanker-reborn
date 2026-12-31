// The Touch Bar's F1 to F12 (platform.md "The Touch Bar"), touched here by the program itself.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#import <AppKit/AppKit.h>

#include <cstdlib>
#include <vector>

namespace platform = reborn::platform;

namespace
{
// The window opened here takes the drawing from the tests' own window: given back when it is closed.
struct DrawingBack
{
    SDL_Window* window = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();

    ~DrawingBack()
    {
        SDL_GL_MakeCurrent(window, context);
    }
};
} // namespace

TEST_CASE("the Touch Bar: F1 to F12 with their names, each touched")
{
    const DrawingBack back; // before the window, so after its end
    platform::Window window;
    platform::WindowSettings settings;

    settings.title = "reborn_gl_tests: the Touch Bar";
    settings.width = 64;
    settings.height = 64;
    settings.hidden = true;
    settings.functionKeys = {"Cockpit", "Outside", "Tower",  "Ground", "Weapon", "Chase",
                             "Chase W", "Ships",   "Target", "Map",    "Clock",  "Picture"};
    REQUIRE(window.open(settings));

    NSTouchBar* bar = nil;

    for (NSWindow* each in NSApp.windows)
    {
        bar = [each.title isEqualToString:@"reborn_gl_tests: the Touch Bar"] ? each.touchBar : bar;
    }

    REQUIRE((bar != nil));
    REQUIRE(bar.defaultItemIdentifiers.count == 1);

    NSStackView* row = static_cast<NSStackView*>([bar itemForIdentifier:bar.defaultItemIdentifiers[0]].view);

    REQUIRE(row.views.count == 12);

    // The room a program has beside the system's own buttons, in points.
    CHECK(row.fittingSize.width <= 685.0);

    platform::Event event;

    while (platform::pollEvent(event))
    {
    }

    std::vector<uint16_t> pressed;
    std::vector<uint16_t> letGo;

    for (NSView* key in row.views)
    {
        [static_cast<NSButton*>(key) performClick:nil];
    }

    while (platform::pollEvent(event))
    {
        if (event.type == platform::EventType::KeyDown)
        {
            pressed.push_back(event.scanCode);
        }
        else if (event.type == platform::EventType::KeyUp)
        {
            letGo.push_back(event.scanCode);
        }
    }

    const std::vector<uint16_t> expected = {0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58};

    CHECK(pressed == expected);
    CHECK(letGo == expected);

    // For the eye: REBORN_TOUCH_BAR_PNG=<file> writes the row as a picture.
    if (const char* file = std::getenv("REBORN_TOUCH_BAR_PNG"))
    {
        row.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        row.frame = NSMakeRect(0, 0, row.fittingSize.width, 30);
        [row layoutSubtreeIfNeeded];

        NSBitmapImageRep* picture = [row bitmapImageRepForCachingDisplayInRect:row.bounds];

        [row cacheDisplayInRect:row.bounds toBitmapImageRep:picture];
        [[picture representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(file) atomically:YES];
    }
}
