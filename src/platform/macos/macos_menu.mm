#include "macos_menu.hpp"

#import <AppKit/AppKit.h>

namespace star::platform::macos {
    static NSString* text_of(const std::string& text) {
        return [NSString stringWithUTF8String:text.c_str()];
    }

    static NSString* key_of(const Shortcut& shortcut) {
        const auto code = static_cast<u16>(shortcut.key);
        if (shortcut.key == KeyCode::Unknown)
            return @"";
        if (shortcut.key == KeyCode::Delete || shortcut.key == KeyCode::Backspace)
            return [NSString stringWithFormat:@"%C", static_cast<unichar>(NSBackspaceCharacter)];
        if (code >= static_cast<u16>(KeyCode::F1) && code <= static_cast<u16>(KeyCode::F12))
            return [NSString stringWithFormat:@"%C", static_cast<unichar>(NSF1FunctionKey + code -
                                                                          static_cast<u16>(KeyCode::F1))];
        return [[NSString stringWithFormat:@"%C", static_cast<unichar>(code)] lowercaseString];
    }

    static NSEventModifierFlags modifiers_of(const Shortcut& shortcut) {
        return (shortcut.command ? NSEventModifierFlagCommand : 0) | (shortcut.shift ? NSEventModifierFlagShift : 0);
    }

    static NSImage* icon_of(const std::string& file) {
        NSImage* image = [[NSImage alloc] initWithContentsOfFile:text_of(file)];
        [image setTemplate:YES];
        image.size = NSMakeSize(16.0, 16.0);
        return image;
    }
} // namespace star::platform::macos

@interface StarMenuAction : NSObject
@property(nonatomic) std::function<void()> action;
- (void)run:(id)sender;
@end

@implementation StarMenuAction
- (void)run:(id)sender {
    if (self.action)
        self.action();
}
@end

namespace star::platform::macos {
    static void fill(NSMenu* menu, const std::vector<MenuItem>& items) {
        [menu removeAllItems];
        menu.autoenablesItems = NO;
        for (const auto& item : items) {
            if (item.label.empty()) {
                [menu addItem:[NSMenuItem separatorItem]];
                continue;
            }
            NSMenuItem* entry = [[NSMenuItem alloc] initWithTitle:text_of(item.label)
                                                           action:@selector(run:)
                                                    keyEquivalent:key_of(item.shortcut)];
            entry.keyEquivalentModifierMask = modifiers_of(item.shortcut);
            entry.enabled = item.enabled;
            entry.state = item.checked ? NSControlStateValueOn : NSControlStateValueOff;
            if (!item.icon.empty())
                entry.image = icon_of(item.icon);

            if (item.items.empty()) {
                StarMenuAction* target = [[StarMenuAction alloc] init];
                target.action = item.action;
                entry.target = target;
                entry.representedObject = target;
            } else {
                entry.submenu = [[NSMenu alloc] initWithTitle:entry.title];
                fill(entry.submenu, item.items);
            }
            [menu addItem:entry];
        }
    }
} // namespace star::platform::macos

@interface StarMenuSource : NSObject <NSMenuDelegate>
@property(nonatomic) std::function<std::vector<star::platform::MenuItem>()> items;
@property(nonatomic, strong) StarMenuAction* shortcut;
@end

@implementation StarMenuSource
- (void)menuNeedsUpdate:(NSMenu*)menu {
    star::platform::macos::fill(menu, self.items());
}

- (BOOL)menuHasKeyEquivalent:(NSMenu*)menu
                    forEvent:(NSEvent*)event
                      target:(id _Nullable* _Nonnull)target
                      action:(SEL _Nullable* _Nonnull)action {
    using namespace star::platform;
    NSString* typed = event.charactersIgnoringModifiers.uppercaseString;
    const auto held = event.modifierFlags;
    if (typed.length != 1 || !(held & NSEventModifierFlagCommand) || (held & NSEventModifierFlagControl))
        return NO;

    const KeyEvent pressed{.key = static_cast<KeyCode>([typed characterAtIndex:0]),
                           .action = InputAction::Press,
                           .ctrl_pressed = false,
                           .alt_pressed = (held & NSEventModifierFlagOption) != 0,
                           .shift_pressed = (held & NSEventModifierFlagShift) != 0,
                           .command_pressed = true};
    const auto items = self.items();
    const auto* item = find_shortcut(items, pressed);
    if (!item)
        return NO;
    self.shortcut = [[StarMenuAction alloc] init];
    self.shortcut.action = item->action;
    *target = self.shortcut;
    *action = @selector(run:);
    return YES;
}
@end

namespace star::platform::macos {
    static bool is_help(const Menu& menu) {
        return menu.title == "Help";
    }

    static void insert_menu(const Menu& menu, const NSInteger index, NSMutableArray* sources) {
        StarMenuSource* source = [[StarMenuSource alloc] init];
        source.items = menu.items;
        [sources addObject:source];

        NSMenu* content = [[NSMenu alloc] initWithTitle:text_of(menu.title)];
        content.delegate = source;
        NSMenuItem* entry = [[NSMenuItem alloc] initWithTitle:content.title action:nil keyEquivalent:@""];
        entry.submenu = content;
        [NSApp.mainMenu insertItem:entry atIndex:index];
        if (is_help(menu))
            NSApp.helpMenu = content;
    }

    static void insert_application_items(const Menu& menu) {
        static NSMutableArray<NSMenuItem*>* added = [NSMutableArray array];
        NSMenu* application = NSApp.mainMenu.itemArray.firstObject.submenu;
        for (NSMenuItem* item in application.itemArray)
            if (!item.action && !item.submenu && !item.separatorItem)
                [application removeItem:item];
        for (NSMenuItem* item in added)
            [application removeItem:item];
        [added removeAllObjects];

        NSMenu* source = [[NSMenu alloc] initWithTitle:@""];
        fill(source, menu.items());
        constexpr NSInteger AFTER_ABOUT = 2;
        for (NSMenuItem* item in source.itemArray) {
            [source removeItem:item];
            [application insertItem:item atIndex:AFTER_ABOUT + static_cast<NSInteger>(added.count)];
            [added addObject:item];
        }
    }

    void set_menu_bar(std::vector<Menu> menus) {
        static NSMutableArray* sources;
        static NSArray<NSMenuItem*>* system_items;
        if (!system_items) {
            const NSInteger repeated = [NSApp.windowsMenu indexOfItemWithTarget:nil
                                                                      andAction:@selector(toggleFullScreen:)];
            if (repeated >= 0)
                [NSApp.windowsMenu removeItemAtIndex:repeated];
            system_items = [NSApp.mainMenu.itemArray copy];
        }
        sources = [NSMutableArray array];

        [NSApp.mainMenu removeAllItems];
        for (NSMenuItem* item in system_items)
            [NSApp.mainMenu addItem:item];
        for (const auto& menu : menus) {
            if (menu.is_application)
                insert_application_items(menu);
            else
                insert_menu(menu, is_help(menu) ? NSApp.mainMenu.numberOfItems : NSApp.mainMenu.numberOfItems - 1,
                            sources);
        }
    }

    void run_menu(void* window, const std::vector<MenuItem>& items, const Vector2& at) {
        NSWindow* owner = (__bridge NSWindow*)window;
        NSView* view = owner.contentView;
        NSMenu* menu = [[NSMenu alloc] initWithTitle:@""];
        fill(menu, items);

        const NSUInteger held = NSEvent.pressedMouseButtons;
        const NSPoint place = NSMakePoint(at.x, view.isFlipped ? at.y : NSHeight(view.bounds) - at.y);
        [menu popUpMenuPositioningItem:nil atLocation:place inView:view];

        const NSUInteger released = held & ~NSEvent.pressedMouseButtons;
        for (const auto [button, type] : {std::pair{0, NSEventTypeLeftMouseUp}, std::pair{1, NSEventTypeRightMouseUp}})
            if (released & (1u << button))
                [NSApp postEvent:[NSEvent mouseEventWithType:type
                                                    location:[view convertPoint:place toView:nil]
                                               modifierFlags:0
                                                   timestamp:NSProcessInfo.processInfo.systemUptime
                                                windowNumber:owner.windowNumber
                                                     context:nil
                                                 eventNumber:0
                                                  clickCount:1
                                                    pressure:0.0f]
                         atStart:YES];
    }
} // namespace star::platform::macos
