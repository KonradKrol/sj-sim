#include "Renderer.h"
#include <QFile>
#include <QOpenGLContext>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <random>
#ifdef JUMP3D_PROFILE
#include <QDebug>
static GLuint profileQuery=0;static const char *profileName=nullptr;static QVector<QPair<const char *,double>> profileTimes;
#define STAGE(name) stage(name)
#else
#define STAGE(name)
#endif

// Desktop constants missing from some GLES-oriented headers.
#ifndef GL_SAMPLE_ALPHA_TO_COVERAGE
#define GL_SAMPLE_ALPHA_TO_COVERAGE 0x809E
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_TEXTURE_2D_MULTISAMPLE
#define GL_TEXTURE_2D_MULTISAMPLE 0x9100
#endif
#ifndef GL_CLAMP_TO_BORDER
#define GL_CLAMP_TO_BORDER 0x812D
#endif

namespace Jump3D {
namespace {
constexpr int lightShadowSize=1024,sunShadowSize=4096,skierShadowSize=768,skierCoverSize=64,sunLayer=HillScene::maximumLights;
constexpr GLint shadowDepth=0x81A5;     // GL_DEPTH_COMPONENT16: centimetres at the ranges of the shadow maps
constexpr GLenum packedColour=0x8C3A; // GL_R11F_G11F_B10F: half the memory, enough for soft light
constexpr int treeSteps=128,snowCount=5200,sprayLimit=2600,trailCount=64,trailPoints=26;
QByteArray resource(const char *name) {QFile file(QStringLiteral(":/jump3d/shaders/")+QLatin1String(name));return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray();}
void store(float *to,const QMatrix4x4 &m) {std::memcpy(to,m.constData(),sizeof(float)*16);}
void store(float *to,const QVector3D &v,float w) {to[0]=v.x();to[1]=v.y();to[2]=v.z();to[3]=w;}
QMatrix4x4 lightView(const QVector3D &position,const QVector3D &direction)
{
    QMatrix4x4 m;m.lookAt(position,position+direction,std::abs(direction.y())>.95f?QVector3D(1,0,0):QVector3D(0,1,0));return m;
}
}

struct Renderer::Uniforms {
    float viewProjection[16],previousViewProjection[16],inverseViewProjection[16],camera[4];
    float lightPosition[16][4],lightDirection[16][4],lightColour[16][4],lightMatrix[16][16];
    float skierMatrix[4][16],skierLight[4],skier[4],occluder[6][4],wind[32][4],windGrid[4],marks[4],hill[4],hillEnds[4];
    float sunMatrix[16],sunDirection[4],sunColour[4],skyZenith[4],skyHorizon[4],skyGlow[4],ambientAbove[4],ambientBelow[4];
    float track[4],trackSide[4][4],nature[4],air[4],lightsAt[8][4];
    float bounceArea[4],lens[4],skierRange[4][4];
};

Renderer::Renderer():m_uniforms(std::make_unique<Uniforms>()) {std::memset(m_uniforms.get(),0,sizeof(Uniforms));}

Renderer::~Renderer()
{
    if(!m_initialized)return;
    for(auto *buffer:{&m_terrain,&m_landing,&m_structures,&m_trees[0],&m_trees[1],&m_visibleTrees[0],&m_visibleTrees[1],&m_flags,&m_skierMesh,&m_distantSkier,&m_flakes,&m_trails,&m_beam,&m_spectators[0],&m_spectators[1],&m_handFlags,&m_podium,&m_banners})release(*buffer);
    for(GLuint p:{m_ground,m_object,m_tree,m_flag,m_skier,m_sky,m_particle,m_ribbon,m_depth,m_treeDepth,m_skierDepth,m_scatter,m_settle,m_cover,m_spread,m_shrink,m_grow,m_final,m_crowd,m_crowdFlag,m_banner,m_bounceProgram,m_distance,m_occlusion,m_soften,m_resolve})if(p)glDeleteProgram(p);
    const GLuint textures[]{m_noise,m_atlas,m_needles,m_bib,m_panorama,m_lightShadow,m_sunShadow,m_skierShadow,m_resolvedColour,m_multisampleAway,m_nations,m_places,m_hoisted,m_tracks,m_multisampleTextures[0],m_multisampleTextures[1]};
    glDeleteTextures(GLsizei(sizeof(textures)/sizeof(textures[0])),textures);
    const GLuint renderbuffers[]{m_multisampleColour,m_multisampleDepth};glDeleteRenderbuffers(2,renderbuffers);
    const GLuint fbos[]{m_multisample,m_resolved,m_shadowFbo};glDeleteFramebuffers(3,fbos);
    release(m_bounce);for(auto &t:m_near)release(t);
    if(m_plainDepth)glDeleteSamplers(1,&m_plainDepth);
    release(m_haze);release(m_rawHaze);release(m_coarse);release(m_skierCover);for(auto &o:m_outputs){release(o.target);if(o.done)glDeleteSync(o.done);}for(auto &t:m_bloom)release(t);
    glDeleteQueries(4,m_timer);glDeleteBuffers(1,&m_uniformBuffer);glDeleteBuffers(readbacks,m_readback);glDeleteVertexArrays(1,&m_emptyVao);
}

GLuint Renderer::program(const QByteArray &vertex,const QByteArray &fragment,const QByteArray &defines,QString &error)
{
    static const QByteArray common=resource("common.glsl"),lighting=resource("lighting.glsl");
    const auto compile=[&](GLenum type,const QByteArray &name)->GLuint {
        const QByteArray header="#version 330 core\n"+(defines.contains("DETAIL")?QByteArray():QByteArray("#define DETAIL 0\n"))+(type==GL_VERTEX_SHADER?QByteArray("#define VERTEX\n"):QByteArray())+defines+common+(name.contains("particle.vert") || type==GL_FRAGMENT_SHADER || name.contains("tree.vert") || name.contains("crowd.vert") || name.contains("banner.vert")?lighting:QByteArray())+"\n#line 1\n";
        const QByteArray text=header+resource(name);const char *source=text.constData();const GLint length=GLint(text.size());
        const GLuint shader=glCreateShader(type);glShaderSource(shader,1,&source,&length);glCompileShader(shader);
        GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[2048];GLsizei size=0;glGetShaderInfoLog(shader,sizeof(log),&size,log);if(error.isEmpty())error=QString::fromLatin1(name)+": "+QString::fromLocal8Bit(log,size);glDeleteShader(shader);return 0;}
        return shader;
    };
    const GLuint v=compile(GL_VERTEX_SHADER,vertex),f=compile(GL_FRAGMENT_SHADER,fragment);
    if(!v || !f)return 0;
    const GLuint result=glCreateProgram();glAttachShader(result,v);glAttachShader(result,f);glLinkProgram(result);glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(result,GL_LINK_STATUS,&ok);
    if(!ok){char log[2048];GLsizei size=0;glGetProgramInfoLog(result,sizeof(log),&size,log);if(error.isEmpty())error=QString::fromLatin1(vertex+"+"+fragment)+": "+QString::fromLocal8Bit(log,size);glDeleteProgram(result);return 0;}
    const GLuint block=glGetUniformBlockIndex(result,"Frame");if(block!=GL_INVALID_INDEX)glUniformBlockBinding(result,block,0);
    glUseProgram(result);
    const std::pair<const char *,int> samplers[]{{"noiseMap",0},{"lightShadow",1},{"skierShadow",2},{"skierCover",13},{"sunShadow",3},{"atlas",4},{"panorama",4},{"needles",4},{"bib",5},{"scene",4},{"bloom",6},{"haze",7},{"source",4},{"distances",4},{"nations",4},
        {"bounceMap",8},{"trackMap",9},{"lightDepth",10},{"skierDepth",11},{"sunDepth",12},{"distanceMap",4},{"colours",4},{"infos",5},{"depths",6},{"occlusion",7}};
    for(const auto &s:samplers){const GLint at=glGetUniformLocation(result,s.first);if(at>=0)glUniform1i(at,s.second);}
    return result;
}

#ifdef JUMP3D_PROFILE
void Renderer::stage(const char *name)
{
    constexpr GLenum elapsed=0x88BF;
    if(profileName){glEndQuery(elapsed);GLuint ns=0;glGetQueryObjectuiv(profileQuery,GL_QUERY_RESULT,&ns);bool found=false;for(auto &t:profileTimes)if(t.first==profileName){t.second+=ns/1e6;found=true;}if(!found)profileTimes.append({profileName,ns/1e6});}
    profileName=name;if(!name){static int n=0;if(++n%240==0){double all=0;for(auto &t:profileTimes){qInfo().nospace()<<"  "<<t.first<<" "<<QString::number(t.second/240,'f',2)<<" ms";all+=t.second/240;t.second=0;}qInfo()<<"  total"<<all;}return;}
    if(!profileQuery)glGenQueries(1,&profileQuery);
    glBeginQuery(elapsed,profileQuery);
}
#endif
void Renderer::use(GLuint p) {glUseProgram(p);}
GLint Renderer::uniform(GLuint p,const char *name)
{
    const std::pair<GLuint,const char *> key{p,name};for(const auto &l:m_locations)if(l.first==key)return l.second;
    m_locations.append({key,glGetUniformLocation(p,name)});return m_locations.last().second;
}
void Renderer::set(GLuint p,const char *name,const QVector4D &v) {glUniform4f(uniform(p,name),v.x(),v.y(),v.z(),v.w());}
void Renderer::screen() {glBindVertexArray(m_emptyVao);glDrawArrays(GL_TRIANGLES,0,3);}

GLuint Renderer::texture(const QImage &image,bool repeat,bool mipmaps,float anisotropy)
{
    const QImage data=image.convertToFormat(QImage::Format_RGBA8888);GLuint id=0;glGenTextures(1,&id);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,data.width(),data.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,data.constBits());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,mipmaps?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
    if(mipmaps)glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameterf(GL_TEXTURE_2D,0x84FE,anisotropy); // anisotropic filtering where available
    while(glGetError()!=GL_NO_ERROR){}
    return id;
}

bool Renderer::initialize(QString &error)
{
    auto *context=QOpenGLContext::currentContext();
    if(!context){error="No OpenGL context";return false;}
    const auto format=context->format();
    if(context->isOpenGLES() || format.majorVersion()<3 || (format.majorVersion()==3 && format.minorVersion()<3)){error="OpenGL 3.3 is required";return false;}
    initializeOpenGLFunctions();m_initialized=true;
    // Part of every OpenGL since 3.2, but missing from the common set of functions.
    m_multisampleTexture=reinterpret_cast<MultisampleTexture>(context->getProcAddress("glTexImage2DMultisample"));
    if(!m_multisampleTexture){error="OpenGL 3.3 is required";return false;}
    glGenVertexArrays(1,&m_emptyVao);glGenBuffers(1,&m_uniformBuffer);glGenBuffers(readbacks,m_readback);glGenQueries(4,m_timer);glGenFramebuffers(1,&m_shadowFbo);
    glBindBuffer(GL_UNIFORM_BUFFER,m_uniformBuffer);glBufferData(GL_UNIFORM_BUFFER,sizeof(Uniforms),nullptr,GL_DYNAMIC_DRAW);glBindBufferBase(GL_UNIFORM_BUFFER,0,m_uniformBuffer);
    m_sky=program("screen.vert","sky.frag",{},error);m_bounceProgram=program("bounce.vert","bounce.frag",{},error);
    m_particle=program("particle.vert","particle.frag",{},error);m_ribbon=program("ribbon.vert","ribbon.frag",{},error);
    m_depth=program("depth.vert","empty.frag",{},error);m_treeDepth=program("tree.vert","tree.frag","#define DEPTH\n",error);m_skierDepth=program("skier.vert","empty.frag","#define DEPTH\n",error);
    m_distance=program("screen.vert","distance.frag",{},error);m_soften=program("screen.vert","soften.frag",{},error);m_settle=program("screen.vert","settle.frag",{},error);
    m_cover=program("screen.vert","cover.frag",{},error);m_spread=program("screen.vert","spread.frag",{},error);m_resolve=program("screen.vert","resolve.frag",{},error);
    m_shrink=program("screen.vert","shrink.frag",{},error);m_grow=program("screen.vert","grow.frag",{},error);m_final=program("screen.vert","final.frag",{},error);
    if(!error.isEmpty() || !compile(0,error))return false;
    glGenSamplers(1,&m_plainDepth);
    for(const GLenum p:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glSamplerParameteri(m_plainDepth,p,GL_NEAREST);
    for(const GLenum p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glSamplerParameteri(m_plainDepth,p,GL_CLAMP_TO_EDGE);
    glSamplerParameteri(m_plainDepth,GL_TEXTURE_COMPARE_MODE,GL_NONE);

    { // Tileable noise: r height, gb its slope, a another octave.
        constexpr int size=512;QVector<float> height(size*size,0.f);std::mt19937 random(7);std::uniform_real_distribution<float> unit(0,1);
        float amplitude=.5f;
        for(int cells=4;cells<=128;cells*=2,amplitude*=.56f) {
            QVector<float> grid(cells*cells);for(auto &g:grid)g=unit(random);
            for(int y=0;y<size;++y)for(int x=0;x<size;++x) {
                const float u=float(x)*cells/size,v=float(y)*cells/size;const int i=int(u),j=int(v);float fu=u-i,fv=v-j;fu=fu*fu*(3-2*fu);fv=fv*fv*(3-2*fv);
                const auto g=[&](int a,int b){return grid[(a%cells)+(b%cells)*cells];};
                height[x+y*size]+=amplitude*((g(i,j)*(1-fu)+g(i+1,j)*fu)*(1-fv)+(g(i,j+1)*(1-fu)+g(i+1,j+1)*fu)*fv-.5f);
            }
        }
        QImage image(size,size,QImage::Format_RGBA8888);
        for(int y=0;y<size;++y){auto *row=image.scanLine(y);for(int x=0;x<size;++x) {
            const auto h=[&](int a,int b){return height[(a+size)%size+((b+size)%size)*size];};
            const float dx=(h(x+1,y)-h(x-1,y))*7,dy=(h(x,y+1)-h(x,y-1))*7;
            const auto pack=[](float v){return quint8(std::clamp(v*.5f+.5f,0.f,1.f)*255);};
            row[x*4]=pack(h(x,y)*1.7f);row[x*4+1]=pack(dx);row[x*4+2]=pack(dy);row[x*4+3]=quint8(unit(random)*255);
        }}
        m_noise=texture(image,true,true,2);
    }
    const auto shadowMap=[&](GLenum kind,int size,int layers) {
        GLuint id=0;glGenTextures(1,&id);glActiveTexture(GL_TEXTURE4);glBindTexture(kind,id);
        if(kind==GL_TEXTURE_2D_ARRAY)glTexImage3D(kind,0,shadowDepth,size,size,layers,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_SHORT,nullptr);
        else glTexImage2D(kind,0,shadowDepth,size,size,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_SHORT,nullptr);
        glTexParameteri(kind,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(kind,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(kind,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(kind,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(kind,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);glTexParameteri(kind,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
        return id;
    };
    m_lightShadow=shadowMap(GL_TEXTURE_2D_ARRAY,lightShadowSize,HillScene::maximumLights);
    m_skierShadow=shadowMap(GL_TEXTURE_2D_ARRAY,skierShadowSize,4);
    m_sunShadow=shadowMap(GL_TEXTURE_2D,sunShadowSize,1);
    for(auto *t:{&m_coarse,&m_skierCover})*t=target(skierCoverSize*4,skierCoverSize,GL_R8,GL_RED,GL_UNSIGNED_BYTE);
    m_skierMesh=upload(buildSkier());m_distantSkier=upload(buildSkier(2));

    const auto dynamic=[&](Buffer &b,bool instanced) {
        glGenVertexArrays(1,&b.vao);glGenBuffers(1,&b.vertices);glBindVertexArray(b.vao);
        if(instanced) {
            const float corners[]{-1,-1,1,-1,-1,1,1,1};glGenBuffers(1,&b.instances);
            glBindBuffer(GL_ARRAY_BUFFER,b.vertices);glBufferData(GL_ARRAY_BUFFER,sizeof(corners),corners,GL_STATIC_DRAW);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,nullptr);
            glBindBuffer(GL_ARRAY_BUFFER,b.instances);
            for(GLuint i=0;i<2;++i){glEnableVertexAttribArray(5+i);glVertexAttribPointer(5+i,4,GL_FLOAT,GL_FALSE,32,reinterpret_cast<const void *>(quintptr(i*16)));glVertexAttribDivisor(5+i,1);}
        } else {
            glBindBuffer(GL_ARRAY_BUFFER,b.vertices);
            for(GLuint i=0;i<3;++i){glEnableVertexAttribArray(i);glVertexAttribPointer(i,4,GL_FLOAT,GL_FALSE,48,reinterpret_cast<const void *>(quintptr(i*16)));}
        }
        glBindVertexArray(0);
    };
    dynamic(m_flakes,true);dynamic(m_trails,false);
    weather(m_environment.weather);
    return glGetError()==GL_NO_ERROR || true;
}

bool Renderer::compile(int detail,QString &error)
{
    const QByteArray level="#define DETAIL "+QByteArray::number(detail)+"\n",cloth=level+"#define FLAG\n";
    struct Wanted {GLuint *to;const char *vertex,*fragment;QByteArray defines;};
    const Wanted all[]{{&m_ground,"ground.vert","ground.frag",level+"#define SNOW\n"},{&m_object,"object.vert","object.frag",level},{&m_tree,"tree.vert","tree.frag",level},{&m_flag,"flag.vert","flag.frag",level},
        {&m_crowd,"crowd.vert","crowd.frag",level},{&m_crowdFlag,"crowd.vert","crowd.frag",cloth},{&m_banner,"banner.vert","crowd.frag",cloth},{&m_skier,"skier.vert","skier.frag",level},
        {&m_scatter,"screen.vert","scatter.frag",level},{&m_occlusion,"screen.vert","occlusion.frag",level}};
    QVector<GLuint> made;for(const auto &w:all)made.append(program(w.vertex,w.fragment,w.defines,error));
    if(made.contains(0)){for(const GLuint p:made)if(p)glDeleteProgram(p);return false;}
    for(int i=0;i<made.size();++i){if(*all[i].to)glDeleteProgram(*all[i].to);*all[i].to=made[i];}
    m_locations.clear();m_detail=detail;return true;
}

Renderer::Buffer Renderer::upload(const Mesh &mesh)
{
    Buffer b;b.count=int(mesh.indices.size());glGenVertexArrays(1,&b.vao);glGenBuffers(1,&b.vertices);glGenBuffers(1,&b.indices);
    glBindVertexArray(b.vao);glBindBuffer(GL_ARRAY_BUFFER,b.vertices);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(mesh.vertices.size())*GLsizeiptr(sizeof(Vertex)),mesh.vertices.constData(),GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(mesh.indices.size())*4,mesh.indices.constData(),GL_STATIC_DRAW);
    describe(&mesh);glBindVertexArray(0);return b;
}

void Renderer::weather(int kind)
{
    constexpr int count[]{0,snowCount,snowCount*5/2,snowCount*3/2,snowCount/4};
    m_snow.resize(count[std::clamp(kind,0,4)]);
    for(auto &f:m_snow) {
        f.position=QVector3D(random()*46,random()*26,random()*46);
        f.size=kind==Environment::Rain?.0022f+.0012f*random():(kind==Environment::HeavySnow?1.9f:1.f)*(.0035f+.0065f*random()*random());
    }
}

void Renderer::describe(const Mesh *)
{
    const auto attribute=[&](GLuint i,int size,GLenum type,bool normalized,std::size_t offset){glEnableVertexAttribArray(i);glVertexAttribPointer(i,size,type,normalized,sizeof(Vertex),reinterpret_cast<const void *>(offset));};
    attribute(0,3,GL_FLOAT,false,offsetof(Vertex,position));attribute(1,3,GL_FLOAT,false,offsetof(Vertex,normal));attribute(2,2,GL_FLOAT,false,offsetof(Vertex,uv));
    attribute(3,4,GL_UNSIGNED_BYTE,true,offsetof(Vertex,color));attribute(4,4,GL_UNSIGNED_BYTE,true,offsetof(Vertex,material));
}

Renderer::Buffer Renderer::withOwnInstances(const Buffer &mesh)
{
    Buffer b;b.count=mesh.count;glGenVertexArrays(1,&b.vao);glBindVertexArray(b.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.vertices);describe(nullptr);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.indices);glBindVertexArray(0);
    attachInstances(b,nullptr,0);return b; // vertices and indices stay owned by the mesh
}

void Renderer::selectTrees(const Scene &scene)
{
    const float *m=m_uniforms->viewProjection;const QVector3D eye=scene.view.eye;const float widest=std::max(std::abs(m[0])+std::abs(m[4])+std::abs(m[8]),1.f),tallest=std::max(std::abs(m[1])+std::abs(m[5])+std::abs(m[9]),1.f);
    m_treeOrder[0].clear();m_treeOrder[1].clear();int count[2][treeSteps]{};
    for(const auto *list:{&m_hill->nearTrees,&m_hill->farTrees})for(const auto &t:*list) {
        const float r=t.scale*.56f,x=t.x,y=t.y+t.scale*.5f,z=t.z;
        const float w=m[3]*x+m[7]*y+m[11]*z+m[15];if(w<-r)continue;
        if(std::abs(m[0]*x+m[4]*y+m[8]*z+m[12])>w+r*widest || std::abs(m[1]*x+m[5]*y+m[9]*z+m[13])>w+r*tallest)continue;
        const float farOff=(QVector3D(x,y,z)-eye).length();const int detail=farOff<52?0:1,step=std::min(treeSteps-1,int(farOff*.25f));
        m_treeOrder[detail].append({step,&t});++count[detail][step];
    }
    // From the nearest to the furthest: hidden branches are rejected without drawing them.
    for(int i=0;i<2;++i) {
        int at=0;for(int &c:count[i]){const int here=c;c=at;at+=here;}
        m_chosenTrees[i].resize(at);auto *sorted=m_chosenTrees[i].data();for(const auto &e:m_treeOrder[i])sorted[count[i][e.first]++]=*e.second;
    }
    for(int i=0;i<2;++i) {
        auto &b=m_visibleTrees[i];b.instanceCount=int(m_chosenTrees[i].size());
        glBindBuffer(GL_ARRAY_BUFFER,b.instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(b.instanceCount)*32,m_chosenTrees[i].constData(),GL_STREAM_DRAW);
    }
}

GLuint Renderer::flagArray(const QVector<QImage> &flags)
{
    if(flags.isEmpty())return 0;
    constexpr int w=160,h=120;GLuint id=0;glGenTextures(1,&id);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D_ARRAY,id);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,w,h,GLsizei(flags.size()),0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    for(int i=0;i<flags.size();++i) {
        QImage flag=flags[i].scaled(w,h,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
        if(flag.isNull()){flag=QImage(w,h,QImage::Format_RGBA8888);flag.fill(Qt::white);}
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,i,w,h,1,GL_RGBA,GL_UNSIGNED_BYTE,flag.constBits());
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);return id;
}

void Renderer::selectCrowd(const Scene &scene,double seconds)
{
    for(auto &list:m_chosenPeople)list.clear();
    m_present=0;if(scene.crowd<=0)return;
    if(!m_seated || scene.audience!=m_audience) {
        m_seated=true;m_audience=scene.audience;m_people=seatAudience(m_hill->seats,m_audience.get());m_teamColours.fill({.3f,.3f,.3f,1},2*Audience::most);
        if(m_nations){glDeleteTextures(1,&m_nations);m_nations=0;}
        const int count=m_audience?std::min<int>(Audience::most,int(m_audience->flags.size())):0;
        for(int i=0;i<count;++i){const auto colours=mainColours(m_audience->flags[i].scaled(64,48));m_teamColours[i*2]=QVector4D(colours.first,1);m_teamColours[i*2+1]=QVector4D(colours.second,1);}
        if(count>0)m_nations=flagArray(m_audience->flags.mid(0,count));
    }
    // Joy spreads at once and fades slowly.
    const float wanted=scene.ceremony>=0?float(.86+.14*std::sin(scene.ceremony*.7)):float(excitement(m_animation,scene.frame,scene.toBeat)),dt=float(std::clamp(seconds,0.,.1));
    m_cheer=m_first || scene.view.cut?m_cheer+(wanted-m_cheer)*.5f:m_cheer+(wanted-m_cheer)*(1-std::exp(-dt*(wanted>m_cheer?3.6f:1.1f)));
    const float hands=scene.ceremony>=0 || applauds(m_animation,scene.frame)?1.f:0.f;
    m_applause=m_first || scene.view.cut?hands:m_applause+(hands-m_applause)*(1-std::exp(-dt*6));
    m_cheerClock=std::fmod(m_cheerClock+dt*(.75+.45*m_cheer),600.);
    const float *m=m_uniforms->viewProjection;const QVector3D eye=scene.view.eye;
    const float widest=std::max(std::abs(m[0])+std::abs(m[4])+std::abs(m[8]),1.f),tallest=std::max(std::abs(m[1])+std::abs(m[5])+std::abs(m[9]),1.f);
    const float lens=1/std::tan(scene.view.fieldOfView*.00872665f); // a long lens brings distant people near
    m_present=std::min<int>(int(m_people.size()),int(std::lround(m_people.size()*turnout(scene.crowd).full)));
    for(int i=0;i<m_present;++i) {
        const auto &p=m_people[i];constexpr float r=1.9f;const float x=p.x,y=p.y+1.1f,z=p.z,w=m[3]*x+m[7]*y+m[11]*z+m[15];if(w<-r)continue;
        if(std::abs(m[0]*x+m[4]*y+m[8]*z+m[12])>w+r*widest || std::abs(m[1]*x+m[5]*y+m[9]*z+m[13])>w+r*tallest)continue;
        const float farOff=(QVector3D(x,y,z)-eye).length()/lens;
        m_chosenPeople[farOff<13?0:farOff<48?1:2].append(p);
        if(p.carries>.5f && p.team>=0)m_chosenPeople[3].append(p);
    }
    Buffer *buffers[]{&m_spectators[0],&m_spectators[1],&m_spectators[2],&m_handFlags};
    for(int i=0;i<4;++i) {
        buffers[i]->instanceCount=int(m_chosenPeople[i].size());if(m_chosenPeople[i].isEmpty())continue;
        glBindBuffer(GL_ARRAY_BUFFER,buffers[i]->instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(m_chosenPeople[i].size())*GLsizeiptr(sizeof(Spectator)),m_chosenPeople[i].constData(),GL_STREAM_DRAW);
    }
}

void Renderer::drawCrowd(const Scene &scene)
{
    if(scene.crowd<=0 || m_people.isEmpty())return;
    for(GLuint program:{m_crowd,m_crowdFlag}) {
        if(program==m_crowdFlag && (!m_nations || m_chosenPeople[3].isEmpty()))continue;
        use(program);set(program,"mood",{m_cheer,scene.reducedMotion?.12f:1.f,float(scene.favourite),float(m_cheerClock)});set(program,"applause",{m_applause,0,0,0});set(program,"sight",QVector4D(scene.view.target,1));
        glUniform4fv(uniform(program,"team"),2*Audience::most,reinterpret_cast<const float *>(m_teamColours.constData()));
        if(program==m_crowdFlag) {
            glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D_ARRAY,m_nations);glBindVertexArray(m_handFlags.vao);
            glDrawElementsInstanced(GL_TRIANGLES,m_handFlags.count,GL_UNSIGNED_INT,nullptr,m_handFlags.instanceCount);
        } else for(int i=0;i<3;++i)if(!m_chosenPeople[i].isEmpty()) {
            glBindVertexArray(m_spectators[i].vao);glDrawElementsInstanced(GL_TRIANGLES,m_spectators[i].count,GL_UNSIGNED_INT,nullptr,m_spectators[i].instanceCount);
        }
    }
}

Renderer::Buffer Renderer::upload(const SkinMesh &mesh)
{
    Buffer b;b.count=int(mesh.indices.size());glGenVertexArrays(1,&b.vao);glGenBuffers(1,&b.vertices);glGenBuffers(1,&b.indices);
    glBindVertexArray(b.vao);glBindBuffer(GL_ARRAY_BUFFER,b.vertices);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(mesh.vertices.size())*GLsizeiptr(sizeof(SkinVertex)),mesh.vertices.constData(),GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(mesh.indices.size())*4,mesh.indices.constData(),GL_STATIC_DRAW);
    const auto attribute=[&](GLuint i,int size,GLenum type,bool normalized,std::size_t offset){glEnableVertexAttribArray(i);glVertexAttribPointer(i,size,type,normalized,sizeof(SkinVertex),reinterpret_cast<const void *>(offset));};
    attribute(0,3,GL_FLOAT,false,offsetof(SkinVertex,position));attribute(1,3,GL_FLOAT,false,offsetof(SkinVertex,normal));
    attribute(2,4,GL_UNSIGNED_BYTE,false,offsetof(SkinVertex,bones));attribute(3,4,GL_UNSIGNED_BYTE,true,offsetof(SkinVertex,weights));attribute(4,4,GL_UNSIGNED_BYTE,false,offsetof(SkinVertex,part));
    glBindVertexArray(0);return b;
}

void Renderer::attachInstances(Buffer &b,const void *data,int count)
{
    b.instanceCount=count;glGenBuffers(1,&b.instances);glBindVertexArray(b.vao);glBindBuffer(GL_ARRAY_BUFFER,b.instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(count)*32,data,GL_STATIC_DRAW);
    for(GLuint i=0;i<2;++i){glEnableVertexAttribArray(5+i);glVertexAttribPointer(5+i,4,GL_FLOAT,GL_FALSE,32,reinterpret_cast<const void *>(quintptr(i*16)));glVertexAttribDivisor(5+i,1);}
    glBindVertexArray(0);
}

void Renderer::release(Buffer &b)
{
    if(b.vao)glDeleteVertexArrays(1,&b.vao);
    for(GLuint id:{b.vertices,b.indices,b.instances})if(id)glDeleteBuffers(1,&id);
    b=Buffer();
}

void Renderer::setHill(const HillGeometry &hill,int stands)
{
    for(auto *b:{&m_terrain,&m_landing,&m_structures,&m_trees[0],&m_trees[1],&m_visibleTrees[0],&m_visibleTrees[1],&m_flags,&m_beam,&m_spectators[0],&m_spectators[1],&m_spectators[2],&m_handFlags,&m_banners})release(*b);
    m_beamGate=0;
    const bool same=m_hill && m_geometry.certificate().id==hill.certificate().id; // only the stands change
    if(!same)for(GLuint *t:{&m_atlas,&m_needles,&m_panorama,&m_tracks})if(*t){glDeleteTextures(1,t);*t=0;}
    const auto before=std::move(m_hill);m_geometry=hill;m_hill=std::make_unique<HillScene>(hill,stands,same?before.get():nullptr);
    m_terrain=upload(m_hill->terrain);m_landing=upload(m_hill->landing);m_structures=upload(m_hill->structures);
    for(int i=0;i<2;++i){m_trees[i]=upload(m_hill->trees[i]);const auto &list=i?m_hill->farTrees:m_hill->nearTrees;attachInstances(m_trees[i],list.constData(),int(list.size()));m_visibleTrees[i]=withOwnInstances(m_trees[i]);}
    { // One waving cloth, repeated for every flag.
        struct Corner {float u,v;};QVector<Corner> grid;QVector<quint32> index;constexpr int w=14,h=6;
        for(int y=0;y<=h;++y)for(int x=0;x<=w;++x)grid.append({float(x)/w,float(y)/h});
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){const quint32 a=quint32(y*(w+1)+x);index<<a<<a+1<<a+w+2<<a<<a+w+2<<a+w+1;}
        m_flags.count=int(index.size());glGenVertexArrays(1,&m_flags.vao);glGenBuffers(1,&m_flags.vertices);glGenBuffers(1,&m_flags.indices);glBindVertexArray(m_flags.vao);
        glBindBuffer(GL_ARRAY_BUFFER,m_flags.vertices);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(grid.size())*8,grid.constData(),GL_STATIC_DRAW);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,8,nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m_flags.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(index.size())*4,index.constData(),GL_STATIC_DRAW);glBindVertexArray(0);
        for(auto *cloth:{&m_handFlags,&m_banners}) { // The same cloth for the flags that people wave and for those on the masts.
            auto &b=*cloth;b.count=m_flags.count;glGenVertexArrays(1,&b.vao);glBindVertexArray(b.vao);glBindBuffer(GL_ARRAY_BUFFER,m_flags.vertices);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,8,nullptr);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m_flags.indices);glBindVertexArray(0);attachInstances(b,nullptr,0);
        }
        attachInstances(m_flags,m_hill->flags.constData(),int(m_hill->flags.size()));
        for(int i=0;i<3;++i){const Buffer figure=upload(buildSpectator(i));m_spectators[i]=figure;attachInstances(m_spectators[i],nullptr,0);}
        m_seated=false;
    }
    if(!same) {
        m_atlas=texture(m_hill->atlas,false);m_needles=texture(m_hill->needles,false,true,2);m_panorama=texture(m_hill->panorama,false,false);m_tracks=texture(m_hill->tracks,false);
        glBindTexture(GL_TEXTURE_2D,m_panorama);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    }
    auto &u=*m_uniforms;
    for(int i=0;i<m_hill->lights.size() && i<HillScene::maximumLights;++i) {
        const auto &l=m_hill->lights[i];store(u.lightPosition[i],l.position,l.range);store(u.lightDirection[i],l.direction,l.cosOuter);store(u.lightColour[i],l.colour,l.cosInner);
        QMatrix4x4 p;p.perspective(2*std::acos(std::clamp(l.cosOuter,.05f,.99f))*57.2958f,1,2.f,l.range);store(u.lightMatrix[i],p*lightView(l.position,l.direction));
    }
    const auto &c=hill.certificate();
    u.windGrid[0]=float(hill.start().x())-30;u.windGrid[1]=31.f/float(hill.xEnd()+40-u.windGrid[0]);u.windGrid[3]=float(std::min<int>(m_hill->lights.size(),HillScene::maximumLights));
    u.marks[0]=float(c.k);u.marks[1]=float(c.hs);u.marks[2]=float(hill.distanceAt(hill.xP()));u.hill[0]=float(c.b2)*.5f;u.hill[1]=float(c.bK)*.5f;u.hill[2]=float(c.bU)*.5f;u.hill[3]=float(c.n);
    u.hillEnds[0]=float(hill.xU());u.hillEnds[1]=float(hill.xEnd());
    findLights();
    m_sunReady=m_bounceReady=false;m_first=true;m_wind.clear();
    u.bounceArea[0]=-10;u.bounceArea[1]=1.f/float(hill.xEnd()+50);u.bounceArea[2]=1.f/140;u.bounceArea[3]=64.f/140;
    renderStaticShadows();
}

void Renderer::findLights()
{
    // Which lamps reach each of 32 sections of the hill, so that the others are not even asked.
    auto &u=*m_uniforms;const float step=1/u.windGrid[1];
    for(int section=0;section<32;++section) {
        const bool outer=section==0 || section==31;int mask=0;
        const float from=u.windGrid[0]+(section-.5f)*step-(outer?200:2),length=step+(outer?400:4);
        for(int i=0;i<int(u.windGrid[3]);++i) {
            const auto &l=m_hill->lights[i];bool reached=false;
            for(float x=from;x<=from+length+.1f && !reached;x+=length/(outer?40:4))for(float z=-160;z<=160 && !reached;z+=4)for(float up=-4;up<=44 && !reached;up+=4) {
                const QVector3D d=QVector3D(x,m_hill->height(x,z)+up,z)-l.position;const float farOff=std::max(1.f,d.length());
                if(farOff>l.range+4)continue;
                // The same limits as in lighting.glsl with a margin for the places between the samples.
                reached=QVector3D::dotProduct(d/farOff,l.direction)>l.cosOuter-4/farOff && l.colour.y()/(farOff*farOff+25)>.003f;
            }
            if(reached)mask|=1<<i;
        }
        u.lightsAt[section/4][section%4]=float(mask);
    }
}

void Renderer::placeBeam(int gate)
{
    gate=std::clamp(gate,1,std::max(1,m_geometry.certificate().gates));if(gate==m_beamGate)return;
    release(m_beam);m_beam=upload(m_hill->startBeam(float(m_geometry.gateLeft(gate))));m_beamGate=gate;
}

void Renderer::renderStaticShadows()
{
    glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFbo);glViewport(0,0,lightShadowSize,lightShadowSize);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    const GLenum none=GL_NONE;glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.2f,5.f);
    for(int i=0;i<m_hill->lights.size() && i<HillScene::maximumLights;++i) {
        glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,m_lightShadow,0,i);glDrawBuffers(1,&none);glReadBuffer(GL_NONE);glClear(GL_DEPTH_BUFFER_BIT);
        use(m_depth);glUniformMatrix4fv(uniform(m_depth,"depthMatrix"),1,GL_FALSE,m_uniforms->lightMatrix[i]);
        for(const auto *b:{&m_terrain,&m_structures}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
        use(m_treeDepth);glUniformMatrix4fv(uniform(m_treeDepth,"depthMatrix"),1,GL_FALSE,m_uniforms->lightMatrix[i]);
        glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,m_needles);glBindVertexArray(m_trees[0].vao);glDrawElementsInstanced(GL_TRIANGLES,m_trees[0].count,GL_UNSIGNED_INT,nullptr,m_trees[0].instanceCount);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,0);
}

void Renderer::renderBounce()
{
    // The ground from above, as bright as the lamps and the sky make it. Its smaller copies answer how
    // much light comes from below to a thing that is high over the snow.
    constexpr int length=256,width=64;m_bounceReady=true;
    if(!m_bounce.fbo){m_bounce=target(length,width,GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);}
    const auto &u=*m_uniforms;
    const QMatrix4x4 above(2*u.bounceArea[1],0,0,-1-2*u.bounceArea[0]*u.bounceArea[1], 0,0,2*u.bounceArea[2],0, 0,-.001f,0,0, 0,0,0,1);
    const auto bind=[&](int unit,GLenum kind,GLuint id){glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(kind,id);};
    bind(0,GL_TEXTURE_2D,m_noise);bind(1,GL_TEXTURE_2D_ARRAY,m_lightShadow);bind(3,GL_TEXTURE_2D,m_sunShadow);
    glBindFramebuffer(GL_FRAMEBUFFER,m_bounce.fbo);glViewport(0,0,length,width);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    use(m_bounceProgram);glUniformMatrix4fv(uniform(m_bounceProgram,"depthMatrix"),1,GL_FALSE,above.constData());
    for(const auto *b:{&m_terrain,&m_landing}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    bind(4,GL_TEXTURE_2D,m_bounce.colour);glGenerateMipmap(GL_TEXTURE_2D);
}

void Renderer::resolve(int w,int h)
{
    // Corners, contacts and thin gaps get less light from the sky. Found at half of the resolution.
    const auto bind=[&](int unit,GLenum kind,GLuint id){glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(kind,id);};
    const auto to=[&](const Target &t){glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glViewport(0,0,t.width,t.height);};
    bind(6,GL_TEXTURE_2D_MULTISAMPLE,m_multisampleTextures[1]);
    STAGE("contacts");to(m_near[0]);use(m_distance);screen();
    bind(4,GL_TEXTURE_2D,m_near[0].colour);glGenerateMipmap(GL_TEXTURE_2D);
    to(m_near[1]);use(m_occlusion);set(m_occlusion,"sunAhead",m_sunAhead);screen();
    to(m_near[2]);use(m_soften);bind(4,GL_TEXTURE_2D,m_near[1].colour);screen();
    STAGE("resolve");glBindFramebuffer(GL_FRAMEBUFFER,m_resolved);glViewport(0,0,w,h);use(m_resolve);
    bind(4,GL_TEXTURE_2D_MULTISAMPLE,m_multisampleTextures[0]);bind(5,GL_TEXTURE_2D_MULTISAMPLE,m_multisampleAway);bind(7,GL_TEXTURE_2D,m_near[2].colour);
    set(m_resolve,"settings",{float(m_samples),1,0,0});screen();
}

void Renderer::renderSunShadow()
{
    // One large map over the whole hill, drawn again only when the time of day changes.
    const QVector3D centre(float(m_geometry.xEnd()*.5-40),float(m_geometry.yU()*.45),0),direction=m_scenery.sunDirection;
    QMatrix4x4 view,projection;view.lookAt(centre+direction*320,centre,{0,1,0});
    const float extent=float(m_geometry.xEnd()+140)*.5f;projection.ortho(-extent,extent,-extent*.62f,extent*.62f,20,700);
    store(m_uniforms->sunMatrix,projection*view);m_sunReady=true;
    if(!m_scenery.sunShadows)return;
    glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_sunShadow,0);
    const GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);glViewport(0,0,sunShadowSize,sunShadowSize);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.f,4.f);
    use(m_depth);glUniformMatrix4fv(uniform(m_depth,"depthMatrix"),1,GL_FALSE,m_uniforms->sunMatrix);
    for(const auto *b:{&m_terrain,&m_structures}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    use(m_treeDepth);glUniformMatrix4fv(uniform(m_treeDepth,"depthMatrix"),1,GL_FALSE,m_uniforms->sunMatrix);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,m_needles);
    for(const auto &b:m_trees){glBindVertexArray(b.vao);glDrawElementsInstanced(GL_TRIANGLES,b.count,GL_UNSIGNED_INT,nullptr,b.instanceCount);}
    glDisable(GL_POLYGON_OFFSET_FILL);glBindFramebuffer(GL_FRAMEBUFFER,0);
}

void Renderer::setCelebration(const Celebration *celebration)
{
    m_ceremony.reset();release(m_podium);for(auto &b:m_bibs)glDeleteTextures(1,&b.second);
    m_bibs.clear();if(m_places)glDeleteTextures(1,&m_places);
    if(m_hoisted)glDeleteTextures(1,&m_hoisted);
    m_places=m_hoisted=0;m_first=true;
    if(!celebration || celebration->steps.isEmpty() || !m_hill)return;
    m_ceremony=std::make_unique<Ceremony>(*celebration,m_geometry,*m_hill);m_podium=upload(m_ceremony->podium());m_places=texture(m_ceremony->lettering(),false);
    for(const auto &f:m_ceremony->figures()){bool known=false;for(const auto &b:m_bibs)known=known || b.first==f.number;if(!known)m_bibs.append({f.number,bib(f.number)});}
    m_hoisted=flagArray(celebration->flags);
}

void Renderer::bindFigure(GLuint program,const Scene &scene,const Ceremony::Figure &figure)
{
    Scene still;still.skier=m_ceremony->skier(figure,scene.ceremony,scene.reducedMotion);still.frame.phase=Phase::Finished;
    QVector<float> bones(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,still.skier.bones[std::size_t(i)]);
    glUniformMatrix4fv(uniform(program,"bone"),Bone::Count,GL_FALSE,bones.constData());bodyForces(program,still);
    GLint at=uniform(program,"arms");float arms[4]{.3f,.3f,0,1};glUniform4fv(at,1,arms); // the skis are in the hand
}

void Renderer::drawCeremony(const Scene &scene)
{
    use(m_skier);glUniform3f(uniform(m_skier,"accent"),.64f,.84f,.18f);
    const float lens=m_renderSize.height()*.5f/std::tan(scene.view.fieldOfView*.00872665f);
    for(const auto &f:m_ceremony->figures()) {
        bindFigure(m_skier,scene,f);
        for(const auto &b:m_bibs)if(b.first==f.number){glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,b.second);}
        const auto &mesh=1.8f*lens/std::max(.1f,(f.feet-scene.view.eye).length())<260?m_distantSkier:m_skierMesh;
        glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
    }
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,m_bib);
    glActiveTexture(GL_TEXTURE4);
    const auto banners=m_ceremony->banners(scene.ceremony,scene.reducedMotion);
    if(m_hoisted && !banners.isEmpty()) {
        static_assert(sizeof(Ceremony::Banner)==32,"a banner is one instance");
        glBindBuffer(GL_ARRAY_BUFFER,m_banners.instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(banners.size())*32,banners.constData(),GL_STREAM_DRAW);
        glBindTexture(GL_TEXTURE_2D_ARRAY,m_hoisted);use(m_banner);set(m_banner,"mood",{0,0,0,scene.reducedMotion?0.f:float(std::fmod(scene.clock,600.))});
        glBindVertexArray(m_banners.vao);glDrawElementsInstanced(GL_TRIANGLES,m_banners.count,GL_UNSIGNED_INT,nullptr,GLsizei(banners.size()));
    }
    glBindTexture(GL_TEXTURE_2D,m_places);use(m_object);glBindVertexArray(m_podium.vao);glDrawElements(GL_TRIANGLES,m_podium.count,GL_UNSIGNED_INT,nullptr);
    glBindTexture(GL_TEXTURE_2D,m_atlas);
}

void Renderer::renderSkierShadows(const Scene &scene)
{
    const bool podium=scene.ceremony>=0 && m_ceremony;const float reach=podium?m_ceremony->radius():2.5f;
    auto &u=*m_uniforms;const QVector3D centre=podium?m_ceremony->centre():(scene.skier.pelvis+scene.frame.position)*.5f;
    store(u.skier,centre,podium?reach+6.5f:9.f);
    // The lights that matter most at this place cast the jumper's shadows.
    struct Candidate {int light;float power;};QVector<Candidate> order;
    if(m_scenery.sunShadows)order.append({sunLayer,1e9f});
    if(m_scenery.floodlights>.05f)for(int i=0;i<int(u.windGrid[3]);++i) {
        const auto &l=m_hill->lights[i];const QVector3D d=centre-l.position;const float farOff=d.length(),cosine=QVector3D::dotProduct(d/farOff,l.direction);
        if(farOff<l.range && cosine>l.cosOuter)order.append({i,l.colour.y()*(cosine-l.cosOuter)/(farOff*farOff)});
    }
    std::sort(order.begin(),order.end(),[](const Candidate &a,const Candidate &b){return a.power>b.power;});
    use(m_skierDepth);glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFbo);glViewport(0,0,skierShadowSize,skierShadowSize);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.8f,3.f);const GLenum none=GL_NONE;
    for(int slot=0;slot<4;++slot) {
        u.skierLight[slot]=slot<order.size()?float(order[slot].light):-1.f;if(slot>=order.size())continue;
        QMatrix4x4 m;
        if(order[slot].light==sunLayer) {
            m.ortho(-reach-.1f,reach+.1f,-reach-.1f,reach+.1f,1,60);m*=lightView(centre+m_scenery.sunDirection*30,-m_scenery.sunDirection);
        } else {
            const auto &l=m_hill->lights[order[slot].light];const float farOff=(centre-l.position).length();
            m.perspective(2*std::atan(reach/farOff)*57.2958f,1,std::max(1.f,farOff-4),farOff+25);m*=lightView(l.position,(centre-l.position).normalized());
        }
        store(u.skierMatrix[slot],m);
        {
            const bool sun=order[slot].light==sunLayer;const float farOff=sun?30.f:(centre-m_hill->lights[order[slot].light].position).length();
            float *r=u.skierRange[slot];r[0]=sun?1.f:std::max(1.f,farOff-4);r[1]=sun?60.f:farOff+25;r[2]=sun?0.f:1.5f;r[3]=.5f/reach;
        }
        glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,m_skierShadow,0,slot);glDrawBuffers(1,&none);glReadBuffer(GL_NONE);glClear(GL_DEPTH_BUFFER_BIT);
        if(podium) {
            use(m_depth);glUniformMatrix4fv(uniform(m_depth,"depthMatrix"),1,GL_FALSE,m.constData());glBindVertexArray(m_podium.vao);glDrawElements(GL_TRIANGLES,m_podium.count,GL_UNSIGNED_INT,nullptr);
            use(m_skierDepth);glUniformMatrix4fv(uniform(m_skierDepth,"depthMatrix"),1,GL_FALSE,m.constData());glBindVertexArray(m_distantSkier.vao);
            for(const auto &f:m_ceremony->figures()){bindFigure(m_skierDepth,scene,f);glDrawElements(GL_TRIANGLES,m_distantSkier.count,GL_UNSIGNED_INT,nullptr);}
            continue;
        }
        glUniformMatrix4fv(uniform(m_skierDepth,"depthMatrix"),1,GL_FALSE,m.constData());
        bodyForces(m_skierDepth,scene);
        glUniformMatrix4fv(uniform(m_skierDepth,"bone"),Bone::Count,GL_FALSE,m_dynamic.constData());
        glBindVertexArray(m_distantSkier.vao);glDrawElements(GL_TRIANGLES,m_distantSkier.count,GL_UNSIGNED_INT,nullptr);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    // Most of the snow is nowhere near the shadow: a coarse picture of it tells where not to look.
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glViewport(0,0,m_coarse.width,m_coarse.height);
    const auto bind=[&](int unit,GLenum kind,GLuint id){glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(kind,id);};
    bind(2,GL_TEXTURE_2D_ARRAY,m_skierShadow);glBindFramebuffer(GL_FRAMEBUFFER,m_coarse.fbo);use(m_cover);
    set(m_cover,"layer",{float(std::min<int>(4,order.size())),float(skierShadowSize)/skierCoverSize,1.f/skierShadowSize,float(skierCoverSize)});screen();
    bind(4,GL_TEXTURE_2D,m_coarse.colour);glBindFramebuffer(GL_FRAMEBUFFER,m_skierCover.fbo);use(m_spread);screen();
    glEnable(GL_DEPTH_TEST);
}

void Renderer::bodyForces(GLuint program,const Scene &scene)
{
    const auto &f=scene.frame;const auto &bones=scene.skier.bones;
    set(program,"bend",{f.bendLeft,f.bendRight,f.tailLeft,f.tailRight});
    set(program,"flutter",{float(std::min(1.,f.speed/27.)),float(f.phase==Phase::Flight?.25+.75*f.turbulence:.2),scene.view.firstPerson?1.f:0.f,scene.view.skisOnly?1.f:0.f});
    // The air as the body meets it: the wind against its own speed.
    const float c=std::cos(f.pathAngle),s=std::sin(f.pathAngle),along=float(f.speed+f.wind.head);
    const QVector3D air(-along*c,along*s,float(f.wind.cross));const float speed=air.length();
    const QVector3D towards=speed>.01f?air/speed:QVector3D(-1,0,0);
    set(program,"swing",{0,-f.slap-.010f*std::clamp(f.load-1,-.6f,1.2f),0,0});
    set(program,"airflow",{towards.x(),towards.y(),towards.z(),std::min(1.2f,speed*speed/(27.f*27.f))});
    const auto bent=[&](int a,int b,float most) {
        const QVector3D u=bones[std::size_t(a)].mapVector(QVector3D(0,1,0)).normalized(),v=bones[std::size_t(b)].mapVector(QVector3D(0,1,0)).normalized();
        return std::clamp(std::acos(std::clamp(QVector3D::dotProduct(u,v),-1.f,1.f))/most,0.f,1.f);
    };
    set(program,"pose",{bent(Bone::ThighL,Bone::ShinL,1.7f),bent(Bone::ThighR,Bone::ShinR,1.7f),bent(Bone::Pelvis,Bone::ThighL,1.8f),bent(Bone::Pelvis,Bone::ThighR,1.8f)});
    set(program,"arms",{bent(Bone::ArmL,Bone::ForearmL,1.1f),bent(Bone::ArmR,Bone::ForearmR,1.1f),f.chatter,0});
}

void Renderer::release(Target &t) {if(t.fbo)glDeleteFramebuffers(1,&t.fbo);if(t.colour)glDeleteTextures(1,&t.colour);t=Target();}

Renderer::Target Renderer::target(int width,int height,GLenum internal,GLenum format,GLenum type)
{
    Target t;t.width=std::max(1,width);t.height=std::max(1,height);glGenTextures(1,&t.colour);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,t.colour);
    glTexImage2D(GL_TEXTURE_2D,0,GLint(internal),t.width,t.height,0,format,type,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&t.fbo);glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t.colour,0);
    return t;
}

void Renderer::resize(QSize size)
{
    const int detail=std::max(0,m_detail);
    const QSize wanted(std::max(16,int(std::lround(size.width()*m_scale))),std::max(16,int(std::lround(size.height()*m_scale))));
    GLint limit=4;glGetIntegerv(GL_MAX_SAMPLES,&limit);
    if(detail>0)for(const GLenum kind:{GLenum(0x910E),GLenum(0x910F)}){GLint most=limit;glGetIntegerv(kind,&most);limit=std::min(limit,std::max(1,most));} // of multisampled textures
    const int samples=std::min(m_wantedSamples,int(limit));
    // Colours without the fourth number need half of the memory traffic. Only the streaks of a
    // following camera ask every point for its distance.
    const bool distances=m_shutter>0;
    if(size==m_size && wanted==m_renderSize && samples==m_samples && distances==m_distances && detail==m_sizedDetail)return;
    m_size=size;if(wanted==m_renderSize && samples==m_samples && distances==m_distances && detail==m_sizedDetail)return;
    m_sizedDetail=detail;
    m_distances=distances;const GLenum colours=distances?GL_RGBA16F:packedColour;
    m_renderSize=wanted;const int w=wanted.width(),h=wanted.height();
    if(!m_multisample){glGenFramebuffers(1,&m_multisample);glGenRenderbuffers(1,&m_multisampleColour);glGenRenderbuffers(1,&m_multisampleDepth);glGenTextures(1,&m_multisampleAway);glGenFramebuffers(1,&m_resolved);}
    m_samples=samples;
    glBindRenderbuffer(GL_RENDERBUFFER,m_multisampleColour);glRenderbufferStorageMultisample(GL_RENDERBUFFER,m_samples,colours,w,h);
    glBindRenderbuffer(GL_RENDERBUFFER,m_multisampleDepth);glRenderbufferStorageMultisample(GL_RENDERBUFFER,m_samples,GL_DEPTH_COMPONENT24,w,h);
    glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,m_multisampleAway);m_multisampleTexture(GL_TEXTURE_2D_MULTISAMPLE,m_samples,detail>0?GL_RGBA8:GL_R8,w,h,GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER,m_multisample);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,m_multisampleColour);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,m_multisampleDepth);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D_MULTISAMPLE,m_multisampleAway,0);
    if(m_multisampleTextures[0]){glDeleteTextures(2,m_multisampleTextures);m_multisampleTextures[0]=m_multisampleTextures[1]=0;}
    for(auto &t:m_near)release(t);
    if(detail>0) {
        // The same two in a form that the shaders can read.
        glGenTextures(2,m_multisampleTextures);const GLenum kinds[]{packedColour,GL_DEPTH_COMPONENT24},places[]{GL_COLOR_ATTACHMENT0,GL_DEPTH_ATTACHMENT};glActiveTexture(GL_TEXTURE4);
        for(int i=0;i<2;++i) {
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,m_multisampleTextures[i]);m_multisampleTexture(GL_TEXTURE_2D_MULTISAMPLE,m_samples,kinds[i],w,h,GL_TRUE);
            glBindFramebuffer(GL_FRAMEBUFFER,m_multisample);glFramebufferTexture2D(GL_FRAMEBUFFER,places[i],GL_TEXTURE_2D_MULTISAMPLE,m_multisampleTextures[i],0);
        }
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,0);
        glBindRenderbuffer(GL_RENDERBUFFER,m_multisampleColour);glRenderbufferStorageMultisample(GL_RENDERBUFFER,m_samples,colours,16,16);
        glBindRenderbuffer(GL_RENDERBUFFER,m_multisampleDepth);glRenderbufferStorageMultisample(GL_RENDERBUFFER,m_samples,GL_DEPTH_COMPONENT24,16,16);
        const int hw=std::max(8,(w+1)/2),hh=std::max(8,(h+1)/2);
        m_near[0]=target(hw,hh,0x822E,0x1903,GL_FLOAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST); // GL_R32F, GL_RED
        for(int i=1;i<3;++i)m_near[i]=target(hw,hh,GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT);
    }
    glDeleteTextures(1,&m_resolvedColour);
    Target resolved=target(w,h,colours,distances?GL_RGBA:GL_RGB,GL_HALF_FLOAT);glDeleteFramebuffers(1,&m_resolved);m_resolved=resolved.fbo;m_resolvedColour=resolved.colour;
    // Haze is soft: more than a quarter of a million points would not be visible.
    const float soft=std::min(.5f,(detail>1?560.f:detail>0?400.f:660.f)/float(w));release(m_haze);release(m_rawHaze);m_haze=target(std::max(8,int(w*soft)),std::max(8,int(h*soft)),packedColour,GL_RGB,GL_HALF_FLOAT);
    if(detail>0)m_rawHaze=target(m_haze.width,m_haze.height,packedColour,GL_RGB,GL_HALF_FLOAT);
    for(auto &t:m_bloom)release(t);
    m_bloom.clear();for(int i=0,bw=w/4,bh=h/4;i<5 && bw>7 && bh>7;++i,bw/=2,bh/=2)m_bloom.append(target(bw,bh,packedColour,GL_RGB,GL_HALF_FLOAT));
}

void Renderer::paintBib(const QString &number)
{
    if(m_bib && number==m_bibNumber)return;
    m_bibNumber=number;if(m_bib)glDeleteTextures(1,&m_bib);
    m_bib=bib(number);
}

// Left: the bib. Right: lettering for the suit, the helmet and the skis, white with the shape in alpha.
GLuint Renderer::bib(const QString &number)
{
    const auto font=[](int size,QFont::Weight weight=QFont::Black){QFont f("Barlow Condensed");f.setWeight(weight);f.setPixelSize(size);return f;};
    if(m_lettering.isNull()) {
        m_lettering=QImage(512,512,QImage::Format_ARGB32_Premultiplied);m_lettering.fill(Qt::transparent);
        QPainter p(&m_lettering);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        p.drawImage(QRect(6,3,500,150),QImage(":/jump3d/textures/wordmark.png"));p.drawImage(QRect(3,163,314,187),QImage(":/jump3d/textures/logo.png"));
        QFont f=font(66);f.setStretch(128);f.setLetterSpacing(QFont::PercentageSpacing,104);const int wide=QFontMetrics(f).horizontalAdvance("KONRAD KRÓL");if(wide>500)f.setPixelSize(66*500/wide);
        p.setFont(f);p.setPen(Qt::white);p.drawText(QRect(0,360,512,70),Qt::AlignCenter,"KONRAD KRÓL");
    }
    QImage image(1024,512,QImage::Format_RGBA8888);image.fill(QColor(255,255,255,0));
    for(int y=0;y<512;++y)for(int x=0;x<512;++x)image.setPixelColor(512+x,y,QColor(255,255,255,qAlpha(m_lettering.pixel(x,y))));
    QPainter p(&image);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.fillRect(0,0,512,512,QColor("#f6f8fc"));p.fillRect(0,0,512,226,QColor("#0c2a5e"));p.fillRect(0,226,512,8,QColor("#d8ee85"));
    p.drawImage(QRect(96,122,320,97),m_lettering,QRect(0,0,512,155));
    QFont f=font(230);const int wide=QFontMetrics(f).horizontalAdvance(number);if(wide>330)f.setPixelSize(230*330/wide);
    p.setFont(f);p.setPen(QColor("#0b1730"));p.drawText(QRect(0,232,512,204),Qt::AlignCenter,number);
    f=font(44,QFont::Bold);f.setLetterSpacing(QFont::PercentageSpacing,106);p.setFont(f);p.setPen(QColor("#0c2a5e"));p.drawText(QRect(0,430,512,50),Qt::AlignCenter,"KONRAD KRÓL");p.end();
    return texture(image,false);
}

void Renderer::updateUniforms(const Scene &scene,float aspect,double seconds)
{
    auto &u=*m_uniforms;const auto &v=scene.view;
    QMatrix4x4 view,projection;projection.perspective(v.fieldOfView,aspect,v.nearPlane,900);view.lookAt(v.eye,v.target,v.up);
    const QMatrix4x4 both=projection*view;
    if(m_first || v.cut)store(u.previousViewProjection,both);else std::memcpy(u.previousViewProjection,u.viewProjection,sizeof(u.viewProjection));
    store(u.viewProjection,both);store(u.inverseViewProjection,both.inverted());
    store(u.camera,v.eye,float(std::fmod(scene.clock,1000.)));
    const float half=std::tan(v.fieldOfView*.00872665f);u.lens[0]=half*aspect;u.lens[1]=half;u.lens[2]=v.nearPlane;u.lens[3]=900;
    m_sunAhead=QVector4D(view.mapVector(m_scenery.sunDirection).normalized(),m_scenery.sunShadows?1.f:0.f);
    float gust=0;
    for(int i=0;i<32;++i) {
        const double x=double(u.windGrid[0])+i/double(u.windGrid[1]);
        const WindSample w=m_animation?m_animation->windAt(m_geometry.distanceAt(std::max(0.,x)),scene.frame.time):WindSample{};
        const double slope=x<0?m_geometry.inrunAngle(m_geometry.inrunLeftAt(std::max(x,m_geometry.start().x()))):m_geometry.landingAngle(x);
        const QVector3D world(float(-w.head*std::cos(slope)),float(w.head*std::sin(slope)),float(w.cross));
        store(u.wind[i],world,world.length());gust=std::max(gust,world.length());
    }
    u.windGrid[2]=float(scene.frame.turbulence);
    m_drift+=seconds*(.4+gust);u.hillEnds[2]=float(std::fmod(m_drift,400.));
    u.marks[3]=float(scene.toBeat);u.hillEnds[3]=float(scene.toAdvance);
    // Spheres that stand in for the body when it darkens the snow below.
    const auto &b=scene.skier.bones;const QVector3D knees=(b[Bone::ShinL].map(Skeleton::joint(Bone::ShinL))+b[Bone::ShinR].map(Skeleton::joint(Bone::ShinR)))*.5f;
    store(u.occluder[0],scene.skier.pelvis,.20f);store(u.occluder[1],scene.skier.chest,.21f);store(u.occluder[2],knees,.17f);
    store(u.occluder[3],b[Bone::BootL].map(Skeleton::joint(Bone::BootL)),.11f);store(u.occluder[4],b[Bone::BootR].map(Skeleton::joint(Bone::BootR)),.11f);store(u.occluder[5],scene.skier.head,.13f);
    // Grooves left by the skis since the landing.
    u.track[3]=0;
    if(m_animation && scene.frame.time>m_animation->landing()) {
        const float first=m_animation->at(m_animation->landing()).position.x(),last=m_animation->at(m_animation->standstill()).position.x(),step=std::max(1.f,(last-first)/15);
        if(!m_trackStarted) { // sampled once per jump
            m_trackStarted=true;double t=m_animation->landing();
            for(int i=0;i<16;++i) {
                while(t<m_animation->standstill() && m_animation->at(t).position.x()<first+step*i)t+=.03;
                u.trackSide[i/4][i%4]=m_animation->at(t).position.z();
            }
        }
        u.track[0]=first;u.track[1]=1/step;u.track[2]=scene.frame.pose.spacing;u.track[3]=scene.frame.position.x();
    }
    const float floods=m_scenery.floodlights;
    for(int i=0;i<int(u.windGrid[3]);++i)store(u.lightColour[i],m_hill->lights[i].colour*floods,m_hill->lights[i].cosInner);
    store(u.sunDirection,m_scenery.sunDirection,m_scenery.sunShadows?1:0);store(u.sunColour,m_scenery.sunColour,floods);
    store(u.skyZenith,m_scenery.zenith,m_scenery.stars);store(u.skyHorizon,m_scenery.horizon,m_scenery.clouds);store(u.skyGlow,m_scenery.glow,m_scenery.gradient);
    const auto &e=m_environment;if(std::abs(e.snow-m_snowShown)>.002f)m_bounceReady=false;
    m_snowShown+=(e.snow-m_snowShown)*float(m_first?1:1-std::exp(-5*seconds));
    const bool rain=e.weather==Environment::Rain;const float mist=m_scenery.mist;
    store(u.nature,QVector3D(m_snowShown,e.plastic?1:0,float(e.season)),rain?1:0);store(u.air,QVector3D((m_scenery.floodlights>.5f?.0016f:.0009f)+mist,(m_scenery.floodlights>.5f?.0030f:.0013f)+mist*.4f,0)
        *std::clamp(std::sqrt(std::tan(v.fieldOfView*.0087266f)/.30f),.40f,1.f),0); // a long lens is fitted with a filter against the haze
    const QVector3D flash=scene.ceremony>=0 && m_ceremony && !scene.reducedMotion?m_ceremony->flash(scene.ceremony):QVector3D();
    store(u.ambientAbove,m_scenery.ambientAbove+flash,m_scenery.hillGlow);store(u.ambientBelow,m_scenery.ambientBelow+flash*.5f,m_scenery.haze);
}

void Renderer::updateParticles(const Scene &scene,double seconds)
{
    const float dt=float(std::clamp(seconds,0.,.05));const QVector3D eye=scene.view.eye;
    const QVector3D cameraVelocity=m_first || scene.view.cut || dt<=0?QVector3D():(eye-m_lastEye)/std::max(dt,1e-3f);m_lastEye=eye;
    const auto &u=*m_uniforms;
    const auto windAt=[&](float x){const float p=std::clamp((x-u.windGrid[0])*u.windGrid[1],0.f,30.999f);const int i=int(p);const float f=p-i;return QVector3D(u.wind[i][0]+(u.wind[i+1][0]-u.wind[i][0])*f,u.wind[i][1]+(u.wind[i+1][1]-u.wind[i][1])*f,u.wind[i][2]+(u.wind[i+1][2]-u.wind[i][2])*f);};
    QVector3D forward=(scene.view.target-eye).normalized();
    const QVector3D low=eye+forward*17-QVector3D(23,13,23),box(46,26,46);
    m_dynamic.resize((m_snow.size()+sprayLimit)*8);
    float *out=m_dynamic.data();
    const auto add=[&](const QVector3D &p,float size,const QVector3D &velocity,float opacity){*out++=p.x();*out++=p.y();*out++=p.z();*out++=size;*out++=velocity.x();*out++=velocity.y();*out++=velocity.z();*out++=opacity;};
    const double t=scene.clock;int n=0;const bool rain=m_environment.weather==Environment::Rain;
    for(auto &f:m_snow) {
        const float phase=float(n++)*1.7f;
        const QVector3D swirl(std::sin(float(t)*1.3f+phase)*.16f,std::sin(float(t)*1.9f+phase*1.3f)*.10f,std::cos(float(t)*1.1f+phase*.7f)*.16f);
        const QVector3D velocity=rain?windAt(f.position.x())*.8f-QVector3D(0,8.2f+f.size*400,0):windAt(f.position.x())*.95f+swirl-QVector3D(0,.32f+f.size*38,0);
        f.position+=velocity*dt;
        for(int a=0;a<3;++a){float &value=f.position[a];const float start=low[a],size=box[a];value-=std::floor((value-start)/size)*size;}
        const QVector3D q=(f.position-low)/23.f-QVector3D(1,.565f,1);
        const float edge=std::clamp(2.6f*(1-std::max(std::abs(q.x()),std::abs(q.z()))),0.f,1.f);
        add(f.position,f.size,velocity-cameraVelocity,(rain?.30f:.55f)*edge);
    }
    // Snow thrown up by the skis.
    const auto &frame=scene.frame;
    if(frame.spray>.02f && frame.phase==Phase::Landed && dt>0) {
        const float turn=frame.pose.heading/57.3f,amount=frame.spray*float(std::min(1.,frame.speed/8.));
        // Snow, or only water shaken off the wet mats.
        const int count=std::min(90,int(amount*(40+std::abs(std::sin(turn))*70)*dt*60*(m_environment.plastic?frame.position.x()<m_geometry.xU()+14?.30f:.04f:1.f)));
        for(int i=0;i<count && m_spray.size()<sprayLimit;++i) {
            const auto &ski=scene.skier.bones[random()<.5f?Bone::SkiL:Bone::SkiR];
            const QVector3D at=ski.map(QVector3D(-1.f+2.2f*random()*(.45f+.55f*std::abs(std::sin(turn))),.01f,.05f*(random()*2-1)));
            const QVector3D along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
            const float side=std::abs(turn)>.3f?(turn>0?-.2f:.2f):random()*2-1;
            const QVector3D velocity=along*float(frame.speed)*(.40f+.45f*random())+QVector3D(random()-.5f,.5f+2.8f*random()*amount+std::abs(std::sin(turn))*1.6f,side*2.4f+(random()-.5f)*1.6f);
            if(m_environment.plastic)m_spray.append({at,velocity*.8f,0,.22f+.30f*random(),.004f+.008f*random()}); // fine drops
            else m_spray.append({at,velocity,0,.5f+.9f*random(),.010f+.035f*random()*random()});
        }
    }
    const bool frost=scene.ceremony<0 && !m_environment.plastic && (m_environment.season==Environment::Winter || m_environment.snow>.5f);
    const QVector3D path(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    const auto often=[&](float rate){const float n=rate*dt;return int(n)+(random()<n-std::floor(n)?1:0);}; // so many in a second
    const auto onSki=[&](float from,float to){return scene.skier.bones[random()<.5f?Bone::SkiL:Bone::SkiR].map(QVector3D(from+(to-from)*random(),.012f,.05f*(random()*2-1)));};
    const auto scatter=[&](float size){return QVector3D(random()-.5f,random()-.5f,random()-.5f)*size;};
    if(frost && dt>0 && m_spray.size()<sprayLimit-60 && !scene.view.cut) {
        const double flying=m_animation?frame.time-m_animation->takeoff():9,landed=m_animation?frame.time-m_animation->landing():9;
        if(frame.phase==Phase::Landed && m_animation) { // the finest snow hangs in the air as a cloud
            const float soft=float(std::exp(-landed*3.2))*std::min(1.f,float(frame.speed)/18.f);
            for(int i=often(260*soft+26*std::min(1.f,float(frame.speed)/20.f)+70*std::min(1.5f,frame.scrape));i>0;--i)
                m_spray.append({onSki(-.95f,.5f),path*float(frame.speed)*(.30f+.35f*random())+QVector3D(0,.35f+1.3f*soft*random(),0)+scatter(1.6f),0,.7f+1.1f*random(),.045f+.06f*random(),3.4f,.10f+.10f*soft,.9f});
        } else if(frame.phase==Phase::Flight && flying<1.1) { // snow from the track falls off the skis
            for(int i=often(float(110*std::exp(-flying*3.4)));i>0;--i)
                m_spray.append({onSki(-1.f,.9f),path*float(frame.speed)*(.80f+.12f*random())+scatter(.9f),0,.35f+.5f*random(),.004f+.009f*random(),1.2f,.6f,3.5f});
        } else if(frame.phase==Phase::Inrun && frame.speed>6) { // ice dust behind the tails
            for(int i=often(float(34*std::min(1.,frame.speed/24)));i>0;--i)
                m_spray.append({onSki(-1.04f,-.8f),path*float(frame.speed)*(.45f+.25f*random())+QVector3D(0,.25f+.5f*random(),0)+scatter(.7f),0,.25f+.30f*random(),.006f+.012f*random(),3.2f,.28f,2.5f});
        }
        // Breath in the frosty air: slow on the beam, quick after the jump.
        const bool waiting=frame.phase==Phase::Waiting,resting=frame.phase==Phase::Finished;
        if(waiting || resting) {
            const double beat=std::sin(scene.clock*(resting?3.1:1.75));
            if(beat>.15)for(int i=often(float(34*beat));i>0;--i) {
                const QVector3D mouth=scene.skier.head+scene.skier.gaze*.055f-scene.skier.up*.075f;
                m_spray.append({mouth+scatter(.012f),scene.skier.gaze*(.75f+.35f*random())-scene.skier.up*.18f+scatter(.16f),0,.8f+.8f*random(),.016f+.010f*random(),6.5f,.085f,-.18f});
            }
        }
    }
    for(int i=0;i<m_spray.size();) {
        auto &s=m_spray[i];s.age+=dt;
        if(s.age>s.life){s=m_spray.last();m_spray.removeLast();continue;}
        const QVector3D wind=windAt(s.position.x());
        s.velocity+=(wind-s.velocity)*std::min(1.f,dt*2.6f);s.velocity.setY(s.velocity.y()-s.weight*dt);s.position+=s.velocity*dt;
        const float ground=float(m_geometry.landingY(std::max(0.f,s.position.x())))+.015f;if(s.position.y()<ground){s.position.setY(ground);s.velocity*=.5f;}
        const float f=s.age/s.life;add(s.position,s.size*(1+s.grow*f),s.velocity-cameraVelocity,s.opacity*(1-f)*std::min(1.f,s.age*25));
        ++i;
    }
    m_dynamic.resize(int(out-m_dynamic.data()));
    if(scene.ceremony>=0 && m_ceremony && !scene.reducedMotion)m_ceremony->particles(scene.ceremony,cameraVelocity,m_dynamic);
    m_flakes.instanceCount=int(m_dynamic.size())/8;
    glBindBuffer(GL_ARRAY_BUFFER,m_flakes.instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(m_dynamic.size())*4,m_dynamic.constData(),GL_STREAM_DRAW);
}

void Renderer::updateTrails(const Scene &scene,double seconds)
{
    m_dynamic.clear();m_trails.count=0;
    if(!scene.windTrails || !m_animation){m_wind.clear();return;}
    const float dt=float(std::clamp(seconds,0.,.05));const double now=scene.frame.time;
    if(m_wind.size()!=trailCount){m_wind.resize(trailCount);for(auto &w:m_wind)w.age=w.life=0;}
    // Threads of air near the jumper, carried by the continuous field of the engine.
    const double middle=std::clamp(double(scene.frame.position.x())+9,6.,m_geometry.xU()-10);
    for(auto &w:m_wind) {
        if(w.age>=w.life || w.points.isEmpty() || std::abs(w.head.x()-middle)>62) {
            const bool fresh=w.life==0;
            w.life=1.5f+1.8f*random();w.age=fresh?w.life*random():0;w.points.clear();
            const double x=std::max(1.,middle+(random()-.42)*74);w.height=.9f+random()*random()*7.5f;
            const float half=m_hill->halfWidth(float(x));
            w.head=QVector3D(float(x),float(m_geometry.landingY(x))+w.height,(random()*2-1)*(half+2.5f));
        }
        // Moves faster than the real air so that its direction can be read during a short flight.
        for(int step=0;step<2;++step) {
            const double x=std::max(0.f,w.head.x()),slope=m_geometry.landingAngle(x);
            const WindSample v=m_animation->windAt(m_geometry.distanceAt(x),now);
            const float flow=2.6f*dt;
            w.head+=QVector3D(float(-v.head*std::cos(slope)),float(v.head*std::sin(slope)),float(v.cross))*flow;
            w.head.setY(w.head.y()+std::sin(float(now)*2.1f+w.height*9+w.head.x()*.25f)*.10f*dt*std::min(3.f,float(std::hypot(v.head,v.cross))));
            w.head.setY(std::max(w.head.y(),float(m_geometry.landingY(std::max(0.f,w.head.x())))+.35f));
        }
        w.age+=dt;
        if(dt>0 && (w.points.isEmpty() || (w.points.last()-w.head).length()>.16f))w.points.append(w.head);
        if(w.points.size()>trailPoints)w.points.removeFirst();
        if(w.points.size()<3)continue;
        const WindSample v=m_animation->windAt(m_geometry.distanceAt(std::max(0.f,w.head.x())),now);
        const float power=float(std::hypot(v.head,v.cross)),share=power>1e-3f?float(v.head)/power:0;
        // Lime: against the jumper, coral: from behind, ice blue: across.
        const QVector3D across(.35f,.66f,1.f),front(.52f,.95f,.20f),back(1.f,.26f,.16f);
        const QVector3D tint=share>=0?across+(front-across)*std::min(1.f,share*1.25f):across+(back-across)*std::min(1.f,-share*1.25f);
        const float life=std::min(1.f,w.age*2.2f)*std::min(1.f,(w.life-w.age)*2.f),opacity=life*std::clamp(.10f+power*.16f,0.f,.62f);
        const int size=int(w.points.size());
        const auto vertex=[&](int i,float side) {
            const QVector3D p=w.points[i],d=(w.points[std::min(size-1,i+1)]-w.points[std::max(0,i-1)]).normalized();const float f=float(i)/(size-1);
            m_dynamic<<p.x()<<p.y()<<p.z()<<side<<d.x()<<d.y()<<d.z()<<(.008f+.018f*f)<<tint.x()<<tint.y()<<tint.z()<<opacity*f*f*(3-2*f);
        };
        for(int i=0;i+1<size;++i){vertex(i,-1);vertex(i,1);vertex(i+1,1);vertex(i,-1);vertex(i+1,1);vertex(i+1,-1);}
    }
    m_trails.count=int(m_dynamic.size())/12;
    glBindBuffer(GL_ARRAY_BUFFER,m_trails.vertices);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(m_dynamic.size())*4,m_dynamic.constData(),GL_STREAM_DRAW);
}

void Renderer::drawWorld(const Scene &scene)
{
    const auto bind=[&](int unit,GLenum kind,GLuint id){glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(kind,id);};
    bind(0,GL_TEXTURE_2D,m_noise);bind(1,GL_TEXTURE_2D_ARRAY,m_lightShadow);bind(2,GL_TEXTURE_2D_ARRAY,m_skierShadow);bind(3,GL_TEXTURE_2D,m_sunShadow);bind(4,GL_TEXTURE_2D,m_atlas);bind(5,GL_TEXTURE_2D,m_bib);
    bind(8,GL_TEXTURE_2D,m_bounce.colour);bind(9,GL_TEXTURE_2D,m_tracks);bind(13,GL_TEXTURE_2D,m_skierCover.colour);
    if(m_detail>0){bind(10,GL_TEXTURE_2D_ARRAY,m_lightShadow);bind(11,GL_TEXTURE_2D_ARRAY,m_skierShadow);bind(12,GL_TEXTURE_2D,m_sunShadow);for(GLuint i=10;i<13;++i)glBindSampler(i,m_plainDepth);}
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    QVector<float> bones(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,scene.skier.bones[std::size_t(i)]);
    STAGE("jumper");
    // The jumper first: everything behind is rejected early.
    if(scene.ceremony>=0 && m_ceremony)drawCeremony(scene);
    else {
    use(m_skier);glUniformMatrix4fv(uniform(m_skier,"bone"),Bone::Count,GL_FALSE,bones.constData());
    bodyForces(m_skier,scene);
    glUniform3f(uniform(m_skier,"accent"),.64f,.84f,.18f);
    // Details smaller than a pixel are left out: the body is this many pixels tall.
    const float tall=1.8f*m_renderSize.height()*.5f/std::tan(scene.view.fieldOfView*.00872665f)/std::max(.1f,(scene.skier.pelvis-scene.view.eye).length());
    const auto &skier=tall<260 && !scene.view.firstPerson?m_distantSkier:m_skierMesh;
    glBindVertexArray(skier.vao);glDrawElements(GL_TRIANGLES,skier.count,GL_UNSIGNED_INT,nullptr);
    }
    STAGE("structures");use(m_object);for(const auto *b:{&m_beam,&m_structures}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    STAGE("flags");use(m_flag);glBindVertexArray(m_flags.vao);glDrawElementsInstanced(GL_TRIANGLES,m_flags.count,GL_UNSIGNED_INT,nullptr,m_flags.instanceCount);
    STAGE("crowd");drawCrowd(scene);
    STAGE("trees");use(m_tree);bind(4,GL_TEXTURE_2D,m_needles);glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    for(const auto &b:m_visibleTrees){glBindVertexArray(b.vao);glDrawElementsInstanced(GL_TRIANGLES,b.count,GL_UNSIGNED_INT,nullptr,b.instanceCount);}
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    // The ground is expensive, so whatever hides it comes first.
    STAGE("ground");use(m_ground);set(m_ground,"trackArea",{1/HillScene::tracksWidth,1/m_hill->tracksLength,0,0});for(const auto *b:{&m_landing,&m_terrain}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    STAGE("sky");use(m_sky);bind(4,GL_TEXTURE_2D,m_panorama);set(m_sky,"panoramaRange",{HillScene::panoramaLow,HillScene::panoramaHigh,0,0});glDepthMask(GL_FALSE);screen();
    const GLenum colour=GL_COLOR_ATTACHMENT0;glDrawBuffers(1,&colour);glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    STAGE("particles");if(m_trails.count>0){use(m_ribbon);glBindVertexArray(m_trails.vao);glDrawArrays(GL_TRIANGLES,0,m_trails.count);}
    use(m_particle);const float h=m_renderSize.height()*.5f;
    set(m_particle,"lens",{m_renderSize.width()*.5f,h,m_environment.weather==Environment::Rain?.022f:.009f,h/std::tan(scene.view.fieldOfView*.00872665f)});
    if(scene.ceremony>=0 && m_ceremony){const auto tints=m_ceremony->palette();glUniform4fv(uniform(m_particle,"tint"),Ceremony::tints,reinterpret_cast<const float *>(tints.constData()));}
    glBindVertexArray(m_flakes.vao);glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,m_flakes.instanceCount);
    glDisable(GL_BLEND);glDepthMask(GL_TRUE);
}

void Renderer::startTimer()
{
#ifndef JUMP3D_PROFILE
    constexpr GLenum elapsed=0x88BF; // GL_TIME_ELAPSED
    if(m_timerUsed[m_timerIndex]) {
        GLuint ready=0;glGetQueryObjectuiv(m_timer[m_timerIndex],GL_QUERY_RESULT_AVAILABLE,&ready);
        if(ready){GLuint ns=0;glGetQueryObjectuiv(m_timer[m_timerIndex],GL_QUERY_RESULT,&ns);m_gpuMilliseconds=m_gpuMilliseconds<=0?ns*1e-6:m_gpuMilliseconds*.9+ns*1e-7;m_timerUsed[m_timerIndex]=false;}
    }
    if(!m_timerUsed[m_timerIndex]){glBeginQuery(elapsed,m_timer[m_timerIndex]);m_measuring=true;}
#endif
}

void Renderer::stopTimer()
{
#ifndef JUMP3D_PROFILE
    if(m_measuring){glEndQuery(0x88BF);m_timerUsed[m_timerIndex]=true;m_timerIndex=(m_timerIndex+1)%4;m_measuring=false;}
#endif
}

Picture Renderer::renderShared(const Scene &scene,QSize size,double seconds,int shown,int waiting)
{
    if(!m_hill || size.isEmpty())return {};
    int next=0;while(next<outputs-1 && (next==shown || next==waiting || next==m_lastOutput))++next;
    Output &o=m_outputs[next];
    if(o.target.width!=size.width() || o.target.height!=size.height()){release(o.target);o.target=target(size.width(),size.height(),GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE);}
    startTimer();draw(scene,size,seconds,o.target);stopTimer();STAGE(nullptr);
    if(o.done)glDeleteSync(o.done);
    o.done=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);glBindVertexArray(0);glFlush();
    // While the card draws this picture, the previous one can be handed over as soon as it is ready.
    const int ready=m_lastOutput>=0?m_lastOutput:next;m_lastOutput=next;
    Output &p=m_outputs[ready];
    if(p.done)for(int i=0;i<20 && glClientWaitSync(p.done,GL_SYNC_FLUSH_COMMANDS_BIT,50000000)==GL_TIMEOUT_EXPIRED;++i){}
    Picture picture;picture.texture=p.target.colour;picture.slot=ready;picture.size=QSize(p.target.width,p.target.height);return picture;
}

QImage Renderer::render(const Scene &scene,QSize size,double seconds,bool wait)
{
    if(!m_hill || size.isEmpty())return {};
    Output &o=m_outputs[0];
    if(o.target.width!=size.width() || o.target.height!=size.height()){release(o.target);o.target=target(size.width(),size.height(),GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE);}
    startTimer();draw(scene,size,seconds,o.target);

    STAGE("readback");
    // Asynchronous read-back through a ring of pixel buffers.
    const int current=m_readbackIndex,other=(current+1)%readbacks;const qsizetype bytes=qsizetype(size.width())*size.height()*4;
    glBindBuffer(GL_PIXEL_PACK_BUFFER,m_readback[current]);
    if(m_readbackSize[current]!=size){glBufferData(GL_PIXEL_PACK_BUFFER,GLsizeiptr(bytes),nullptr,GL_STREAM_READ);m_readbackSize[current]=size;}
    glPixelStorei(GL_PACK_ALIGNMENT,4);glReadBuffer(GL_COLOR_ATTACHMENT0);glReadPixels(0,0,size.width(),size.height(),GL_BGRA,GL_UNSIGNED_BYTE,nullptr);
    stopTimer();
    m_readbackIndex=other;
    const int ready=wait?current:other;QImage image;
    if(m_readbackSize[ready]==size) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER,m_readback[ready]);
        if(const void *data=glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,GLsizeiptr(bytes),GL_MAP_READ_BIT)) {
            image=QImage(size,QImage::Format_RGB32);std::memcpy(image.bits(),data,std::size_t(bytes));glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);glBindVertexArray(0);glFlush();STAGE(nullptr);
    return image;
}

void Renderer::draw(const Scene &scene,QSize size,double seconds,Target &output)
{
    const auto &wanted=Scenery::byId(scene.scenery);const bool hour=wanted.id!=m_scenery.id || !m_sunReady;
    if(scene.environment.weather!=m_environment.weather)weather(scene.environment.weather);
    if(hour || scene.environment!=m_environment) {
        m_environment=scene.environment;m_scenery=wanted.in(m_environment);m_bounceReady=false;
        if(hour){renderSunShadow();m_first=true;}
    }
    if(m_wantedDetail!=m_detail && m_wantedDetail!=m_refusedDetail){QString error;if(!compile(m_wantedDetail,error)){qWarning("3D detail: %s",qPrintable(error));m_refusedDetail=m_wantedDetail;}}
    resize(size);paintBib(scene.number);placeBeam(m_animation?m_animation->script().gate:m_geometry.certificate().gates/2);
    m_dynamic.resize(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(m_dynamic.data()+i*16,scene.skier.bones[std::size_t(i)]);
    updateUniforms(scene,float(size.width())/size.height(),seconds);
    STAGE("jumper shadows");renderSkierShadows(scene);STAGE("other");
    selectTrees(scene);selectCrowd(scene,seconds);updateParticles(scene,seconds);updateTrails(scene,seconds);
    glBindBuffer(GL_UNIFORM_BUFFER,m_uniformBuffer);glBufferSubData(GL_UNIFORM_BUFFER,0,sizeof(Uniforms),m_uniforms.get());glBindBufferBase(GL_UNIFORM_BUFFER,0,m_uniformBuffer);
    if(!m_bounceReady)renderBounce();

    const int w=m_renderSize.width(),h=m_renderSize.height();const GLenum both[]{GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
    glBindFramebuffer(GL_FRAMEBUFFER,m_multisample);const bool beams=m_scenery.haze>.01f || m_detail>0;glDrawBuffers(beams?2:1,both); // only the haze asks how far everything is
    glViewport(0,0,w,h);STAGE("clear");glClear(GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT);glEnable(GL_MULTISAMPLE);
    drawWorld(scene);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    if(m_detail>0)resolve(w,h);
    else {STAGE("resolve");glBindFramebuffer(GL_READ_FRAMEBUFFER,m_multisample);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,m_resolved);glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);}

    const auto bind=[&](int unit,GLuint id){glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(GL_TEXTURE_2D,id);};
    const bool joined=beams && m_rawHaze.fbo;glBindFramebuffer(GL_FRAMEBUFFER,joined?m_rawHaze.fbo:m_haze.fbo);glViewport(0,0,m_haze.width,m_haze.height);
    STAGE("haze");if(beams){glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,m_multisampleAway);use(m_scatter);screen();}else {glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);}
    if(joined){glBindFramebuffer(GL_FRAMEBUFFER,m_haze.fbo);use(m_settle);bind(4,m_rawHaze.colour);screen();}
    // Glow around lamps and bright snow.
    STAGE("bloom");use(m_shrink);GLuint source=m_resolvedColour;float sw=float(w),sh=float(h);
    for(int i=0;i<m_bloom.size();++i) {
        const auto &t=m_bloom[i];glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glViewport(0,0,t.width,t.height);bind(4,source);
        set(m_shrink,"texel",{1/sw,1/sh,i==0?1.f:0.f,0});screen();source=t.colour;sw=float(t.width);sh=float(t.height);
    }
    use(m_grow);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
    for(int i=int(m_bloom.size())-1;i>0;--i) {
        const auto &from=m_bloom[i],&to=m_bloom[i-1];glBindFramebuffer(GL_FRAMEBUFFER,to.fbo);glViewport(0,0,to.width,to.height);bind(4,from.colour);
        set(m_grow,"texel",{1.f/from.width,1.f/from.height,.92f,0});screen();
    }
    glDisable(GL_BLEND);
    STAGE("final");glBindFramebuffer(GL_FRAMEBUFFER,output.fbo);glViewport(0,0,output.width,output.height);use(m_final);
    bind(4,m_resolvedColour);bind(6,m_bloom.isEmpty()?0:m_bloom.first().colour);bind(7,m_haze.colour);
    set(m_final,"settings",{scene.reducedMotion || m_first || scene.view.cut?0.f:m_shutter,m_scenery.exposure,.42f,std::clamp(1.15f-.75f*m_scale,.25f,.8f)});set(m_final,"texel",{1.f/m_haze.width,1.f/m_haze.height,float(w),float(h)});set(m_final,"modes",{m_scale<.995f?1.f:0.f,beams?joined?2.f:1.f:0.f,0,0});screen();
    glDepthMask(GL_TRUE);m_first=false;
}

}
