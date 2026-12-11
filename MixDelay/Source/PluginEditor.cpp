#include "PluginEditor.h"
#include <optional>
#include <cstdlib>
namespace {
juce::Font font(float n,bool bold=false){auto f=juce::Font(juce::FontOptions(n));return bold?f.boldened():f;}
juce::String role(const juce::Component& c){return c.getProperties()["softRole"].toString();}
void pill(juce::TextButton& b,const char* name){b.getProperties().set("softRole",name);}
// A click opens numeric entry on release; a drag stays a native Slider gesture.
// Delaying mouseDown until the drag threshold avoids starting host automation
// for a simple click and prevents the text editor from stealing the drag.
class DragEditLabel final : public juce::Label {
public:
    explicit DragEditLabel(juce::Slider& value,bool doubleOnly=false):slider(&value),doubleClickOnly(doubleOnly){setMouseCursor(juce::MouseCursor::UpDownResizeCursor);setKeyboardType(juce::TextInputTarget::decimalKeyboard);}
    void mouseDown(const juce::MouseEvent& e) override {
        press.reset();dragging=false;
        if(isEnabled()&&e.mods.isLeftButtonDown()&&!e.mods.isPopupMenu())press.emplace(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        auto* s=slider.getComponent();if(!s||!press)return;
        juce::Component::SafePointer<DragEditLabel> alive(this);
        if(!dragging){if(e.getDistanceFromDragStart()<3)return;dragging=true;dispatch(*press,true);if(!alive)return;}
        dispatch(e,false);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        const bool armed=press.has_value(),wasDragged=dragging;press.reset();dragging=false;
        if(wasDragged){if(slider)slider->mouseUp(e.getEventRelativeTo(slider.getComponent()));return;}
        if(!doubleClickOnly&&armed&&isEnabled()&&getLocalBounds().contains(e.getPosition())&&e.getDistanceFromDragStart()<3&&!e.mods.isPopupMenu())showEditor();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {if(isEnabled()&&!e.mods.isPopupMenu())showEditor();}
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& w) override {if(slider)slider->mouseWheelMove(e.getEventRelativeTo(slider.getComponent()),w);}
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {return createIgnoredAccessibilityHandler(*this);}
private:
    void dispatch(const juce::MouseEvent& e,bool down){
        auto* s=slider.getComponent();if(!s||!press)return;
        const auto native=e.getEventRelativeTo(s),origin=press->getEventRelativeTo(s);
        const bool horizontal=s->isHorizontal(),snaps=s->getSliderSnapsToMousePosition();
        const auto mapped=horizontal?native.withNewPosition(juce::Point<float>{origin.position.x+press->position.y-e.position.y,origin.position.y}):native;
        // The number always drags relatively, vertically. Restore the track's
        // normal click-to-position behaviour after each forwarded native event.
        if(horizontal)s->setSliderSnapsToMousePosition(false);
        if(down)s->mouseDown(mapped);else s->mouseDrag(mapped);
        if(slider)slider->setSliderSnapsToMousePosition(snaps);
    }
    juce::Component::SafePointer<juce::Slider> slider;
    std::optional<juce::MouseEvent> press;
    bool dragging=false,doubleClickOnly=false;
};

}
DelayLook::DelayLook(float popupFontSize):popupSize(popupFontSize){
    colours=Palette{
        juce::Colour(0xff191b1f),juce::Colour(0xff282b30),juce::Colour(0xfff4f2eb),juce::Colour(0xffb4b9b9),juce::Colour(0xff40454b),juce::Colour(0xff505760),juce::Colour(0xffff927f),juce::Colour(0xff443330),juce::Colour(0xff221714),
        juce::Colour(0xff282b30),juce::Colour(0xfff4f2eb),juce::Colour(0xffb4b9b9),juce::Colour(0xff282b30),juce::Colour(0xfff4f2eb),juce::Colour(0xff505760),juce::Colour(0xffff927f)};
    const auto& c=colours;
    setColour(juce::Slider::thumbColourId,c.accent);setColour(juce::Slider::trackColourId,c.accent);setColour(juce::Slider::backgroundColourId,c.track);
    setColour(juce::Slider::textBoxTextColourId,c.ink);setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId,c.ink);setColour(juce::Label::outlineColourId,juce::Colours::transparentBlack);
    setColour(juce::TextEditor::backgroundColourId,c.surface);setColour(juce::TextEditor::textColourId,c.ink);setColour(juce::TextEditor::outlineColourId,c.line);setColour(juce::TextEditor::focusedOutlineColourId,c.accent);setColour(juce::TextEditor::highlightColourId,c.accent.withAlpha(.3f));
    setColour(juce::ComboBox::backgroundColourId,c.surface);setColour(juce::ComboBox::textColourId,c.chromeInk);setColour(juce::ComboBox::outlineColourId,juce::Colours::transparentBlack);setColour(juce::ComboBox::arrowColourId,c.chromeMuted);setColour(juce::ComboBox::focusedOutlineColourId,c.accent);
    setColour(juce::PopupMenu::backgroundColourId,c.surface);setColour(juce::PopupMenu::textColourId,c.ink);setColour(juce::PopupMenu::highlightedBackgroundColourId,c.tint);setColour(juce::PopupMenu::highlightedTextColourId,c.accent);
    setColour(juce::TextButton::textColourOffId,c.muted);setColour(juce::TextButton::textColourOnId,c.accent);
}
void DelayLook::drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float position,float start,float end,juce::Slider& slider){
    if(role(slider)=="dragValue")return;
    const float r=std::min(float(w),float(h))*.5f-4,cx=x+w*.5f,cy=y+h*.5f;
    juce::Path arc;arc.addCentredArc(cx,cy,r,r,0,start,end,true);g.setColour(colours.dialTrack);g.strokePath(arc,juce::PathStrokeType(4,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
    arc.clear();arc.addCentredArc(cx,cy,r,r,0,start,start+position*(end-start),true);g.setColour(colours.dialAccent.withAlpha(slider.isEnabled()?1.f:.35f));g.strokePath(arc,juce::PathStrokeType(4,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
void DelayLook::drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float sliderPos,float,float,juce::Slider::SliderStyle,juce::Slider& slider){
    if(role(slider)=="inline")return;
    const float cy=y+h*.5f,left=x+6.f,right=x+w-6.f;
    const double fraction=slider.valueToProportionOfLength(slider.getValue());const float pos=left+float(fraction)*(right-left);
    juce::ignoreUnused(sliderPos);
    const float alpha=slider.isEnabled()?1.f:.35f;
    g.setColour(colours.track.withAlpha(alpha));g.fillRoundedRectangle(left,cy-2,right-left,4,2);
    g.setColour(colours.accent.withAlpha(alpha));g.fillRoundedRectangle(left,cy-2,std::max(0.f,pos-left),4,2);g.fillEllipse(pos-6,cy-6,12,12);
    g.setColour(colours.surface);g.drawEllipse(pos-6,cy-6,12,12,2);
}
juce::Slider::SliderLayout DelayLook::getSliderLayout(juce::Slider& s){
    const auto r=role(s);const int w=s.getWidth(),h=s.getHeight();juce::Slider::SliderLayout result;
    if(r=="time"){result.sliderBounds={0,0,w,h};result.textBoxBounds={1,h/2-20,w-2,40};}
    else if(r=="amount"){result.sliderBounds={0,h-22,w,20};result.textBoxBounds={w-96,-1,96,32};}
    else if(r=="smallAmount"){result.sliderBounds={0,h-20,w,18};result.textBoxBounds={w-94,0,94,24};}
    else if(r=="filter"){result.sliderBounds={0,h-16,w,15};result.textBoxBounds={w-95,-1,95,20};}
    else if(r=="inline"){result.sliderBounds={0,0,w,h};result.textBoxBounds={w-92,0,92,h};}
    else if(r=="dragValue"){const int valueWidth=int(s.getProperties()["valueWidth"]);result.sliderBounds={0,0,w,h};result.textBoxBounds={w-valueWidth,0,valueWidth,h};}
    else return juce::LookAndFeel_V4::getSliderLayout(s);
    return result;
}
juce::Label* DelayLook::createSliderTextBox(juce::Slider& s){
    const auto r=role(s);
    juce::Label* label=new DragEditLabel(s,r=="time");
    if(r!="time"){
        label->setTooltip("Drag up/down; click to enter a value.");
        label->setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);
        label->setColour(juce::Label::textWhenEditingColourId,colours.ink);
        label->setColour(juce::Label::outlineWhenEditingColourId,colours.accent);
        label->setColour(juce::TextEditor::textColourId,colours.ink);label->setColour(juce::TextEditor::backgroundColourId,colours.surface);
        label->setColour(juce::TextEditor::highlightColourId,colours.accent.withAlpha(.3f));
    }
    if(r=="time"){label->setEditable(false,false);label->setInterceptsMouseClicks(true,false);label->setKeyboardType(juce::TextInputTarget::textKeyboard);label->setTooltip("Drag up/down; double-click to enter a note or time in ms.");}
    const bool time=r=="time";const auto fieldInk=time?colours.dialInk:colours.ink;
    label->setColour(juce::Label::outlineWhenEditingColourId,colours.accent);label->setColour(juce::TextEditor::focusedOutlineColourId,colours.accent);
    label->setColour(juce::Label::textWhenEditingColourId,fieldInk);label->setColour(juce::TextEditor::textColourId,fieldInk);label->setColour(juce::TextEditor::backgroundColourId,colours.surface);
    float size=time?(bool(s.getProperties()["timeSync"])?28.f:18.f):r=="amount"?27.f:r=="smallAmount"?18.f:r=="inline"?14.f:12.f;
    label->setFont(font(size,time||r=="amount"));label->setJustificationType(time?juce::Justification::centred:juce::Justification::centredRight);
    label->setBorderSize(juce::BorderSize<int>(0));label->setColour(juce::Label::outlineColourId,juce::Colours::transparentBlack);label->setColour(juce::Label::textColourId,fieldInk);return label;
}
void DelayLook::drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool over,bool down){
    const auto kind=role(b);const bool on=b.getToggleState();auto area=b.getLocalBounds().toFloat().reduced(1);
    if(kind=="bypass"&&(on||over||down)){g.setColour(colours.chromeSurface);g.fillRoundedRectangle(area,12);return;}
    if(on||over||down){g.setColour(on&&kind=="solid"?colours.accent:on&&kind=="reverb"?colours.background:colours.tint);g.fillRoundedRectangle(area,std::min(14.f,area.getHeight()*.5f));}
    if(b.hasKeyboardFocus(false)){g.setColour(kind=="bypass"?colours.dialAccent:colours.accent);g.drawRoundedRectangle(area,12,1);}
}
void DelayLook::drawButtonText(juce::Graphics& g,juce::TextButton& b,bool over,bool){
    const auto kind=role(b);const bool on=b.getToggleState();const auto& c=colours;const float alpha=b.isEnabled()?1.f:.4f;
    auto text=b.getLocalBounds();g.setColour((on&&kind=="solid"?c.accentInk:on?c.accent:c.muted).withAlpha(alpha));
    if(kind=="link"){
        const float cx=b.getWidth()*.5f;g.drawRoundedRectangle(cx-7,6,9,6,3,1.2f);g.drawRoundedRectangle(cx-1,10,9,6,3,1.2f);text.removeFromTop(19);
    }else if(kind=="bypass"){
        const float cx=9,cy=b.getHeight()*.5f;juce::Path power;power.addCentredArc(cx,cy,5.5f,5.5f,0,.5f,juce::MathConstants<float>::twoPi-.5f,true);g.setColour((on?c.chromeMuted:c.dialAccent).withAlpha(alpha));g.strokePath(power,juce::PathStrokeType(1.3f));g.drawLine(cx,cy-7,cx,cy-1,1.3f);text.removeFromLeft(21);g.setColour(c.chromeMuted.withAlpha(alpha));
    }
    g.setFont(font(kind=="link"?10.f:11.f,on&&kind=="solid"));g.drawText(b.getButtonText(),text.reduced(2,0),juce::Justification::centred);
}
void DelayLook::drawComboBox(juce::Graphics& g,int w,int h,bool,int,int,int,int,juce::ComboBox& box){
    g.setColour(role(box)=="mode"?colours.background:colours.chromeSurface);g.fillRoundedRectangle(0,0,float(w),float(h),h*.5f);
    juce::Path arrow;arrow.startNewSubPath(w-17.f,h*.44f);arrow.lineTo(w-13.f,h*.58f);arrow.lineTo(w-9.f,h*.44f);g.setColour(colours.chromeMuted);g.strokePath(arrow,juce::PathStrokeType(1.2f));
    if(box.hasKeyboardFocus(true)){g.setColour(colours.dialAccent);g.drawRoundedRectangle(.5f,.5f,w-1.f,h-1.f,h*.5f,1);}
}
juce::Font DelayLook::getComboBoxFont(juce::ComboBox&){return font(11);}
juce::Font DelayLook::getPopupMenuFont(){return popupSize>0?font(popupSize):juce::LookAndFeel_V4::getPopupMenuFont();}
DelayControl::DelayControl(MixDelayProcessor& p,const char* id,const char* title,Style layout):style(layout){
    const char* key=style==Style::amount?"amount":style==Style::smallAmount?"smallAmount":style==Style::filter?"filter":style==Style::inlineValue?"inline":"dragValue";
    knob.getProperties().set("softRole",key);knob.setName(id);knob.setTitle(title);knob.setSliderStyle(style==Style::dragValue?juce::Slider::RotaryVerticalDrag:juce::Slider::LinearHorizontal);knob.setTextBoxStyle(juce::Slider::TextBoxAbove,false,96,30);knob.setScrollWheelEnabled(true);if(style==Style::inlineValue||style==Style::dragValue)knob.setSliderSnapsToMousePosition(false);
    knob.setMouseDragSensitivity(220);
    if(style==Style::dragValue){knob.getProperties().set("valueWidth",juce::String(id)=="decay"?52:juce::String(id)=="attack"?54:60);knob.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);knob.setTooltip("Drag up/down; click to enter a value.");}
    if(juce::String(id)=="feedback"||juce::String(id)=="mix"||juce::String(id)=="reverb")knob.setNumDecimalPlacesToDisplay(0);
    knob.setDoubleClickReturnValue(true,p.parameters.getParameter(id)->convertFrom0to1(p.parameters.getParameter(id)->getDefaultValue()));addAndMakeVisible(knob);
    label.setText(title,juce::dontSendNotification);label.setFont(font(style==Style::filter?10.f:style==Style::dragValue?11.f:style==Style::inlineValue?11.f:12.f));label.setInterceptsMouseClicks(true,false);label.addMouseListener(this,false);label.setTooltip("Double-click to reset");addAndMakeVisible(label);
    attachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters,id,knob);
    const juce::String name=id,unit=p.parameters.getParameter(id)->getLabel();
    knob.textFromValueFunction=[name,unit](double v){
        if(std::abs(v)<.005)v=0;
        if((name=="hpf"&&v<=20.01)||(name=="lpf"&&v>=19999))return juce::String("Off");
        if((name=="hpf"||name=="lpf")&&v>=1000)return juce::String(v/1000,1)+" kHz";
        int decimals=name=="feedback"||name=="mix"||name=="reverb"||name=="hpf"||name=="lpf"?0:1;
        if(name=="attack"||name=="release"||name=="decay")decimals=std::abs(v-std::round(v))<.005?0:1;
        return juce::String(v,decimals)+" "+unit;
    };
    knob.valueFromTextFunction=[name](const juce::String& t){if(t.containsIgnoreCase("off"))return name=="lpf"?20000.:20.;return t.getDoubleValue()*(t.containsIgnoreCase("kHz")?1000:1);};knob.updateText();
}
void DelayControl::resized(){
    knob.setBounds(getLocalBounds());label.setBounds(0,0,getWidth()-98,style==Style::amount?28:20);
    if(style==Style::filter)label.setBounds(0,0,getWidth()-95,18);
    if(style==Style::inlineValue)label.setBounds(0,0,getWidth()-92,getHeight());
    if(style==Style::dragValue)label.setBounds(0,0,getWidth()-int(knob.getProperties()["valueWidth"]),getHeight());
}
void DelayControl::lookAndFeelChanged(){if(auto* look=dynamic_cast<DelayLook*>(&getLookAndFeel()))label.setColour(juce::Label::textColourId,look->palette().muted);}
void DelayControl::mouseDoubleClick(const juce::MouseEvent& e){if(e.eventComponent==&label&&isEnabled()&&!e.mods.isPopupMenu())knob.mouseDoubleClick(e.getEventRelativeTo(&knob));}
DelayTime::DelayTime(MixDelayProcessor& p,bool r):processor(p),right(r){
    label.setText(right?"Time R":"Time L",juce::dontSendNotification);label.setFont(font(11));label.setJustificationType(juce::Justification::centred);label.setInterceptsMouseClicks(true,false);label.addMouseListener(this,false);label.setTooltip("Double-click to reset");addAndMakeVisible(label);
    knob.setName(right?"Time R":"Time L");knob.setTitle(right?"Time R":"Time L");knob.getProperties().set("softRole","time");knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);knob.setRotaryParameters(juce::MathConstants<float>::pi*1.25f,juce::MathConstants<float>::pi*2.75f,true);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,110,40);knob.setMouseDragSensitivity(180);knob.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);knob.setTooltip("Drag up/down; double-click the value to type.");addAndMakeVisible(knob);
    knob.textFromValueFunction=[this](double v){return sync?juce::StringArray{"1/64","1/32","1/16","1/8","1/4","1/2","1/1"}[juce::jlimit(0,6,juce::roundToInt(v))]:juce::String(v,v>=1000?0:1)+" ms";};
    knob.valueFromTextFunction=[this](const juce::String& text){
        auto t=text.trim().toLowerCase().replaceCharacter(',', '.');
        if(sync){const int i=juce::StringArray{"1/64","1/32","1/16","1/8","1/4","1/2","1/1"}.indexOf(t);return i>=0?double(i):knob.getValue();}
        double scale=1;if(t.endsWith("ms"))t=t.dropLastCharacters(2).trim();else if(t.endsWith("s")){scale=1000;t=t.dropLastCharacters(1).trim();}
        const auto utf8=t.toRawUTF8();char* end=nullptr;const double number=std::strtod(utf8,&end)*scale;
        return end!=utf8&&*end==0&&std::isfinite(number)?number:knob.getValue();
    };
    knob.onDragStart=[this]{dragging=processor.parameters.getParameter(id());dragging->beginChangeGesture();};
    knob.onValueChange=[this]{auto* param=dragging?dragging:processor.parameters.getParameter(id());if(!dragging)param->beginChangeGesture();param->setValueNotifyingHost(param->convertTo0to1(float(sync?6-knob.getValue():knob.getValue())));if(!dragging)param->endChangeGesture();};
    knob.onDragEnd=[this]{if(dragging)dragging->endChangeGesture();dragging=nullptr;};
    for(int i=0;i<3;++i){auto& b=rhythms[size_t(i)];b.setButtonText(juce::StringArray{"Note","Dot","Triplet"}[i]);pill(b,"pill");addAndMakeVisible(b);b.onClick=[this,i]{auto* param=processor.parameters.getParameter(id(true));param->beginChangeGesture();param->setValueNotifyingHost(param->convertTo0to1(float(i)));param->endChangeGesture();refresh();};}refresh();
}
juce::String DelayTime::id(bool rhythm) const {const bool r=right&&processor.value("link")<.5f&&processor.value("mode")<.5f;return juce::String(rhythm?"rhythm":sync?"note":"time")+(r?"R":"L");}
void DelayTime::refresh(){
    const bool next=processor.value("sync")>.5f;
    if(initial||next!=sync){if(dragging)return;sync=next;initial=false;auto range=sync?juce::NormalisableRange<double>(0,6,1):juce::NormalisableRange<double>(1,18000,.1);if(!sync)range.setSkewForCentre(500);knob.setNormalisableRange(range);knob.getProperties().set("timeSync",sync);knob.lookAndFeelChanged();}
    for(int i=0;i<knob.getNumChildComponents();++i)if(auto* text=dynamic_cast<juce::Label*>(knob.getChildComponent(i)))if(text->isBeingEdited())return;
    auto* parameter=processor.parameters.getParameter(id());const double defaultValue=parameter->convertFrom0to1(parameter->getDefaultValue());knob.setDoubleClickReturnValue(true,sync?6-defaultValue:defaultValue);
    const double v=processor.parameters.getRawParameterValue(id())->load();if(!dragging)knob.setValue(sync?6-v:v,juce::dontSendNotification);knob.updateText();const auto rhythm=processor.parameters.getRawParameterValue(id(true))->load();for(int i=0;i<3;++i){rhythms[size_t(i)].setEnabled(sync);rhythms[size_t(i)].setToggleState(juce::roundToInt(rhythm)==i,juce::dontSendNotification);}
}
void DelayTime::resized(){label.setBounds(0,0,getWidth(),18);knob.setBounds(10,20,getWidth()-20,getHeight()-49);for(int i=0;i<3;++i)rhythms[size_t(i)].setBounds(i*getWidth()/3,getHeight()-26,getWidth()/3-1,25);}
void DelayTime::lookAndFeelChanged(){if(auto* look=dynamic_cast<DelayLook*>(&getLookAndFeel()))label.setColour(juce::Label::textColourId,look->palette().muted);}
void DelayTime::mouseDoubleClick(const juce::MouseEvent& e){if(e.eventComponent==&label&&isEnabled()&&!e.mods.isPopupMenu())knob.mouseDoubleClick(e.getEventRelativeTo(&knob));}
MixDelayEditor::MixDelayEditor(MixDelayProcessor& p):AudioProcessorEditor(p),processor(p),timeL(p,false),timeR(p,true),feedback(p,"feedback","Feedback",DelayControl::Style::amount),hpf(p,"hpf","High-pass",DelayControl::Style::filter),lpf(p,"lpf","Low-pass",DelayControl::Style::filter),duck(p,"duck","Ducking",DelayControl::Style::smallAmount),reverb(p,"reverb","Reverb",DelayControl::Style::smallAmount),decay(p,"decay","Decay",DelayControl::Style::dragValue),mix(p,"mix","Mix",DelayControl::Style::amount),output(p,"output","Output",DelayControl::Style::inlineValue),attack(p,"attack","Attack",DelayControl::Style::dragValue),release(p,"release","Release",DelayControl::Style::dragValue){
    setLookAndFeel(&look);addAndMakeVisible(canvas);
    for(juce::Component* c:std::initializer_list<juce::Component*>{&timeL,&timeR,&feedback,&hpf,&lpf,&duck,&reverb,&decay,&mix,&output,&attack,&release})canvas.addAndMakeVisible(c);
    characterAttachment=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("character"),[this](float v){for(int i=0;i<3;++i)characterButtons[size_t(i)].setToggleState(juce::roundToInt(v)==i,juce::dontSendNotification);},nullptr);
    for(int i=0;i<3;++i){auto& b=characterButtons[size_t(i)];b.setButtonText(juce::StringArray{"Digital","Tape","Plex"}[i]);pill(b,"solid");canvas.addAndMakeVisible(b);b.onClick=[this,i]{characterAttachment->setValueAsCompleteGesture(float(i));};}characterAttachment->sendInitialUpdate();
    reverbAttachment=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("reverbType"),[this](float v){for(int i=0;i<2;++i)reverbButtons[size_t(i)].setToggleState(juce::roundToInt(v)==i,juce::dontSendNotification);},nullptr);
    for(int i=0;i<2;++i){auto& b=reverbButtons[size_t(i)];b.setButtonText(i==0?"Hall":"Plate");pill(b,"reverb");canvas.addAndMakeVisible(b);b.onClick=[this,i]{reverbAttachment->setValueAsCompleteGesture(float(i));};}reverbAttachment->sendInitialUpdate();
    sync.setClickingTogglesState(true);canvas.addAndMakeVisible(sync);syncAttachment=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("sync"),[this](float v){sync.setToggleState(v>.5f,juce::dontSendNotification);},nullptr);sync.onClick=[this]{processor.setSyncFromEditor(sync.getToggleState());timeL.refresh();timeR.refresh();};syncAttachment->sendInitialUpdate();
    for(auto entry:{std::pair<juce::TextButton*,const char*>{&link,"link"},{&bypass,"bypass"}}){entry.first->setClickingTogglesState(true);canvas.addAndMakeVisible(entry.first);buttons.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.parameters,entry.second,*entry.first));}
    canvas.addAndMakeVisible(tap);pill(tap,"pill");tap.setTooltip("Tap the desired repeat interval. Sync: nearest note/dot/triplet at project tempo. Free: milliseconds.");
    tap.onClick=[this]{const bool synced=processor.value("sync")>.5f;if(synced!=tapWasSynced){tapTempo.reset();tapWasSynced=synced;}const double now=juce::Time::getMillisecondCounterHiRes();tapFlashUntil=now+120;tap.setToggleState(true,juce::dontSendNotification);if(auto ms=tapTempo.tap(now)){processor.setTappedIntervalFromEditor(*ms);tap.setTooltip("Tapped interval: "+juce::String(*ms,1)+" ms. Sync snaps to note/dot/triplet at project BPM; free mode keeps milliseconds.");timeL.refresh();timeR.refresh();}};
    pill(sync,"pill");pill(link,"link");pill(bypass,"bypass");
    link.setTooltip("Link L/R delay times; preserve stereo audio");
    for(int i=0;i<3;++i)mode.addItem(juce::StringArray{"Stereo","Wide","Ping Pong"}[i],i+1);mode.getProperties().set("softRole","mode");mode.setLookAndFeel(&modeLook);canvas.addAndMakeVisible(mode);modeAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.parameters,"mode",mode);
    preset.setName("Presets");preset.onChange=[this]{presetChanged();};preset.onOpen=[this]{refreshPresets();};canvas.addAndMakeVisible(preset);refreshPresets();
    sendLookAndFeelChange();setResizable(true,true);getConstrainer()->setFixedAspectRatio(double(mixdelay::ui::width)/mixdelay::ui::height);setResizeLimits(mixdelay::ui::minWidth,mixdelay::ui::minHeight,mixdelay::ui::maxWidth,mixdelay::ui::maxHeight);setSize(mixdelay::ui::width,mixdelay::ui::height);startTimerHz(30);timerCallback();
}
MixDelayEditor::~MixDelayEditor(){stopTimer();setLookAndFeel(nullptr);}
void MixDelayEditor::timerCallback(){if(tap.getToggleState()&&juce::Time::getMillisecondCounterHiRes()>=tapFlashUntil)tap.setToggleState(false,juce::dontSendNotification);timeL.refresh();timeR.refresh();link.setEnabled(processor.value("mode")<.5f);selectCurrentPreset();const float reduction=processor.reduction.load();if(std::abs(reduction-lastReduction)>.02f){lastReduction=reduction;repaint(juce::Rectangle<float>(20,437,190,20).transformedBy(canvas.getTransform()).toNearestInt());}}
void MixDelayEditor::selectCurrentPreset(){
    if(processor.getUserPresetId().isNotEmpty()){
        for(size_t i=0;i<userEntries.size();++i)if(userEntries[i].id==processor.getUserPresetId()){const int selected=100+int(i);if(preset.getSelectedId()!=selected)preset.setSelectedId(selected,juce::dontSendNotification);return;}
        preset.setText("Custom",juce::dontSendNotification);return;
    }
    const int selected=processor.getCurrentProgram()+1;if(preset.getSelectedId()!=selected)preset.setSelectedId(selected,juce::dontSendNotification);
}
void MixDelayEditor::refreshPresets(){
    userEntries=userPresets.list();preset.clear(juce::dontSendNotification);preset.addSectionHeading("Factory");
    for(int i=0;i<processor.getNumPrograms();++i)preset.addItem(processor.getProgramName(i),i+1);
    if(!userEntries.empty()){preset.addSectionHeading("User");for(size_t i=0;i<userEntries.size();++i)preset.addItem(userEntries[i].name,100+int(i));}
    const bool user=std::any_of(userEntries.begin(),userEntries.end(),[this](const auto& entry){return entry.id==processor.getUserPresetId();});
    preset.addSeparator();preset.addItem("Save as…",100001);preset.addItem("Save",100002);preset.addItem("Rename…",100003);preset.addItem("Delete…",100004);
    for(int id:{100002,100003,100004})preset.setItemEnabled(id,user);selectCurrentPreset();
}
void MixDelayEditor::presetError(const juce::Result& result){if(result.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"MixDelay preset",result.getErrorMessage(),"OK",this);}
void MixDelayEditor::presetChanged(){
    const int id=preset.getSelectedId();
    if(id>=1&&id<=processor.getNumPrograms()){processor.setCurrentProgram(id-1);refreshPresets();return;}
    if(id>=100&&id<100+int(userEntries.size())){const auto entry=userEntries[size_t(id-100)];juce::MemoryBlock state;auto result=userPresets.load(entry.id,state);if(result.wasOk()&&!processor.loadUserPreset(state))result=juce::Result::fail("Invalid MixDelay state");if(result.wasOk())processor.setUserPresetId(entry.id);presetError(result);refreshPresets();return;}
    selectCurrentPreset();
    if(id==100001)presetNameDialog(false);
    else if(id==100002){for(const auto& entry:userEntries)if(entry.id==processor.getUserPresetId()){juce::MemoryBlock state;processor.getStateInformation(state);auto identity=entry.id;presetError(userPresets.save(entry.name,state,identity));break;}refreshPresets();}
    else if(id==100003)presetNameDialog(true);
    else if(id==100004)deletePresetDialog();
}
void MixDelayEditor::presetNameDialog(bool rename){
    juce::String identity,name=processor.getProgramName(processor.getCurrentProgram())+" Copy";
    for(const auto& entry:userEntries)if(entry.id==processor.getUserPresetId()){name=entry.name+(rename?"":" Copy");if(rename)identity=entry.id;break;}
    auto* dialog=new juce::AlertWindow(rename?"Rename preset":"Save preset as","",juce::MessageBoxIconType::NoIcon,this);
    dialog->addTextEditor("name",name,"Name");dialog->addButton(rename?"Rename":"Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MixDelayEditor> safe(this);juce::Component::SafePointer<juce::AlertWindow> window(dialog);
    dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,window,identity,rename](int answer) mutable {
        if(answer!=1||!safe||!window)return;const auto name=window->getTextEditorContents("name");juce::Result result=juce::Result::ok();
        if(rename)result=safe->userPresets.rename(identity,name);
        else {juce::MemoryBlock state;safe->processor.getStateInformation(state);result=safe->userPresets.save(name,state,identity);}
        if(result.wasOk())safe->processor.setUserPresetId(identity);safe->presetError(result);safe->refreshPresets();
    }),true);
}
void MixDelayEditor::deletePresetDialog(){
    const auto identity=processor.getUserPresetId();if(identity.isEmpty())return;
    auto* dialog=new juce::AlertWindow("Delete preset","Delete this user preset?",juce::MessageBoxIconType::QuestionIcon,this);
    dialog->addButton("Delete",1);dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));juce::Component::SafePointer<MixDelayEditor> safe(this);
    dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,identity](int answer){if(answer!=1||!safe)return;auto result=safe->userPresets.remove(identity);safe->presetError(result);safe->refreshPresets();}),true);
}
void MixDelayEditor::resized(){
    canvas.setBounds(0,0,mixdelay::ui::width,mixdelay::ui::height);canvas.setTransform(juce::AffineTransform::scale(getWidth()/float(mixdelay::ui::width),getHeight()/float(mixdelay::ui::height)));
    preset.setBounds(410,18,240,30);bypass.setBounds(669,18,70,30);
    mode.setBounds(253,78,88,26);tap.setBounds(350,78,53,26);sync.setBounds(412,78,58,26);
    timeL.setBounds(58,111,144,147);timeR.setBounds(283,111,144,147);link.setBounds(222,154,38,41);
    for(int i=0;i<3;++i)characterButtons[size_t(i)].setBounds(255+i*71,273,70,27);
    feedback.setBounds(518,81,210,72);mix.setBounds(518,199,210,58);output.setBounds(518,273,210,25);
    hpf.setBounds(34,353,202,28);lpf.setBounds(34,392,202,28);
    duck.setBounds(272,334,202,49);attack.setBounds(272,394,95,25);release.setBounds(372,394,102,25);
    reverb.setBounds(510,334,218,49);decay.setBounds(636,394,92,25);
    for(int i=0;i<2;++i)reverbButtons[size_t(i)].setBounds(510+i*58,394,55,25);
}
void MixDelayEditor::paint(juce::Graphics& original){
    juce::Graphics::ScopedSaveState save(original);original.addTransform(juce::AffineTransform::scale(getWidth()/float(mixdelay::ui::width),getHeight()/float(mixdelay::ui::height)));auto& g=original;const auto& c=look.palette();g.fillAll(c.background);
    g.setColour(c.chromeInk);g.setFont(font(23,true));g.drawText("MixDelay",57,16,170,32,juce::Justification::left);
    g.setColour(c.dialAccent);g.drawEllipse(24,25,15,15,2);g.setColour(c.dialAccent.withAlpha(.48f));g.drawEllipse(32,25,15,15,2);
    g.setColour(c.surface);g.fillRoundedRectangle(14,65,474,244,20);g.fillRoundedRectangle(14,321,732,112,20);g.fillRoundedRectangle(500,65,246,108,20);g.fillRoundedRectangle(500,185,246,124,20);
    g.setColour(c.ink);g.setFont(font(14,true));g.drawText("Delay",34,79,90,23,juce::Justification::left);
    g.setColour(c.line);g.drawHorizontalLine(266,34,468);g.setColour(c.dialTrack);g.drawHorizontalLine(264,518,728);g.setColour(c.line);g.drawVerticalLine(252,338,416);g.drawVerticalLine(490,338,416);
    g.setColour(c.muted);g.setFont(font(11));g.drawText("Character",34,276,110,20,juce::Justification::left);
    g.setColour(c.ink);g.setFont(font(12));g.drawText("Filters",34,333,160,19,juce::Justification::left);
    const float gr=juce::jlimit(0.f,24.f,processor.reduction.load());g.setColour(c.chromeMuted);g.setFont(font(10));g.drawText("GR",24,439,22,15,juce::Justification::left);g.setColour(c.dialTrack);g.fillRoundedRectangle(50,445,64,3,1.5f);if(gr>0){g.setColour(c.dialAccent);g.fillRoundedRectangle(50,445,64*gr/24.f,3,1.5f);}g.setColour(c.chromeMuted);g.drawText(juce::String(gr<.05f?0.f:-gr,1)+" dB",124,438,80,17,juce::Justification::left);g.drawText("By Andrey Novikov   0.1.2 r10",490,438,246,17,juce::Justification::right);
}
