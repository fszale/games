#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

@interface AppDelegate : NSObject <NSApplicationDelegate, WKNavigationDelegate>
@property NSWindow *window;
@property WKWebView *game;
@end

@implementation AppDelegate
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSRect visible = NSScreen.mainScreen.visibleFrame;
    NSRect size = NSMakeRect(0, 0, MIN(1120, visible.size.width - 36), MIN(745, visible.size.height - 55));
    self.window = [[NSWindow alloc] initWithContentRect:size
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                  NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO];
    self.window.title = @"Suncrest Duel";
    self.window.minSize = NSMakeSize(620, 445);
    self.window.backgroundColor = [NSColor colorWithRed:0.035 green:0.055 blue:0.082 alpha:1];
    WKWebViewConfiguration *config = [WKWebViewConfiguration new];
    config.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
    self.game = [[WKWebView alloc] initWithFrame:size configuration:config];
    self.game.underPageBackgroundColor = self.window.backgroundColor;
    self.game.navigationDelegate = self;
    self.window.contentView = self.game;
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.game];
    [NSApp activateIgnoringOtherApps:YES];
    NSURL *folder = [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"game" isDirectory:YES];
    [self.game loadFileURL:[folder URLByAppendingPathComponent:@"index.html"] allowingReadAccessToURL:folder];
}
- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation {
    [self.window makeFirstResponder:webView];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return YES; }
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        AppDelegate *delegate = [AppDelegate new];
        app.delegate = delegate;
        NSMenu *bar = [NSMenu new];
        NSMenuItem *main = [NSMenuItem new];
        [bar addItem:main];
        NSMenu *menu = [NSMenu new];
        [menu addItemWithTitle:@"Quit Suncrest Duel" action:@selector(terminate:) keyEquivalent:@"q"];
        main.submenu = menu;
        NSMenuItem *view = [NSMenuItem new];
        [bar addItem:view];
        NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"View"];
        NSMenuItem *fullscreen = [viewMenu addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
        fullscreen.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagCommand;
        view.submenu = viewMenu;
        app.mainMenu = bar;
        [app run];
    }
    return 0;
}
