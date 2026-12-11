#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/UISettings.h"
#define JUCE_VST3HEADERS_INCLUDE_HEADERS_ONLY 1
#include <juce_audio_processors_headless/format_types/juce_VST3Headers.h>
#include <public.sdk/source/vst/hosting/hostclasses.h>
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <iostream>
using namespace Steinberg;
namespace {
struct Frame final : IPlugFrame {
    uint32 refs=1; int calls=0; IPlugView* view=nullptr; NSView* parent=nullptr;
    tresult PLUGIN_API queryInterface(const TUID id,void** out) override {
        if(FUnknownPrivate::iidEqual(id,IPlugFrame::iid)||FUnknownPrivate::iidEqual(id,FUnknown::iid)){*out=static_cast<IPlugFrame*>(this);addRef();return kResultOk;}*out=nullptr;return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override {return ++refs;}
    uint32 PLUGIN_API release() override {return --refs;}
    tresult PLUGIN_API resizeView(IPlugView* v,ViewRect* r) override {
        if(v!=view||!r||++calls>2000)return kResultFalse;
        [parent setFrameSize:NSMakeSize(r->getWidth(),r->getHeight())];
        return view->onSize(r); // Deliberately re-enter, as REAPER may do.
    }
};
}
int resizeHostChecks(const juce::String& bundlePath) {
    int failures=0, checks=0;
    auto check=[&](bool ok,const char* name){++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<name<<'\n';}};
    auto binary=juce::File(bundlePath).getChildFile("Contents/MacOS").findChildFiles(juce::File::findFiles,false)[0];
    void* module=dlopen(binary.getFullPathName().toRawUTF8(),RTLD_NOW|RTLD_LOCAL);
    check(module!=nullptr,"load native VST3 module");if(!module)return 1;
    auto url=CFURLCreateFromFileSystemRepresentation(nullptr,(const UInt8*)bundlePath.toRawUTF8(),bundlePath.getNumBytesAsUTF8(),true);
    auto bundle=CFBundleCreate(nullptr,url);CFRelease(url);
    auto entry=reinterpret_cast<bool(*)(CFBundleRef)>(dlsym(module,"bundleEntry"));
    auto leave=reinterpret_cast<bool(*)()>(dlsym(module,"bundleExit"));
    if(entry)entry(bundle);
    auto getFactory=reinterpret_cast<IPluginFactory*(*)()>(dlsym(module,"GetPluginFactory"));
    auto* factory=getFactory?getFactory():nullptr;check(factory!=nullptr,"VST3 factory");if(!factory)return 1;
    Vst::HostApplication host;
    Vst::IComponent* processor=nullptr;
    for(int i=0;i<factory->countClasses();++i){PClassInfo info{};factory->getClassInfo(i,&info);if(std::strcmp(info.category,kVstAudioEffectClass)==0){factory->createInstance(info.cid,Vst::IComponent::iid,(void**)&processor);break;}}
    check(processor!=nullptr,"raw VST3 component");if(!processor)return 1;
    processor->initialize(&host);TUID controllerID{};processor->getControllerClassId(controllerID);
    Vst::IEditController* controller=nullptr;factory->createInstance(controllerID,Vst::IEditController::iid,(void**)&controller);
    check(controller!=nullptr,"raw VST3 controller");if(!controller)return 1;
    controller->initialize(&host);
    Vst::IConnectionPoint *a=nullptr,*b=nullptr;processor->queryInterface(Vst::IConnectionPoint::iid,(void**)&a);controller->queryInterface(Vst::IConnectionPoint::iid,(void**)&b);
    if(a&&b){a->connect(b);b->connect(a);}
    auto* view=controller->createView(Vst::ViewType::kEditor);check(view!=nullptr,"raw VST3 view");if(!view)return 1;
    ViewRect initial{};view->getSize(&initial);
    NSView* parent=[[NSView alloc] initWithFrame:NSMakeRect(0,0,initial.getWidth(),initial.getHeight())];
    NSWindow* window=[[NSWindow alloc] initWithContentRect:[parent frame] styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    [window setReleasedWhenClosed:NO];[window setContentView:parent];
    Frame frame;frame.view=view;frame.parent=parent;view->setFrame(&frame);
    check(view->attached((__bridge void*)parent,kPlatformTypeNSView)==kResultOk,"native view attached");
    check([[parent subviews] count]>0,"native plugin child exists");
    // Simulate the host applying unconstrained outer dimensions first. No event
    // loop is run between onSize and these assertions: this catches one-frame gaps.
    for(int i=0;i<160;++i){
        const int width=mixcomp::editorWidth+(i%80)*8;
        ViewRect raw{0,0,width,mixcomp::editorHeight+(i%67)*5};
        if(i%3==0)raw.right=initial.getWidth(); // vertical edge
        [parent setFrameSize:NSMakeSize(raw.getWidth(),raw.getHeight())];
        view->onSize(&raw);
        ViewRect actual{};view->getSize(&actual);
        const auto size=[parent frame].size;
        check(std::abs(size.width-actual.getWidth())<=1&&std::abs(size.height-actual.getHeight())<=1,"host frame matches plugin before next event");
        check(std::abs(actual.getHeight()-mixcomp::heightForWidth(actual.getWidth()))<=1,"aspect preserved during live drag");
        bool nativeFits=true;
        for(NSView* child in [parent subviews]){auto s=[child frame].size;nativeFits=nativeFits&&std::abs(s.width-size.width)<=1&&std::abs(s.height-size.height)<=1;}
        check(nativeFits,"native plugin peer matches host immediately");
    }
    constexpr auto zoomHeight=mixcomp::editorHeight*3/2;
    ViewRect base{0,0,mixcomp::editorWidth,mixcomp::editorHeight};view->onSize(&base);
    ViewRect vertical{0,0,mixcomp::editorWidth,zoomHeight};view->onSize(&vertical);
    ViewRect edgeResult{};view->getSize(&edgeResult);
    check(edgeResult.getWidth()==mixcomp::editorWidth*3/2&&edgeResult.getHeight()==zoomHeight,"vertical edge scales both dimensions");
    ViewRect horizontal{0,0,884,zoomHeight};view->onSize(&horizontal);view->getSize(&edgeResult);
    check(edgeResult.getWidth()==884&&edgeResult.getHeight()==mixcomp::heightForWidth(884),"horizontal edge scales both dimensions");
    const int before=frame.calls;juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    check(frame.calls-before<5,"resize settles without feedback loop");
    view->removed();view->setFrame(nullptr);view->release();[window setContentView:nil];[parent release];[window release];
    if(a&&b){a->disconnect(b);b->disconnect(a);}if(a)a->release();if(b)b->release();controller->terminate();controller->release();processor->terminate();processor->release();factory->release();if(leave)leave();CFRelease(bundle);dlclose(module);
    std::cout<<checks<<" raw VST3 resize checks, "<<failures<<" failures\n";return failures?1:0;
}
