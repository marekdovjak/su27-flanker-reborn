#include "platform/sdl/TouchBar.h"

#include <SDL3/SDL.h>

#import <AppKit/AppKit.h>

namespace
{
NSTouchBarItemIdentifier const kKeysItem = @"reborn.function-keys";
constexpr CGFloat kKeyWidth = 51.0; // twelve of them fit beside the system's own buttons
constexpr CGFloat kKeySpace = 4.0;
constexpr CGFloat kKeyHeight = 30.0; // the bar's

void push(SDL_Scancode scancode, bool pressed)
{
    SDL_Event event{};

    event.type = pressed ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = SDL_GetWindowID(SDL_GetKeyboardFocus());
    event.key.scancode = scancode;
    event.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
    event.key.mod = static_cast<SDL_Keymod>(SDL_GetModState() & SDL_KMOD_SHIFT);
    event.key.down = pressed;
    SDL_PushEvent(&event);
}

// A key's face: its number, its name under it. A picture, as a button's own title is one line there.
NSImage* keyFace(int number, NSString* name)
{
    NSString* key = [NSString stringWithFormat:@"F%d", number];

    return [NSImage
         imageWithSize:NSMakeSize(kKeyWidth - 2.0, kKeyHeight)
               flipped:NO
        drawingHandler:^BOOL(NSRect face) {
          NSDictionary* upper = @{
              NSFontAttributeName : [NSFont boldSystemFontOfSize:11.0],
              NSForegroundColorAttributeName : NSColor.whiteColor
          };
          NSDictionary* lower = @{
              NSFontAttributeName : [NSFont systemFontOfSize:10.5],
              NSForegroundColorAttributeName : [NSColor colorWithWhite:0.85 alpha:1.0]
          };
          const NSSize keySize = [key sizeWithAttributes:upper];
          const NSSize nameSize = [name sizeWithAttributes:lower];
          [key drawAtPoint:NSMakePoint((face.size.width - keySize.width) / 2.0, face.size.height / 2.0)
              withAttributes:upper];
          [name drawAtPoint:NSMakePoint((face.size.width - nameSize.width) / 2.0,
                                        face.size.height / 2.0 - nameSize.height + 1.0)
              withAttributes:lower];
          return YES;
        }];
}
} // namespace

@interface RebornFunctionKeys : NSObject <NSTouchBarDelegate>
@property(nonatomic, copy) NSArray<NSString*>* names;

@end

@implementation RebornFunctionKeys

- (NSTouchBarItem*)touchBar:(NSTouchBar*)touchBar makeItemForIdentifier:(NSTouchBarItemIdentifier)identifier
{
    (void)touchBar;

    NSMutableArray<NSView*>* keys = [NSMutableArray array];

    for (NSUInteger i = 0; i < self.names.count; ++i)
    {
        const int number = static_cast<int>(i) + 1;
        NSButton* key = [NSButton buttonWithImage:keyFace(number, self.names[i])
                                           target:self
                                           action:@selector(touched:)];

        key.tag = static_cast<NSInteger>(i);
        key.accessibilityLabel = [NSString stringWithFormat:@"F%d %@", number, self.names[i]];
        [key.widthAnchor constraintEqualToConstant:kKeyWidth].active = YES;
        [keys addObject:key];
    }

    NSStackView* row = [NSStackView stackViewWithViews:keys];

    row.spacing = kKeySpace;

    NSCustomTouchBarItem* item = [[NSCustomTouchBarItem alloc] initWithIdentifier:identifier];

    item.view = row;

    return item;
}

- (void)touched:(NSButton*)key
{
    const SDL_Scancode scancode = static_cast<SDL_Scancode>(SDL_SCANCODE_F1 + key.tag);

    push(scancode, true);
    push(scancode, false);
}

@end

namespace reborn::platform
{

void showFunctionKeys(SDL_Window* window, const std::array<const char*, 12>& names)
{
    NSWindow* shown = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                 SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);

    if (shown == nil)
    {
        return;
    }

    if (names[0] == nullptr)
    {
        shown.touchBar = nil;
        return;
    }

    static RebornFunctionKeys* keys = nil; // the bar keeps its delegate weakly

    keys = [[RebornFunctionKeys alloc] init];

    NSMutableArray<NSString*>* words = [NSMutableArray array];

    for (const char* name : names)
    {
        [words addObject:@(name != nullptr ? name : "")];
    }

    keys.names = words;

    NSTouchBar* bar = [[NSTouchBar alloc] init];

    bar.delegate = keys;
    bar.defaultItemIdentifiers = @[ kKeysItem ];
    shown.touchBar = bar;
}

} // namespace reborn::platform
