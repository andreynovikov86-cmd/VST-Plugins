#include "PluginEditor.h"
#include <cmath>

namespace {
const juce::Colour background{0xff1b1d20}, panel{0xff23262a}, display{0xff141719};
const juce::Colour text{0xffeceeee}, muted{0xffa7afb4}, grid{0xff2c3236}, accent{0xff49def2};
const juce::Colour track{0xff465057}, selected{0xff20363c};
constexpr int panelWidth=mixcomp::editorWidth-22;
constexpr int gainReadoutHeight=12;
constexpr double gainTaper=1.8;
const juce::Rectangle<float> displayBounds{11,50,panelWidth,146}, curveBounds{469,87,102,98};
const juce::Rectangle<int> modeBounds{mixcomp::editorWidth-212,13,201,24}, channelBounds{mixcomp::editorWidth-308,13,60,24};
const std::array<juce::Rectangle<int>,2> gaugeBounds{{{584,69,24,121},{608,69,24,121}}};

juce::Font font(float size,bool bold=false) {
    return juce::Font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain));
}
juce::Font presetFont() {return font(10.25f,true);}

constexpr auto presetExtension=".mixcomp";
constexpr auto presetPattern="*.mixcomp";

juce::File userPresetDirectory() {
    return MixCompUISettings::defaultFile().getSiblingFile("Presets");
}

float meterPosition(float db) {
    db=juce::jlimit(0.0f,20.0f,db);
    return db<=5?db*.1f:.5f+(db-5)/30;
}
void drawArrow(juce::Graphics& g,float x,float y) {
    juce::Path arrow;
    arrow.startNewSubPath(x-2.5f,y-1);
    arrow.lineTo(x,y+1.5f);
    arrow.lineTo(x+2.5f,y-1);
    g.setColour(muted);
    g.strokePath(arrow,juce::PathStrokeType(1));
}
}

// Let short moves near unity make small gain changes without changing host automation positions.
double MixCompEditor::GainSlider::proportionOfLengthToValue(double position) {
    const auto travel=2.0*position-1.0;
    return getMaximum()*std::copysign(std::expm1(gainTaper*std::abs(travel)),travel)/std::expm1(gainTaper);
}

double MixCompEditor::GainSlider::valueToProportionOfLength(double value) {
    const auto travel=std::log1p((std::abs(value)/getMaximum())*std::expm1(gainTaper))/gainTaper;
    return .5+.5*std::copysign(travel,value);
}

MixCompLook::MixCompLook() {
    setColour(juce::Slider::textBoxTextColourId,text);
    setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxHighlightColourId,accent.withAlpha(.3f));
    setColour(juce::ComboBox::backgroundColourId,display);
    setColour(juce::ComboBox::textColourId,text);
    setColour(juce::PopupMenu::backgroundColourId,panel);
    setColour(juce::PopupMenu::textColourId,text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,selected);
    setColour(juce::PopupMenu::highlightedTextColourId,accent);
    setColour(juce::BubbleComponent::backgroundColourId,juce::Colour(0xff263037));
    setColour(juce::BubbleComponent::outlineColourId,grid);
}
juce::Label* MixCompLook::createSliderTextBox(juce::Slider& slider) {
    auto* label=juce::LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(font(10,true));
    label->setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);
    label->setColour(juce::Label::outlineColourId,juce::Colours::transparentBlack);
    label->setColour(juce::Label::textWhenEditingColourId,text);
    label->setColour(juce::TextEditor::outlineColourId,juce::Colours::transparentBlack);
    label->setColour(juce::TextEditor::focusedOutlineColourId,juce::Colours::transparentBlack);
    if(slider.getComponentID()=="filter") label->setJustificationType(juce::Justification::centredLeft);
    return label;
}
void MixCompLook::drawLabel(juce::Graphics& g,juce::Label& label) {
    if(dynamic_cast<juce::Slider*>(label.getParentComponent())==nullptr) {
        juce::LookAndFeel_V4::drawLabel(g,label);
        return;
    }
    if(label.isBeingEdited()) return;
    g.setColour(label.findColour(juce::Label::textColourId));
    g.setFont(getLabelFont(label));
    g.drawFittedText(label.getText(),label.getLocalBounds(),label.getJustificationType(),1);
}
juce::Font MixCompLook::getLabelFont(juce::Label& label) {
    return dynamic_cast<juce::Slider*>(label.getParentComponent())?font(10,true):label.getFont();
}
juce::Font MixCompLook::getPopupMenuFont() {return presetFont();}
juce::Font MixCompLook::getComboBoxFont(juce::ComboBox&) {return font(10.5f,true);}
juce::Slider::SliderLayout MixCompLook::getSliderLayout(juce::Slider& slider) {
    const auto bounds=slider.getLocalBounds();
    if(slider.getComponentID()=="filter")
        return {{0,1,25,25},{26,13,bounds.getWidth()-26,13}};
    if(dynamic_cast<MixCompEditor::GainSlider*>(&slider)!=nullptr)
        return {bounds.withTrimmedTop(gainReadoutHeight),{}};
    return juce::LookAndFeel_V4::getSliderLayout(slider);
}
void MixCompLook::drawComboBox(juce::Graphics& g,int width,int height,bool,int,int,int,int,juce::ComboBox& box) {
    g.setColour(box.isMouseOver()?display.brighter(.1f):display);
    g.fillRoundedRectangle(0,0,static_cast<float>(width),static_cast<float>(height),5);
    drawArrow(g,static_cast<float>(width)-11,static_cast<float>(height)*.5f);
}

void MixCompLook::drawRotarySlider(juce::Graphics& g,int x,int y,int width,int height,float position,float start,float end,juce::Slider& slider) {
    const auto cx=static_cast<float>(x)+static_cast<float>(width)*.5f;
    const auto cy=static_cast<float>(y)+static_cast<float>(height)*.5f;
    const auto mini=slider.getComponentID()=="filter";
    const auto radius=juce::jmin(mini?9.5f:17.0f,static_cast<float>(juce::jmin(width,height))*.5f-1.5f);
    const auto angle=juce::jmap(position,start,end);
    const auto caps=juce::PathStrokeType(mini?1.8f:2.1f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded);
    juce::Path arc;
    arc.addCentredArc(cx,cy,radius,radius,0,start,end,true);
    g.setColour(track);
    g.strokePath(arc,caps);
    g.setColour(accent);
    if(position>.001f) {
        juce::Path active;
        active.addCentredArc(cx,cy,radius,radius,0,start,angle,true);
        g.strokePath(active,caps);
    }
    if(mini) {
        const auto dx=std::sin(angle),dy=-std::cos(angle);
        g.drawLine(cx+dx*3,cy+dy*3,cx+dx*6,cy+dy*6,1.1f);
    }
    if(slider.hasKeyboardFocus(true))
        g.drawEllipse(cx-radius-3,cy-radius-3,2*(radius+3),2*(radius+3),.6f);
}

void MixCompLook::drawLinearSlider(juce::Graphics& g,int x,int y,int width,int height,float position,float minPosition,
                                    float maxPosition,juce::Slider::SliderStyle style,juce::Slider& slider) {
    const auto* meter=dynamic_cast<MixCompEditor::GainSlider*>(&slider);
    if(meter==nullptr) {
        juce::LookAndFeel_V4::drawLinearSlider(g,x,y,width,height,position,minPosition,maxPosition,style,slider);
        return;
    }
    const auto cx=static_cast<float>(x)+static_cast<float>(width)*.5f;
    constexpr float trackWidth=3.5f;
    constexpr float handleHalfHeight=4.5f;
    const auto top=static_cast<float>(y)+2;
    const auto bottom=static_cast<float>(y+height)-2;
    const auto levelY=[top,bottom](float db) {
        return juce::jmap(mixcomp::signalMeterFraction(db),bottom,top);
    };
    const auto rmsY=levelY(meter->rms);
    const auto peakY=levelY(meter->peak);
    g.setColour(juce::Colour(0xff303336));
    g.fillRect(cx-trackWidth*.5f,top,trackWidth,bottom-top);
    const auto unityY=static_cast<float>(y)+static_cast<float>(height)*.5f;
    g.setColour(muted.withAlpha(.62f));
    g.fillRect(cx-10.0f,unityY-.45f,2.5f,.9f);
    g.fillRect(cx+7.5f,unityY-.45f,2.5f,.9f);
    if(rmsY<bottom) {
        constexpr float inwardLength=9.5f;
        g.setColour(juce::Colour(0xff6a7074));
        g.fillRect(cx-trackWidth*.5f,rmsY,trackWidth,bottom-rmsY);
        g.setColour(accent);
        g.fillRect(cx-(meter->isLeftMeter?trackWidth*.5f:inwardLength),rmsY-.65f,trackWidth*.5f+inwardLength,1.3f);
    }
    if(peakY<bottom) {
        g.setColour(muted);
        g.fillRect(cx-trackWidth*.5f,peakY-.5f,trackWidth,1.0f);
    }

    const auto handleY=juce::jmap(position,static_cast<float>(y),static_cast<float>(y+height),
                                 top+handleHalfHeight,bottom-handleHalfHeight);
    constexpr float side=4.5f, inner=2.5f;
    juce::Path handle;
    handle.startNewSubPath(cx-inner,handleY-handleHalfHeight);
    handle.lineTo(cx-side,handleY-handleHalfHeight);
    handle.lineTo(cx-side,handleY+handleHalfHeight);
    handle.lineTo(cx-inner,handleY+handleHalfHeight);
    handle.startNewSubPath(cx+inner,handleY-handleHalfHeight);
    handle.lineTo(cx+side,handleY-handleHalfHeight);
    handle.lineTo(cx+side,handleY+handleHalfHeight);
    handle.lineTo(cx+inner,handleY+handleHalfHeight);
    g.setColour(display);
    g.strokePath(handle,juce::PathStrokeType(2.5f));
    g.setColour(slider.isMouseOverOrDragging()?text:muted.brighter(.22f));
    g.strokePath(handle,juce::PathStrokeType(1.1f));

    g.setFont(font(10));
    g.setColour(muted);
    g.drawText(slider.getTextFromValue(slider.getValue()),x,y-gainReadoutHeight,width,gainReadoutHeight,juce::Justification::centred);
}

void MixCompLook::drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool over,bool down) {
    auto colour=button.getToggleState()?selected:button.getName()=="preset"?panel:display;
    if(over||down) colour=colour.brighter(.12f);
    g.setColour(colour);
    g.fillRoundedRectangle(button.getLocalBounds().toFloat(),5);
}
void MixCompLook::drawButtonText(juce::Graphics& g,juce::TextButton& button,bool,bool) {
    g.setFont(button.getName()=="preset"?presetFont():font(10.25f,true));
    g.setColour(button.getToggleState()?accent:button.getName()=="preset"?text:muted);
    if(button.getName()=="preset") {
        auto area=button.getLocalBounds().reduced(8,0);
        area.removeFromRight(10);
        g.drawText(button.getButtonText(),area,juce::Justification::centredLeft);
        drawArrow(g,static_cast<float>(button.getWidth())-11,static_cast<float>(button.getHeight())*.5f);
    } else {
        g.drawText(button.getButtonText(),button.getLocalBounds(),juce::Justification::centred);
    }
}

MixCompControl::MixCompControl(const juce::String& name,bool small):mini(small) {
    label.setText(name,juce::dontSendNotification);
    label.setJustificationType(mini?juce::Justification::centredLeft:juce::Justification::centred);
    label.setColour(juce::Label::textColourId,mini?muted:text);
    label.setFont(font(mini?9.5f:10.25f));
    label.setInterceptsMouseClicks(false,false);
    addAndMakeVisible(label);
    knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setRotaryParameters(juce::MathConstants<float>::pi*1.28f,juce::MathConstants<float>::pi*2.72f,true);
    knob.setTextBoxStyle(mini?juce::Slider::TextBoxRight:juce::Slider::TextBoxBelow,false,mini?46:60,16);
    knob.setComponentID(mini?"filter":"dial");
    knob.setScrollWheelEnabled(true);
    knob.setMouseDragSensitivity(180);
    knob.setName(name);
    addAndMakeVisible(knob);
}
void MixCompControl::bind(MixCompProcessor& processor,const juce::String& id) {
    if(id==attachedID) return;
    attachment.reset();
    attachedID=id;
    auto* parameter=processor.parameters.getParameter(id);
    knob.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));
    attachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters,id,knob);
    const auto unit=parameter->getLabel();
    knob.textFromValueFunction=[parameter,unit](double value) {
        auto formatted=parameter->getText(parameter->convertTo0to1(static_cast<float>(value)),32);
        if(unit=="dB") return formatted+" dB";
        if(unit=="Hz"&&formatted.endsWith(" k")) return formatted+"Hz";
        return formatted;
    };
    knob.updateText();
}
void MixCompControl::resized() {
    if(mini) {
        label.setBounds(27,0,getWidth()-27,13);
        knob.setBounds(getLocalBounds());
        label.toFront(false);
    } else {
        label.setBounds(0,0,getWidth(),14);
        knob.setBounds(0,14,getWidth(),getHeight()-14);
    }
}

MixCompEditor::Bounds::Bounds(MixCompEditor& owner):editor(owner) {
    setSizeLimits(mixcomp::editorWidth,mixcomp::editorHeight,2*mixcomp::editorWidth,2*mixcomp::editorHeight);
    setFixedAspectRatio(mixcomp::editorAspect);
}
void MixCompEditor::Bounds::checkBounds(juce::Rectangle<int>& rectangle,const juce::Rectangle<int>& previous,
                                      const juce::Rectangle<int>& limits,bool top,bool left,bool bottom,bool right) {
    const auto request=rectangle.withZeroOrigin();
    ComponentBoundsConstrainer::checkBounds(rectangle,previous,limits,top,left,bottom,right);
    if(rectangle.withZeroOrigin()!=request) editor.triggerAsyncUpdate();
}

MixCompEditor::MixCompEditor(MixCompProcessor& owner):AudioProcessorEditor(owner),comp(owner) {
    setLookAndFeel(&look);
    setOpaque(true);
    addAndMakeVisible(content);
    content.setInterceptsMouseClicks(false,true);
    for(size_t index=0;index<knobs.size();++index) {
        knobs[index]=std::make_unique<MixCompControl>(mixcomp::labels[index],index==7||index==8);
        content.addAndMakeVisible(*knobs[index]);
    }
    const std::array<const char*,3> modeNames{"Stereo","Dual Mono","M/S"};
    for(size_t index=0;index<modeButtons.size();++index) {
        auto& button=modeButtons[index];
        button.setButtonText(modeNames[index]);
        button.onClick=[this,index]{comp.setActual("mode",static_cast<float>(index));updateControls();};
        content.addAndMakeVisible(button);
    }
    for(size_t index=0;index<channelButtons.size();++index) {
        auto& button=channelButtons[index];
        button.onClick=[this,index]{comp.selectedChannel.store(static_cast<int>(index));updateControls();};
        content.addAndMakeVisible(button);
    }

    presetButton.setName("preset");
    presetButton.setTitle("Presets");
    presetButton.onClick=[this]{showPresetMenu();};
    bypassButton.setName("bypass");
    bypassButton.setClickingTogglesState(true);
    linkButton.onClick=[this] {
        const auto id=comp.readParameters().mode==mixcomp::Mode::midSide?"msLink":"dualLink";
        comp.setActual(id,comp.parameters.getRawParameterValue(id)->load()>.5f?0:1);
        updateControls();
    };
    listenButton.onClick=[this]{comp.listen.store(!comp.listen.load());updateControls();};
    for(auto* button:{&presetButton,&bypassButton,&linkButton,&listenButton})
        content.addAndMakeVisible(*button);
    bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(comp.parameters,"bypass",bypassButton);
    sidechain.addItem("Internal",1);
    sidechain.addItem("External",2);
    sidechain.onChange=[this]{comp.setActual("external",sidechain.getSelectedId()==2?1:0);};
    content.addAndMakeVisible(sidechain);
    for(auto* slider:{&input,&output}) {
        slider->setName(slider==&input?"Input Gain":"Output Gain");
        slider->setSliderSnapsToMousePosition(false);
        slider->setDoubleClickReturnValue(true,0);
        slider->setMouseDragSensitivity(gaugeBounds[0].getHeight()-gainReadoutHeight);
        content.addAndMakeVisible(*slider);
    }
    inputAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(comp.parameters,"input",input);
    outputAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(comp.parameters,"output",output);
    for(auto* slider:{&input,&output})
        slider->textFromValueFunction=[](double value){return juce::String(value,1);};
    lastMeterBlock=comp.meterBlockCount.load(std::memory_order_acquire);
    for(size_t channel=0;channel<needles.size();++channel) {
        needles[channel]=comp.reductionMeter[channel].load(std::memory_order_relaxed);
        detectorLevels[channel]=comp.detectorMeter[channel].load(std::memory_order_relaxed);
    }
    input.peak=comp.inputMeter.load(std::memory_order_relaxed);
    output.peak=comp.outputMeter.load(std::memory_order_relaxed);
    input.rms=comp.inputRmsMeter.load(std::memory_order_relaxed);
    output.rms=comp.outputRmsMeter.load(std::memory_order_relaxed);

    setConstrainer(&bounds);
    setResizable(true,true);
    const auto width=settings->getWidth();
    setSize(width,mixcomp::heightForWidth(width));
    ready=true;
    settings->addChangeListener(this);
    updateControls();
    lastMeterFrameMs=lastMeterActivityMs=juce::Time::getMillisecondCounterHiRes();
    startTimerHz(60);
}
MixCompEditor::~MixCompEditor() {
    stopTimer();
    cancelPendingUpdate();
    settings->removeChangeListener(this);
    settings->save();
    comp.listen.store(false);
    setResizable(false,false);
    setConstrainer(nullptr);
    setLookAndFeel(nullptr);
}

void MixCompEditor::showPresetMenu() {
    if(presetChooser||renameDialog) return;
    if(displayedPreset!=juce::File{}&&!displayedPreset.existsAsFile()) setDisplayedPreset({});

    auto files=userPresetDirectory().findChildFiles(juce::File::findFiles,false,presetPattern);
    files.sort();

    juce::PopupMenu menu;
    menu.setLookAndFeel(&look);
    menu.addItem(static_cast<int>(PresetAction::save),juce::String::fromUTF8("Save Preset…"));
    menu.addItem(static_cast<int>(PresetAction::load),juce::String::fromUTF8("Load Preset…"));
    menu.addSeparator();
    menu.addItem(static_cast<int>(PresetAction::exportFile),juce::String::fromUTF8("Export Preset…"));
    menu.addItem(static_cast<int>(PresetAction::importFile),juce::String::fromUTF8("Import Preset…"));
    juce::PopupMenu renameMenu,deleteMenu;
    const auto editor=juce::Component::SafePointer<MixCompEditor>(this);
    for(const auto& file:files) {
        const auto name=file.getFileNameWithoutExtension();
        renameMenu.addItem(name,[editor,file]{if(editor!=nullptr) editor->renamePreset(file);});
        deleteMenu.addItem(name,[editor,file]{if(editor!=nullptr) editor->deletePreset(file);});
    }
    menu.addSeparator();
    menu.addSubMenu(juce::String::fromUTF8("Rename Preset…"),renameMenu,!files.isEmpty());
    menu.addSubMenu(juce::String::fromUTF8("Delete Preset…"),deleteMenu,!files.isEmpty());

    if(!files.isEmpty()) menu.addSeparator();
    for(const auto& file:files)
        menu.addItem(file.getFileNameWithoutExtension(),true,file==displayedPreset,
                     [editor,file]{if(editor!=nullptr) editor->useUserPreset(file,PresetAction::load);});

    const auto options=juce::PopupMenu::Options().withTargetComponent(presetButton)
                           .withDeletionCheck(presetButton).withMinimumWidth(presetButton.getWidth())
                           .withStandardItemHeight(22);
    menu.showMenuAsync(options,[editor](int item) {
        if(editor!=nullptr&&item>=static_cast<int>(PresetAction::save)&&item<=static_cast<int>(PresetAction::importFile))
            editor->chooseUserPreset(static_cast<PresetAction>(item));
    });
}

void MixCompEditor::chooseUserPreset(PresetAction action) {
    const bool writing=action==PresetAction::save||action==PresetAction::exportFile;
    const auto documents=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    auto folder=documents;
    if(action==PresetAction::save||action==PresetAction::load) {
        const auto presets=userPresetDirectory();
        if(presets.createDirectory().wasOk()) folder=presets;
    }
    const auto label=presetButton.getButtonText();
    const auto name=label=="Presets"?juce::String("MixComp"):label;
    const auto start=writing?folder.getChildFile(name+presetExtension):folder;
    const std::array<const char*,4> titles{"Save MixComp Preset","Load MixComp Preset",
                                          "Export MixComp Preset","Import MixComp Preset"};
    presetChooser=std::make_unique<juce::FileChooser>(titles[static_cast<size_t>(action)-1],
                                                     start,presetPattern,true,false,this);
    using Browser=juce::FileBrowserComponent;
    const auto mode=writing?Browser::saveMode|Browser::warnAboutOverwriting:Browser::openMode;
    presetChooser->launchAsync(mode|Browser::canSelectFiles,
        [editor=juce::Component::SafePointer<MixCompEditor>(this),action](const juce::FileChooser& chooser) {
            if(editor==nullptr) return;
            const auto file=chooser.getResult();
            editor->presetChooser.reset();
            if(file!=juce::File{}) editor->useUserPreset(file,action);
        });
}

void MixCompEditor::useUserPreset(const juce::File& file,PresetAction action) {
    const bool writing=action==PresetAction::save||action==PresetAction::exportFile;
    const bool importing=action==PresetAction::importFile;
    const bool success=writing ? file.hasFileExtension(presetExtension)&&comp.saveUserPreset(file)
                               : importing ? comp.importUserPreset(file,userPresetDirectory())
                                           : comp.loadUserPreset(file);
    if(success) {
        if(action==PresetAction::save||action==PresetAction::load) setDisplayedPreset(file);
        if(action==PresetAction::load) updateControls();
        return;
    }
    const std::array<const char*,4> titles{"Could Not Save Preset","Could Not Load Preset",
                                          "Could Not Export Preset","Could Not Import Preset"};
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
        titles[static_cast<size_t>(action)-1],
        writing?"Check that the destination is writable and the file ends in .mixcomp."
               :importing?"Check that the file is a valid MixComp preset and the Presets folder is writable."
                         :"The file is unreadable or is not a valid MixComp preset.","OK",this);
}

void MixCompEditor::setDisplayedPreset(const juce::File& file) {
    displayedPreset=file;
    presetButton.setButtonText(file==juce::File{}?"Presets":file.getFileNameWithoutExtension());
}

void MixCompEditor::renamePreset(const juce::File& file) {
    renameDialog=std::make_unique<juce::AlertWindow>("Rename Preset","Enter the new preset name.",
                                                   juce::MessageBoxIconType::NoIcon,this);
    renameDialog->addTextEditor("name",file.getFileNameWithoutExtension());
    renameDialog->addButton("Rename",1,juce::KeyPress(juce::KeyPress::returnKey));
    renameDialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
    renameDialog->enterModalState(true,juce::ModalCallbackFunction::create(
        [editor=juce::Component::SafePointer<MixCompEditor>(this),file](int choice) {
            if(editor==nullptr||editor->renameDialog==nullptr) return;
            const auto name=editor->renameDialog->getTextEditorContents("name");
            editor->renameDialog.reset();
            if(choice!=1) return;

            juce::File renamed;
            const auto result=MixCompProcessor::renameUserPreset(file,name,renamed);
            if(result.failed())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Could Not Rename Preset",result.getErrorMessage(),"OK",editor.getComponent());
            else if(editor->displayedPreset==file)
                editor->setDisplayedPreset(renamed);
        }));
}

void MixCompEditor::deletePreset(const juce::File& file) {
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,"Delete Preset",
        "Move \""+file.getFileNameWithoutExtension()+"\" to the Trash?","Move to Trash","Cancel",this,
        juce::ModalCallbackFunction::create([editor=juce::Component::SafePointer<MixCompEditor>(this),file](int choice) {
            if(editor==nullptr||choice!=1) return;
            if(!file.moveToTrash())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Could Not Delete Preset","The preset could not be moved to the Trash.","OK",editor.getComponent());
            else if(editor->displayedPreset==file)
                editor->setDisplayedPreset({});
        }));
}

void MixCompEditor::updateControls() {
    const auto params=comp.readParameters();
    const auto mode=static_cast<int>(params.mode),channel=juce::jlimit(0,1,comp.selectedChannel.load());
    for(size_t index=0;index<modeButtons.size();++index)
        modeButtons[index].setToggleState(static_cast<int>(index)==mode,juce::dontSendNotification);
    for(size_t index=0;index<channelButtons.size();++index) {
        auto& button=channelButtons[index];
        button.setVisible(mode!=0);
        button.setButtonText(mode==2?(index==0?"Mid":"Side"):(index==0?"L":"R"));
        button.setToggleState(static_cast<int>(index)==channel,juce::dontSendNotification);
    }
    linkButton.setVisible(mode!=0);
    linkButton.setToggleState(comp.parameters.getRawParameterValue(mode==2?"msLink":"dualLink")->load()>.5f,juce::dontSendNotification);
    listenButton.setToggleState(comp.listen.load(),juce::dontSendNotification);
    sidechain.setSelectedId(params.external?2:1,juce::dontSendNotification);

    const auto bank=comp.selectedBank();
    if(bank==displayedBank) return;
    displayedBank=bank;
    for(size_t index=0;index<knobs.size();++index)
        knobs[index]->bind(comp,MixCompProcessor::channelID(bank,static_cast<int>(index)));
}

void MixCompEditor::timerCallback() {
    updateControls();
    const auto now=juce::Time::getMillisecondCounterHiRes();
    const auto elapsed=now-lastMeterFrameMs;
    lastMeterFrameMs=now;
    const auto block=comp.meterBlockCount.load(std::memory_order_acquire);
    if(block!=lastMeterBlock) lastMeterActivityMs=now;
    lastMeterBlock=block;
    const bool active=now-lastMeterActivityMs<400;
    const auto needleBlend=mixcomp::meterBlend(.42f,elapsed);
    const auto curveRiseBlend=mixcomp::meterBlend(.5f,elapsed);
    const auto curveFallBlend=mixcomp::meterBlend(.24f,elapsed);
    for(size_t channel=0;channel<needles.size();++channel) {
        const auto reduction=active?comp.reductionMeter[channel].load(std::memory_order_relaxed):0.0f;
        needles[channel]+=needleBlend*(reduction-needles[channel]);
        auto& level=detectorLevels[channel];
        if(active) {
            const auto target=juce::jlimit(-72.0f,6.0f,comp.detectorMeter[channel].load(std::memory_order_relaxed));
            level=juce::jmax(-72.0f,level);
            level+=(target>level?curveRiseBlend:curveFallBlend)*(target-level);
        } else {
            level=-200;
        }
    }
    input.peak=active?comp.inputMeter.load(std::memory_order_relaxed):-200.0f;
    output.peak=active?comp.outputMeter.load(std::memory_order_relaxed):-200.0f;
    input.rms=active?comp.inputRmsMeter.load(std::memory_order_relaxed):-200.0f;
    output.rms=active?comp.outputRmsMeter.load(std::memory_order_relaxed):-200.0f;
    repaint(0,0,getWidth(),juce::roundToInt(197*contentScale));
}

void MixCompEditor::resized() {
    const auto width=juce::jlimit(mixcomp::editorWidth,2*mixcomp::editorWidth,getWidth());
    const auto height=mixcomp::heightForWidth(width);
    if(ready&&(width!=getWidth()||height!=getHeight())) {
        triggerAsyncUpdate();
        return;
    }
    contentScale=static_cast<float>(width)/static_cast<float>(mixcomp::editorWidth);
    content.setBounds(0,0,mixcomp::editorWidth,mixcomp::editorHeight);
    content.setTransform(juce::AffineTransform::scale(contentScale));
    appliedWidth=width;
    if(ready) {
        if(!applyingSharedSize) settings->setWidth(width);
        triggerAsyncUpdate();
    }
    presetButton.setBounds(130,13,143,24);
    for(size_t index=0;index<modeButtons.size();++index)
        modeButtons[index].setBounds(modeBounds.getX()+2+66*static_cast<int>(index),15,65,20);
    channelButtons[0].setBounds(channelBounds.getX()+2,15,26,20);
    channelButtons[1].setBounds(channelBounds.getX()+29,15,29,20);
    linkButton.setBounds(modeBounds.getX()-33,15,28,20);
    constexpr std::array<size_t,8> order{0,1,2,3,4,5,9,6};
    for(size_t index=0;index<order.size();++index) {
        constexpr int controlsWidth=panelWidth-10;
        const auto left=16+controlsWidth*static_cast<int>(index)/8;
        const auto right=16+controlsWidth*static_cast<int>(index+1)/8;
        knobs[order[index]]->setBounds(left,209,right-left,75);
    }
    sidechain.setBounds(42,303,85,23);
    listenButton.setBounds(134,303,48,23);
    knobs[7]->setBounds(199,302,75,27);
    knobs[8]->setBounds(279,302,75,27);
    bypassButton.setBounds(mixcomp::editorWidth-115,303,96,23);
    input.setBounds(gaugeBounds[0]);
    output.setBounds(gaugeBounds[1]);
}

void MixCompEditor::changeListenerCallback(juce::ChangeBroadcaster*) {
    const auto width=settings->getWidth();
    if(width==appliedWidth) return;
    const juce::ScopedValueSetter<bool> guard(applyingSharedSize,true);
    setSize(width,mixcomp::heightForWidth(width));
}
void MixCompEditor::handleAsyncUpdate() {
    if(!ready) return;
    int width=getWidth();
    if(width==appliedWidth&&getHeight()!=mixcomp::heightForWidth(appliedWidth))
        width=juce::roundToInt(getHeight()*mixcomp::editorAspect);
    width=juce::jlimit(mixcomp::editorWidth,2*mixcomp::editorWidth,width);
    const auto height=mixcomp::heightForWidth(width);
    if(width!=getWidth()||height!=getHeight()) {
        setSize(width,height);
        return;
    }
    if(auto* parent=getParentComponent()) parent->childBoundsChanged(this);
}

void MixCompEditor::drawNeedle(juce::Graphics& g,juce::Rectangle<float> area,float reduction,const juce::String& channel) const {
    const auto centre=juce::Point<float>(area.getCentreX(),239);
    constexpr float radius=131;
    const auto angle=[](float db){return juce::degreesToRadians(-48.0f-84*meterPosition(db));};
    const auto point=[&](float db,float distance) {
        const auto a=angle(db);
        return centre+juce::Point<float>(std::cos(a),std::sin(a))*distance;
    };
    const juce::Graphics::ScopedSaveState scope(g);
    g.reduceClipRegion(area.toNearestInt());
    g.setFont(font(10,true));
    g.setColour(text);
    g.drawText(channel,area.withTrimmedLeft(7).withHeight(14),juce::Justification::centredLeft);
    juce::Path arc;
    arc.addCentredArc(centre.x,centre.y,radius,radius,0,juce::degreesToRadians(-42.0f),juce::degreesToRadians(42.0f),true);
    g.setColour(juce::Colour(0xff53636e));
    g.strokePath(arc,juce::PathStrokeType(1.2f));
    struct Tick {float db; bool labelled;};
    constexpr std::array<Tick,15> ticks{{
        {0,true},{1,false},{2,true},{3,true},{4,false},{5,true},{6.5f,false},{8,false},
        {10,true},{11.5f,false},{13,false},{15,true},{16.5f,false},{18,false},{20,true}
    }};
    g.setFont(font(9));
    for(const auto [tick,major]:ticks) {
        g.setColour(major?juce::Colour(0xff91a1ad):juce::Colour(0xff657580));
        g.drawLine({point(tick,radius),point(tick,radius+(major?7:3))},1);
        if(major) {
            g.setColour(muted);
            g.drawText(juce::String(static_cast<int>(tick)),juce::Rectangle<float>(20,12).withCentre(point(tick,radius+14)),
                       juce::Justification::centred);
        }
    }
    g.reduceClipRegion(area.withBottom(167).toNearestInt());
    g.setColour(accent);
    g.drawLine({centre,point(reduction,radius-7)},1.8f);
}

void MixCompEditor::drawCurve(juce::Graphics& g,const mixcomp::Channel& channel,int lane) const {
    const auto box=curveBounds;
    const auto x=[&](float db){return box.getX()+(db+60)/66*box.getWidth();};
    const auto y=[&](float db){return box.getBottom()-(db+60)/66*box.getHeight();};
    const juce::Graphics::ScopedSaveState scope(g);
    g.reduceClipRegion(box.expanded(1).toNearestInt());
    g.setColour(grid);
    for(float db=-60;db<=0;db+=12) {
        g.drawLine(x(db),box.getY(),x(db),box.getBottom(),.75f);
        g.drawLine(box.getX(),y(db),box.getRight(),y(db),.75f);
    }
    const float dashes[]{2,3};
    g.setColour(juce::Colour(0xff606b71));
    g.drawDashedLine({box.getBottomLeft(),box.getTopRight()},dashes,2,.8f);
    g.setColour(juce::Colour(0xff266470));
    g.drawLine(x(channel.threshold),box.getY(),x(channel.threshold),box.getBottom(),.65f);

    const auto bypassed=bypassButton.getToggleState();
    const auto pointOnCurve=[&](float inputDb) {
        const auto reduction=bypassed?0.0f:static_cast<float>(mixcomp::gainReduction(inputDb,channel));
        return juce::Point<float>{x(inputDb),y(juce::jlimit(-60.0f,6.0f,inputDb-reduction))};
    };
    juce::Path curve;
    curve.startNewSubPath(pointOnCurve(-60));
    for(float db=-59.5f;db<=6;db+=.5f)
        curve.lineTo(pointOnCurve(db));
    g.setColour(accent);
    g.strokePath(curve,juce::PathStrokeType(1.45f));

    // The marker reads the static curve. Attack/release dynamics are shown on the GR needles.
    const auto key=detectorLevels[static_cast<size_t>(lane)];
    if(key<=-60) return;
    const auto marker=pointOnCurve(juce::jlimit(-60.0f,6.0f,key));
    const auto px=marker.x,py=marker.y;
    g.setColour(accent.withAlpha(.19f));
    g.fillEllipse(px-5,py-5,10,10);
    g.setColour(accent);
    g.fillEllipse(px-2.5f,py-2.5f,5,5);
}

void MixCompEditor::paint(juce::Graphics& g) {
    g.fillAll(background);
    g.addTransform(juce::AffineTransform::scale(contentScale));
    g.setColour(accent);
    g.drawEllipse(15,19,11,11,1.3f);
    g.setColour(accent.withAlpha(.57f));
    g.drawEllipse(21.5f,19,11,11,1.3f);
    g.setColour(text);
    g.setFont(font(20,true));
    g.drawText("MixComp",37,12,90,24,juce::Justification::centredLeft);
    g.setColour(display);
    g.fillRoundedRectangle(modeBounds.toFloat(),6);
    if(channelButtons[0].isVisible()) g.fillRoundedRectangle(channelBounds.toFloat(),6);
    g.fillRoundedRectangle(displayBounds,9);
    g.setColour(panel);
    g.fillRoundedRectangle(11,204,panelWidth,85,8);
    g.setColour(juce::Colour(0xff202326));
    g.fillRoundedRectangle(11,297,panelWidth,35,7);
    g.setColour(grid);
    for(int x:{238,461,581}) g.drawVerticalLine(x,59,189);
    g.drawVerticalLine(191,303,326);

    const auto state=comp.readParameters();
    const bool ms=state.mode==mixcomp::Mode::midSide;
    drawNeedle(g,{16,59,222,130},needles[0],ms?"Mid":"L");
    drawNeedle(g,{240,59,220,130},needles[1],ms?"Side":"R");
    g.setFont(font(10,true));
    g.setColour(text);
    g.drawText("Curve",470,59,95,16,juce::Justification::centredLeft);
    g.drawText("IN",gaugeBounds[0].withY(55).withHeight(14),juce::Justification::centred);
    g.drawText("OUT",gaugeBounds[1].withY(55).withHeight(14),juce::Justification::centred);
    g.setFont(font(9));
    g.setColour(muted);
    g.drawText("SC",20,303,20,23,juce::Justification::centredLeft);
    const auto lane=state.mode==mixcomp::Mode::stereo?0:juce::jlimit(0,1,comp.selectedChannel.load());
    drawCurve(g,state.channels[static_cast<size_t>(state.listenBank)],lane);
}
