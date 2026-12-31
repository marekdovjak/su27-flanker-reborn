// The system's window for sharing a file on the Mac, the iPad and the iPhone (.claude/docs/platform.md "Sharing a
// file"): AirDrop, Messages, Mail and what else the person has there.
#include "platform/Platform.h"

#include <SDL3/SDL.h>

#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

#include <string>

namespace reborn::platform
{

// At the button `from` of the window, in its pixels; false with the reason in `error`.
bool shareAppleFile(SDL_Window* window, const char* path, const WindowBox& from, std::string& error)
{
    NSString* const name = @(path);
    NSURL* const file = name != nil ? [NSURL fileURLWithPath:name] : nil;

    if (file == nil || ![file checkResourceIsReachableAndReturnError:nil])
    {
        error = "the file is not there";
        return false;
    }

    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);

#if TARGET_OS_IOS
    UIWindow* const shown =
        (__bridge UIWindow*)SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
    UIViewController* const under = shown.rootViewController;

    if (under == nil || under.presentedViewController != nil)
    {
        error = under == nil ? "there is no window" : "another window is open";
        return false;
    }

    UIActivityViewController* const sheet = [[UIActivityViewController alloc] initWithActivityItems:@[ file ]
                                                                              applicationActivities:nil];

    // The iPad lays it beside the button and refuses to show it without a place.
    const CGFloat scale = shown.screen.nativeScale > 0.0 ? shown.screen.nativeScale : 1.0;

    sheet.popoverPresentationController.sourceView = under.view;
    sheet.popoverPresentationController.sourceRect =
        CGRectMake(from.x / scale, from.y / scale, from.width / scale, from.height / scale);
    [under presentViewController:sheet animated:YES completion:nil];
#else
    NSWindow* const shown =
        (__bridge NSWindow*)SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    NSView* const view = shown.contentView;

    if (view == nil)
    {
        error = "there is no window";
        return false;
    }

    const CGFloat scale = shown.backingScaleFactor > 0.0 ? shown.backingScaleFactor : 1.0;
    NSRect place = NSMakeRect(from.x / scale, from.y / scale, from.width / scale, from.height / scale);

    if (!view.flipped)
    {
        place.origin.y = view.bounds.size.height - place.origin.y - place.size.height;
    }

    static NSSharingServicePicker* picker = nil; // it has to live as long as its window

    picker = [[NSSharingServicePicker alloc] initWithItems:@[ file ]];
    [picker showRelativeToRect:place ofView:view preferredEdge:view.flipped ? NSRectEdgeMaxY : NSRectEdgeMinY];
#endif

    return true;
}

} // namespace reborn::platform
