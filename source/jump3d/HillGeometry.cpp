#include "HillGeometry.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr double pi=3.14159265358979323846;
constexpr double ruler=1.005;
double rad(double degrees) {return degrees*pi/180;}
}

HillGeometry::HillGeometry(const HillCertificate &certificate):c(certificate)
{
    if(c.k<=0)return;
    const double beta=rad(c.beta),betaP=rad(c.betaP),betaL=rad(c.betaL),beta0=rad(c.beta0);
    // Landing area P-K-L.
    const auto radius=[](double length,double turn){return std::abs(turn)<1e-4 || length<=0?0.:length/turn;};
    m_upper={c.n,-c.h,beta,c.rL>0?c.rL:radius(c.l1,betaP-beta)};m_lower={c.n,-c.h,beta,c.rL>0?c.rL:radius(c.l2,beta-betaL)};
    double atL=beta;
    if(c.rL>0) {
        // L follows from l2 when it is given: it is more precise than the rounded angle. Some
        // certificates keep the l2 of the former, shorter hill size; the arc reaches the new one.
        const double arc=c.hs-c.k>c.l2+1.5?c.hs-c.k:c.l2;
        atL=c.l2>0?beta-arc/c.rL:betaL;
    } else if(m_lower.radius!=0)atL=betaL;
    m_xp=m_upper.radius!=0?m_upper.xAt(betaP):c.n-c.l1*std::cos(beta);m_yp=m_upper.yAt(m_xp);
    m_xl=m_lower.radius!=0?m_lower.xAt(atL):c.n+c.l2*std::cos(beta);m_yl=m_lower.yAt(m_xl);
    // Knoll: cubic parabola with the given height and tangent at both ends.
    const double u=-m_yp-c.s-m_xp*std::tan(beta0),v=m_xp*(std::tan(betaP)-std::tan(beta0));
    m_knoll2=3*u-v;m_knoll3=v-2*u;
    // Transition L-U: parabola rotated by tau (equations 15-19).
    double low=-1.2,high=pi/2-atL-.01;
    for(int i=0;i<80;++i) {
        const double middle=(low+high)/2;
        if(std::pow(std::cos(middle)/std::cos(middle+atL),3)>c.r2L/c.r2)high=middle;else low=middle;
    }
    m_tau=(low+high)/2;
    m_c=1/(2*c.r2*std::pow(std::cos(m_tau),3));
    m_a=-std::tan(atL+m_tau)/2/m_c;
    // An outrun that keeps falling continues the curve without a step.
    const double b=-std::tan(m_tau+std::max(0.0,rad(c.outrunSlope)))/2/m_c;
    m_xu=m_xl+m_c*std::sin(m_tau)*(m_a*m_a-b*b)+std::cos(m_tau)*(b-m_a);
    m_yu=m_yl-m_c*std::cos(m_tau)*(m_a*m_a-b*b)+std::sin(m_tau)*(b-m_a);

    // Inrun: table, transition curve and the straight part, tabulated by length.
    const double alpha=rad(c.alpha),gamma=rad(c.gamma),turn=gamma-alpha;
    const double e2x=-c.t*std::cos(alpha),e2y=c.t*std::sin(alpha);
    m_track.append({0,0,0,alpha});m_track.append({c.t,e2x,e2y,alpha});
    double left=c.t;
    constexpr int steps=240;
    if(c.circularInrun) {
        for(int i=1;i<=steps;++i) {
            const double angle=alpha+turn*i/steps;
            m_track.append({left+c.r1*(angle-alpha),e2x-c.r1*(std::sin(angle)-std::sin(alpha)),e2y+c.r1*(std::cos(alpha)-std::cos(angle)),angle});
        }
    } else {
        const double d=2*c.r1*std::sin(turn)*std::cos(turn)*std::cos(turn),cubic=std::tan(turn)/3/d/d,f=std::tan(turn)*d/3;
        const double e1x=-(c.t*std::cos(alpha)+f*std::sin(gamma)+d*std::cos(gamma)),e1y=c.t*std::sin(alpha)-f*std::cos(gamma)+d*std::sin(gamma);
        double length=0,px=e2x,py=e2y;
        for(int i=1;i<=steps;++i) {
            const double xi=d*(steps-i)/steps,eta=cubic*xi*xi*xi;
            const double x=e1x+xi*std::cos(gamma)+eta*std::sin(gamma),y=e1y-xi*std::sin(gamma)+eta*std::cos(gamma);
            length+=std::hypot(x-px,y-py);px=x;py=y;
            m_track.append({left+length,x,y,gamma-std::atan(3*cubic*xi*xi)});
        }
    }
    const auto end=m_track.last();
    const double straight=c.e1-end.left+14; // room behind the highest gate
    m_track.append({end.left+straight,end.x-straight*std::cos(gamma),end.y+straight*std::sin(gamma),gamma});
}

double HillGeometry::Arc::yAt(double at) const
{
    if(radius==0)return y-(at-x)*std::tan(angle);
    const double across=at-x-radius*std::sin(angle);
    return y+radius*std::cos(angle)-std::copysign(std::sqrt(std::max(0.,radius*radius-across*across)),radius);
}
double HillGeometry::Arc::angleAt(double at) const {return radius==0?angle:std::asin(std::clamp((x+radius*std::sin(angle)-at)/radius,-1.,1.));}
double HillGeometry::Arc::xAt(double slope) const {return x+radius*(std::sin(angle)-std::sin(slope));}

double HillGeometry::transitionXi(double x) const
{
    const double st=std::sin(m_tau),ct=std::cos(m_tau),dx=x-m_xl-m_c*m_a*m_a*st+m_a*ct;
    if(std::abs(st)<1e-9)return dx/ct;
    return (ct-std::sqrt(std::max(0.0,ct*ct-4*m_c*dx*st)))/2/m_c/st;
}

double HillGeometry::landingY(double x) const
{
    if(x<=0)return -c.s-x*std::tan(rad(c.beta0));
    if(x<m_xp){const double q=x/m_xp;return -c.s-x*std::tan(rad(c.beta0))-m_knoll2*q*q-m_knoll3*q*q*q;}
    if(x<m_xl)return (x<c.n?m_upper:m_lower).yAt(x);
    if(x<m_xu){const double xi=transitionXi(x);return m_yl-m_c*std::cos(m_tau)*(m_a*m_a-xi*xi)-std::sin(m_tau)*(m_a-xi);}
    const double along=x-m_xu,rise=rad(-c.outrunSlope);
    if(rise<=0)return m_yu+along*std::tan(rise);
    // A rising outrun starts with the radius of the end of the transition unless it has its own.
    const double r=c.outrunRadius,bend=r*std::sin(rise);
    return along<bend?m_yu+r-std::sqrt(r*r-along*along):m_yu+r*(1-std::cos(rise))+(along-bend)*std::tan(rise);
}

double HillGeometry::landingAngle(double x) const
{
    if(x<=0)return rad(c.beta0);
    if(x<m_xp){const double q=x/m_xp;return std::atan(std::tan(rad(c.beta0))+(2*m_knoll2*q+3*m_knoll3*q*q)/m_xp);}
    if(x<m_xl)return (x<c.n?m_upper:m_lower).angleAt(x);
    if(x<m_xu)return -m_tau-std::atan(2*m_c*transitionXi(x));
    if(c.outrunSlope>=0)return rad(c.outrunSlope);
    return -std::min(rad(-c.outrunSlope),std::asin(std::min(1.0,(x-m_xu)/c.outrunRadius)));
}

double HillGeometry::landingCurvature(double x) const
{
    return (landingAngle(x+.25)-landingAngle(x-.25))/.5*std::cos(landingAngle(x));
}

double HillGeometry::distanceAt(double x) const {return x<=0?0:ruler*std::hypot(x,landingY(x));}

double HillGeometry::xAt(double distance) const
{
    if(distance<=distanceAt(1e-6))return 0;
    double low=0,high=distance+1;
    for(int i=0;i<60;++i){const double middle=(low+high)/2;if(distanceAt(middle)<distance)low=middle;else high=middle;}
    return (low+high)/2;
}

double HillGeometry::widthAt(double x) const
{
    if(x<=0)return c.b2;
    if(x<c.n)return c.b2+(c.bK-c.b2)*x/c.n;
    if(x<m_xu)return c.bK+(c.bU-c.bK)*(x-c.n)/(m_xu-c.n);
    return c.bU;
}

QPointF HillGeometry::inrun(double left) const
{
    if(m_track.size()<2)return {};
    left=std::clamp(left,0.0,m_track.last().left);
    const auto next=std::max(std::upper_bound(m_track.begin(),m_track.end()-1,left,[](double value,const TrackPoint &p){return value<p.left;}),m_track.begin()+1);
    const auto &b=*next,&a=*(next-1);
    const double f=(left-a.left)/(b.left-a.left);
    return {a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f};
}

double HillGeometry::inrunAngle(double left) const
{
    if(m_track.size()<2)return 0;
    left=std::clamp(left,0.0,m_track.last().left);
    const auto next=std::max(std::upper_bound(m_track.begin(),m_track.end()-1,left,[](double value,const TrackPoint &p){return value<p.left;}),m_track.begin()+1);
    const auto &b=*next,&a=*(next-1);
    return a.angle+(b.angle-a.angle)*(left-a.left)/(b.left-a.left);
}

double HillGeometry::inrunCurvature(double left) const {return (inrunAngle(left+.25)-inrunAngle(left-.25))/.5;}

double HillGeometry::inrunLeftAt(double x) const
{
    if(m_track.size()<2)return 0;
    double low=0,high=m_track.last().left;
    for(int i=0;i<50;++i){const double middle=(low+high)/2;if(inrun(middle).x()>x)low=middle;else high=middle;}
    return (low+high)/2;
}

double HillGeometry::gateLeft(int gate) const
{
    return std::min(c.e1,c.e2+(std::clamp(gate,1,std::max(1,c.gates))-1)*c.gateSpacing);
}

HillGeometry::Audit HillGeometry::audit() const
{
    return {distanceAt(c.n)-c.k,c.p>0?distanceAt(m_xp)-c.p:0,c.zU>0?-m_yu-c.zU:0};
}

}
