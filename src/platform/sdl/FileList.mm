#include "platform/sdl/FileList.h"

#include <SDL3/SDL.h>

#import <UIKit/UIKit.h>

@interface RebornFileList : UITableViewController
@property(nonatomic, copy) NSArray<NSString*>* parts;            // the parts' names
@property(nonatomic, copy) NSArray<NSArray<NSString*>*>* files;  // each part's files
@property(nonatomic) NSInteger part;                             // the one shown
@property(nonatomic, copy) NSString* last;                       // the file chosen before, nil: none
@property(nonatomic, copy) NSString* chosen;                     // nil until a file is touched
@end

@implementation RebornFileList

- (void)viewDidLoad
{
    [super viewDidLoad];
    [self.tableView registerClass:UITableViewCell.class forCellReuseIdentifier:@"file"];
    if (self.parts.count > 1)
    {
        UISegmentedControl* parts = [[UISegmentedControl alloc] initWithItems:self.parts];
        parts.selectedSegmentIndex = self.part;
        [parts addTarget:self action:@selector(partChosen:) forControlEvents:UIControlEventValueChanged];
        self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithCustomView:parts];
    }
}

- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    const NSUInteger row = self.last != nil ? [self.files[self.part] indexOfObject:self.last] : NSNotFound;
    if (row != NSNotFound)
    {
        [self.tableView selectRowAtIndexPath:[NSIndexPath indexPathForRow:static_cast<NSInteger>(row) inSection:0]
                                    animated:NO
                              scrollPosition:UITableViewScrollPositionMiddle];
    }
}

- (void)partChosen:(UISegmentedControl*)parts
{
    self.part = parts.selectedSegmentIndex;
    [self.tableView reloadData];
    [self.tableView setContentOffset:CGPointMake(0, -self.tableView.adjustedContentInset.top) animated:NO];
}

- (NSInteger)tableView:(UITableView*)tableView numberOfRowsInSection:(NSInteger)section
{
    (void)tableView;
    (void)section;
    return static_cast<NSInteger>(self.files[self.part].count);
}

- (UITableViewCell*)tableView:(UITableView*)tableView cellForRowAtIndexPath:(NSIndexPath*)path
{
    UITableViewCell* cell = [tableView dequeueReusableCellWithIdentifier:@"file" forIndexPath:path];
    UIListContentConfiguration* content = cell.defaultContentConfiguration;
    content.text = self.files[self.part][path.row].stringByDeletingPathExtension;
    cell.contentConfiguration = content;
    return cell;
}

- (void)tableView:(UITableView*)tableView didSelectRowAtIndexPath:(NSIndexPath*)path
{
    (void)tableView;
    self.chosen = self.files[self.part][path.row];
}

@end

namespace reborn::platform
{

namespace
{
UIWindow* windowInFront()
{
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes)
    {
        if ([scene isKindOfClass:UIWindowScene.class])
        {
            return [[UIWindow alloc] initWithWindowScene:static_cast<UIWindowScene*>(scene)];
        }
    }
    return nil;
}

// What was chosen before, for the next list of the process.
NSInteger& lastPart()
{
    static NSInteger part = 0;
    return part;
}

NSString* __strong& lastFile()
{
    static NSString* file = nil;
    return file;
}
} // namespace

bool chooseFromList(const char* title, const std::string& folder, std::span<const FileFilter> filters,
                    std::string& chosen, std::string& error)
{
    @autoreleasepool
    {
        NSError* reason = nil;
        NSArray<NSString*>* all = [NSFileManager.defaultManager contentsOfDirectoryAtPath:@(folder.c_str())
                                                                                    error:&reason];
        if (all == nil)
        {
            error = folder + ": " + (reason != nil ? reason.localizedDescription.UTF8String : "cannot be read");
            return false;
        }
        all = [all sortedArrayUsingSelector:@selector(localizedStandardCompare:)];
        NSMutableArray<NSString*>* parts = [NSMutableArray array];
        NSMutableArray<NSArray<NSString*>*>* files = [NSMutableArray array];
        for (const FileFilter& filter : filters)
        {
            NSString* extension = @(filter.extensions);
            if ([extension containsString:@";"])
            {
                continue; // the parts together
            }
            NSIndexSet* fit = [all indexesOfObjectsPassingTest:^BOOL(NSString* name, NSUInteger, BOOL*) {
              return [name.pathExtension caseInsensitiveCompare:extension] == NSOrderedSame;
            }];
            // "Missions (*.mis)": the name without what only a file dialog needs.
            [parts addObject:[@(filter.name) componentsSeparatedByString:@" ("].firstObject];
            [files addObject:[all objectsAtIndexes:fit]];
        }
        UIWindow* window = windowInFront();
        if (window == nil || parts.count == 0)
        {
            error = "no window for the list of files";
            return false;
        }

        RebornFileList* list = [[RebornFileList alloc] initWithStyle:UITableViewStyleInsetGrouped];
        list.title = @(title);
        list.parts = parts;
        list.files = files;
        list.part = lastPart() < static_cast<NSInteger>(parts.count) ? lastPart() : 0;
        list.last = lastFile();
        window.rootViewController = [[UINavigationController alloc] initWithRootViewController:list];
        window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
        [window makeKeyAndVisible];
        while (list.chosen == nil)
        {
            SDL_PumpEvents();
            SDL_Delay(10);
        }
        window.hidden = YES;
        window.rootViewController = nil;
        lastPart() = list.part;
        lastFile() = list.chosen;
        chosen = folder;
        if (chosen.empty() || chosen.back() != '/')
        {
            chosen += '/';
        }
        chosen += list.chosen.UTF8String;
        return true;
    }
}

} // namespace reborn::platform
