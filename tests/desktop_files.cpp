#include "file_drag.hpp"
#include <iostream>
#ifdef __APPLE__
#include "files_macos.hpp"
@interface FileSource : NSObject
@property(strong) NSPasteboard* draggingPasteboard;
@end
@implementation FileSource
- (NSPoint)draggingLocation { return NSMakePoint(10,15); }
- (NSDragOperation)draggingSourceOperationMask { return NSDragOperationCopy; }
@end
#else
#include "files_x11.hpp"
#endif

int main() {
    int drops=0,leaves=0;
    std::vector<std::wstring> paths;
    int offers=0,x=0,y=0;
    xn::FileHandler reject=[&](const xn::FileEvent& e){
        if (e.phase==xn::FilePhase::enter) ++offers;
        return false;
    };
    xn::FileHandler accept=[&](const xn::FileEvent& event) {
        if (event.phase==xn::FilePhase::drop) {++drops;paths=event.paths;x=event.x;y=event.y;}
        if (event.phase==xn::FilePhase::leave) ++leaves;
        return !event.formats.empty();
    };
#ifdef __APPLE__
    @autoreleasepool {
        [NSApplication sharedApplication];
        auto* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,100,100)
            styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
        auto* root=[[XNFileReceiver alloc] initWithFrame:window.contentView.bounds];
        window.contentView=root;
        [root acceptFiles:accept];
        auto* dest=[[XNFileReceiver alloc] initWithFrame:NSMakeRect(4,5,80,80)];
        [root addSubview:dest];
        [dest acceptFiles:reject];
        FileSource* source=[FileSource new];
        NSPasteboard* board=[NSPasteboard pasteboardWithUniqueName];
        source.draggingPasteboard=board;
        if (![board writeObjects:@[[NSURL fileURLWithPath:@"/tmp/one two.txt" isDirectory:NO],
                                   [NSURL fileURLWithPath:@"/tmp/\u044f.png" isDirectory:NO]]]) return 2;
        id<NSDraggingInfo> drag=(id<NSDraggingInfo>)source;
        if ([dest draggingEntered:drag]!=NSDragOperationCopy) return 3;
        [dest draggingExited:drag];
        if ([dest draggingEntered:drag]!=NSDragOperationCopy || ![dest performDragOperation:drag]) return 4;
        [board releaseGlobally];
        [window orderOut:nil];
    }
#else
    auto* d=XOpenDisplay(nullptr);
    if (!d) return 2;
    auto create=[&]{return XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,100,100,0,0,0);};
    auto dest=create(),source=create();
    auto atom=[&](const char* s){return XInternAtom(d,s,False);};
    auto type=atom("text/uri-list");
    XSetSelectionOwner(d,atom("XdndSelection"),source,CurrentTime);
    xn::desktop::Xdnd receiver(d,dest,[&](int x,int y){return xn::detail::FileHit{&reject,x-4,y-5}.withHost(accept,x,y);});
    auto send=[&](const char* message,long a=0,long b=0) {
        XEvent e{};
        e.xclient.type=ClientMessage;e.xclient.format=32;e.xclient.window=dest;
        e.xclient.message_type=atom(message);
        e.xclient.data.l[0]=source;e.xclient.data.l[1]=a;e.xclient.data.l[2]=b;
        return receiver.event(e);
    };
    for (int i=0;i<2;++i) {
        if (!send("XdndEnter",5L<<24,type) || !send("XdndPosition",0,(10<<16)|15)) return 3;
        if (!send(i==0 ? "XdndLeave" : "XdndDrop")) return 4;
    }
    XEvent request{};
    XSync(d,False);
    if (!XCheckTypedEvent(d,SelectionRequest,&request)) return 5;
    auto& r=request.xselectionrequest;
    if (r.target!=type || r.requestor!=dest) return 6;
    const unsigned char data[]="file:///tmp/one%20two.txt\r\nfile:///tmp/%D1%8F.png\r\n";
    XChangeProperty(d,dest,r.property,type,8,PropModeReplace,data,sizeof(data)-1);
    XEvent response{};
    response.xselection.type=SelectionNotify;response.xselection.requestor=dest;
    response.xselection.selection=r.selection;response.xselection.target=type;response.xselection.property=r.property;
    if (!receiver.event(response)) return 7;
    XDestroyWindow(d,source);XDestroyWindow(d,dest);XCloseDisplay(d);
#endif
    if (offers!=2 || x!=10 || y!=15 || leaves!=1 || drops!=1 || paths!=std::vector<std::wstring>{L"/tmp/one two.txt",L"/tmp/\u044f.png"}) {
        std::cerr<<"leaves "<<leaves<<" drops "<<drops<<" paths "<<paths.size()<<'\n';return 8;
    }
}
