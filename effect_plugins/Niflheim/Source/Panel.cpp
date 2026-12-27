#include "Panel.h"
#include <NiflArt.h>

namespace nifl
{
using namespace juce;
namespace
{
using Rect=Rectangle<float>;
const Colour ivory{0xffeee6d7}, ice{0xff9bd9f0}, ash{0xffaab4b8}, black{0xff090d11};
constexpr float pi=MathConstants<float>::pi;
const char* sections[]{"GATE","AMP","CAB","EQ"};
constexpr int knobX[]{535,659,783,907,1031,1155,583,717,851,985,1119};
constexpr int pages[]{gateOn,-1,cabOn,eqOn};
const Rect brandArea{12,6,162,60};
const Rect inputArea{182,0,250,73};
const Rect qualityButton{436,13,105,47};

static void label(Graphics& g,String s,float x,float y,float w,float size,Colour colour=ivory,bool roman=true)
{
    g.setFont(Font(FontOptions(roman?"Georgia":"Segoe UI",size,Font::bold)));
    g.setColour(colour);
    g.drawText(s,Rect(x-w*.5f,y-size*.65f,w,size*1.3f),Justification::centred,true);
}
static void circle(Graphics& g,float x,float y,float r,Colour c)
{
    g.setColour(c);
    g.fillEllipse(x-r,y-r,2*r,2*r);
}
static void glow(Graphics& g,float x,float y,float r,Colour c)
{
    g.setGradientFill(ColourGradient(c,x,y,c.withAlpha(0.f),x+r,y,true));
    g.fillEllipse(x-r,y-r,2*r,2*r);
}
static void metal(Graphics& g,float x,float y,float r,Colour top,Colour bottom)
{
    g.setGradientFill(ColourGradient(top,x-r*.36f,y-r,bottom,x+r*.36f,y+r,false));
    g.fillEllipse(x-r,y-r,2*r,2*r);
}
static void plaque(Graphics& g,Rect r)
{
    g.setGradientFill(ColourGradient(Colour(0xff232931),0,r.getY(),black,0,r.getBottom(),false));
    g.fillRoundedRectangle(r,7);
    g.setColour(Colour(0xff80786b));
    g.drawRoundedRectangle(r.reduced(1),6,1.4f);
    g.setColour(Colour(0xff42484c));
    g.drawRoundedRectangle(r.reduced(5),4,1);
}
static void bolt(Graphics& g,float x,float y)
{
    circle(g,x,y,9,black);
    metal(g,x,y,7,Colour(0xffab9c89),Colour(0xff302b28));
    g.setColour(black);
    g.drawLine(x-3,y+3,x+3,y-3,2.6f);
}
static Image knobFace(bool silver)
{
    Image im(Image::ARGB,164,164,true);
    Graphics g(im);
    g.addTransform(AffineTransform::scale(2));
    metal(g,41,41,38,Colour(0xff888276),black);
    circle(g,41,41,36,black);
    for (int i=0;i<36;++i)
    {
        float a=i*pi/18;
        g.setColour(Colour(0xff303035));
        g.drawLine(41+31*std::cos(a),41+31*std::sin(a),41+35*std::cos(a),41+35*std::sin(a),1.8f);
    }
    metal(g,41,41,32,silver?ivory:Colour(0xff5a5852),Colour(0xff17181c));
    Random rng(183);
    for (int y=11;y<=71;++y)
        for (int x=11;x<=71;++x)
        {
            float r=std::hypot(float(x-41),float(y-41));
            if (r>30) continue;
            float a=std::atan2(float(y-41),float(x-41));
            float l=.53f+.21f*std::cos(2*a+2)+.15f*std::cos(6*a-1)
                    +.055f*std::sin(3.6f*r)+.08f*rng.nextFloat()-.003f*(y-41);
            int v=std::clamp(int(silver?65+161*l:8+37*l),8,242);
            g.setColour(Colour::fromRGB(uint8(v+3),uint8(v+1),uint8(silver?v-5:v+3)));
            g.fillRect(x,y,1,1);
        }
    return im;
}
static Image faceplate()
{
    Image im(Image::ARGB,1154,264,true);
    Graphics g(im);
    plaque(g,{0,0,1154,264});
    Random rng(31018);
    for (int i=0;i<54000;++i)
    {
        float x=9+rng.nextFloat()*1130, y=9+rng.nextFloat()*246;
        g.setColour((i%2?ivory:black).withAlpha(.012f+.055f*rng.nextFloat()));
        g.drawLine(x,y,x+4*rng.nextFloat(),y-1.6f*rng.nextFloat(),1);
    }
    for (int x:{22,1132}) for (int y:{22,242}) bolt(g,float(x),float(y));
    g.setColour(Colour(0xff4c4c4d));
    for (float x:{246.f,1014.f}) g.drawVerticalLine(int(x),39,224);
    label(g,"POWER",71,81,96,21);
    label(g,"STOCK",169,81,115,20);
    label(g,"MODIFIED",169,201,123,18);
    label(g,"Melancholy Dolphin",133,239,198,17,ash);
    for (int j=0;j<2;++j)
    {
        float y=87.f+112*j;
        label(g,j?"LOW":"HIGH",1077,y-42,100,21);
        circle(g,1077,y,29,black);
        metal(g,1077,y,26,ivory,Colour(0xff706154));
        circle(g,1077,y,22,black);
        metal(g,1077,y,19,Colour(0xff84715d),ivory);
        circle(g,1077,y,16,Colour(0xff050608));
    }
    return im;
}

class Panel final : public Component, private Timer
{
    Bindings b;
    Image scene=ImageCache::getFromMemory(NiflArt::Niflheimconceptv2_png,NiflArt::Niflheimconceptv2_pngSize);
    Image brand=ImageCache::getFromMemory(NiflArt::MelancholyDolphin_png,NiflArt::MelancholyDolphin_pngSize)
                    .rescaled(324,120,Graphics::highResamplingQuality);
    Image plate=faceplate(),silver=knobFace(true),ebony=knobFace(false);
    int page=1,hover=-1,drag=-1;
    float origin=0,activity=0,sustain=0,time=0;
    bool failed=false;
    Settings last{};
    int lastPreset=-1;
    bool lastMotion=false;
    String filename;
    std::unique_ptr<FileChooser> chooser;

    float normal(int id) const { return b.params[id]->getValue(); }
    float value(int id) const { return b.params[id]->convertFrom0to1(normal(id)); }
    bool on(int id) const { return normal(id)>.5f; }
    void write(int id,float v)
    {
        auto* p=b.params[id];
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
        repaint();
    }
    void select(int index)
    {
        b.preset=(index+int(std::size(presets)))%int(std::size(presets));
        const auto& p=presets[b.preset.load()];
        for (int i=0;i<11;++i) write(presence+i,p.knobs[i]);
        write(mode,float(p.modified));
        write(cabinet,float(p.cab));
    }
    void showPresets()
    {
        PopupMenu menu;
        int i=0;
        for (const auto& p:presets)
        {
            menu.addItem(i+1,p.name,true,i==b.preset);
            ++i;
        }
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
            localAreaToGlobal(Rectangle<int>(625,12,336,48))),[self=SafePointer<Panel>(this)](int item)
            { if (item && self) self->select(item-1); });
    }
    void loadFile()
    {
        chooser=std::make_unique<FileChooser>("Load a cabinet impulse response",File{},"*.wav");
        chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
            [self=SafePointer<Panel>(this)](const FileChooser& fc)
            {
                if (!self || !fc.getResult().existsAsFile()) return;
                self->failed=!self->b.importIR(fc.getResult());
                if (!self->failed)
                {
                    self->filename=self->b.irName();
                    self->write(cabinet,3);
                }
                self->repaint();
            });
    }
    void timerCallback() override
    {
        const bool motion=b.animation.load();
        const float target=std::min(1.f,b.peak.exchange(0)*6);
        activity=motion && on(power)?std::max(target,.85f*activity):0;
        sustain+=.08f*(activity-sustain);
        if (motion) time+=1.f/24;
        bool changed=motion || lastMotion!=motion || lastPreset!=b.preset;
        lastMotion=motion;
        lastPreset=b.preset;
        for (int i=0;i<count;++i)
        {
            float v=normal(i);
            changed|=v!=last[i];
            last[i]=v;
        }
        if (page==2)
        {
            auto name=b.irName();
            changed|=name!=filename;
            filename=name;
        }
        if (changed) repaint();
    }

    void atmosphere(Graphics& g)
    {
        const bool live=on(power),winter=live && on(mode),moving=b.animation;
        const float t=moving?time:0;
        const float fog=winter?normal(hollow):live?.1f:.55f;
        for (int j=0;j<4;++j)
        {
            float x=(j%2?1510.f:70.f)+55*std::sin(.18f*t+j);
            glow(g,x,300.f+j*110,210,ice.withAlpha(.035f+.16f*fog));
        }
        if (live)
            for (float x:{304.f,382.f,1204.f,1282.f})
            {
                float amount=moving?activity:0;
                glow(g,x,397,89,Colour(0xffef6730).withAlpha(.12f+.27f*amount));
                for (int j=-1;j<=1;++j)
                    glow(g,x+j*4,397,13,Colour(0xffff893a).withAlpha(.16f+.32f*amount));
            }
        if (winter)
        {
            Random random(7825);
            float frostLevel=normal(frost),sharp=normal(razor);
            for (int j=0;j<460;++j)
            {
                float x=191+random.nextFloat()*(119+452*frostLevel);
                if (j%2) x=1574-x;
                float y=224+3*random.nextFloat();
                float length=(3+random.nextFloat()*random.nextFloat()*32*sharp)*(.3f+.7f*frostLevel);
                g.setColour(ice.withAlpha(.08f+random.nextFloat()*.39f));
                g.drawLine(x,y,x+1,y+length,.8f+random.nextFloat()*2.8f);
            }
            for (float x:{181.f,1396.f})
            {
                glow(g,x,772,96,ice.withAlpha(.16f+.13f*frostLevel));
                g.setColour(ice.withAlpha(.72f));
                g.drawLine(x,756,x,789,2);
                g.drawLine(x,764,x+9,772,2);
                g.drawLine(x,775,x-9,767,2);
            }
        }
        Random random(625);
        float wind=winter?normal(storm)*(.36f+(moving?sustain:0.f)):0;
        int flakes=live&&!winter?14:64+int(186*wind);
        for (int i=0;i<flakes;++i)
        {
            float speed=35+random.nextFloat()*85;
            float x=std::fmod(random.nextFloat()*width+t*speed*(.24f+wind),float(width));
            float y=std::fmod(random.nextFloat()*height+t*speed,float(height));
            if (x>196 && x<1378 && y>265 && y<795) continue;
            g.setColour(ivory.withAlpha(.20f+random.nextFloat()*.51f));
            g.drawLine(x,y,x+wind*4,y+1+wind*3,1+random.nextFloat()*1.7f);
        }
    }

    String reading(int id) const
    {
        const auto& d=defs[id];
        float v=value(id);
        return (d.min<0 && v>.04f?String("+"):String())+String(v,d.step>=1?0:d.step<.1f?2:1)
              +(String(d.unit).isEmpty()?"":" ")+d.unit;
    }
    void dial(Graphics& g,int id,float x,float y)
    {
        const bool small=id>=frost && id<=storm;
        const bool dim=small && !on(mode);
        const bool active=id==hover || id==drag;
        const float radius=small?33.f:38.f;
        const float a=(normal(id)-.5f)*1.5f*pi;
        const auto tint=active?ice:dim?Colour(0xff81858a):ivory;
        const bool inDrawer=id>=threshold;
        String title=String(defs[id].name).toUpperCase();
        if (id==threshold || id==releaseMs) title=title.fromFirstOccurrenceOf(" ",false,false);
        label(g,active && (!inDrawer || id==mic)?reading(id):title,x,y-radius-25,
            inDrawer?186.f:121.f,21,tint);
        glow(g,x+2,y+10,radius+21,Colours::black);
        if (active) glow(g,x,y,radius+23,ice.withAlpha(.45f));
        for (int j=0;j<=10;++j)
        {
            float angle=(j-5)*.15f*pi,dx=std::sin(angle),dy=-std::cos(angle);
            float l=radius+4, h=l+(j%5?6:10);
            g.setColour(tint);
            g.drawLine(x+l*dx,y+l*dy,x+h*dx,y+h*dy,j%5?1.6f:2.7f);
        }
        float r=radius*41/38;
        g.setOpacity(1.f);
        g.drawImage(small?ebony:silver,Rect(x-r,y-r,r*2,r*2));
        float dx=std::sin(a),dy=-std::cos(a);
        g.setColour(small?tint:black);
        g.drawLine(x+dx*8,y+dy*8,x+dx*(radius-3),y+dy*(radius-3),4);
        circle(g,x+dx*(radius-1),y+dy*(radius-1),2.5f,dim?ash:ice);
        if (dim) circle(g,x,y,radius,black.withAlpha(.4f));
    }
    void hardware(Graphics& g)
    {
        g.setOpacity(1.f);
        g.drawImageAt(plate,210,507);
        if (on(mode) && on(power))
        {
            Random rand(567);
            for (int i=0;i<int(36*normal(grit));++i)
            {
                float x=470+rand.nextFloat()*730,y=648+rand.nextFloat()*3;
                g.setColour(Colour(0x585d5049));
                g.drawLine(x,y,x+6,y-5);
                g.drawLine(x+6,y-5,x+14,y-3);
            }
        }
        for (int i=0;i<11;++i) dial(g,presence+i,float(knobX[i]),i<6?597.f:713.f);
        const bool powered=on(power),mod=on(mode);
        plaque(g,{248,614,64,92});
        auto red=powered?Colour(0xffee3722):Colour(0xff632522);
        if (powered) glow(g,280,660,73,red.withAlpha(.31f));
        g.setGradientFill(ColourGradient(red,0,powered?633.f:690.f,Colour(0xff3d0c0a),0,powered?696.f:626.f,false));
        g.fillRoundedRectangle(259,625,42,70,4);
        label(g,"I",280,644,32,22,powered?ivory:ash,false);
        label(g,"O",280,676,32,21,powered?ash:ivory,false);
        metal(g,379,648,29,ivory,black);
        circle(g,379,648,24,black);
        metal(g,379,648,20,Colour(0xff857467),ivory);
        circle(g,379,648,15,black);
        float end=mod?684.f:612.f;
        g.setGradientFill(ColourGradient(Colour(0xff514c47),369,648,ivory,386,648,false));
        g.drawLine(379,648,379,end,17);
        metal(g,379,end,11,ivory,Colour(0xff413b39));
        circle(g,437,648,14,black);
        auto light=mod?ice:Colour(0xfff58c55);
        if (powered) glow(g,437,648,34,light.withAlpha(.58f));
        metal(g,437,648,9,powered?light:ash,black);
        float jackY=on(sensitivity)?706.f:594.f;
        g.setColour(ice);
        g.drawEllipse(1256,jackY-31,62,62,2.5f);
        circle(g,1242,jackY,4,ice);
    }
    void trim(Graphics& g,int id,float x)
    {
        const bool input=id==inputTrim;
        const float start=x+(input?77:105), length=input?79.f:127.f;
        label(g,input?"INPUT":"OUTPUT",x+(input?34:48),37,input?68.f:96.f,19);
        label(g,reading(id),x+(input?205:286),37,input?89.f:104.f,19,hover==id?ice:ivory,false);
        float v=start+length*normal(id);
        g.setColour(Colour(0xff4a545b));
        g.fillRect(start,35.f,length,4.f);
        g.setColour(ice);
        g.fillRect(start,36.f,v-start,2.f);
        metal(g,v,37,8,ivory,Colour(0xff657a84));
    }
    void chrome(Graphics& g)
    {
        g.setGradientFill(ColourGradient(Colour(0xff151c22),0,0,Colour(0xf906090c),0,73,false));
        g.fillRect(0,0,width,73);
        g.setColour(Colour(0xff847d70));
        g.drawHorizontalLine(72,0,width);
        g.drawImage(brand,brandArea);
        trim(g,inputTrim,inputArea.getX());
        trim(g,outputTrim,1229);
        plaque(g,qualityButton);
        label(g,"OS",qualityButton.getX()+30,36,40,17,ash,false);
        label(g,on(oversampling)?"4"+String::charToString(0xd7):String("OFF"),
              qualityButton.getX()+73,36,50,20,on(oversampling)?ice:ivory,false);
        label(g,b.animation?"MOTION  ON":"MOTION  OFF",1110,36,169,18,b.animation?ice:ash,false);
        int index=b.preset;
        label(g,String(index+1).paddedLeft('0',2)+"   /   "+presets[index].name,793,36,368,26);
        for (float sign:{-1.f,1.f})
        {
            float x=793+sign*219;
            g.setColour(ivory);
            g.drawLine(x,27,x+sign*9,36,2.6f);
            g.drawLine(x,45,x+sign*9,36,2.6f);
        }
        plaque(g,{428,895,730,78});
        for (int j=0;j<4;++j)
        {
            float x=535.f+172*j;
            if (j==page)
            {
                g.setColour(ice.withAlpha(.11f));
                g.fillRect(x-83,902.f,166.f,64.f);
                g.setColour(ice);
                g.fillRect(x-51,963.f,102.f,2.f);
            }
            if (j) { g.setColour(Colour(0xff42474c)); g.drawVerticalLine(int(x)-86,917,951); }
            label(g,sections[j],x,934,118,24,j==page?ice:ivory);
            circle(g,x-60,934,4,on(j==1?power:pages[j])?ice:Colour(0xff41484c));
        }
    }
    void drawer(Graphics& g)
    {
        plaque(g,{221,277,1144,218});
        const int id=pages[page];
        label(g,sections[page],357,353,212,34);
        plaque(g,{279,390,156,52});
        label(g,on(id)?"ENABLED":"OFF",357,416,145,20,on(id)?ice:ash,false);
        if (page==0)
        {
            dial(g,threshold,692,397);
            dial(g,releaseMs,969,397);
            label(g,reading(threshold),692,466,200,18,ice,false);
            label(g,reading(releaseMs),969,466,200,18,ice,false);
        }
        if (page==3)
            for (int j=0;j<3;++j)
            {
                float x=624.f+267*j;
                dial(g,eqLow+j,x,397);
                label(g,reading(eqLow+j),x,466,190,18,ice,false);
            }
        if (page==2)
        {
            for (int j=0;j<4;++j)
            {
                float x=576.f+165*j;
                plaque(g,{x-80,314,160,51});
                label(g,defs[cabinet].choices[j],x,339,149,20,int(value(cabinet))==j?ice:ash);
            }
            plaque(g,{496,396,160,51});
            label(g,"LOAD WAV",576,421,148,18,ivory,false);
            label(g,failed?"Use a mono or stereo WAV up to 4 MB":filename.isEmpty()?"No IR loaded  /  Frost 1960":filename,
                882,421,420,19,failed?Colour(0xffebad8c):ash,false);
            if (value(cabinet)<3)
            {
                dial(g,mic,1235,397);
                label(g,"57    /    RIBBON",1235,466,185,16,ash,false);
            }
            else label(g,"IR",1235,384,160,34,ice);
        }
    }

    int hit(Point<float> p) const
    {
        if (inputArea.contains(p)) return inputTrim;
        if (p.y<73 && p.x>1210) return outputTrim;
        auto within=[&](float x,float y){return std::abs(p.x-x)<58 && p.y>y-72 && p.y<y+43;};
        for (int j=0;j<11;++j)
            if (within(float(knobX[j]),j<6?597.f:713.f)) return presence+j;
        if (page==0)
        {
            if (within(692,397)) return threshold;
            if (within(969,397)) return releaseMs;
        }
        if (page==2 && value(cabinet)<3 && within(1235,397)) return mic;
        if (page==3)
            for (int j=0;j<3;++j)
                if (within(624.f+267*j,397)) return eqLow+j;
        return -1;
    }
    void mouseMove(const MouseEvent& e) override
    {
        int id=qualityButton.contains(e.position)?oversampling:hit(e.position);
        if (id==hover) return;
        hover=id;
        setMouseCursor(id==oversampling?MouseCursor::PointingHandCursor:
                       id<0?MouseCursor::NormalCursor:MouseCursor::DraggingHandCursor);
        repaint();
    }
    void mouseExit(const MouseEvent&) override { hover=-1; repaint(); }
    void mouseDown(const MouseEvent& e) override
    {
        float x=e.position.x,y=e.position.y;
        auto inside=[=](float left,float top,float w,float h){return Rect(left,top,w,h).contains(x,y);};
        int id=hit(e.position);
        if (id>=0)
        {
            if (e.getNumberOfClicks()>1) return write(id,defs[id].initial);
            drag=id;
            origin=normal(id);
            b.params[id]->beginChangeGesture();
            repaint();
            return;
        }
        if (qualityButton.contains(e.position)) write(oversampling,!on(oversampling));
        else if (inside(242,561,77,163)) write(power,!on(power));
        else if (inside(323,564,132,166)) write(mode,!on(mode));
        else if (inside(1231,531,111,220)) write(sensitivity,y>=650);
        else if (inside(1027,0,164,73)) b.animation=!b.animation.load();
        else if (inside(536,0,74,73)) select(b.preset-1);
        else if (inside(977,0,74,73)) select(b.preset+1);
        else if (inside(610,0,367,73)) showPresets();
        else if (inside(449,895,688,78))
        {
            page=int((x-449)/172);
            failed=false;
            if (page==2) filename=b.irName();
        }
        else if (page!=1 && inside(276,384,162,64)) write(pages[page],!on(pages[page]));
        else if (page==2 && inside(496,314,660,51)) write(cabinet,float(int((x-496)/165)));
        else if (page==2 && inside(496,396,160,51)) loadFile();
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (drag<0) return;
        auto d=e.position-e.mouseDownPosition;
        float change=(d.x-d.y)/(e.mods.isShiftDown()?1600.f:240.f);
        b.params[drag]->setValueNotifyingHost(std::clamp(origin+change,0.f,1.f));
        repaint();
    }
    void mouseUp(const MouseEvent&) override
    {
        if (drag>=0) b.params[drag]->endChangeGesture();
        drag=-1;
        repaint();
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel) override
    {
        int id=hit(e.position);
        if (id<0 || drag>=0) return;
        float v=normal(id)+wheel.deltaY*(e.mods.isShiftDown()?.02f:.2f);
        write(id,b.params[id]->convertFrom0to1(std::clamp(v,0.f,1.f)));
    }
public:
    explicit Panel(Bindings bindings) : b(std::move(bindings))
    {
        setOpaque(true);
        setSize(width,height);
        startTimerHz(24);
    }
    ~Panel() override
    {
        stopTimer();
        if (drag>=0) b.params[drag]->endChangeGesture();
    }
    void paint(Graphics& g) override
    {
        g.drawImageAt(scene,0,0);
        if (!on(power)) g.fillAll(black.withAlpha(.31f));
        atmosphere(g);
        hardware(g);
        chrome(g);
        if (page!=1) drawer(g);
    }
};
}
std::unique_ptr<Component> makePanel(Bindings b) { return std::make_unique<Panel>(std::move(b)); }
}
