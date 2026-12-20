#include "Mesh.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
quint8 byte(float value) {return quint8(std::lround(std::clamp(value,0.f,1.f)*255));}
}

quint32 Mesh::add(const QVector3D &p,const QVector3D &n,const QVector2D &uv,const Surface &s)
{
    vertices.append(Vertex{{p.x(),p.y(),p.z()},{n.x(),n.y(),n.z()},{uv.x(),uv.y()},
        {byte(s.r),byte(s.g),byte(s.b),byte(s.occlusion)},{byte(s.roughness),byte(s.metal),byte(s.glow),byte(s.textured)}});
    return quint32(vertices.size()-1);
}

void Mesh::quad(const QVector3D &a,const QVector3D &b,const QVector3D &c,const QVector3D &d,const Surface &s,const QVector2D &uv0,const QVector2D &uv1)
{
    const QVector3D n=QVector3D::crossProduct(b-a,d-a).normalized();
    const quint32 i=add(a,n,{uv0.x(),uv1.y()},s);add(b,n,uv1,s);add(c,n,{uv1.x(),uv0.y()},s);add(d,n,uv0,s);
    triangle(i,i+1,i+2);triangle(i,i+2,i+3);
}

void Mesh::box(const QVector3D &c,const QVector3D &x,const QVector3D &y,const QVector3D &z,const Surface &s)
{
    quad(c+x-y+z,c+x-y-z,c+x+y-z,c+x+y+z,s);quad(c-x-y-z,c-x-y+z,c-x+y+z,c-x+y-z,s);
    quad(c-x+y+z,c+x+y+z,c+x+y-z,c-x+y-z,s);quad(c-x-y-z,c+x-y-z,c+x-y+z,c-x-y+z,s);
    quad(c-x-y+z,c+x-y+z,c+x+y+z,c-x+y+z,s);quad(c+x-y-z,c-x-y-z,c-x+y-z,c+x+y-z,s);
}

void Mesh::beam(const QVector3D &a,const QVector3D &b,float width,float height,const Surface &s,const QVector3D &hint)
{
    const QVector3D x=(b-a)*.5f,direction=x.normalized();
    QVector3D z=QVector3D::crossProduct(direction,hint);
    if(z.lengthSquared()<1e-5f)z=QVector3D::crossProduct(direction,{1,0,0});
    z.normalize();
    box((a+b)*.5f,x,QVector3D::crossProduct(z,direction)*(height*.5f),z*(width*.5f),s);
}

void Mesh::tube(const QVector3D &a,const QVector3D &b,float ra,float rb,int sides,const Surface &s,bool caps)
{
    const QVector3D axis=(b-a).normalized();
    const QVector3D u=QVector3D::crossProduct(axis,std::abs(axis.y())>.9f?QVector3D(1,0,0):QVector3D(0,1,0)).normalized(),v=QVector3D::crossProduct(axis,u);
    const float slope=(ra-rb)/std::max(1e-5f,(b-a).length());
    const quint32 first=quint32(vertices.size());
    for(int i=0;i<=sides;++i) {
        const float angle=6.2831853f*i/sides;const QVector3D d=u*std::cos(angle)+v*std::sin(angle),n=(d+axis*slope).normalized();
        add(a+d*ra,n,{float(i)/sides,0},s);add(b+d*rb,n,{float(i)/sides,1},s);
    }
    for(int i=0;i<sides;++i){const quint32 k=first+quint32(i)*2;triangle(k,k+2,k+3);triangle(k,k+3,k+1);}
    if(caps)for(int end=0;end<2;++end) {
        const QVector3D c=end?b:a,n=end?axis:-axis;const float r=end?rb:ra;const quint32 centre=add(c,n,{},s);
        for(int i=0;i<=sides;++i){const float angle=6.2831853f*i/sides;add(c+(u*std::cos(angle)+v*std::sin(angle))*r,n,{},s);}
        for(quint32 i=0;i<quint32(sides);++i){if(end)triangle(centre,centre+1+i,centre+2+i);else triangle(centre,centre+2+i,centre+1+i);}
    }
}

FieldMesh polygonize(const Field &field,const QVector3D &low,const QVector3D &high,float step)
{
    const int nx=int((high.x()-low.x())/step)+2,ny=int((high.y()-low.y())/step)+2,nz=int((high.z()-low.z())/step)+2;
    const auto index=[&](int x,int y,int z){return x+nx*(y+ny*z);};
    const auto point=[&](int x,int y,int z){return low+QVector3D(x,y,z)*step;};
    QVector<float> values(nx*ny*nz,1);
    // Blocks far from the surface are filled with the sign only.
    constexpr int block=6;const float reach=step*block*.95f;
    for(int bz=0;bz<nz;bz+=block)for(int by=0;by<ny;by+=block)for(int bx=0;bx<nx;bx+=block) {
        const float middle=field(point(bx,by,bz)+QVector3D(1,1,1)*(step*block*.5f));
        const bool skip=std::abs(middle)>reach*1.7f;
        for(int z=bz;z<std::min(nz,bz+block);++z)for(int y=by;y<std::min(ny,by+block);++y)for(int x=bx;x<std::min(nx,bx+block);++x)
            values[index(x,y,z)]=skip?middle:field(point(x,y,z));
    }
    FieldMesh mesh;QVector<qint32> cell(nx*ny*nz,-1);
    const auto gradient=[&](const QVector3D &p) {
        const float e=step*.35f;
        return QVector3D(field(p+QVector3D(e,0,0))-field(p-QVector3D(e,0,0)),field(p+QVector3D(0,e,0))-field(p-QVector3D(0,e,0)),field(p+QVector3D(0,0,e))-field(p-QVector3D(0,0,e))).normalized();
    };
    for(int z=0;z<nz-1;++z)for(int y=0;y<ny-1;++y)for(int x=0;x<nx-1;++x) {
        float corner[8];int inside=0;
        for(int i=0;i<8;++i){corner[i]=values[index(x+(i&1),y+(i>>1&1),z+(i>>2&1))];inside+=corner[i]<0;}
        if(inside==0 || inside==8)continue;
        QVector3D sum;int crossings=0;
        for(int a=0;a<8;++a)for(int bit=1;bit<8;bit<<=1)if(!(a&bit)) {
            const int b=a|bit;if((corner[a]<0)==(corner[b]<0))continue;
            const float f=corner[a]/(corner[a]-corner[b]);
            const QVector3D pa(a&1,a>>1&1,a>>2&1),pb(b&1,b>>1&1,b>>2&1);
            sum+=pa+(pb-pa)*f;++crossings;
        }
        QVector3D p=low+(QVector3D(x,y,z)+sum/float(crossings))*step;
        QVector3D n=gradient(p);
        p-=n*std::clamp(field(p),-step*.5f,step*.5f); // pull the vertex onto the exact surface
        cell[index(x,y,z)]=qint32(mesh.positions.size());mesh.positions.append(p);mesh.normals.append(n);
    }
    const auto face=[&](int a,int b,int c,int d,bool flip) {
        if(a<0 || b<0 || c<0 || d<0)return;
        if(flip)std::swap(b,d);
        mesh.indices<<quint32(a)<<quint32(b)<<quint32(c)<<quint32(a)<<quint32(c)<<quint32(d);
    };
    for(int z=1;z<nz-1;++z)for(int y=1;y<ny-1;++y)for(int x=1;x<nx-1;++x) {
        const bool here=values[index(x,y,z)]<0;
        if(here!=(values[index(x+1,y,z)]<0))face(cell[index(x,y-1,z-1)],cell[index(x,y,z-1)],cell[index(x,y,z)],cell[index(x,y-1,z)],!here);
        if(here!=(values[index(x,y+1,z)]<0))face(cell[index(x-1,y,z-1)],cell[index(x-1,y,z)],cell[index(x,y,z)],cell[index(x,y,z-1)],!here);
        if(here!=(values[index(x,y,z+1)]<0))face(cell[index(x-1,y-1,z)],cell[index(x,y-1,z)],cell[index(x,y,z)],cell[index(x-1,y,z)],!here);
    }
    return mesh;
}

}
