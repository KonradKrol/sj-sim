#pragma once
#include <algorithm>
#include <cmath>

// Small pieces from which the sounds of the jumper and of the weather are made.
namespace Jump3D::SoundParts {

constexpr int rate=48000;
constexpr float tau=6.2831853f;

struct Filter {                  // state variable filter, stable while it is being tuned
    float g=0,k=1,h=0,a=0,b=0;
    void tune(float frequency,float q) {g=std::tan(3.14159265f*std::clamp(frequency,20.f,20000.f)/rate);k=1/q;h=1/(1+g*(g+k));}
    float band(float x) {const float high=(x-(k+g)*a-b)*h,v=g*high;const float m=v+a;a=m+v;const float w=g*m,l=w+b;b=l+w;return m*k;}
    float low(float x) {const float before=b;band(x);return .5f*(b+before);}
};
struct Ring {                    // rings like something that was struck
    float a=0,b=0,c=0,d=0,e=0;
    void tune(float frequency,float seconds) {const float r=std::exp(-1.f/(seconds*rate));c=2*r*std::cos(tau*frequency/rate);d=r*r;e=std::sin(tau*frequency/rate);}
    float run(float x) {const float y=x*e+c*a-d*b;b=a;a=y;return y;}
};
struct Drift {                   // wanders smoothly
    float from=0,to=0,at=1;
    float next(float step,float target) {at+=step;if(at>=1){from=to;to=target;at=0;}return from+(to-from)*at*at*(3-2*at);}
};
struct Noise {                   // -1..1
    unsigned state=2463534242u;
    float operator()() {state^=state<<13;state^=state>>17;state^=state<<5;return float(int(state))*4.6566e-10f;}
};
inline float ease(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}

}
