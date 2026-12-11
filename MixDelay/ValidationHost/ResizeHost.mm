#include <juce_audio_utils/juce_audio_utils.h>
#define JUCE_VST3HEADERS_INCLUDE_HEADERS_ONLY 1
#include <juce_audio_processors_headless/format_types/juce_VST3Headers.h>
#include <public.sdk/source/vst/hosting/hostclasses.h>
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <iostream>
using namespace Steinberg;
namespace {
struct Frame final : IPlugFrame {
    uint32 refs=1; int calls=0; bool auditClient=false;int oldSizeFailures=0,clientRequests=0; IPlugView* view=nullptr; NSView* parent=nullptr;
    tresult PLUGIN_API queryInterface(const TUID id,void** out) override {
        if(FUnknownPrivate::iidEqual(id,IPlugFrame::iid)||FUnknownPrivate::iidEqual(id,FUnknown::iid)){*out=static_cast<IPlugFrame*>(this);addRef();return kResultOk;}*out=nullptr;return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override {return ++refs;}
    uint32 PLUGIN_API release() override {return --refs;}
    tresult PLUGIN_API resizeView(IPlugView* v,ViewRect* r) override {
        if(v!=view||!r||++calls>2000)return kResultFalse;
        if(auditClient){
            ViewRect reported{};v->getSize(&reported);const auto previous=[parent frame].size;
            ++clientRequests;if(reported.getWidth()!=juce::roundToInt(previous.width)||reported.getHeight()!=juce::roundToInt(previous.height))++oldSizeFailures;
        }
        const auto oldFrame=[[parent window] frame];
        [[parent window] setContentSize:NSMakeSize(r->getWidth(),r->getHeight())];
        [[parent window] setFrameTopLeftPoint:NSMakePoint(oldFrame.origin.x,NSMaxY(oldFrame))];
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
    auto contentsFit=[&]{
        for(NSView* child in [parent subviews]){void* pointer=nullptr;object_getInstanceVariable(child,"owner",&pointer);
            auto* peer=static_cast<juce::ComponentPeer*>(pointer);if(!peer)continue;
            auto* editor=dynamic_cast<juce::AudioProcessorEditor*>(peer->getComponent().getChildComponent(0));if(!editor)return false;
            auto* canvas=editor->getChildComponent(0);if(!canvas)return false;
            const auto box=canvas->getBoundsInParent();
            if(box.getBottom()>editor->getHeight()+1||box.getRight()>editor->getWidth()+1)return false;
            for(int i=0;i<canvas->getNumChildComponents();++i)if(canvas->getChildComponent(i)->getBottom()>canvas->getHeight())return false;
        }
        return true;
    };
    // Simulate the host applying unconstrained outer dimensions first. No event
    // loop is run between onSize and these assertions: this catches one-frame gaps.
    for(int i=0;i<160;++i){
        const int width=760+(i%80)*8;
        ViewRect raw{0,0,width,460+(i%67)*5};
        if(i%3==0)raw.right=initial.getWidth(); // vertical edge
        [parent setFrameSize:NSMakeSize(raw.getWidth(),raw.getHeight())];
        view->onSize(&raw);
        check(std::abs(raw.getHeight()-std::round(raw.getWidth()*460.0/760))<=1,"onSize returns accepted dimensions to the host");
        ViewRect actual{};view->getSize(&actual);
        const auto size=[parent frame].size;
        check(std::abs(size.width-actual.getWidth())<=1&&std::abs(size.height-actual.getHeight())<=1,"host frame matches plugin before next event");
        check(std::abs(actual.getHeight()-std::round(actual.getWidth()*460.0/760))<=1,"aspect preserved during live drag");
        bool nativeFits=true;
        for(NSView* child in [parent subviews]){auto s=[child frame].size;nativeFits=nativeFits&&std::abs(s.width-size.width)<=1&&std::abs(s.height-size.height)<=1;}
        check(nativeFits,"native plugin peer matches host immediately");
        check(contentsFit(),"footer and controls fit inside the native viewport during drag");
    }
    ViewRect base{0,0,760,460};view->onSize(&base);
    ViewRect vertical{0,0,760,690};view->onSize(&vertical);
    ViewRect edgeResult{};view->getSize(&edgeResult);
    check(edgeResult.getWidth()==1140&&edgeResult.getHeight()==690,"vertical edge scales both dimensions");
    ViewRect horizontal{0,0,988,690};view->onSize(&horizontal);view->getSize(&edgeResult);
    check(edgeResult.getWidth()==988&&edgeResult.getHeight()==598,"horizontal edge scales both dimensions");
    // REAPER can repeat the same unconstrained corner rectangle between
    // message-loop ticks. It must not alternate between width- and height-fit.
    ViewRect stableBase{0,0,988,598};view->onSize(&stableBase);
    ViewRect firstFit{};
    for(int i=0;i<10;++i){
        ViewRect repeated{0,0,920,475};
        [parent setFrameSize:NSMakeSize(920,475)];view->onSize(&repeated);
        ViewRect fitted{};view->getSize(&fitted);if(i==0)firstFit=fitted;
        check(fitted.getWidth()==firstFit.getWidth()&&fitted.getHeight()==firstFit.getHeight(),"repeated corner request never changes scale direction");
        juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
        ViewRect afterEvents{};view->getSize(&afterEvents);
        check(afterEvents.getWidth()==firstFit.getWidth()&&afterEvents.getHeight()==firstFit.getHeight(),"queued resize notifications do not move accepted size");
    }
    for(int i=0;i<60;++i){
        ViewRect corner{0,0,640+6*i,350+2*i};
        [parent setFrameSize:NSMakeSize(corner.getWidth(),corner.getHeight())];view->onSize(&corner);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(3);
        ViewRect accepted{};view->getSize(&accepted);
        check(accepted.getWidth()==640+6*i,"continuous corner drag follows width without jumps between events");
        const auto size=[parent frame].size;
        check(std::abs(size.width-accepted.getWidth())<=1&&std::abs(size.height-accepted.getHeight())<=1,"continuous drag keeps native host and editor sizes aligned");
    }
    // Exercise the real internal ResizableCornerComponent in the loaded module.
    // The pinned JUCE NSView stores its ComponentPeer in the documented-in-source
    // owner ivar. Both test host and plugin use this exact JUCE build/ABI.
    ViewRect clientBase{0,0,760,460};[window setContentSize:NSMakeSize(760,460)];[parent setFrameSize:NSMakeSize(760,460)];view->onSize(&clientBase);
    NSView* native=[[parent subviews] objectAtIndex:0];void* peerPointer=nullptr;
    object_getInstanceVariable(native,"owner",&peerPointer);
    auto* peer=static_cast<juce::ComponentPeer*>(peerPointer);
    auto* editor=peer?dynamic_cast<juce::AudioProcessorEditor*>(peer->getComponent().getChildComponent(0)):nullptr;
    juce::ResizableCornerComponent* corner=nullptr;
    if(editor)for(int i=0;i<editor->getNumChildComponents();++i)
        if(auto* candidate=dynamic_cast<juce::ResizableCornerComponent*>(editor->getChildComponent(i)))corner=candidate;
    check(corner!=nullptr,"find actual internal corner in the native VST3 editor");
    if(corner){
        const auto down=corner->localPointToGlobal(juce::Point<float>(corner->getWidth()-2.0f,corner->getHeight()-2.0f));
        const auto stamp=juce::Time::getCurrentTime();
        auto event=[&](float dx,float dy,bool moved){
            const auto anchor=corner->getLocalPoint(nullptr,down);
            const auto position=corner->getLocalPoint(nullptr,down.translated(dx,dy));
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),position,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,corner,corner,stamp,anchor,stamp,1,moved);
        };
        frame.auditClient=true;const int priorRequests=frame.calls;
        static_cast<juce::Component*>(corner)->mouseDown(event(0,0,false));int previousWidth=760;
        for(int i=1;i<=30;++i){
            static_cast<juce::Component*>(corner)->mouseDrag(event(i*5,i*5*460.0f/760,true));
            juce::MessageManager::getInstance()->runDispatchLoopUntil(3);
            ViewRect result{};view->getSize(&result);
            check(result.getWidth()>=previousWidth&&result.getWidth()<=760+i*5+3,"internal corner grows continuously with the pointer");previousWidth=result.getWidth();
        }
        static_cast<juce::Component*>(corner)->mouseUp(event(150,150*460.0f/760,true));frame.auditClient=false;
        check(frame.calls>priorRequests&&previousWidth>760+120,"actual corner initiates resizeView requests");
        check(frame.oldSizeFailures==0,"plugin request reports old host size until onSize acknowledges it");
    }
    const int before=frame.calls;juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    check(frame.calls-before<5,"resize settles without feedback loop");
    view->removed();view->setFrame(nullptr);view->release();[window setContentView:nil];[parent release];[window release];
    if(a&&b){a->disconnect(b);b->disconnect(a);}if(a)a->release();if(b)b->release();controller->terminate();controller->release();processor->terminate();processor->release();factory->release();if(leave)leave();CFRelease(bundle);dlclose(module);
    std::cout<<checks<<" raw VST3 resize checks, "<<failures<<" failures\n";return failures?1:0;
}

// The JUCE host editor is a native VST3 wrapper, not the plug-in's C++ editor.
juce::AudioProcessorEditor* nativePluginEditor(juce::AudioProcessorEditor& outer){
    outer.addToDesktop(juce::ComponentPeer::windowIsTemporary);outer.setVisible(true);
    auto* peer=outer.getPeer();if(!peer)return nullptr;
    std::function<juce::AudioProcessorEditor*(NSView*)> find=[&](NSView* view)->juce::AudioProcessorEditor* {
        void* owner=nullptr;if([NSStringFromClass([view class]) hasPrefix:@"JUCEView_"])object_getInstanceVariable(view,"owner",&owner);
        if(auto* innerPeer=static_cast<juce::ComponentPeer*>(owner)){
            auto& root=innerPeer->getComponent();
            if(auto* editor=dynamic_cast<juce::AudioProcessorEditor*>(&root))if(editor!=&outer)return editor;
            for(int i=0;i<root.getNumChildComponents();++i)if(auto* editor=dynamic_cast<juce::AudioProcessorEditor*>(root.getChildComponent(i)))if(editor!=&outer)return editor;
        }
        for(NSView* child in [view subviews])if(auto* editor=find(child))return editor;return nullptr;
    };
    return find((__bridge NSView*)peer->getNativeHandle());
}
