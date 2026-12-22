#include "macos_window.hpp"

#import <AppKit/AppKit.h>

@interface StarTitleBar : NSObject
@property(nonatomic, weak) NSWindow* window;
@property(nonatomic, strong) NSToolbar* toolbar;
@property(nonatomic, strong) id monitor;
@property(nonatomic) std::function<bool(const star::Vector2&)> isDragArea;
@end

@implementation StarTitleBar
- (void)attach {
    NSWindow* window = self.window;
    window.titlebarAppearsTransparent = YES;
    window.titleVisibility = NSWindowTitleHidden;
    window.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
    self.toolbar = [[NSToolbar alloc] initWithIdentifier:@"title"];
    window.toolbar = self.toolbar;
    window.toolbarStyle = NSWindowToolbarStyleUnifiedCompact;
    [self fillWindow:nil];

    NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(enterFullScreen:) name:NSWindowWillEnterFullScreenNotification object:window];
    [center addObserver:self selector:@selector(fillWindow:) name:NSWindowDidEnterFullScreenNotification object:window];
    [center addObserver:self selector:@selector(fillWindow:) name:NSWindowWillExitFullScreenNotification object:window];
    [center addObserver:self selector:@selector(exitFullScreen:) name:NSWindowDidExitFullScreenNotification object:window];

    __weak StarTitleBar* bar = self;
    self.monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown
                                                         handler:^NSEvent*(NSEvent* event) {
                                                           return [bar takes:event] ? nil : event;
                                                         }];
}

- (void)detach {
    [NSEvent removeMonitor:self.monitor];
    [NSNotificationCenter.defaultCenter removeObserver:self];
}

- (void)fillWindow:(NSNotification*)notification {
    self.window.styleMask |= NSWindowStyleMaskFullSizeContentView;
}

- (void)enterFullScreen:(NSNotification*)notification {
    self.window.toolbar = nil;
    [self fillWindow:notification];
}

- (void)exitFullScreen:(NSNotification*)notification {
    self.window.toolbar = self.toolbar;
    [self fillWindow:notification];
}

- (BOOL)takes:(NSEvent*)event {
    NSWindow* window = self.window;
    if (event.window != window || !self.isDragArea)
        return NO;
    for (const auto kind : {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
        NSButton* button = [window standardWindowButton:kind];
        if (NSPointInRect([button convertPoint:event.locationInWindow fromView:nil], button.bounds))
            return NO;
    }

    const NSPoint place = event.locationInWindow;
    if (!self.isDragArea({static_cast<float>(place.x), static_cast<float>(NSHeight(window.frame) - place.y)}))
        return NO;
    if (event.clickCount == 2)
        [self doubleClick];
    else
        [window performWindowDragWithEvent:event];
    return YES;
}

- (void)doubleClick {
    NSString* action = [NSUserDefaults.standardUserDefaults stringForKey:@"AppleActionOnDoubleClick"];
    if ([action isEqualToString:@"Minimize"])
        [self.window performMiniaturize:nil];
    else if (![action isEqualToString:@"None"])
        [self.window performZoom:nil];
}
@end

@interface StarMenuFrames : NSObject
@property(nonatomic) std::function<void()> draw;
@property(nonatomic, strong) NSTimer* timer;
@end

@implementation StarMenuFrames
- (void)attach {
    NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(start:) name:NSMenuDidBeginTrackingNotification object:nil];
    [center addObserver:self selector:@selector(stop:) name:NSMenuDidEndTrackingNotification object:nil];
}

- (void)detach {
    [self stop:nil];
    [NSNotificationCenter.defaultCenter removeObserver:self];
}

- (void)start:(NSNotification*)notification {
    if (self.timer)
        return;
    const NSInteger rate = MAX(NSScreen.mainScreen.maximumFramesPerSecond, 60);
    __weak StarMenuFrames* frames = self;
    self.timer = [NSTimer timerWithTimeInterval:1.0 / static_cast<double>(rate)
                                        repeats:YES
                                          block:^(NSTimer*) {
                                            if (frames.draw)
                                                frames.draw();
                                          }];
    [NSRunLoop.currentRunLoop addTimer:self.timer forMode:NSRunLoopCommonModes];
}

- (void)stop:(NSNotification*)notification {
    [self.timer invalidate];
    self.timer = nil;
}
@end

namespace star::platform::macos {
    struct TitleBar::State {
        StarTitleBar* bar;
    };

    TitleBar::TitleBar(void* window, std::function<bool(const Vector2&)> is_drag_area)
        : m_state(std::make_unique<State>(State{[[StarTitleBar alloc] init]})) {
        m_state->bar.window = (__bridge NSWindow*)window;
        m_state->bar.isDragArea = std::move(is_drag_area);
        [m_state->bar attach];
    }

    TitleBar::~TitleBar() {
        [m_state->bar detach];
    }

    f32 TitleBar::buttons_width() const {
        NSWindow* window = m_state->bar.window;
        if (window.styleMask & NSWindowStyleMaskFullScreen)
            return 0.0f;
        NSButton* first = [window standardWindowButton:NSWindowCloseButton];
        NSButton* last = [window standardWindowButton:NSWindowZoomButton];
        const CGFloat margin = NSMinX([first convertRect:first.bounds toView:nil]);
        return static_cast<f32>(NSMaxX([last convertRect:last.bounds toView:nil]) + margin);
    }

    struct MenuFrames::State {
        StarMenuFrames* frames;
    };

    MenuFrames::MenuFrames(std::function<void()> draw)
        : m_state(std::make_unique<State>(State{[[StarMenuFrames alloc] init]})) {
        m_state->frames.draw = std::move(draw);
        [m_state->frames attach];
    }

    MenuFrames::~MenuFrames() {
        [m_state->frames detach];
    }

    void set_edited(void* window, const bool edited) {
        ((__bridge NSWindow*)window).documentEdited = edited;
    }
} // namespace star::platform::macos
