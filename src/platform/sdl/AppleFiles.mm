// Files the system gives the program on the Mac, the iPad and the iPhone (.claude/docs/platform.md "A file given by the
// system"). The Mac: whether its window takes a drop; a file opened with the program comes through SDL. The iPad and the
// iPhone: SDL gives on a file's path alone, and a file outside the program's folder can be read only by the address the
// system gave, so SDL's method for it is replaced by one that reads the file.
#include "platform/Platform.h"
#include "platform/sdl/GivenFiles.h"

#include <SDL3/SDL.h>

#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#else
#import <AppKit/AppKit.h>
#endif

namespace reborn::platform
{

#if TARGET_OS_IOS

namespace
{
// The system puts a copy of what came by AirDrop or a mail into the program's own Inbox, for the program to take away.
void removeFromInbox(NSURL* address)
{
    NSURL* const documents = [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory
                                                                  inDomains:NSUserDomainMask]
                                 .firstObject;
    NSString* const inbox = [documents URLByAppendingPathComponent:@"Inbox"].URLByResolvingSymlinksInPath.path;
    NSURL* const file = address.URLByResolvingSymlinksInPath;

    if (inbox != nil && [file.URLByDeletingLastPathComponent.path isEqualToString:inbox])
    {
        [NSFileManager.defaultManager removeItemAtURL:file error:nil];
    }
}

// In place of SDLUIKitSceneDelegate's handleURL:, for each file the program is started with or given while it runs. Read
// away from the main thread: a file of a cloud may have to be fetched first.
void giveAddress(id /*self*/, SEL /*command*/, NSURL* address)
{
    if (!address.isFileURL)
    {
        return;
    }

    static const dispatch_queue_t reader = dispatch_queue_create("given files", DISPATCH_QUEUE_SERIAL);

    countReading(1);
    dispatch_async(reader, ^{
      const BOOL allowed = [address startAccessingSecurityScopedResource];
      NSError* error = nil;
      __block bool read = false;
      [[[NSFileCoordinator alloc] initWithFilePresenter:nil] coordinateReadingItemAtURL:address
                                                                                options:NSFileCoordinatorReadingWithoutChanges
                                                                                  error:&error
                                                                             byAccessor:^(NSURL* now) {
                                                                               holdFileAt(now.path.UTF8String, false);
                                                                               read = true;
                                                                             }];
      if (!read)
      {
          holdFileAt(address.path.UTF8String, false); // with the reason why it cannot be read
      }
      removeFromInbox(address);
      if (allowed)
      {
          [address stopAccessingSecurityScopedResource];
      }
      countReading(-1);
    });
}
} // namespace

void startAppleFiles()
{
    const SEL name = NSSelectorFromString(@"handleURL:");
    const Class scene = NSClassFromString(@"SDLUIKitSceneDelegate");

    if (scene == Nil || class_getInstanceMethod(scene, name) == nullptr)
    {
        log("Files cannot be opened with this program: SDL's part for it is another");
        return;
    }

    class_replaceMethod(scene, name, reinterpret_cast<IMP>(giveAddress), "v@:@");
}

void setAppleDrops(SDL_Window* /*window*/, bool /*takes*/)
{
    // Nothing is dropped onto the window there.
}

#else

void startAppleFiles()
{
}

void setAppleDrops(SDL_Window* window, bool takes)
{
    NSWindow* const shown = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                       SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);

    if (takes)
    {
        [shown registerForDraggedTypes:@[ NSPasteboardTypeFileURL ]];
    }
    else
    {
        [shown unregisterDraggedTypes];
    }
}

#endif

} // namespace reborn::platform
