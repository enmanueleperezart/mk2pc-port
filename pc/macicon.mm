// macOS only: Dock icon while the plain executable runs (no .app bundle needed) and the ROM-folder chooser.
#import <Cocoa/Cocoa.h>
#include "icon_mac.h"

extern "C" void mk2_set_dock_icon(void)
{
    @autoreleasepool {
        NSData *d = [NSData dataWithBytes:mk2_icon_png length:mk2_icon_png_len];
        NSImage *im = [[NSImage alloc] initWithData:d];
        if (im) [NSApp setApplicationIconImage:im];
    }
}

// Dock icon from raw RGBA pixels (made at run time from the player's own ROM)
extern "C" void mk2_set_dock_icon_rgba(const unsigned char *rgba, int w, int h)
{
    @autoreleasepool {
        NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4
            hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32];
        if (!rep) return;
        unsigned char *o = [rep bitmapData];   // Cocoa expects premultiplied alpha
        for (size_t i = 0; i < (size_t)w * h; i++) { const unsigned a = rgba[i * 4 + 3]; for (int k = 0; k < 3; k++) o[i * 4 + k] = (unsigned char)(rgba[i * 4 + k] * a / 255); o[i * 4 + 3] = (unsigned char)a; }
        NSImage *im = [[NSImage alloc] initWithSize:NSMakeSize(w, h)];
        [im addRepresentation:rep];
        [NSApp setApplicationIconImage:im];
    }
}

// Folder chooser for the ROM folder (used when the .app is started without ROMs). Returns 1 and the UTF-8 path in out.
extern "C" int mk2_choose_folder(char *out, int n)
{
    int ok = 0;
    @autoreleasepool {
        [NSApp activateIgnoringOtherApps:YES];
        NSOpenPanel *pn = [NSOpenPanel openPanel];
        pn.canChooseDirectories = YES; pn.canChooseFiles = NO; pn.allowsMultipleSelection = NO;
        pn.message = @"Folder with the ROM files (the files INSIDE mk2.zip, unzipped)";
        if ([pn runModal] == NSModalResponseOK && pn.URL) { snprintf(out, n, "%s", pn.URL.path.UTF8String); ok = 1; }
    }
    return ok;
}
