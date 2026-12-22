#import <AppKit/AppKit.h>

#include "star/platform/system.hpp"

namespace star::platform {
    static NSURL* url_of(const std::filesystem::path& file) {
        return [NSURL fileURLWithPath:[NSString stringWithUTF8String:file.c_str()]];
    }

    void show_file(const std::filesystem::path& file) {
        [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[ url_of(file) ]];
    }

    void remember_recent_file(const std::filesystem::path& file) {
        [NSDocumentController.sharedDocumentController noteNewRecentDocumentURL:url_of(file)];
    }

    bool move_to_trash(const std::filesystem::path& file) {
        return [NSFileManager.defaultManager trashItemAtURL:url_of(file) resultingItemURL:nil error:nil];
    }

    void set_appearance(const Appearance appearance) {
        NSAppearance* wanted = nil;
        if (appearance != Appearance::System)
            wanted = [NSAppearance appearanceNamed:appearance == Appearance::Light ? NSAppearanceNameAqua
                                                                                   : NSAppearanceNameDarkAqua];
        if (NSApp.appearance != wanted)
            NSApp.appearance = wanted;
    }

    bool prefers_reduced_motion() {
        return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
    }

    bool can_pick_screen_color() {
        return true;
    }

    void pick_screen_color(std::function<void(const Vector3&)> picked) {
        [[[NSColorSampler alloc] init] showSamplerWithSelectionHandler:^(NSColor* chosen) {
          NSColor* color = [chosen colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
          if (color)
              picked({static_cast<f32>(color.redComponent), static_cast<f32>(color.greenComponent),
                      static_cast<f32>(color.blueComponent)});
        }];
    }
} // namespace star::platform
