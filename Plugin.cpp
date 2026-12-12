#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Midi.hpp"
#include <mutex>
using namespace juce;
namespace {
const Colour bg(0xff141820), panel(0xff202733), ink(0xffeff2f8), muted(0xffa4afc2), accent(0xff91ecc0);
const char* schema=R"({"type":"OBJECT","properties":{"bpm":{"type":"INTEGER"},"bars":{"type":"INTEGER"},"notes":{"type":"ARRAY","items":{"type":"OBJECT","properties":{"pitch":{"type":"INTEGER"},"start":{"type":"NUMBER"},"duration":{"type":"NUMBER"},"velocity":{"type":"INTEGER"}},"required":["pitch","start","duration","velocity"]}}},"required":["bpm","bars","notes"]})";
var parse(const String& s){var v; auto r=JSON::parse(s,v);if(r.failed())throw std::runtime_error("Invalid JSON response");return v;}
var prop(const var& v,const char* name){return v.getProperty(Identifier(name),var());}
double num(const var& v,const char* name){auto p=prop(v,name);if(!(p.isInt()||p.isInt64()||p.isDouble()))throw std::runtime_error("Missing or invalid numeric note field");double d=double(p);if(!std::isfinite(d))throw std::runtime_error("Non-finite number");return d;}
int integer(const var& v,const char* name){auto d=num(v,name);if(d!=std::floor(d)||d<-1000000||d>1000000)throw std::runtime_error("Invalid integer field");return int(d);}
pm::Melody decode(const String& text){auto v=parse(text);pm::Melody m;m.bpm=integer(v,"bpm");m.bars=integer(v,"bars");auto notes=prop(v,"notes");auto* a=notes.getArray();if(a==nullptr||a->size()>1024)throw std::runtime_error("Invalid notes array");for(auto& n:*a)m.notes.push_back({integer(n,"pitch"),num(n,"start"),num(n,"duration"),integer(n,"velocity")});pm::validate(m);return m;}
pm::Melody generate(const String& key,const String& model,const String& prompt){
    if(!model.startsWith("gemini-")||model.containsAnyOf("/?:#& \r\n"))throw std::runtime_error("Invalid Gemini model ID");
    auto payload=parse(R"({"contents":[{"role":"user","parts":[{"text":""}]}],"generationConfig":{"responseMimeType":"application/json","maxOutputTokens":8192}})");
    auto content=prop(payload,"contents")[0]; auto part=prop(content,"parts")[0];
    part.getDynamicObject()->setProperty("text", "You are a skilled MIDI composer. Return original musical notes only, as JSON. Use 4/4 time; start and duration are in quarter-note beats, start is zero-based. Pitch is MIDI 0-127; velocity 1-127. BPM 30-300. Use 1-32 bars, default 4 bars and 120 BPM. Keep every note inside the clip. Respect requested scale, tempo, style and length. Use musical motifs, phrasing, rhythmic variety and sensible pitch range. Polyphony only if requested. Prefer under 180 notes. User request:\n"+prompt);
    prop(payload,"generationConfig").getDynamicObject()->setProperty("responseSchema",parse(schema));
    auto url=URL("https://generativelanguage.googleapis.com/v1beta/models/"+model+":generateContent").withPOSTData(JSON::toString(payload,true));
    int code=0;auto options=URL::InputStreamOptions(URL::ParameterHandling::inPostData).withHttpRequestCmd("POST").withExtraHeaders("Content-Type: application/json\r\nx-goog-api-key: "+key+"\r\n").withConnectionTimeoutMs(45000).withNumRedirectsToFollow(0).withStatusCode(&code);
    auto stream=url.createInputStream(options);if(!stream)throw std::runtime_error(("Connection failed (HTTP "+String(code)+")").toStdString());
    MemoryBlock data;stream->readIntoMemoryBlock(data,1024*1024);auto response=String::fromUTF8(static_cast<const char*>(data.getData()),int(data.getSize()));
    if(code<200||code>=300){String hint=code==400?"Check request/model":code==401||code==403?"Check API key and permissions":code==404?"Choose an available Gemini model":code==429?"Quota or rate limit exceeded":"Gemini service error";throw std::runtime_error(("HTTP "+String(code)+": "+hint).toStdString());}
    auto root=parse(response);auto candidates=prop(root,"candidates");if(!candidates.isArray()||candidates.size()==0)throw std::runtime_error("Gemini returned no candidates");auto candidate=candidates[0];auto reason=prop(candidate,"finishReason").toString();if(reason.isNotEmpty()&&reason!="STOP")throw std::runtime_error(("Gemini stopped: "+reason).toStdString());
    auto parts=prop(prop(candidate,"content"),"parts");String text;if(auto* a=parts.getArray())for(auto& p:*a)if(!bool(prop(p,"thought")))text+=prop(p,"text").toString();if(text.isEmpty())throw std::runtime_error("Gemini returned no note data");return decode(text);
}
File writeMidi(const pm::Melody& m){auto data=pm::encode(m);auto dir=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Prompt MIDI").getChildFile("Clips");if(dir.createDirectory().failed())throw std::runtime_error("Cannot create MIDI directory");auto f=dir.getChildFile("PromptMIDI-"+Uuid().toString()+".mid");if(!f.replaceWithData(data.data(),data.size()))throw std::runtime_error("Cannot write MIDI file");return f;}
struct Snapshot { bool busy=false; String status="Enter your Gemini API key and prompt."; pm::Melody melody; File file; int revision=0; };
class Processor final:public AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){}
    ~Processor() override { pool.removeAllJobs(true,-1); }
    String key=SystemStats::getEnvironmentVariable("GEMINI_API_KEY",String()), model="gemini-3.5-flash-lite", prompt="Dark melodic techno lead in A minor, 4 bars, 128 BPM, syncopated and hypnotic";
    String getKey(){std::lock_guard<std::mutex> g(configLock);return key;} String getModel(){std::lock_guard<std::mutex> g(configLock);return model;} String getPrompt(){std::lock_guard<std::mutex> g(configLock);return prompt;}
    void setKey(String s){std::lock_guard<std::mutex> g(configLock);key=std::move(s);} void setModel(String s){std::lock_guard<std::mutex> g(configLock);model=std::move(s);} void setPrompt(String s){std::lock_guard<std::mutex> g(configLock);prompt=std::move(s);}
    Snapshot snapshot(){std::lock_guard<std::mutex> g(lock);return state;}
    void request(bool demo){auto k=getKey().trim(),m=getModel().trim(),p=getPrompt().trim();{std::lock_guard<std::mutex> g(lock);if(state.busy)return;if(!demo&&(k.isEmpty()||p.isEmpty()||k.containsAnyOf("\r\n"))){state.status="Enter a valid API key and prompt.";++state.revision;return;}state.busy=true;state.status=demo?"Creating demo MIDI...":"Generating with Gemini...";++state.revision;}
        pool.addJob([this,k,m,p,demo]{try{auto melody=demo?pm::demo():generate(k,m,p);auto f=writeMidi(melody);std::lock_guard<std::mutex> g(lock);state.melody=std::move(melody);state.file=f;state.status=String(int(state.melody.notes.size()))+" notes  /  "+String(state.melody.bars)+" bars  /  "+String(state.melody.bpm)+" BPM";state.busy=false;++state.revision;}catch(const std::exception& e){std::lock_guard<std::mutex> g(lock);state.status="Error: "+String(e.what());state.busy=false;++state.revision;} });
    }
    const String getName() const override{return "Prompt MIDI";} void prepareToPlay(double,int)override{} void releaseResources()override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{return l.getMainOutputChannelSet()==AudioChannelSet::mono()||l.getMainOutputChannelSet()==AudioChannelSet::stereo();}
    void processBlock(AudioBuffer<float>& b,MidiBuffer& midi)override{b.clear();midi.clear();}
    bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 0;}
    bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
    // Never store the secret in a DAW session or preset.
    void getStateInformation(MemoryBlock& dest)override{XmlElement x("PromptMIDI");std::lock_guard<std::mutex> g(configLock);x.setAttribute("model",model);x.setAttribute("prompt",prompt);copyXmlToBinary(x,dest);}
    void setStateInformation(const void* data,int size)override{if(auto x=getXmlFromBinary(data,size))if(x->hasTagName("PromptMIDI")){std::lock_guard<std::mutex> g(configLock);model=x->getStringAttribute("model",model);prompt=x->getStringAttribute("prompt",prompt);}}
private:std::mutex lock,configLock;Snapshot state;ThreadPool pool{1};
};
class ClipView final:public Component {
public:Snapshot clip;std::function<void()> dragFailed;
    void paint(Graphics& g)override{auto r=getLocalBounds().toFloat();g.setColour(panel);g.fillRoundedRectangle(r,9);auto grid=r.reduced(14,32);grid.removeFromBottom(12);g.setColour(muted);g.setFont(13);g.drawText(clip.file.existsAsFile()?"DRAG MIDI INTO YOUR DAW":"MIDI PREVIEW",getLocalBounds().removeFromTop(30),Justification::centred);
        if(clip.melody.notes.empty()){g.drawText("Your notes will appear here",grid,Justification::centred);return;}int lo=127,hi=0;for(auto n:clip.melody.notes){lo=std::min(lo,n.pitch);hi=std::max(hi,n.pitch);}lo=std::max(0,lo-2);hi=std::min(127,std::max(lo+11,hi+2));float h=grid.getHeight()/float(hi-lo+1);float beats=float(clip.melody.bars*4);for(int b=0;b<=clip.melody.bars*4;++b){g.setColour(Colours::white.withAlpha(b%4==0?0.18f:0.05f));float x=grid.getX()+grid.getWidth()*b/beats;g.drawVerticalLine(int(x),grid.getY(),grid.getBottom());}for(auto n:clip.melody.notes){float x=grid.getX()+grid.getWidth()*float(n.start)/beats;float y=grid.getY()+h*(hi-n.pitch);g.setColour(accent.withAlpha(0.55f+0.45f*n.velocity/127.0f));g.fillRoundedRectangle(x,y+1,std::max(2.0f,grid.getWidth()*float(n.duration)/beats-1),std::max(2.0f,h-2),2);}}
    void mouseDown(const MouseEvent&)override{dragged=false;}void mouseDrag(const MouseEvent& e)override{if(dragged||e.getDistanceFromDragStart()<5||!clip.file.existsAsFile())return;dragged=true;StringArray files;files.add(clip.file.getFullPathName());if(!DragAndDropContainer::performExternalDragDropOfFiles(files,false,this)&&dragFailed)dragFailed();}
private:bool dragged=false;
};
class Editor final:public AudioProcessorEditor,private Timer {
public:explicit Editor(Processor& p):AudioProcessorEditor(p),proc(p){setSize(620,520);setResizable(false,false);
        setup(key,"Gemini API key",p.getKey());key.setPasswordCharacter(0x2022);setup(model,"Model ID",p.getModel());setup(prompt,"Describe your melody...",p.getPrompt());prompt.setMultiLine(true);prompt.setReturnKeyStartsNewLine(true);prompt.setScrollbarsShown(true);
        for(auto* b:{&gen,&demo,&save,&folder}){addAndMakeVisible(*b);b->setColour(TextButton::buttonColourId,panel);b->setColour(TextButton::textColourOffId,ink);}gen.setColour(TextButton::buttonColourId,accent);gen.setColour(TextButton::textColourOffId,bg);
        addAndMakeVisible(view);addAndMakeVisible(status);status.setColour(Label::textColourId,muted);status.setFont(Font(13.0f));status.setJustificationType(Justification::centredLeft);status.setMinimumHorizontalScale(0.65f);
        key.onTextChange=[this]{proc.setKey(key.getText());};model.onTextChange=[this]{proc.setModel(model.getText());};prompt.onTextChange=[this]{proc.setPrompt(prompt.getText());};gen.onClick=[this]{proc.request(false);refresh();};demo.onClick=[this]{proc.request(true);refresh();};folder.onClick=[this]{auto f=view.clip.file;if(f.existsAsFile())f.revealToUser();};save.onClick=[this]{auto f=view.clip.file;if(!f.existsAsFile())return;chooser=std::make_unique<FileChooser>("Save MIDI",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("melody.mid"),"*.mid");Component::SafePointer<Editor> safe(this);chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[safe,f](const FileChooser& fc){if(safe==nullptr)return;auto target=fc.getResult();if(target==File())return;if(!target.hasFileExtension("mid"))target=target.withFileExtension("mid");if(target==f||f.copyFileTo(target))safe->status.setText("Saved: "+target.getFileName(),dontSendNotification);else safe->status.setText("Could not save MIDI.",dontSendNotification);});};view.dragFailed=[this]{status.setText("Drag unavailable. Use Save MIDI or Show file.",dontSendNotification);};refresh();startTimerHz(8);}
    void paint(Graphics& g)override{g.fillAll(bg);g.setColour(ink);g.setFont(Font(28.0f,Font::bold));g.drawText("PROMPT / MIDI",22,15,400,40,Justification::centredLeft);g.setColour(accent);g.setFont(12);g.drawText("GEMINI  /  VST3",420,20,178,30,Justification::centredRight);g.setColour(muted);g.drawText("API KEY  (session only)",22,63,350,18,Justification::centredLeft);g.drawText("MODEL",370,63,228,18,Justification::centredLeft);g.drawText("PROMPT",22,130,576,18,Justification::centredLeft);}
    void resized()override{key.setBounds(22,84,334,34);model.setBounds(370,84,228,34);prompt.setBounds(22,151,576,87);gen.setBounds(22,250,366,40);demo.setBounds(400,250,198,40);view.setBounds(22,303,576,146);save.setBounds(22,460,130,32);folder.setBounds(162,460,130,32);status.setBounds(22,493,576,22);}
private:
    void setup(TextEditor& e,const String& placeholder,const String& value){addAndMakeVisible(e);e.setColour(TextEditor::backgroundColourId,panel);e.setColour(TextEditor::textColourId,ink);e.setColour(TextEditor::outlineColourId,Colour(0xff343e50));e.setColour(TextEditor::focusedOutlineColourId,accent);e.setFont(Font(15.0f));e.setTextToShowWhenEmpty(placeholder,muted);e.setText(value,false);}
    void timerCallback()override{refresh();}void refresh(){auto s=proc.snapshot();if(s.revision==last)return;last=s.revision;view.clip=s;view.setMouseCursor(s.file.existsAsFile()?MouseCursor::DraggingHandCursor:MouseCursor::NormalCursor);view.repaint();gen.setEnabled(!s.busy);demo.setEnabled(!s.busy);gen.setButtonText(s.busy?"Generating...":"Generate MIDI");save.setEnabled(s.file.existsAsFile());folder.setEnabled(s.file.existsAsFile());status.setText(s.status,dontSendNotification);}
    Processor& proc;TextEditor key,model,prompt;TextButton gen{"Generate MIDI"},demo{"Offline demo"},save{"Save MIDI"},folder{"Show file"};ClipView view;Label status;int last=-1;std::unique_ptr<FileChooser> chooser;
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
