// Keep Cocoa and WebKit headers isolated from the engine's platform macros.
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <WebKit/WebKit.h>
#include "source_panorama.h"

using namespace SourcePanorama;
static WKWebView *surface;
static Page active;
static int previousTime, previousCash;
static NSDictionary *lastRoster;
static NSTimeInterval nextRosterCheck;
static int percent;
static bool levelReady, documentReady, homeShown, openSettings;
static NSMutableArray<NSDictionary *> *pending;
static NSString *const names[] = { @"", @"mainmenu", @"teamselectmenu", @"buymenu", @"loadingscreen", @"pausemenu" };

@interface SourcePanelHost : NSObject<WKScriptMessageHandler,WKNavigationDelegate>
@property(nonatomic,copy) NSURL *entry;
@property(nonatomic) BOOL centerBuyWheel;
@end
@implementation SourcePanelHost
- (void)userContentController:(WKUserContentController *)sender didReceiveScriptMessage:(WKScriptMessage *)msg
{
    if (msg.webView != surface || !msg.frameInfo.mainFrame || ![msg.body isKindOfClass:NSDictionary.class])
        return;
    NSDictionary *body = msg.body;
    NSString *type = body[@"type"];
    if (![type isKindOfClass:NSString.class]) return;
    if ([type isEqual:@"log"] || [type isEqual:@"ready"]) {
        if ([type isEqual:@"ready"]) {
            if (self.centerBuyWheel && !documentReady && active == Buy) {
                WKWebView *view = surface;
                NSString *position = @"(()=>{const logo=document.getElementById('TeamLogo');if(!logo)return null;"
                    "const r=logo.getBoundingClientRect();return [(r.x+r.width/2)/innerWidth,(r.y+r.height/2)/innerHeight]})()";
                NSPoint mouse = NSEvent.mouseLocation;
                [view evaluateJavaScript:position completionHandler:^(id result, NSError *error) {
                    if (error || view != surface || !view.window.isKeyWindow || active != Buy ||
                        !NSEqualPoints(mouse, NSEvent.mouseLocation) ||
                        ![result isKindOfClass:NSArray.class] || [result count] != 2) return;
                    CGFloat x = [result[0] doubleValue], y = [result[1] doubleValue];
                    if (!(x > 0 && x < 1 && y > 0 && y < 1)) return;
                    NSPoint local = NSMakePoint(x * NSWidth(view.bounds), (view.isFlipped ? y : 1-y) * NSHeight(view.bounds));
                    NSPoint point = [view.window convertPointToScreen:[view convertPoint:local toView:nil]];
                    CGWarpMouseCursorPosition(CGPointMake(point.x, NSMaxY(NSScreen.screens.firstObject.frame) - point.y));
                }];
            }
            documentReady = true;
            if (active == Home) homeShown = true;
            if ((active == PauseMenu || active == Home) && openSettings) {
                openSettings = false;
                Key(active, "key_settings");
            }
            if (active == Loading) Progress(percent * .01f, levelReady);
        }
        fprintf(stderr, "[Panorama] %s %s\n", type.UTF8String, [body[@"value"] description].UTF8String);
        return;
    }
    // Restoring a settings tab can update every numeric control at once.
    if (pending.count < 96 && [@[@"join",@"close",@"buy",@"rebuy",@"autobuy",@"map",@"exit",@"setting",@"bindings",@"background",@"save",@"refresh",@"video",@"pause"] containsObject:type])
        [pending addObject:body];
}
- (void)webView:(WKWebView *)view decidePolicyForNavigationAction:(WKNavigationAction *)action
        decisionHandler:(void (^)(WKNavigationActionPolicy))decision
{
    // One initial local document, no external pages or user navigations.
    const BOOL authorized = self.entry && [action.request.URL isEqual:self.entry] && action.targetFrame.mainFrame;
    if (authorized) self.entry = nil;
    decision(authorized ?
        WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)view
{
    if (view == surface) [pending addObject:@{@"type":@"close"}];
}
@end

static NSString *String(const char *s) { return [NSString stringWithUTF8String:s] ?: @""; }

static NSArray *BuyItems(const State &s)
{
    NSMutableArray *items = [NSMutableArray array];
    for (int i=0; i<6; ++i) [items addObject:[NSMutableArray array]];
    for (int i=0; i<s.itemCount; ++i) {
        const Item &item = s.items[i];
        [items[item.category] addObject:@{@"title":String(item.title),@"gun":String(item.gun),
            @"price":@(item.price),@"clip":@(item.clip),@"reserve":@(item.reserve),
            @"damage":@(item.damage),@"cycleTime":@(item.cycleTime),@"armorRatio":@(item.armorRatio),
            @"reward":@(item.reward),@"rewardPercent":@(item.rewardPercent)}];
    }
    return items;
}

// Pass an in-memory still to the original backbuffer panel. The image
// stays inside this WKWebView and is not written to the screenshot folder.
static NSString *Backbuffer(const State &s)
{
    if (!s.backbuffer) return @"";
    unsigned char *planes[5] = {const_cast<unsigned char *>(s.backbuffer)};
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc]
        initWithBitmapDataPlanes:planes pixelsWide:s.width pixelsHigh:s.height
        bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO
        colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:s.width*3 bitsPerPixel:24];
    NSData *data = [bitmap representationUsingType:NSBitmapImageFileTypeJPEG
        properties:@{NSImageCompressionFactor:@0.91}];
    return data ? [@"data:image/jpeg;base64," stringByAppendingString:[data base64EncodedStringWithOptions:0]] : @"";
}

static NSDictionary *RosterData(const Roster &s)
{
    NSMutableArray *players = [NSMutableArray array];
    for (int i=0; i<s.count; ++i) {
        const Player &p = s.players[i];
        [players addObject:@{@"id":@(p.id),@"team":@(p.team),@"bot":@(p.bot),@"name":String(p.name)}];
    }
    return @{@"players":players, @"team":@(s.team), @"local":@(s.local)};
}

static NSString *StateJSON(const State &s)
{
    NSDictionary *roster = RosterData(s);
    if (s.page == Teams) lastRoster = roster;
    NSMutableDictionary *settings = [NSMutableDictionary dictionary];
    NSMutableDictionary *defaults = [NSMutableDictionary dictionary];
    for (int i=0; i<s.numSettings; ++i) {
        settings[String(s.settings[i].name)] = @(s.settings[i].value).stringValue;
        defaults[String(s.settings[i].name)] = @(s.settings[i].defaultValue).stringValue;
    }
    NSMutableDictionary *video = [NSMutableDictionary dictionary];
    for (int i=0; i<s.numVideo; ++i) {
        video[String(s.video[i].name)] = @(s.video[i].value);
        defaults[String(s.video[i].name)] = @(s.video[i].defaultValue).stringValue;
    }
    NSDictionary *data = @{@"video":video,@"settings":settings,@"page":names[s.page],@"language":String(s.language),@"team":@(s.team),
        @"settingDefaults":defaults,@"showLegacyNotice":@(s.page == Home && !homeShown),
        @"background":String(s.background),@"frame":Backbuffer(s),
        @"display":@{@"width":@(s.width),@"height":@(s.height),@"samples":@(s.samples),
            @"DisplayModeEnum":@(s.displayMode),@"FilteringMode":@(s.filtering),
            @"CSMQualityLevel":@(s.shadows),@"ModelTextureDetail":@(s.textureDetail),
            @"EffectDetail":@(s.effects),@"ShaderDetail":@(s.shaders),
            @"MatQueueMode":@(s.queueMode),@"FXAA":@(int(s.fxaa)),
            @"VSync":@(s.vsync),@"ColorMode":@(int(s.tv)),@"MotionBlur":@(int(s.motionBlur))},
        @"local":@(s.local),@"players":roster[@"players"],@"map":String(s.map),@"items":BuyItems(s),
        @"noNumberBuy":@(s.noNumberBuy),
        @"cash":@(s.cash),@"seconds":@(s.seconds),
        @"bindings":@{@"bind_cancelselect":String(s.cancel),@"bind_rebuy":String(s.rebuy),
            @"bind_autobuy":String(s.autobuy),@"buywheel_donate_key":String(s.donate)},
        @"cvars":@{@"game_type":@(s.gameType).stringValue,@"game_mode":@(s.gameMode).stringValue,
            @"mp_roundtime":@(s.roundTime).stringValue,@"mp_fraglimit":@(s.fragLimit).stringValue,
            @"mp_maxrounds":@(s.maxRounds).stringValue}};
    NSData *json = [NSJSONSerialization dataWithJSONObject:data options:0 error:nil];
    return [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding];
}

void SourcePanorama::Dismiss(Page page)
{
    if (!surface || (page != None && page != active)) return;
    fprintf(stderr,"[Panorama] closing %s\n",names[active].UTF8String);
    [surface.configuration.userContentController removeScriptMessageHandlerForName:@"panorama"];
    [surface stopLoading];
    [surface removeFromSuperview];
    lastRoster = nil;
    nextRosterCheck = 0;
    pending = nil;
    surface = nil;
    active = None;
}

bool SourcePanorama::Present(const State &s)
{
    @autoreleasepool {
        if (![NSThread isMainThread]) return false;
        if (active == s.page && surface) return true;
        NSWindow *window = NSApp.keyWindow ?: NSApp.mainWindow;
        if (!window) for (NSWindow *candidate in NSApp.windows) {
            if (candidate.isVisible && candidate.canBecomeKeyWindow) { window = candidate; break; }
        }
        NSURL *base = [NSURL fileURLWithPath:[String(s.game) stringByAppendingPathComponent:@"rocketui/legacy"] isDirectory:YES];
        NSURL *entry = [base URLByAppendingPathComponent:@"index.html"];
        if (!window.contentView || ![NSFileManager.defaultManager fileExistsAtPath:entry.path]) return false;
        Dismiss(None);
        SourcePanelHost *host = [SourcePanelHost new];
        host.centerBuyWheel = s.page == Buy && s.centerBuyWheel;
        WKWebViewConfiguration *config = [WKWebViewConfiguration new];
        config.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
        NSString *script = [@"window.NativeState=" stringByAppendingString:StateJSON(s)];
        [config.userContentController addUserScript:[[WKUserScript alloc] initWithSource:script
            injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES]];
        [config.userContentController addScriptMessageHandler:host name:@"panorama"];
        pending = [NSMutableArray array];
        active = s.page;
        percent = 0;
        levelReady = documentReady = openSettings = false;
        previousTime = s.seconds;
        previousCash = s.cash;
        NSView *parent = window.contentView;
        surface = [[WKWebView alloc] initWithFrame:parent.bounds configuration:config];
        host.entry = entry;
        surface.navigationDelegate = host;
        surface.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [parent addSubview:surface positioned:NSWindowAbove relativeTo:nil];
        [window makeFirstResponder:surface];
        [surface loadFileURL:entry allowingReadAccessToURL:base];
        fprintf(stderr,"[Panorama] opening %s %.0fx%.0f\n",names[active].UTF8String,
                parent.bounds.size.width,parent.bounds.size.height);
        return true;
    }
}

bool SourcePanorama::DonationHeld(int key)
{
    const CGKeyCode codes[] = { kVK_Control, kVK_Option, kVK_Shift };
    return key >= 0 && key < 3 && CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, codes[key]);
}

bool SourcePanorama::Poll(Action &out)
{
    if (!surface) return false;
    @autoreleasepool {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);
        NSDictionary *action = pending.firstObject;
        if (!action) return false;
        out.page = active;
        out.number = [action[@"number"] isKindOfClass:NSNumber.class] ? [action[@"number"] floatValue] : NAN;
        out.gameType = [action[@"gameType"] intValue];
        out.gameMode = [action[@"gameMode"] intValue];
        out.difficulty = [action[@"difficulty"] intValue];
        strlcpy(out.type, [action[@"type"] UTF8String], sizeof(out.type));
        strlcpy(out.value, [action[@"value"] description].UTF8String ?: "", sizeof(out.value));
        if ([action[@"type"] isEqual:@"video"] && [action[@"values"] isKindOfClass:NSDictionary.class]) {
            NSDictionary *values = action[@"values"];
            for (int i=0; i<NumVideoOptions; ++i) {
                id value = values[String(videoOptions[i].name)];
                if (![value isKindOfClass:NSNumber.class]) continue;
                out.edited[i] = true;
                out.video[i] = [value floatValue];
            }
        }
        [pending removeObjectAtIndex:0];
        return true;
    }
}

void SourcePanorama::Progress(float fraction, bool ready)
{
    if (!surface || active != Loading) return;
    percent = MAX(percent, MIN(100, (int)lround(fraction * 100)));
    levelReady |= ready;
    if (!documentReady) return;
    [surface evaluateJavaScript:[NSString stringWithFormat:@"Controls.progress(%d,%d)",percent,levelReady]
              completionHandler:nil];
}

Page SourcePanorama::Current() { return active; }

void SourcePanorama::UpdateSettings(const State &state, int revision)
{
    if (!surface || (active != Home && active != PauseMenu) || !documentReady) return;
    @autoreleasepool {
        NSString *script = [NSString stringWithFormat:@"Controls.readSettings(%@,%d)",StateJSON(state),revision];
        [surface evaluateJavaScript:script completionHandler:^(id result, NSError *error) {
            if (error) fprintf(stderr,"[Panorama] input failed %s\n",error.description.UTF8String);
        }];
    }
}

void SourcePanorama::UpdateBindings(const KeyBinding *bindings, int count)
{
    if (!surface || (active != Home && active != PauseMenu)) return;
    @autoreleasepool {
        NSMutableDictionary *keys = [NSMutableDictionary dictionary];
        for (int i=0; i<count; ++i) {
            NSString *action = String(bindings[i].action);
            keys[action] = String(bindings[i].key);
            keys[[@"pad:" stringByAppendingString:action]] = String(bindings[i].joystick);
        }
        NSData *payload = [NSJSONSerialization dataWithJSONObject:keys options:0 error:nil];
        NSString *json = [[NSString alloc] initWithData:payload encoding:NSUTF8StringEncoding];
        [surface evaluateJavaScript:[NSString stringWithFormat:@"Controls.updateBindings(%@)",json]
            completionHandler:nil];
    }
}

void SourcePanorama::Update(int seconds, int cash)
{
    if (!surface || surface.loading || !documentReady) return;
    if (active == Teams && CFAbsoluteTimeGetCurrent() >= nextRosterCheck) {
        // Read while this page is visible, including after the timer stops.
        nextRosterCheck = CFAbsoluteTimeGetCurrent() + .25;
        Roster current{};
        ReadRoster(current);
        NSDictionary *roster = RosterData(current);
        if (![roster isEqual:lastRoster]) {
            lastRoster = roster;
            NSData *payload = [NSJSONSerialization dataWithJSONObject:roster options:0 error:nil];
            NSString *json = [[NSString alloc] initWithData:payload encoding:NSUTF8StringEncoding];
            [surface evaluateJavaScript:[NSString stringWithFormat:@"Controls.updateRoster(%@)",json]
                      completionHandler:nil];
        }
    }
    const bool refresh = active == Buy && BuyItemsDirty();
    if (!refresh && seconds == previousTime && cash == previousCash) return;
    previousTime = seconds;
    previousCash = cash;
    NSString *items = @"null";
    if (refresh) {
        State state{};
        BuyState(state);
        NSData *payload = [NSJSONSerialization dataWithJSONObject:BuyItems(state) options:0 error:nil];
        items = [[NSString alloc] initWithData:payload encoding:NSUTF8StringEncoding];
    }
    [surface evaluateJavaScript:[NSString stringWithFormat:@"Controls.update(%d,%d,%@)",seconds,cash,items]
              completionHandler:nil];
}

bool SourcePanorama::Key(Page page, const char *key, bool activate)
{
    if (!surface || (page != None && active != page)) return false;
    if ((active == PauseMenu || active == Home) && !documentReady && !strcmp(key, "key_settings")) {
        openSettings = true;
        return true;
    }
    NSData *payload = [NSJSONSerialization dataWithJSONObject:@[String(key)] options:0 error:nil];
    NSString *arg = [[NSString alloc] initWithData:payload encoding:NSUTF8StringEncoding];
    NSString *method = activate ? @"activate" : @"key";
    [surface evaluateJavaScript:[NSString stringWithFormat:@"Host.%@(%@[0])",method,arg]
        completionHandler:^(id result, NSError *error) {
            if (error) fprintf(stderr,"[Panorama] input failed %s\n",error.description.UTF8String);
        }];
    return true;
}

void SourcePanorama::Snapshot(const char *directory)
{
    if (!surface) return;
    NSString *file = [String(directory) stringByAppendingPathComponent:
        [NSString stringWithFormat:@"screenshots/source_%@.tiff",names[active]]];
    [surface takeSnapshotWithConfiguration:nil completionHandler:^(NSImage *image, NSError *error) {
        // Source exports its own PNG symbols. Stay out of ImageIO's PNG writer.
        if ([image.TIFFRepresentation writeToFile:file atomically:YES]) fprintf(stderr,"[Panorama] saved %s\n",file.UTF8String);
        else fprintf(stderr,"[Panorama] snapshot failed %s\n",error.localizedDescription.UTF8String ?: "");
    }];
}
