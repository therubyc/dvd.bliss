#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>

namespace bliss::gear
{
using namespace juce;
inline const Colour red {0xffff655b};

inline void line(Graphics& g, Point<float> a, Point<float> b)
{
    int x=roundToInt(a.x), y=roundToInt(a.y);
    const int ex=roundToInt(b.x), ey=roundToInt(b.y), dx=std::abs(ex-x), dy=-std::abs(ey-y);
    const int sx=x<ex?1:-1, sy=y<ey?1:-1;
    int error=dx+dy;
    for (;;)
    {
        g.fillRect(x,y,1,1);
        if (x==ex && y==ey) break;
        const int e=2*error;
        if (e>=dy) { error+=dy; x+=sx; }
        if (e<=dx) { error+=dx; y+=sy; }
    }
}

template<class Curve>
void graph(Graphics& g, Rectangle<float> r, Curve sample)
{
    Point<float> previous;
    const int width=std::max(2,roundToInt(r.getWidth()));
    for (int i=0;i<width;++i)
    {
        const Point<float> p {r.getX()+i,r.getBottom()-r.getHeight()*std::clamp(sample(i/float(width-1)),0.f,1.f)};
        if (i) line(g,previous,p);
        previous=p;
    }
}

inline float filter(float x,float cut,float res,int type)
{
    const float z=(x-cut)*9.f, peak=std::exp(-1.9f*z*z);
    const float lp=1.f/(1.f+std::exp(z*(type==2?2.45f:1.35f)));
    if (type==3) return .10f+(.53f+.30f*res)*peak;
    if (type==4) return .13f+.49f*(1.f-lp)+.25f*res*peak;
    if (type==5) return .64f-(.27f+.30f*res)*peak;
    if (type>=7 && type<=9) return .48f+(.10f+.26f*res)*std::sin((x-cut)*(type==9?21.f:54.f));
    if (type==10) return .14f+.40f*peak+(.22f+.25f*res)*std::exp(-(z-1.6f)*(z-1.6f));
    return .13f+.48f*lp+(.08f+.32f*res)*peak;
}

inline void glyph(Graphics& g, Rectangle<float> r, const String& id, float k)
{
    const auto oneOf=[&](std::initializer_list<const char*> names)
    {
        return std::any_of(names.begin(),names.end(),[&](const char* n){return id==n;});
    };
    if (oneOf({"balance","sampleLevel","sparkleMix","sparkleTime","depth","feedback","driftFeedback","follow","readLevel","bpm"}))
    {
        const bool mix=id=="balance" || id=="sampleLevel";
        const int n=mix?2:5;
        for (int i=0;i<n;++i)
        {
            const float a=mix?(i==0?1.f-k:k):std::pow(.18f+.71f*k,float(i));
            const float height=r.getHeight()*(.09f+.89f*a);
            const float width=id=="sparkleTime"?1.f+k*2.7f:1.5f;
            const float x=r.getX()+r.getWidth()*(i+.5f)/n;
            g.fillRect(Rectangle<float>(x-width*.5f,r.getBottom()-height,width,height).getSmallestIntegerContainer());
        }
        return;
    }
    graph(g,r,[&](float x)
    {
        if (oneOf({"cutoff","end","res","filterMix","envAmount","keyTrack","filterLfo","driftPitch","driftMix"}))
            return filter(x,id=="res"?.49f:.16f+.64f*k,k,id=="driftPitch"?7:2);
        if (id=="pulse" || id=="pwm") return std::fmod(x*1.9f+.10f,1.f)<.15f+.69f*k?.84f:.16f;
        if (id.endsWithIgnoreCase("attack")) return .08f+.83f*std::min(1.f,x/(.09f+.75f*k));
        if (id.endsWithIgnoreCase("release") || id.endsWithIgnoreCase("decay"))
            return .09f+.83f*std::exp(-x*3.1f/(.14f+.77f*k));
        if (id.endsWithIgnoreCase("sustain")) return x<.19f?.16f+3.8f*x:.13f+.75f*k;
        if (id=="gateMs" || id=="arpGate") return x<.10f+.78f*k?.82f:.13f;
        if (id.startsWith("mod") && id.endsWith("Depth")) return .5f+(k-.5f)*x;
        const float wave=std::sin(6.2831853f*x*(1.15f+k*2.7f));
        if (oneOf({"drift","motion","lfoRate","modLfo1","modLfo2","driftRate","drawRate","tune","detune"})) return .5f+.42f*wave;
        if (id=="drive") return .5f+.42f*std::tanh(wave*(.62f+5*k));
        if (oneOf({"noiseMix","ringMix","texture"}))
            return .5f+.26f*wave+k*.21f*std::sin(6.2831853f*x*(id=="noiseMix"?17.f:5.f));
        if (id=="drawSlew") return .12f+.76f*(1.f-std::exp(-x*(1.8f+11.f*(1.f-k))));
        return .14f+.70f*std::pow(x,.35f+k*3.25f);
    });
}

inline Image bayerTile()
{
    Image tile(Image::ARGB,8,8,true);
    constexpr std::array<int,16> bayer {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    for (int y=0;y<8;++y)
        for (int x=0;x<8;++x)
            tile.setPixelAt(x,y,Colour(bayer[(y%4)*4+x%4] < (y%4==0?6:2) ? 0xffc7c7c7 : 0xffb9b9b9));
    return tile;
}
}
