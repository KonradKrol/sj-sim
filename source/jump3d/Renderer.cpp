#include "Renderer.h"
#include "Surroundings.h"
#include <QColor>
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
#ifndef GL_CLAMP_TO_BORDER
#define GL_CLAMP_TO_BORDER 0x812D
#endif

namespace Jump3D {
namespace {
constexpr int lightShadowSize=1024,sunShadowSize=4096,skierShadowSize=768,skierCoverSize=64,sunLayer=HillScene::maximumLights;
constexpr GLint shadowDepth=0x81A5;     // GL_DEPTH_COMPONENT16: centimetres at the ranges of the shadow maps
constexpr int pieceCorners=768; // of one piece of a large mesh that is drawn or left out as a whole
constexpr GLenum packedColour=0x8C3A; // GL_R11F_G11F_B10F: half the memory, enough for soft light
constexpr int treeSteps=128,snowCount=5200,sprayLimit=5200,trailCount=64,trailPoints=26;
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
    float track[4],trackSide[64][4],nature[4],air[4],lightsAt[8][4];
    float bounceArea[4],lens[4],skierRange[4][4],shift[4],cameraBefore[4],backwards[16],storm[4],weather[4],sea[4],bolt[4],valley[4],snowLie[4];
};

Renderer::Renderer():m_uniforms(std::make_unique<Uniforms>()) {std::memset(m_uniforms.get(),0,sizeof(Uniforms));}

Renderer::~Renderer()
{
    if(!m_initialized)return;
    for(auto *buffer:{&m_heldThings,&m_terrain,&m_landing,&m_structures,&m_trees[0],&m_trees[1],&m_trees[2],&m_trees[3],&m_trees[4],&m_trees[5],&m_visibleTrees[0],&m_visibleTrees[1],&m_visibleTrees[2],&m_visibleTrees[3],&m_visibleTrees[4],&m_visibleTrees[5],&m_flags,&m_skierMesh,&m_distantSkier,&m_flakes,&m_trails,&m_beam,&m_spectators[0],&m_spectators[1],&m_spectators[2],&m_spectators[3],&m_spectators[4],&m_spectators[5],&m_handFlags,&m_podium,&m_banners})release(*buffer);
    for(GLuint p:{m_ground,m_object,m_heldObject,m_tree,m_flag,m_skier,m_sky,m_particle,m_ribbon,m_depth,m_treeDepth,m_treePlaces,m_skierDepth,m_scatter,m_settle,m_cover,m_spread,m_shrink,m_grow,m_final,m_meter,m_crowd,m_crowdFlag,m_crowdFaces,m_banner,m_bounceProgram,m_distance,m_occlusion,m_soften,m_resolve,m_gather,m_join,m_skierSmall})if(p)glDeleteProgram(p);
    const GLuint textures[]{m_partnerBib,m_noise,m_atlas,m_needles,m_bib,m_panorama,m_lightShadow,m_sunShadow,m_skierShadow,m_nations,m_places,m_hoisted,m_tracks,m_land,m_photo,m_valley,m_panoramaSun,m_worldTextures[0],m_worldTextures[1],m_worldTextures[2],m_worldTextures[3]};
    glDeleteTextures(GLsizei(sizeof(textures)/sizeof(textures[0])),textures);
    const GLuint fbos[]{m_world,m_shadowFbo};glDeleteFramebuffers(2,fbos);
    release(m_bounce);for(auto &t:m_near)release(t);release(m_small);for(auto &t:m_distances)release(t);for(auto &t:m_memory)release(t);for(auto &t:m_figure)release(t);glDeleteTextures(2,m_figureExtra);
    if(m_plainDepth)glDeleteSamplers(1,&m_plainDepth);
    if(m_softNoise)glDeleteSamplers(1,&m_softNoise);
    release(m_haze);release(m_rawHaze);release(m_measured);release(m_coarse);release(m_skierCover);for(auto &o:m_outputs){release(o.target);if(o.done)glDeleteSync(o.done);}for(auto &t:m_bloom)release(t);
    glDeleteQueries(4,m_timer);glDeleteBuffers(1,&m_uniformBuffer);glDeleteBuffers(readbacks,m_readback);glDeleteVertexArrays(1,&m_emptyVao);
}

GLuint Renderer::program(const QByteArray &vertex,const QByteArray &fragment,const QByteArray &defines,QString &error)
{
    static const QByteArray common=resource("common.glsl"),lighting=resource("lighting.glsl");
    const auto compile=[&](GLenum type,const QByteArray &name)->GLuint {
        const QByteArray header="#version 330 core\n#extension GL_ARB_texture_gather : enable\n"+(defines.contains("DETAIL")?QByteArray():QByteArray("#define DETAIL 0\n"))+(type==GL_VERTEX_SHADER?QByteArray("#define VERTEX\n"):QByteArray())+defines+common+(name.contains("particle.vert") || type==GL_FRAGMENT_SHADER || name.contains("tree.vert") || name.contains("crowd.vert") || name.contains("banner.vert")?lighting:QByteArray())+"\n#line 1\n";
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
    const std::pair<const char *,int> samplers[]{{"noiseMap",0},{"softNoise",18},{"lightShadow",1},{"skierShadow",2},{"skierCover",13},{"sunShadow",3},{"atlas",4},{"panorama",4},{"needles",4},{"bib",5},{"scene",4},{"bloom",6},{"haze",14},{"source",4},{"distances",15},{"nations",4},
        {"bounceMap",8},{"trackMap",9},{"coverMap",7},{"photoMap",5},{"valleyLight",16},{"panoramaSun",17},{"lightDepth",10},{"skierDepth",11},{"sunDepth",12},{"distanceMap",4},{"colours",4},{"infos",5},{"depths",6},{"occlusion",7},{"before",5},{"past",6},{"motion",7},{"distant",5},{"figure",7},{"ahead",6},{"meter",9}};
    for(const auto &s:samplers){const GLint at=glGetUniformLocation(result,s.first);if(at>=0)glUniform1i(at,s.second);}
    return result;
}

#ifdef JUMP3D_PROFILE
void Renderer::stage(const char *name)
{
    // The card notes the time between the stages without stopping, so that they overlap as they do in the game.
    using Counter=void (QOPENGLF_APIENTRYP)(GLuint,GLenum);using Result=void (QOPENGLF_APIENTRYP)(GLuint,GLenum,quint64 *);
    static const auto counter=reinterpret_cast<Counter>(QOpenGLContext::currentContext()->getProcAddress("glQueryCounter"));
    static const auto result=reinterpret_cast<Result>(QOpenGLContext::currentContext()->getProcAddress("glGetQueryObjectui64v"));
    static QVector<std::pair<const char *,GLuint>> notes[3];static int frame=0,n=0;auto &now=notes[frame%3];
    GLuint id=0;glGenQueries(1,&id);counter(id,0x8E28);now.append({name,id});if(name)return;
    ++frame;auto &old=notes[frame%3];quint64 last=0;const char *what=nullptr;
    for(const auto &o:old) {
        quint64 t=0;result(o.second,GL_QUERY_RESULT,&t);glDeleteQueries(1,&o.second);
        if(what){bool found=false;for(auto &p:profileTimes)if(p.first==what){p.second+=double(t-last)/1e6;found=true;}if(!found)profileTimes.append({what,double(t-last)/1e6});}
        what=o.first;last=t;
    }
    old.clear();
    if(++n%60==0){double all=0;for(auto &t:profileTimes){qInfo().nospace()<<"  "<<t.first<<" "<<QString::number(t.second/60,'f',2)<<" ms";all+=t.second/60;t.second=0;}qInfo()<<"  total"<<all;}
}
#endif
void Renderer::use(GLuint p) {glUseProgram(p);}
GLint Renderer::uniform(GLuint p,const char *name)
{
    const std::pair<GLuint,const char *> key{p,name};for(const auto &l:m_locations)if(l.first==key)return l.second;
    m_locations.append({key,glGetUniformLocation(p,name)});return m_locations.last().second;
}
void Renderer::set(GLuint p,const char *name,const QVector4D &v) {glUniform4f(uniform(p,name),v.x(),v.y(),v.z(),v.w());}
void Renderer::bind(int unit,GLuint id,GLenum kind) {glActiveTexture(GLenum(GL_TEXTURE0+unit));glBindTexture(kind,id);}
void Renderer::screen() {glBindVertexArray(m_emptyVao);glDrawArrays(GL_TRIANGLES,0,3);}

GLuint Renderer::texture(const QImage &image,bool repeat,bool mipmaps,float anisotropy)
{
    const QImage data=image.convertToFormat(QImage::Format_RGBA8888);GLuint id=0;glGenTextures(1,&id);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,data.width(),data.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,data.constBits());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,mipmaps?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
    if(mipmaps)glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameterf(GL_TEXTURE_2D,0x84FE,anisotropy); // anisotropic filtering where available
    glTexParameterf(GL_TEXTURE_2D,0x8501,m_fineness); // GL_TEXTURE_LOD_BIAS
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
    glGenVertexArrays(1,&m_emptyVao);glGenBuffers(1,&m_uniformBuffer);glGenBuffers(readbacks,m_readback);glGenQueries(4,m_timer);glGenFramebuffers(1,&m_shadowFbo);
    glBindBuffer(GL_UNIFORM_BUFFER,m_uniformBuffer);glBufferData(GL_UNIFORM_BUFFER,sizeof(Uniforms),nullptr,GL_DYNAMIC_DRAW);glBindBufferBase(GL_UNIFORM_BUFFER,0,m_uniformBuffer);
    m_sky=program("screen.vert","sky.frag",{},error);m_bounceProgram=program("bounce.vert","bounce.frag",{},error);
    m_particle=program("particle.vert","particle.frag",{},error);m_ribbon=program("ribbon.vert","ribbon.frag",{},error);
    m_depth=program("depth.vert","empty.frag",{},error);m_treeDepth=program("tree.vert","tree.frag","#define DEPTH\n",error);m_skierDepth=program("skier.vert","empty.frag","#define DEPTH\n",error);
    m_distance=program("screen.vert","distance.frag",{},error);m_soften=program("screen.vert","soften.frag",{},error);m_settle=program("screen.vert","settle.frag",{},error);
    m_cover=program("screen.vert","cover.frag",{},error);m_spread=program("screen.vert","spread.frag",{},error);m_gather=program("screen.vert","gather.frag",{},error);m_join=program("screen.vert","figure.frag",{},error);
    m_meter=program("screen.vert","meter.frag",{},error);m_shrink=program("screen.vert","shrink.frag",{},error);m_grow=program("screen.vert","grow.frag",{},error);m_final=program("final.vert","final.frag",{},error);
    if(!error.isEmpty() || !compile(0,error))return false;
    glGenSamplers(1,&m_plainDepth);
    for(const GLenum p:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glSamplerParameteri(m_plainDepth,p,GL_NEAREST);
    for(const GLenum p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glSamplerParameteri(m_plainDepth,p,GL_CLAMP_TO_EDGE);
    glSamplerParameteri(m_plainDepth,GL_TEXTURE_COMPARE_MODE,GL_NONE);
    glGenSamplers(1,&m_softNoise);glSamplerParameteri(m_softNoise,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glSamplerParameteri(m_softNoise,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    for(const GLenum p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glSamplerParameteri(m_softNoise,p,GL_REPEAT);
    glSamplerParameterf(m_softNoise,GL_TEXTURE_MIN_LOD,3);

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
    weather(m_environment);
    return glGetError()==GL_NO_ERROR || true;
}

bool Renderer::compile(int detail,QString &error)
{
    const QByteArray level="#define DETAIL "+QByteArray::number(detail)+"\n",cloth=level+"#define FLAG\n";
    struct Wanted {GLuint *to;const char *vertex,*fragment;QByteArray defines;};
    const Wanted all[]{{&m_ground,"ground.vert","ground.frag",level+"#define SNOW\n"},{&m_object,"object.vert","object.frag",level},{&m_heldObject,"object.vert","object.frag",level+"#define HELD\n"},{&m_tree,"tree.vert","tree.frag",level},{&m_treePlaces,"tree.vert","tree.frag",level+"#define PLACES\n"},{&m_flag,"flag.vert","flag.frag",level},
        {&m_crowd,"crowd.vert","crowd.frag",level},{&m_crowdFlag,"crowd.vert","crowd.frag",cloth},{&m_crowdFaces,"crowd.vert","crowd.frag",level+"#define FACES\n"},{&m_banner,"banner.vert","crowd.frag",cloth},{&m_skier,"skier.vert","skier.frag",level+"#define CONTACTS\n"},{&m_skierSmall,"skier.vert","skier.frag",level+"#define SMALL\n"},
        {&m_scatter,"screen.vert","scatter.frag",level},{&m_resolve,"screen.vert","resolve.frag",level+"#define CONTACTS\n"},{&m_occlusion,"screen.vert","occlusion.frag",level}};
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
    describe(&mesh);glBindVertexArray(0);
    if(b.count>=pieceCorners*8)for(int from=0;from<b.count;from+=pieceCorners) {
        Piece p{{1e9f,1e9f,1e9f},{-1e9f,-1e9f,-1e9f}};
        for(int i=from;i<std::min(b.count,from+pieceCorners);++i)for(int a=0;a<3;++a) {
            const float v=mesh.vertices[int(mesh.indices[i])].position[a];p.low[a]=std::min(p.low[a],v);p.high[a]=std::max(p.high[a],v);
        }
        b.pieces.append(p);
    }
    return b;
}

// Pieces of the land and of the buildings that lie beside or behind the picture are not sent to the card at all.
void Renderer::look(Buffer &b)
{
    b.seen.clear();if(b.pieces.isEmpty()){b.seen.append({0,b.count});return;}
    const float *m=m_uniforms->viewProjection;float side[5][4]; // left, right, below, above and behind
    for(int i=0;i<4;++i){const float w=m[i*4+3];side[0][i]=w+m[i*4];side[1][i]=w-m[i*4];side[2][i]=w+m[i*4+1];side[3][i]=w-m[i*4+1];side[4][i]=w+m[i*4+2];}
    for(int n=0;n<b.pieces.size();++n) {
        const auto &p=b.pieces[n];bool in=true;
        for(int s=0;s<5 && in;++s){float most=side[s][3];for(int a=0;a<3;++a)most+=std::max(side[s][a]*p.low[a],side[s][a]*p.high[a]);in=most>-.01f;}
        if(!in)continue;
        const int from=n*pieceCorners,count=std::min(pieceCorners,b.count-from);
        if(!b.seen.isEmpty() && b.seen.last().first+b.seen.last().second==from)b.seen.last().second+=count;else b.seen.append({from,count});
    }
}

void Renderer::drawSeen(const Buffer &b)
{
    glBindVertexArray(b.vao);
    for(const auto &s:b.seen)glDrawElements(GL_TRIANGLES,s.second,GL_UNSIGNED_INT,reinterpret_cast<const void *>(quintptr(s.first)*4));
}

void Renderer::weather(const Environment &environment)
{
    const auto air=environment.felt();
    m_snow.resize(int(snowCount*air.fall));m_veils.resize(air.drift>0?420:air.pour>=1?170:0);
    for(auto &v:m_veils){v.position=QVector3D(random()*64,random(),random()*64);v.size=.35f+.75f*random();}
    for(auto &f:m_snow) {
        f.position=QVector3D(random()*46,random()*26,random()*46);
        f.size=air.size*(air.wet?.0022f+.0012f*random():.0035f+.0065f*random()*random());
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
    // Keep the entire run clear, including the part the athlete has yet to reach.
    // In plan view this is the triangle between the camera and both ends of the hill.
    const bool tracking=m_animation && scene.ceremony<0 && !scene.view.firstPerson;
    if(!tracking || scene.view.cut)m_treeHidden.clear();
    m_nextTreeHidden.clear();
    const float start=float(m_geometry.start().x()),end=float(m_geometry.xEnd());
    const float side=eye.z()<0?-1.f:1.f,depth=std::abs(eye.z());
    const float left=eye.x()-start,right=end-eye.x();
    const float leftLength=std::hypot(left,depth),rightLength=std::hypot(right,depth);
    const auto inPath=[&](float x,float z,float margin) {
        z*=side;
        return z>=-margin && z<=depth+margin && x>=std::min(start,eye.x())-margin && x<=std::max(end,eye.x())+margin
            && depth*(x-start)-z*left>=-margin*leftLength
            && depth*(end-x)-z*right>=-margin*rightLength;
    };
    const auto hidden=[&](const TreeInstance &t) {
        if(!tracking)return false;
        // Decide as a crown enters the frame. Never pop a trunk back into a moving shot.
        const auto previous=m_treeHidden.constFind(&t);
        const bool hide=previous!=m_treeHidden.constEnd()?previous.value():inPath(t.x,t.z,5.f+t.scale*.32f);
        m_nextTreeHidden.insert(&t,hide);
        return hide;
    };
    for(auto &order:m_treeOrder)order.clear();
    int count[4][treeSteps]{};
    constexpr float plain=150; // further away a few triangles are enough for the trees of the groves
    for(const auto *list:{&m_hill->nearTrees,&m_hill->farTrees})for(const auto &t:*list) {
        const float r=t.scale*.56f,x=t.x,y=t.y+t.scale*.5f,z=t.z;
        const float w=m[3]*x+m[7]*y+m[11]*z+m[15];if(w<-r)continue;
        if(std::abs(m[0]*x+m[4]*y+m[8]*z+m[12])>w+r*widest || std::abs(m[1]*x+m[5]*y+m[9]*z+m[13])>w+r*tallest)continue;
        if(hidden(t))continue;
        const float farOff=(QVector3D(x,y,z)-eye).length();const int detail=(farOff<52?0:1)+(t.leafy()?2:0),step=std::min(treeSteps-1,int(farOff*.25f));
        m_treeOrder[detail].append({step,&t});++count[detail][step];
    }
    // The groves of the valley: simple trees, but the usual ones where a flying camera comes close.
    m_chosenTrees[4].clear();m_chosenTrees[5].clear();
    QVector<std::pair<float,const HillScene::Grove *>> order;for(const auto &g:m_hill->groves)order.append({(g.middle-eye).lengthSquared(),&g});
    std::sort(order.begin(),order.end(),[](const auto &a,const auto &b){return a.first<b.first;});
    for(const auto &o:order) {
        const auto &g=*o.second;
        const QVector3D &p=g.middle;const float w=m[3]*p.x()+m[7]*p.y()+m[11]*p.z()+m[15];if(w<-g.reach)continue;
        if(std::abs(m[0]*p.x()+m[4]*p.y()+m[8]*p.z()+m[12])>w+g.reach*widest || std::abs(m[1]*p.x()+m[5]*p.y()+m[9]*p.z()+m[13])>w+g.reach*tallest)continue;
        const bool close=(p-eye).length()<g.reach+plain;
        if(!close && (!tracking || !inPath(p.x(),p.z(),g.reach+12.f))){m_chosenTrees[4]+=g.needles;m_chosenTrees[5]+=g.leaves;continue;}
        for(const auto *list:{&g.needles,&g.leaves})for(const auto &t:*list) {
            if(hidden(t))continue;
            const float farOff=(QVector3D(t.x,t.y+t.scale*.5f,t.z)-eye).length();const bool leafy=list==&g.leaves;
            if(farOff>plain){m_chosenTrees[leafy?5:4].append(t);continue;}
            const int detail=(farOff<52?0:1)+(leafy?2:0),step=std::min(treeSteps-1,int(farOff*.25f));m_treeOrder[detail].append({step,&t});++count[detail][step];
        }
    }
    m_treeHidden.swap(m_nextTreeHidden);
    // The twigs of the fall line. Where the skis have crossed it they lie in the snow.
    m_trodden.clear();if(!m_environment.plastic)m_trodden=m_hill->twigs;
    const bool crossed=scene.frame.phase!=Phase::Waiting && scene.ceremony<0;
    for(auto &t:m_trodden) {
        if(crossed && t.x<scene.frame.position.x()+1.2f && std::abs(t.z-scene.frame.position.z())<.34f && scene.frame.phase!=Phase::Inrun){t.lean=(t.lean<0?-1.f:1.f)*2.6f;t.scale*=.45f;}
        const float w=m[3]*t.x+m[7]*t.y+m[11]*t.z+m[15],farOff=(QVector3D(t.x,t.y,t.z)-eye).length();
        if(w<.1f || farOff>150 || std::abs(m[0]*t.x+m[4]*t.y+m[8]*t.z+m[12])>w+widest)continue;
        const int detail=farOff<9?0:1,step=std::min(treeSteps-1,int(farOff*.25f));m_treeOrder[detail].append({step,&t});++count[detail][step];
    }
    // From the nearest to the furthest: hidden branches are rejected without drawing them.
    for(int i=0;i<4;++i) {
        int at=0;for(int &c:count[i]){const int here=c;c=at;at+=here;}
        m_chosenTrees[i].resize(at);auto *sorted=m_chosenTrees[i].data();for(const auto &e:m_treeOrder[i])sorted[count[i][e.first]++]=*e.second;
    }
    for(int i=0;i<6;++i) {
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
    const float wanted=scene.ceremony>=0?float(.86+.14*std::sin(scene.ceremony*.7)):scene.joy>=0?scene.joy:float(excitement(m_animation,scene.frame,scene.toBeat)),dt=float(std::clamp(seconds,0.,.1));
    m_cheer=m_first || scene.view.cut?m_cheer+(wanted-m_cheer)*.5f:m_cheer+(wanted-m_cheer)*(1-std::exp(-dt*(wanted>m_cheer?3.6f:1.1f)));
    const float hands=scene.ceremony>=0 || applauds(m_animation,scene.frame)?1.f:0.f;
    m_applause=m_first || scene.view.cut?hands:m_applause+(hands-m_applause)*(1-std::exp(-dt*6));
    m_cheerStep=scene.view.cut?0:dt*(.75f+.45f*m_cheer);m_cheerClock=std::fmod(m_cheerClock+m_cheerStep,600.);
    const float *m=m_uniforms->viewProjection;const QVector3D eye=scene.view.eye;
    const float widest=std::max(std::abs(m[0])+std::abs(m[4])+std::abs(m[8]),1.f),tallest=std::max(std::abs(m[1])+std::abs(m[5])+std::abs(m[9]),1.f);
    const float lens=1/std::tan(scene.view.fieldOfView*.00872665f); // a long lens brings distant people near
    m_present=std::min<int>(int(m_people.size()),int(std::lround(m_people.size()*turnout(scene.crowd).full)));
    // Nobody stands right before a fan: the way to the hill stays free, wherever the head is turned.
    const bool among=scene.peopleFrom<2;const float hillX=float(m_geometry.certificate().n)*.6f-eye.x(),hillZ=-eye.z(),hillFar=std::max(1.f,std::hypot(hillX,hillZ));
    for(int i=0;i<m_present;++i) {
        const auto &p=m_people[i];constexpr float r=1.9f;const float x=p.x,y=p.y+1.1f,z=p.z,w=m[3]*x+m[7]*y+m[11]*z+m[15];if(w<-r)continue;
        if(std::abs(m[0]*x+m[4]*y+m[8]*z+m[12])>w+r*widest || std::abs(m[1]*x+m[5]*y+m[9]*z+m[13])>w+r*tallest)continue;
        const float farOff=(QVector3D(x,y,z)-eye).length()/lens;
        if(among) {
            const float dx=x-eye.x(),dz=z-eye.z(),off=std::hypot(dx,dz);
            if(off<1.9f && p.y+1.62f>eye.y()-.22f && dx*hillX+dz*hillZ>.72f*off*hillFar)continue;
        }
        // Whoever is seen from close has a face, hands and clothes of their own.
        m_chosenPeople[farOff<.75f?4:farOff<(among?1.7f:1.4f)?5:farOff<(among?9.f:6.f)?6:farOff<15?0:farOff<48?1:2].append(p);
        if(p.carries>.5f && p.team>=0)m_chosenPeople[3].append(p);
    }
    for(int i=4;i<7;++i)std::sort(m_chosenPeople[i].begin(),m_chosenPeople[i].end(),[&](const Spectator &a,const Spectator &b){return (QVector3D(a.x,a.y,a.z)-eye).lengthSquared()<(QVector3D(b.x,b.y,b.z)-eye).lengthSquared();});
    Buffer *buffers[]{&m_spectators[0],&m_spectators[1],&m_spectators[2],&m_handFlags,&m_spectators[3],&m_spectators[4],&m_spectators[5]};
    for(int i=0;i<7;++i) {
        buffers[i]->instanceCount=int(m_chosenPeople[i].size());if(m_chosenPeople[i].isEmpty())continue;
        glBindBuffer(GL_ARRAY_BUFFER,buffers[i]->instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(m_chosenPeople[i].size())*GLsizeiptr(sizeof(Spectator)),m_chosenPeople[i].constData(),GL_STREAM_DRAW);
    }
}

void Renderer::drawCrowd(const Scene &scene)
{
    if(scene.crowd<=0 || m_people.isEmpty())return;
    for(GLuint program:{m_crowdFaces,m_crowd,m_crowdFlag}) { // the closest first: they hide the others
        if(program==m_crowdFaces && m_chosenPeople[4].isEmpty() && m_chosenPeople[5].isEmpty() && m_chosenPeople[6].isEmpty())continue;
        if(program==m_crowdFlag && (!m_nations || m_chosenPeople[3].isEmpty()))continue;
        use(program);set(program,"mood",{m_cheer,scene.reducedMotion?.12f:1.f,float(scene.favourite),float(m_cheerClock)});set(program,"applause",{m_applause,m_cheerStep,scene.peopleFrom,scene.fanSpirit});set(program,"sight",scene.greeting?QVector4D(scene.view.eye,2):QVector4D(scene.view.target,scene.reducedMotion?0.f:1.f));
        glUniform4fv(uniform(program,"team"),2*Audience::most,reinterpret_cast<const float *>(m_teamColours.constData()));
        if(program==m_crowdFlag) {
            glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D_ARRAY,m_nations);glBindVertexArray(m_handFlags.vao);
            glDrawElementsInstanced(GL_TRIANGLES,m_handFlags.count,GL_UNSIGNED_INT,nullptr,m_handFlags.instanceCount);
        } else for(int i=program==m_crowdFaces?3:0;i<(program==m_crowdFaces?6:3);++i)if(!m_chosenPeople[i<3?i:i+1].isEmpty()) {
            const Buffer &figure=m_spectators[i];glBindVertexArray(figure.vao);glDrawElementsInstanced(GL_TRIANGLES,figure.count,GL_UNSIGNED_INT,nullptr,figure.instanceCount);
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
    for(auto *b:{&m_terrain,&m_landing,&m_structures,&m_trees[0],&m_trees[1],&m_trees[2],&m_trees[3],&m_trees[4],&m_trees[5],&m_visibleTrees[0],&m_visibleTrees[1],&m_visibleTrees[2],&m_visibleTrees[3],&m_visibleTrees[4],&m_visibleTrees[5],&m_flags,&m_beam,&m_spectators[0],&m_spectators[1],&m_spectators[2],&m_spectators[3],&m_spectators[4],&m_spectators[5],&m_handFlags,&m_banners})release(*b);
    m_beamGate=0;
    const bool same=m_hill && m_geometry.certificate().id==hill.certificate().id; // only the stands change
    if(!same)for(GLuint *t:{&m_atlas,&m_needles,&m_panorama,&m_tracks,&m_land,&m_photo,&m_valley,&m_panoramaSun})if(*t){glDeleteTextures(1,t);*t=0;}
    if(!same){m_valleySun={};m_valleyArea={};}
    m_treeHidden.clear();m_nextTreeHidden.clear();
    m_mastVisibility.clear();
    const auto before=std::move(m_hill);m_geometry=hill;m_hill=std::make_unique<HillScene>(hill,stands,same?before.get():nullptr);
    m_terrain=upload(m_hill->terrain);m_landing=upload(m_hill->landing);m_structures=upload(m_hill->structures);
    for(int i=0;i<6;++i) {
        m_trees[i]=upload(m_hill->trees[i]);QVector<TreeInstance> list;
        if(i>3)for(const auto &g:m_hill->groves)list+=i==4?g.needles:g.leaves;
        else for(const auto &t:i%2?m_hill->farTrees:m_hill->nearTrees)if(t.leafy()==(i>1))list.append(t);
        attachInstances(m_trees[i],list.constData(),int(list.size()));m_visibleTrees[i]=withOwnInstances(m_trees[i]);
    }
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
        for(int i=0;i<6;++i){const Buffer figure=upload(i>=3?buildNeighbour(i-3):buildSpectator(i));m_spectators[i]=figure;attachInstances(m_spectators[i],nullptr,0);}
        m_seated=false;
    }
    if(!same) {
        m_atlas=texture(m_hill->atlas,false);m_needles=texture(m_hill->needles,false,true,2);m_panorama=texture(m_hill->panorama,false,false);m_tracks=texture(m_hill->tracks,false);
        glBindTexture(GL_TEXTURE_2D,m_panorama);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        m_landArea={};
        if(m_hill->real && !m_hill->real->cover.isNull()) {
            const QRectF a=m_hill->real->coverArea;m_land=texture(m_hill->real->cover,false,true,4);
            m_landArea={float(a.left()),float(a.top()),float(1/a.width()),float(1/a.height())};
        }
        m_photoU={};m_photoV={};
        if(m_hill->real && !m_hill->real->photo.isNull()) {
            m_photo=texture(m_hill->real->photo,false,true,8);m_photoU=m_hill->real->photoU();m_photoV=m_hill->real->photoV();
        }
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
        glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,m_needles);glUniform1f(uniform(m_treeDepth,"bare"),.6f);
        for(const auto *b:{&m_trees[0],&m_trees[2]}){glBindVertexArray(b->vao);glDrawElementsInstanced(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr,b->instanceCount);}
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
    bind(0,m_noise);bind(1,m_lightShadow,GL_TEXTURE_2D_ARRAY);bind(3,m_sunShadow);
    glBindFramebuffer(GL_FRAMEBUFFER,m_bounce.fbo);glViewport(0,0,length,width);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    use(m_bounceProgram);glUniformMatrix4fv(uniform(m_bounceProgram,"depthMatrix"),1,GL_FALSE,above.constData());
    for(const auto *b:{&m_terrain,&m_landing}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    bind(4,m_bounce.colour);glGenerateMipmap(GL_TEXTURE_2D);
}

void Renderer::resolve(bool hazy)
{
    const auto to=[&](const Target &t){glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glViewport(0,0,t.width,t.height);};
    STAGE("haze");
    if(hazy) {
        to(m_rawHaze);use(m_scatter);bind(15,m_worldTextures[1]);screen();
        to(m_haze);use(m_settle);bind(4,m_rawHaze.colour);screen();
    }
    bind(6,m_worldTextures[3]);
    if(m_detail>0) {
        // Corners, contacts and thin gaps get less light from the sky. Found at half of the resolution.
        STAGE("contacts");to(m_near[0]);use(m_distance);screen();
        bind(4,m_near[0].colour);glGenerateMipmap(GL_TEXTURE_2D);
        to(m_near[1]);use(m_occlusion);set(m_occlusion,"sunAhead",m_sunAhead);screen();
        to(m_near[2]);use(m_soften);bind(4,m_near[1].colour);screen();
        bind(7,m_near[2].colour);
    }
    STAGE("resolve");const Target &reduced=m_small;to(reduced);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,m_distances[m_turn].colour,0);use(m_resolve);bind(4,m_worldTextures[0]);bind(5,m_worldTextures[1]);bind(14,m_haze.colour);
    set(m_resolve,"settings",{hazy?1.f:0.f,1,0,0});screen();
    // What this picture adds to all the earlier ones.
    STAGE("gather");Target &now=m_memory[m_turn];to(now);use(m_gather);
    bind(4,reduced.colour);bind(5,m_memory[1-m_turn].colour);bind(6,m_distances[1-m_turn].colour);bind(7,m_worldTextures[2]);bind(15,m_distances[m_turn].colour);
    set(m_gather,"sizes",{float(reduced.width),float(reduced.height),float(now.width),float(now.height)});
    set(m_gather,"memory",{float(m_known),10,m_shiftBefore.x(),m_shiftBefore.y()});screen();
    m_known=Everything;
}

// The real mountains around a valley hide the low sun: their shade, worked out once for each sun.
void Renderer::shadeValley()
{
    if(!m_hill || !m_hill->real || !m_scenery.sunShadows || m_scenery.sunDirection.y()<=0){m_valleyArea={};return;}
    if(m_valley && m_valleySun==m_scenery.sunDirection)return;
    QRectF a;const QImage shade=m_hill->real->mountainShade(m_scenery.sunDirection,a);
    if(m_valley)glDeleteTextures(1,&m_valley);
    m_valley=texture(shade,false);bind(16,m_valley);
    if(m_panoramaSun)glDeleteTextures(1,&m_panoramaSun);
    m_panoramaSun=texture(m_hill->panoramaShade(m_scenery.sunDirection),false);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);bind(17,m_panoramaSun);
    m_valleySun=m_scenery.sunDirection;m_valleyArea={float(a.left()),float(a.top()),float(1/a.width()),float(1/a.height())};
}

void Renderer::renderSunShadow()
{
    // One large map over the whole hill, drawn again only when the time of day changes.
    const QVector3D centre(float(m_geometry.xEnd()*.5-40),float(m_geometry.yU()*.45),0),direction=m_scenery.sunDirection;
    QMatrix4x4 view,projection;view.lookAt(centre+direction*430,centre,std::abs(direction.y())>.9999f?QVector3D(0,0,1):QVector3D(0,1,0));
    const float extent=float(m_geometry.xEnd()+140)*.5f;projection.ortho(-extent,extent,-extent*.62f,extent*.62f,10,1000);
    store(m_uniforms->sunMatrix,projection*view);m_sunReady=true;
    if(!m_scenery.sunShadows)return;
    glBindFramebuffer(GL_FRAMEBUFFER,m_shadowFbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_sunShadow,0);
    const GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);glViewport(0,0,sunShadowSize,sunShadowSize);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.f,4.f);
    use(m_depth);glUniformMatrix4fv(uniform(m_depth,"depthMatrix"),1,GL_FALSE,m_uniforms->sunMatrix);
    for(const auto *b:{&m_terrain,&m_structures}){glBindVertexArray(b->vao);glDrawElements(GL_TRIANGLES,b->count,GL_UNSIGNED_INT,nullptr);}
    use(m_treeDepth);glUniformMatrix4fv(uniform(m_treeDepth,"depthMatrix"),1,GL_FALSE,m_uniforms->sunMatrix);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,m_needles);glUniform1f(uniform(m_treeDepth,"bare"),bareTrees());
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
    if(const GLint before=uniform(program,"boneBefore");before>=0) {
        const auto old=m_ceremony->skier(figure,std::max(0.,scene.ceremony-(m_figureAge>0?std::clamp(double(m_uniforms->camera[3]-m_uniforms->cameraBefore[3]),0.,.1):0.)),scene.reducedMotion);
        for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,old.bones[std::size_t(i)]);
        glUniformMatrix4fv(before,Bone::Count,GL_FALSE,bones.constData());
    }
    GLint at=uniform(program,"arms");float arms[4]{.3f,.3f,0,1};glUniform4fv(at,1,arms); // the skis are in the hand
}

// Where the jumper, or everybody on the podium, is in the window: points counted from below.
QRect Renderer::figureArea(const Scene &scene) const
{
    const QRect all(QPoint(),m_size);float x0=2,y0=2,x1=-2,y1=-2;bool near_=false;
    const auto add=[&](const QVector3D &p,float reach) {
        const QVector4D c=m_steadyView*QVector4D(p,1);if(c.w()<reach+.3f){near_=near_ || c.w()>-reach-.3f;return;}
        const float rx=reach*m_lensBefore(0,0)/(c.w()-reach),ry=reach*m_lensBefore(1,1)/(c.w()-reach),x=c.x()/c.w(),y=c.y()/c.w();
        x0=std::min(x0,x-rx);x1=std::max(x1,x+rx);y0=std::min(y0,y-ry);y1=std::max(y1,y+ry);
    };
    if(scene.ceremony>=0 && m_ceremony)for(const auto &f:m_ceremony->figures())add(f.feet+QVector3D(0,1.1f,0),1.9f);
    else {
        if(!scene.showSkier)return {};
        for(int i=0;i<Bone::Count;++i) {
            const auto &m=scene.skier.bones[std::size_t(i)];const QVector3D joint=Skeleton::joint(i);
            if(i==Bone::SkiL || i==Bone::SkiR)for(const float at:{-1.2f,-.4f,.5f,1.4f})add(m.map(joint+QVector3D(at,0,0)),.50f);else add(m.map(joint),.45f);
        }
        if(scene.partner.shown)add(scene.partner.skier.pelvis+QVector3D(0,.1f,0),1.9f);
    }
    if(near_ || scene.view.firstPerson)return all;
    if(x1<x0)return {};
    const auto point=[](float v,int size){return int(std::lround(std::clamp((v*.5f+.5f)*float(size),0.f,float(size))));};
    return QRect(QPoint(point(x0,m_size.width())-4,point(y0,m_size.height())-4),QPoint(point(x1,m_size.width())+4,point(y1,m_size.height())+4)).intersected(all);
}

QRectF Renderer::share(const QRect &r) const {return QRectF(double(r.x())/m_size.width(),double(r.y())/m_size.height(),double(r.width())/m_size.width(),double(r.height())/m_size.height());}

const QStringList &Outfit::keys() {static const QStringList all{"skis","boots","straps","legs","sleeves","gloves","helmet","legsBack","sleevesBack"};return all;}
const QStringList &Outfit::usual() {static const QStringList all{"#203f70","#e1e7f0","#292f3a","#28436d","#28436d","#242932","#e7ecf3","#28436d","#28436d"};return all;}
QString Outfit::checked(const QString &colour)
{
    QString c=colour.trimmed().toLower();if(!c.startsWith('#'))c.prepend('#');
    if(c.size()==4)c=QString("#")+c[1]+c[1]+c[2]+c[2]+c[3]+c[3]; // #abc
    if(c.size()!=7)return {};for(int i=1;i<7;++i)if(!c[i].isDigit() && (c[i]<'a' || c[i]>'f'))return {};
    return c;
}
Outfit Outfit::from(const QVariantMap &colours)
{
    // From the bytes of the screen to the light that the shader works with.
    const auto linear=[](const QString &hex){const QColor c(hex);const auto f=[](double v){return float(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4));};return QVector3D(f(c.redF()),f(c.greenF()),f(c.blueF()));};
    Outfit o{Outfit::Raw{}};QVector3D *places[]{&o.skis,&o.boots,&o.straps,&o.legs,&o.sleeves,&o.gloves,&o.helmet,&o.legsBack,&o.sleevesBack};bool same=true;
    for(int i=0;i<keys().size();++i) {
        QString c=checked(colours.value(keys()[i]).toString());
        if(c.isEmpty() && keys()[i].endsWith("Back"))c=checked(colours.value(keys()[i].chopped(4)).toString());
        if(c.isEmpty())c=usual()[i];
        *places[i]=linear(c);if(i==0)same=c==usual()[i];
    }
    const QString bib=checked(colours.value("leaderBib").toString());
    if(!bib.isEmpty())o.leaderBib=linear(bib);
    o.ownSkis=!same;return o;
}

void Renderer::dress(GLuint program,const Outfit &o)
{
    const std::pair<const char *,const QVector3D *> colours[]{{"skiColour",&o.skis},{"bootColour",&o.boots},{"strapColour",&o.straps},{"legColour",&o.legs},{"sleeveColour",&o.sleeves},{"gloveColour",&o.gloves},{"helmetColour",&o.helmet},
        {"leaderBib",&o.leaderBib},{"legBackColour",&o.legsBack},{"sleeveBackColour",&o.sleevesBack}};
    for(const auto &[name,c]:colours)glUniform3f(uniform(program,name),c->x(),c->y(),c->z());
    glUniform1f(uniform(program,"ownSkis"),o.ownSkis?1.f:0.f);
}

void Renderer::drawFigures(GLuint program,const Scene &scene,bool reduced)
{
    glUniform3f(uniform(program,"accent"),.21f,.24f,.11f);const float lens=m_size.height()*.5f/std::tan(scene.view.fieldOfView*.00872665f);
    if(scene.ceremony<0 || !m_ceremony) {
        if(!scene.showSkier)return;
        QVector<float> bones(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,scene.skier.bones[std::size_t(i)]);
        glUniformMatrix4fv(uniform(program,"bone"),Bone::Count,GL_FALSE,bones.constData());glUniformMatrix4fv(uniform(program,"boneBefore"),Bone::Count,GL_FALSE,m_figureAge>0 && m_bonesBefore.size()==bones.size()?m_bonesBefore.constData():bones.constData());
        if(!reduced)m_bonesBefore=bones;
        bodyForces(program,scene);dress(program,scene.outfit);
        // Details smaller than a point are left out.
        const float tall=1.8f*lens/std::max(.1f,(scene.skier.pelvis-scene.view.eye).length());
        const auto &mesh=(reduced || tall<260) && !scene.view.firstPerson?m_distantSkier:m_skierMesh;
        glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
        if(scene.partner.shown) {
            Scene other;other.skier=scene.partner.skier;other.frame.phase=Phase::Finished;other.view=scene.view;
            for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,other.skier.bones[std::size_t(i)]);
            glUniformMatrix4fv(uniform(program,"bone"),Bone::Count,GL_FALSE,bones.constData());glUniformMatrix4fv(uniform(program,"boneBefore"),Bone::Count,GL_FALSE,m_figureAge>0 && m_partnerBefore.size()==bones.size()?m_partnerBefore.constData():bones.constData());
            if(!reduced)m_partnerBefore=bones;
            bodyForces(program,other);dress(program,scene.partner.outfit);if(!reduced && m_partnerBib)bind(5,m_partnerBib);
            const auto &far_=reduced || 1.8f*lens/std::max(.1f,(other.skier.pelvis-scene.view.eye).length())<260?m_distantSkier:m_skierMesh;
            glBindVertexArray(far_.vao);glDrawElements(GL_TRIANGLES,far_.count,GL_UNSIGNED_INT,nullptr);
            if(!reduced)bind(5,m_bib);
        }
        return;
    }
    for(const auto &f:m_ceremony->figures()) {
        dress(program,Outfit::from(f.outfit));
        bindFigure(program,scene,f);
        if(!reduced)for(const auto &b:m_bibs)if(b.first==f.number)bind(5,b.second);
        const auto &mesh=reduced || 1.8f*lens/std::max(.1f,(f.feet-scene.view.eye).length())<260?m_distantSkier:m_skierMesh;
        glBindVertexArray(mesh.vao);glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
    }
}

// The jumper is what everybody looks at: drawn with all the points of the window, apart from the world.
void Renderer::renderFigures(const Scene &scene,bool hazy)
{
    STAGE("jumper");const QRect area=figureArea(scene),before=m_figureArea;m_figureArea=area;if(area.isEmpty()){m_figureAge=0;return;}
    bind(0,m_noise);bind(4,m_atlas);bind(5,m_bib);bind(6,m_distances[m_turn].colour);if(m_detail>0)bind(7,m_near[2].colour);bind(8,m_bounce.colour);bind(14,m_haze.colour);
    glBindFramebuffer(GL_FRAMEBUFFER,m_figure[2].fbo);glViewport(0,0,m_size.width(),m_size.height());glEnable(GL_SCISSOR_TEST);glScissor(area.x(),area.y(),area.width(),area.height());
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    STAGE("jumper drawn");use(m_skier);set(m_skier,"window",{1.f/m_size.width(),1.f/m_size.height(),hazy?1.f:0.f,0});drawFigures(m_skier,scene,false);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    STAGE("join");glBindFramebuffer(GL_FRAMEBUFFER,m_figure[m_turn].fbo);use(m_join);bind(4,m_figure[2].colour);bind(5,m_figure[1-m_turn].colour);bind(7,m_figureExtra[0]);
    bind(6,m_figureExtra[1]);
    set(m_join,"currentArea",{float(area.x()),float(area.y()),float(area.x()+area.width()),float(area.y()+area.height())});
    set(m_join,"sizes",{float(m_size.width()),float(m_size.height()),0,0});set(m_join,"area",{before.left()+1.f,before.top()+1.f,float(before.right()),float(before.bottom())});
    set(m_join,"memory",{before.isEmpty()?0.f:float(std::min(m_figureAge,6)),0,0,0});screen();glDisable(GL_SCISSOR_TEST);++m_figureAge;
}

void Renderer::drawCeremony(const Scene &scene)
{
    glActiveTexture(GL_TEXTURE4);
    const auto banners=m_ceremony->banners(scene.ceremony,scene.reducedMotion);
    if(m_hoisted && !banners.isEmpty()) {
        static_assert(sizeof(Ceremony::Banner)==32,"a banner is one instance");
        glBindBuffer(GL_ARRAY_BUFFER,m_banners.instances);glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(banners.size())*32,banners.constData(),GL_STREAM_DRAW);
        glBindTexture(GL_TEXTURE_2D_ARRAY,m_hoisted);use(m_banner);set(m_banner,"mood",{scene.reducedMotion?0.f:float(std::clamp(m_uniforms->camera[3]-m_uniforms->cameraBefore[3],0.f,.1f)),0,0,scene.reducedMotion?0.f:float(std::fmod(scene.clock,600.))});
        glBindVertexArray(m_banners.vao);glDrawElementsInstanced(GL_TRIANGLES,m_banners.count,GL_UNSIGNED_INT,nullptr,GLsizei(banners.size()));
    }
    bind(4,m_places);use(m_object);glBindVertexArray(m_podium.vao);glDrawElements(GL_TRIANGLES,m_podium.count,GL_UNSIGNED_INT,nullptr);
    glBindTexture(GL_TEXTURE_2D,m_atlas);
}

void Renderer::renderSkierShadows(const Scene &scene)
{
    const bool podium=scene.ceremony>=0 && m_ceremony;
    if(!podium && !scene.showSkier){
        m_uniforms->skier[3]=0;
        for(float &light:m_uniforms->skierLight)light=-1;
        return;
    }
    // The other athlete of a pair shares the shadow when both stand close together.
    const QVector3D own=(scene.skier.pelvis+scene.frame.position)*.5f;const float apart=scene.partner.shown?(scene.partner.skier.pelvis-scene.skier.pelvis).length():1e9f;const bool pair=!podium && apart<5;
    const float reach=podium?m_ceremony->radius():pair?2.5f+apart*.5f:2.5f;
    auto &u=*m_uniforms;const QVector3D centre=podium?m_ceremony->centre():pair?(own+scene.partner.skier.pelvis-QVector3D(0,.45f,0))*.5f:own;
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
        if(pair) {
            QVector<float> bones(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(bones.data()+i*16,scene.partner.skier.bones[std::size_t(i)]);
            glUniformMatrix4fv(uniform(m_skierDepth,"bone"),Bone::Count,GL_FALSE,bones.constData());glDrawElements(GL_TRIANGLES,m_distantSkier.count,GL_UNSIGNED_INT,nullptr);
        }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    STAGE("shadow cover");
    // Most of the snow is nowhere near the shadow: a coarse picture of it tells where not to look.
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glViewport(0,0,m_coarse.width,m_coarse.height);
    bind(2,m_skierShadow,GL_TEXTURE_2D_ARRAY);glBindFramebuffer(GL_FRAMEBUFFER,m_coarse.fbo);use(m_cover);
    set(m_cover,"layer",{float(std::min<int>(4,order.size())),float(skierShadowSize)/skierCoverSize,1.f/skierShadowSize,float(skierCoverSize)});screen();
    bind(4,m_coarse.colour);glBindFramebuffer(GL_FRAMEBUFFER,m_skierCover.fbo);use(m_spread);screen();
    glEnable(GL_DEPTH_TEST);
}

void Renderer::setAnimation(const JumpAnimation *animation)
{
    m_animation=animation;
    m_spray.clear();
    m_spray.reserve(sprayLimit);
    m_sprayTime=0;
    if(!animation)return;

    // Cache the grooves before playback. The landing frame only reveals their length.
    auto &u=*m_uniforms;
    const double end=animation->standstill();
    double lo=animation->landing();
    const float first=animation->groundPosition(lo).x();
    const float step=std::max(.01f,(animation->groundPosition(end).x()-first)/63);
    const float scale=float(animation->script().style.bodyHeight/FlightStyle::usualHeight);
    u.track[0]=first;
    u.track[1]=1/step;
    for(int i=0;i<64;++i){
        double hi=end;
        for(int n=0;n<13;++n){
            const double mid=(lo+hi)*.5;
            if(animation->groundPosition(mid).x()<first+step*i)lo=mid;
            else hi=mid;
        }
        const auto frame=animation->at(hi);
        const float turn=frame.pose.heading*.017453293f;
        const float offset=frame.pose.spacing*scale*std::cos(turn)-.5f*frame.pose.stagger*std::sin(turn);
        u.trackSide[i][0]=frame.position.z();
        u.trackSide[i][1]=std::abs(offset);
        u.trackSide[i][2]=std::sin(turn);
        u.trackSide[i][3]=std::min(1.f,float(frame.speed)/4.f);
    }
    m_fallStart=animation->bodyDown()>0?animation->groundPosition(animation->bodyDown()).x():0;
}

// Where the skis struck the snow and where a fallen body ploughs it: strength of the blow, where the furrow begins, where it ends.
QVector4D Renderer::tornSnow(const Scene &scene) const
{
    if(!m_animation || m_environment.plastic)return {};
    const float settling=m_environment.weather==Environment::Blizzard?.28f:m_environment.weather==Environment::HeavySnow?.50f:1.f;
    const float wear=settling*std::min(1.f,m_animation->script().jumpsSinceGrooming/32.f);
    if(scene.frame.time<=m_animation->landing())return {0,0,0,wear};
    const double down=m_animation->bodyDown();float from=1e6f;
    if(down>0 && scene.frame.time>down)from=m_fallStart;
    return {float(std::clamp(m_animation->impact()/3.4,.5,1.4)),from,scene.frame.position.x()+.35f,wear};
}

void Renderer::bodyForces(GLuint program,const Scene &scene)
{
    const auto &f=scene.frame;const auto &bones=scene.skier.bones;
    // Snow that stays on the clothes: a little on the legs after the landing, a lot after a fall.
    const double landed=m_animation?f.time-m_animation->landing():-1;const bool real=landed>0 && !m_environment.plastic;
    const auto grown=[](double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return float(x*x*(3-2*x));};
    set(program,"snowed",{real && m_animation->script().landing==Landing::Fall?.56f*grown(.5,4.,landed):0.f,real?.62f*grown(0,1.6,landed):0.f,m_environment.plastic?0.f:m_environment.weather==Environment::Blizzard?.62f:m_environment.weather==Environment::HeavySnow?.30f:0.f,0});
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
    bool apart=false; // a ski that came off in a fall: its cords are torn
    if(f.phase==Phase::Landed || f.phase==Phase::Finished)for(int i=0;i<2;++i)apart=apart || (bones[std::size_t(i?Bone::BootR:Bone::BootL)].map(Skeleton::joint(i?Bone::BootR:Bone::BootL))-bones[std::size_t(i?Bone::SkiR:Bone::SkiL)].map(QVector3D(-.10f,.08f,0))).length()>.5f;
    set(program,"pose",{bent(Bone::ThighL,Bone::ShinL,1.7f),bent(Bone::ThighR,Bone::ShinR,1.7f),bent(Bone::Pelvis,Bone::ThighL,1.8f),bent(Bone::Pelvis,Bone::ThighR,1.8f)});
    set(program,"arms",{bent(Bone::ArmL,Bone::ForearmL,1.1f),bent(Bone::ArmR,Bone::ForearmR,1.1f),f.chatter,apart?1.f:0.f});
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
    if(size!=m_size) {
        m_size=size;for(auto &t:m_memory){release(t);t=target(size.width(),size.height(),0x8059,GL_RGBA,0x8368);} // GL_RGB10_A2, GL_UNSIGNED_INT_2_10_10_10_REV
        // Full-resolution figure colour and visibility, motion vectors, and depth.
        if(!m_figureExtra[0])glGenTextures(2,m_figureExtra);
        for(int i=0;i<2;++i) {
            glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,m_figureExtra[i]);glTexImage2D(GL_TEXTURE_2D,0,i?GL_DEPTH_COMPONENT24:0x822F,size.width(),size.height(),0,i?GL_DEPTH_COMPONENT:0x8227,i?GL_UNSIGNED_INT:GL_HALF_FLOAT,nullptr);
            for(const GLenum f:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(GL_TEXTURE_2D,f,GL_NEAREST);
        }
        for(auto &t:m_figure){release(t);t=target(size.width(),size.height(),GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT);}
        const GLenum both[]{GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};glBindFramebuffer(GL_FRAMEBUFFER,m_figure[2].fbo);glDrawBuffers(2,both);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,m_figureExtra[0],0);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_figureExtra[1],0);
        m_figureArea=QRect();
        m_known=Nothing;
        for(auto &t:m_bloom)release(t);
        m_bloom.clear();for(int i=0,w=size.width()/4,h=size.height()/4;i<5 && w>7 && h>7;++i,w/=2,h/=2)m_bloom.append(target(w,h,packedColour,GL_RGB,GL_HALF_FLOAT));
    }
    if(wanted==m_renderSize && detail==m_sizedDetail)return;
    m_sizedDetail=detail;m_renderSize=wanted;m_known=std::min(m_known,Colours);const int w=wanted.width(),h=wanted.height();
    if(!m_world){glGenFramebuffers(1,&m_world);glGenTextures(4,m_worldTextures);}
    const GLenum places[]{GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
    // Colours, what is known about each point, the way of things that move and the depth.
    struct Kind {GLenum internal,format,type,place;};
    const Kind kinds[]{{packedColour,GL_RGB,GL_HALF_FLOAT,GL_COLOR_ATTACHMENT0},{GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE,GL_COLOR_ATTACHMENT1},{0x822F,0x8227,GL_HALF_FLOAT,GL_COLOR_ATTACHMENT2},{GL_DEPTH_COMPONENT24,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,GL_DEPTH_ATTACHMENT}}; // GL_RG16F, GL_RG
    glBindFramebuffer(GL_FRAMEBUFFER,m_world);glActiveTexture(GL_TEXTURE4);
    for(int i=0;i<4;++i) {
        glBindTexture(GL_TEXTURE_2D,m_worldTextures[i]);glTexImage2D(GL_TEXTURE_2D,0,GLint(kinds[i].internal),w,h,0,kinds[i].format,kinds[i].type,nullptr);
        for(const GLenum f:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(GL_TEXTURE_2D,f,GL_NEAREST);
        for(const GLenum f:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(GL_TEXTURE_2D,f,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,kinds[i].place,GL_TEXTURE_2D,m_worldTextures[i],0);
    }
    // Patterns are drawn as finely as the window shows them, not as coarsely as the small picture would.
    m_fineness=std::log2(float(w)/float(size.width()))-.4f;QVector<GLuint> patterns{m_noise,m_atlas,m_needles,m_bib,m_tracks,m_places};for(const auto &b:m_bibs)patterns.append(b.second);
    for(const GLuint t:patterns)if(t){glBindTexture(GL_TEXTURE_2D,t);glTexParameterf(GL_TEXTURE_2D,0x8501,t==m_needles?m_fineness*.6f:m_fineness);} // a whole forest of fine needles is expensive
    glSamplerParameterf(m_softNoise,0x8501,m_fineness);
    release(m_small);const auto exact=[&]{for(const GLenum f:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(GL_TEXTURE_2D,f,GL_NEAREST);};
    for(auto &t:m_distances){release(t);t=target(w,h,0x822D,GL_RED,GL_HALF_FLOAT);exact();} // GL_R16F
    m_small=target(w,h,packedColour,GL_RGB,GL_HALF_FLOAT);exact();glDrawBuffers(2,places);
    for(auto &t:m_near)release(t);
    if(detail>0) {
        const int hw=std::max(8,(w+1)/2),hh=std::max(8,(h+1)/2);
        m_near[0]=target(hw,hh,0x822E,0x1903,GL_FLOAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST); // GL_R32F, GL_RED
        for(int i=1;i<3;++i)m_near[i]=target(hw,hh,GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT);
    }
    // Haze is soft: more than a quarter of a million points would not be visible.
    const float soft=std::min(.5f,(detail>1?384.f:detail>0?360.f:320.f)/float(w));
    for(auto *t:{&m_haze,&m_rawHaze}){release(*t);*t=target(std::max(8,int(w*soft)),std::max(8,int(h*soft)),packedColour,GL_RGB,GL_HALF_FLOAT);}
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
    p.fillRect(0,0,512,512,QColor("#e6e8e8"));p.fillRect(0,0,512,226,QColor("#14294a"));p.fillRect(0,226,512,8,QColor("#a3a872"));
    p.drawImage(QRect(96,122,320,97),m_lettering,QRect(0,0,512,155));
    QFont f=font(230);const int wide=QFontMetrics(f).horizontalAdvance(number);if(wide>330)f.setPixelSize(230*330/wide);
    p.setFont(f);p.setPen(QColor("#0b1730"));p.drawText(QRect(0,232,512,204),Qt::AlignCenter,number);
    f=font(44,QFont::Bold);f.setLetterSpacing(QFont::PercentageSpacing,106);p.setFont(f);p.setPen(QColor("#0c2a5e"));p.drawText(QRect(0,430,512,50),Qt::AlignCenter,"KONRAD KRÓL");p.end();
    return texture(image,false);
}

void Renderer::updateUniforms(const Scene &scene,float aspect,double seconds)
{
    auto &u=*m_uniforms;const auto &v=scene.view;
    constexpr float drawnTo=4200; // the far corners of the real ground seen from a high camera
    QMatrix4x4 view,projection;projection.perspective(v.fieldOfView,aspect,v.nearPlane,drawnTo);view.lookAt(v.eye,v.target,v.up);
    const QMatrix4x4 both=projection*view;
    const bool fresh=m_first || v.cut;if(fresh)m_figureAge=0;
    store(u.previousViewProjection,fresh?both:m_steadyView);store(u.cameraBefore,fresh?v.eye:m_lastCamera,fresh?float(std::fmod(scene.clock,1000.)):u.camera[3]);
    {
        // Worked out with more digits than the card has: an error of a tenth of a point in every picture would blur all of them together.
        using Three=std::array<double,3>;
        const auto unit=[](Three a){const double l=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);for(auto &x:a)x/=l;return a;};
        const auto cross=[](const Three &a,const Three &b){return Three{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        const auto dot=[](const Three &a,const Three &b){return float(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]);};
        const Three back=unit({double(v.eye.x())-v.target.x(),double(v.eye.y())-v.target.y(),double(v.eye.z())-v.target.z()}),right=unit(cross({v.up.x(),v.up.y(),v.up.z()},back));
        const std::array<Three,3> axes{right,cross(back,right),back};
        if(fresh){m_axes=axes;m_lensBefore=projection;m_lastCamera=v.eye;}
        const Three way{double(v.eye.x())-m_lastCamera.x(),double(v.eye.y())-m_lastCamera.y(),double(v.eye.z())-m_lastCamera.z()};QMatrix4x4 turn;
        for(std::size_t r=0;r<3;++r){for(std::size_t c=0;c<3;++c)turn(int(r),int(c))=dot(m_axes[r],axes[c]);turn(int(r),3)=dot(m_axes[r],way);}
        store(u.backwards,m_lensBefore*turn);m_axes=axes;m_lensBefore=projection;
    }
    m_steadyView=both;m_lastCamera=v.eye;
    // Every picture looks between the points of the one before: together they see far more than one could.
    const auto part=[](int i,int base){float f=1,r=0;for(;i>0;i/=base){f/=float(base);r+=f*float(i%base);}return r-.5f;};
    const int round=std::clamp(int(std::lround(9.f/(m_scale*m_scale))),8,48);m_shake=(m_shake+1)%(round*64);
    m_shiftBefore=fresh?QVector2D():QVector2D(u.shift[0],u.shift[1]);
    u.shift[0]=2*part(m_shake%round+1,2)/float(m_renderSize.width());u.shift[1]=2*part(m_shake%round+1,3)/float(m_renderSize.height());
    u.shift[2]=float(m_renderSize.width())/float(m_size.width());u.shift[3]=float(m_shake%64);
    QMatrix4x4 shaken;shaken.translate(u.shift[0],u.shift[1]);
    store(u.viewProjection,shaken*both);store(u.inverseViewProjection,both.inverted());
    store(u.camera,v.eye,float(std::fmod(scene.clock,1000.)));
    const float half=std::tan(v.fieldOfView*.00872665f);u.lens[0]=half*aspect;u.lens[1]=half;u.lens[2]=v.nearPlane;u.lens[3]=drawnTo;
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
    {
        // The wind of the weather blows where the one of the competition does, only harder, and in gusts.
        const auto &air=m_scenery.air;QVector3D real;for(int i=10;i<26;++i)real+=QVector3D(u.wind[i][0],0,u.wind[i][2])/16;
        const QVector3D wanted=(real+QVector3D(-.16f,0,.42f)).normalized();m_blowing=fresh && m_first?wanted:(m_blowing+(wanted-m_blowing)*float(1-std::exp(-seconds*.5))).normalized();
        const double t=scene.clock;const float gusty=float(.74+.16*std::sin(t*.61+1.3*std::sin(t*.23))+.10*std::sin(t*1.9+2*std::sin(t*.47))+.07*std::sin(t*4.3));
        m_storm=air.blow*gusty;m_thick=air.blow>10 || air.pour>=1?float(1+.42*std::sin(t*.37+1.7*std::sin(t*.19))*(.6+.4*std::sin(t*.83))):1.f;
        u.storm[0]=m_storm;u.storm[1]=m_blowing.x();u.storm[2]=m_blowing.z();u.storm[3]=air.broken;
        u.weather[0]=air.drift;u.weather[1]=air.frost;u.weather[2]=air.heat*(m_scenery.sunShadows && !scene.reducedMotion?1.f:0.f);u.weather[3]=air.pour;
        u.sea[0]=float(m_geometry.yU())*.56f;u.sea[1]=1.7f;u.sea[2]=air.sea*.0155f*std::clamp(std::sqrt(std::tan(v.fieldOfView*.0087266f)/.30f),.45f,1.f);
        const Lightning l=air.thunder>0 && scene.sky>=0?Lightning::last(scene.sky):Lightning{};u.sea[3]=air.thunder*l.glare(scene.reducedMotion);
        const float high=.10f+.12f*l.close;u.bolt[0]=std::cos(l.bearing)*std::cos(high);u.bolt[1]=std::sin(high);u.bolt[2]=std::sin(l.bearing)*std::cos(high);u.bolt[3]=float(l.number%97);
        for(int i=0;i<4;++i)u.valley[i]=m_valleyArea[i];
        // Snow goes first from the slopes turned to the midday sun: south where the hill really stands, else where
        // the sun of the day stands.
        const auto &where=m_geometry.certificate();
        QPointF noon=m_hill && m_hill->real?m_hill->real->noon():where.latitude && where.bearing?Surroundings::noonAt(*where.latitude,*where.bearing)
            :QPointF(Scenery::byId("day").sunDirection.x(),Scenery::byId("day").sunDirection.z());
        noon/=std::max(1e-6,std::hypot(noon.x(),noon.y()));u.snowLie[0]=float(noon.x());u.snowLie[1]=float(noon.y());
        u.snowLie[2]=m_hill?m_hill->leafShare:0;u.snowLie[3]=m_hill?m_hill->leafTop:0;
    }
    m_drift+=seconds*(.4+gust+m_storm);u.hillEnds[2]=float(std::fmod(m_drift,400.));
    u.marks[3]=float(scene.toBeat);u.hillEnds[3]=float(scene.toAdvance);
    // Spheres that stand in for the body when it darkens the snow below.
    const auto &b=scene.skier.bones;const QVector3D knees=(b[Bone::ShinL].map(Skeleton::joint(Bone::ShinL))+b[Bone::ShinR].map(Skeleton::joint(Bone::ShinR)))*.5f;
    store(u.occluder[0],scene.skier.pelvis,.20f);store(u.occluder[1],scene.skier.chest,.21f);store(u.occluder[2],knees,.17f);
    store(u.occluder[3],b[Bone::BootL].map(Skeleton::joint(Bone::BootL)),.11f);store(u.occluder[4],b[Bone::BootR].map(Skeleton::joint(Bone::BootR)),.11f);store(u.occluder[5],scene.skier.head,.13f);
    // Grooves left by the skis since the landing.
    u.track[3]=0;
    if(m_animation && scene.frame.time>m_animation->landing()) {
        u.track[2]=u.trackSide[0][1];u.track[3]=scene.frame.position.x();
    }
    const float floods=m_scenery.floodlights;
    for(int i=0;i<int(u.windGrid[3]);++i)store(u.lightColour[i],m_hill->lights[i].colour*floods,m_hill->lights[i].cosInner);
    store(u.sunDirection,m_scenery.sunDirection,m_scenery.sunShadows?1:0);store(u.sunColour,m_scenery.sunColour,floods);
    store(u.skyZenith,m_scenery.zenith,m_scenery.stars);store(u.skyHorizon,m_scenery.horizon,m_scenery.clouds);store(u.skyGlow,m_scenery.glow,m_scenery.gradient);
    const auto &e=m_environment;if(std::abs(e.snow-m_snowShown)>.002f)m_bounceReady=false;
    m_snowShown+=(e.snow-m_snowShown)*float(m_first?1:1-std::exp(-5*seconds));
    const bool rain=m_scenery.air.wet;const float mist=m_scenery.mist*m_thick;
    store(u.nature,QVector3D(m_snowShown,e.plastic?1:0,float(e.season)),rain?1:0);const float clear=m_scenery.floodlights>.5f?0.f:m_scenery.air.clear; // a fine day sees far
    // On a clear day one sees forty or fifty kilometres: the mountains a few kilometres away stand out sharp and
    // only slightly blue, the haze of a grey day hides them.
    store(u.air,QVector3D((m_scenery.floodlights>.5f?.0016f:.0009f-.00078f*clear)+mist,(m_scenery.floodlights>.5f?.0030f:.0013f-.00122f*clear)+mist*.4f,m_scenery.valley)
        *std::clamp(std::sqrt(std::tan(v.fieldOfView*.0087266f)/.30f),.40f,1.f),float(m_geometry.yU())); // a long lens is fitted with a filter against the haze
    const QVector3D flash=scene.ceremony>=0 && m_ceremony && !scene.reducedMotion?m_ceremony->flash(scene.ceremony):QVector3D();
    const QVector3D glare=QVector3D(.56f,.64f,.92f)*u.sea[3]*(m_scenery.floodlights>.5f?.75f:.62f); // lightning
    store(u.ambientAbove,m_scenery.ambientAbove+flash+glare,m_scenery.hillGlow);store(u.ambientBelow,m_scenery.ambientBelow+flash*.5f+glare*.45f,m_scenery.haze);
}

void Renderer::updateParticles(const Scene &scene,double seconds)
{
    const float dt=float(std::clamp(seconds,0.,.05));const QVector3D eye=scene.view.eye;
    const QVector3D cameraVelocity=m_first || scene.view.cut || dt<=0?QVector3D():(eye-m_lastEye)/std::max(dt,1e-3f);m_lastEye=eye;
    const auto &u=*m_uniforms;
    const QVector3D storm=m_blowing*m_storm;const auto &air=m_scenery.air;
    const auto windAt=[&](float x){const float p=std::clamp((x-u.windGrid[0])*u.windGrid[1],0.f,30.999f);const int i=int(p);const float f=p-i;return storm+QVector3D(u.wind[i][0]+(u.wind[i+1][0]-u.wind[i][0])*f,u.wind[i][1]+(u.wind[i+1][1]-u.wind[i][1])*f,u.wind[i][2]+(u.wind[i+1][2]-u.wind[i][2])*f);};
    QVector3D forward=(scene.view.target-eye).normalized();
    const QVector3D low=eye+forward*17-QVector3D(23,13,23),box(46,26,46);
    m_dynamic.resize((m_snow.size()+m_veils.size()+sprayLimit+100+(m_hill?m_hill->chimneys.size()*smokePuffs:0))*8);
    float *out=m_dynamic.data();
    const auto add=[&](const QVector3D &p,float size,const QVector3D &velocity,float opacity){*out++=p.x();*out++=p.y();*out++=p.z();*out++=size;*out++=velocity.x();*out++=velocity.y();*out++=velocity.z();*out++=opacity;};
    const double t=scene.clock;int n=0;const bool rain=air.wet;
    for(auto &f:m_snow) {
        const float phase=float(n++)*1.7f;
        const QVector3D swirl(std::sin(float(t)*1.3f+phase)*.16f,std::sin(float(t)*1.9f+phase*1.3f)*.10f,std::cos(float(t)*1.1f+phase*.7f)*.16f);
        const QVector3D velocity=rain?windAt(f.position.x())*.8f-QVector3D(0,8.2f+f.size*400,0):windAt(f.position.x())*.95f+swirl*(1+.35f*m_storm)-QVector3D(0,(.32f+f.size*38)*(air.frost>0?.28f:air.heat>0?.10f:1.f),0);
        f.position+=velocity*dt;
        for(int a=0;a<3;++a){float &value=f.position[a];const float start=low[a],size=box[a];value-=std::floor((value-start)/size)*size;}
        const QVector3D q=(f.position-low)/23.f-QVector3D(1,.565f,1);
        const float edge=std::clamp(2.6f*(1-std::max(std::abs(q.x()),std::abs(q.z()))),0.f,1.f);
        if(air.frost>0) { // thin plates of ice: nearly always dark, for a moment as bright as a mirror
            const float turn=std::sin(float(t)*(1.1f+.9f*std::sin(phase*3.1f))*2.2f+phase*5.3f),flare=turn>.80f?(turn-.80f)/.20f:0.f;if(flare<=0)continue;
            add(f.position,f.size*(.6f+.5f*flare),velocity-cameraVelocity,-(21+std::min(.96f,flare*flare*edge)));continue;
        }
        add(f.position,f.size,velocity-cameraVelocity,(rain?.30f+.10f*air.pour:.55f)*edge);
    }
    if(!m_veils.isEmpty()) {
        // Snow that the wind drags over the ground, the spray of a downpour.
        const QVector3D corner=eye+forward*24-QVector3D(32,0,32);
        for(auto &v:m_veils) {
            v.position+=QVector3D(storm.x(),0,storm.z())*dt*(.55f+.35f*v.position.y())*(air.pour>=1?.35f:1.f);
            for(int a:{0,2}){float &value=v.position[a];const float start=corner[a];value-=std::floor((value-start)/64)*64;}
            const float x=v.position.x(),z=v.position.z(),side=std::abs(z);const bool hill=x>=0 && x<float(m_geometry.xEnd()) && side<m_hill->halfWidth(x)+.6f;
            if(x<0 && side<3.2f)continue;
            const float ground=hill?float(m_geometry.landingY(x)):m_hill->height(x,z);
            const QVector3D at(x,ground+(.10f+.55f*v.position.y())*v.size*1.25f,z),to=at-eye;const float far=to.length(),ahead=QVector3D::dotProduct(to,forward);if(ahead<.6f)continue;
            const float rim=std::clamp(2.4f*(1-std::max(std::abs(x-corner.x()-32),std::abs(z-corner.z()-32))/32),0.f,1.f),close=air.pour>=1?std::clamp((far-6.5f)/7.f,0.f,1.f):std::clamp((far-2.2f)/5.f,0.f,1.f);
            const float pulse=.45f+.55f*std::sin(float(t)*.9f+v.position.y()*37.f+x*.06f);
            const float thick=(air.pour>=1?.082f:.26f)*rim*close*pulse;if(thick>.004f)add(at,v.size*(air.pour>=1?1.1f:.62f),-cameraVelocity,-(22+thick));
        }
    }
    // Smoke of the stoves in the houses on a cold day: it rises, bends with the wind and thins out.
    if(m_hill && !m_hill->chimneys.isEmpty() && !m_environment.plastic && m_environment.snow>.3f && !air.wet && air.blow<10) {
        const QVector3D drift=QVector3D(storm.x(),0,storm.z())+QVector3D(.55f,0,.35f);
        for(const auto &c:m_hill->chimneys) {
            const QVector3D top=c.toVector3D(),to=top-eye;const float far=to.length();
            if(far>900 || QVector3D::dotProduct(to,forward)<-30)continue;
            for(int k=0;k<smokePuffs;++k) {
                const float age=float(std::fmod(t*.034+c.w()*7.3+double(k)/smokePuffs,1.)),wave=std::sin(float(t)*.7f+c.w()*20+k*1.9f);
                const QVector3D at=top+QVector3D(0,age*16+age*age*6,0)+drift*(age*age*24)+QVector3D(wave,0,-wave)*age*1.4f;
                const float thick=.55f*std::pow(1-age,1.3f)*std::min(1.f,age*10);
                if(thick>.004f)add(at,.55f+age*4.2f,drift*.4f-cameraVelocity,-(23+thick));
            }
        }
    }
    // Snow thrown up by the skis.
    const auto &frame=scene.frame;
    if(frame.spray>.02f && frame.phase==Phase::Landed && dt>0) {
        const float turn=frame.pose.heading/57.3f,amount=frame.spray*float(std::min(1.,frame.speed/8.));
        // Snow, or only water shaken off the wet mats.
        const int count=std::min(55,int(amount*(22+std::abs(std::sin(turn))*35)*dt*60*(m_environment.plastic?frame.position.x()<m_geometry.xU()+14?.30f:.04f:1.f)));
        for(int i=0;i<count && m_spray.size()<sprayLimit;++i) {
            const auto &ski=scene.skier.bones[random()<.5f?Bone::SkiL:Bone::SkiR];
            QVector3D at=ski.map(QVector3D(-1.f+2.2f*random()*(.45f+.55f*std::abs(std::sin(turn))),.01f,.05f*(random()*2-1)));
            if(frame.scrape>.02f) { // a fallen body ploughs the snow itself
                const auto &leg=scene.skier.bones[random()<.5f?Bone::ShinL:Bone::ShinR];const QVector3D knee=leg.map(Skeleton::joint(leg==scene.skier.bones[Bone::ShinL]?Bone::ShinL:Bone::ShinR));
                at=scene.skier.pelvis+((random()<.5f?scene.skier.head:knee)-scene.skier.pelvis)*random()+QVector3D(random()-.5f,0,random()-.5f)*.3f;
                at.setY(float(m_geometry.landingY(std::max(0.f,at.x())))+.04f);
            }
            const QVector3D along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
            const float skid=std::sin(turn);
            const float side=(random()*2-1)*(1-.65f*std::abs(skid))-skid*(.48f+.45f*random());
            const QVector3D velocity=along*float(frame.speed)*(.40f+.45f*random())+QVector3D(random()-.5f,.5f+2.8f*random()*amount+std::abs(std::sin(turn))*1.6f,side*2.4f+(random()-.5f)*1.6f);
            if(m_environment.plastic)m_spray.append({at,velocity*.8f,0,.22f+.30f*random(),.004f+.008f*random()}); // fine drops
            else m_spray.append({at,velocity,0,.28f+.50f*random(),.007f+.023f*random()*random()});
        }
    }
    // The moment a ski falls flat: the snow below it bursts out on both sides along its whole length.
    const double sprayBefore=m_sprayTime;m_sprayTime=frame.time;
    if(m_animation && scene.ceremony<0 && frame.phase==Phase::Landed && frame.time>sprayBefore && frame.time-sprayBefore<.3) {
        const float hard=float(std::clamp(m_animation->impact()/3.4,.5,1.5))*(m_animation->script().landing==Landing::Fall?1.2f:1.f);
        const QVector3D along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0),above(-along.y(),along.x(),0);
        const bool wet=m_environment.plastic;
        for(int ski=0;ski<2;++ski)if(const double touched=m_animation->touchdown(ski==1);touched+.085>sprayBefore && touched<=frame.time) {
            // The ski loads progressively from first contact to full compression.
            // Integrate over frame boundaries to keep the emission independent of FPS.
            const auto emitted=[touched](double time){
                const double remaining=std::clamp(1.-(time-touched)/.085,0.,1.);
                return 1.-remaining*remaining;
            };
            const auto grains=[&](float count){return int(count*emitted(frame.time))-int(count*emitted(sprayBefore));};
            const auto &bone=scene.skier.bones[ski?Bone::SkiR:Bone::SkiL];
            // Fewer, slightly larger grains when the spray occupies only a few pixels.
            const float detail=std::clamp(5.f/((frame.position-eye).length()*std::tan(scene.view.fieldOfView*.00872665f)+.01f),.25f,1.f);
            const float budget=detail*(m_detail==0?.34f:m_detail==1?.55f:.78f);
            const float sizeScale=1.f+.42f*(1.f-budget);
            for(int i=grains((wet?150:430)*hard*budget);i>0 && m_spray.size()<sprayLimit;--i) {
                const float side=random()<.5f?-1.f:1.f,place=random(),strong=random()*random(); // most of it stays low, some is thrown high
                const QVector3D out(0,0,side);
                const QVector3D velocity=along*float(frame.speed)*(.42f+.55f*random())+out*(.7f+4.6f*strong+1.5f*random())*hard+above*(.3f+4.9f*strong*random()+1.5f*random())*hard;
                if(wet)m_spray.append({bone.map(QVector3D(-1.05f+2.3f*place,.02f,side*.055f)),velocity*.85f,0,.20f+.40f*random(),.004f+.009f*random(),2.2f,.50f});
                else m_spray.append({bone.map(QVector3D(-1.05f+2.3f*place,.02f,side*.055f)),velocity,0,.35f+.9f*random(),sizeScale*(.005f+.034f*random()*random()*random()),2.2f,.50f,8.5f});
            }
            // The finest part becomes a cloud that stays behind.
            for(int i=grains((wet?16:64)*hard*budget);i>0 && m_spray.size()<sprayLimit;--i) {
                const float side=random()*2-1;
                m_spray.append({bone.map(QVector3D(-1.1f+2.2f*random(),.04f,side*.10f)),along*float(frame.speed)*(.18f+.50f*random())+QVector3D(0,0,side*2.3f*hard)+above*(.35f+1.7f*random())*hard,0,
                    wet?.35f+.35f*random():.8f+1.3f*random(),.06f+.09f*random(),wet?2.6f:5.f,wet?.035f:.055f+.05f*random(),.7f});
            }
        }
    }
    // A hand on the snow ploughs a small furrow.
    if(frame.phase==Phase::Landed && dt>0)for(int i=0;i<2;++i)if(const float weight=frame.hand[std::size_t(i)].weight;weight>.75f && frame.speed>3) {
        const auto &bone=scene.skier.bones[std::size_t(i?Bone::HandR:Bone::HandL)];const QVector3D along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
        QVector3D at=bone.map(Skeleton::joint(i?Bone::HandR:Bone::HandL)+Skeleton::armDirection(i?1:-1)*.10f);at.setY(std::min(at.y(),float(m_geometry.landingY(std::max(0.f,at.x())))+.05f));
        for(int n=int((m_environment.plastic?110:420)*dt*std::min(1.,frame.speed/16.)+random());n>0 && m_spray.size()<sprayLimit;--n) {
            const float strong=random()*random();const QVector3D velocity=along*float(frame.speed)*(.35f+.45f*random())+QVector3D(0,.5f+3.2f*strong,(i?1.f:-1.f)*(.3f+2.2f*random())+(random()-.5f)*1.4f);
            if(m_environment.plastic)m_spray.append({at,velocity*.8f,0,.20f+.30f*random(),.004f+.007f*random()});
            else m_spray.append({at,velocity,0,.35f+.7f*random(),.006f+.026f*random()*random(),2.2f,.5f,8.f});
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
            for(int i=often(340*soft+26*std::min(1.f,float(frame.speed)/20.f)+70*std::min(1.5f,frame.scrape));i>0;--i)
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
        const bool slowing=frame.phase==Phase::Landed && frame.speed<6 && m_animation && m_animation->script().landing!=Landing::Fall;
        if((waiting || resting || slowing) && !scene.view.firstPerson && (scene.skier.head-eye).lengthSquared()<55*55) {
            const double cycle=scene.clock*(waiting?.30:.49)+.042*std::sin(scene.clock*.91);
            const double phase=cycle-std::floor(cycle);
            const float beat=float(std::clamp(phase/.085,0.,1.)*std::clamp((.46-phase)/.35,0.,1.));
            if(beat>0)for(int i=often(48*beat);i>0;--i) {
                const QVector3D mouth=scene.skier.head+scene.skier.gaze*.055f-scene.skier.up*.075f;
                m_spray.append({mouth+scatter(.012f),scene.skier.gaze*(.38f+.52f*beat+.25f*random())-scene.skier.up*.18f+scatter(.16f)+storm*.35f,0,(.8f+.8f*random())*(1+.8f*air.frost),.016f+.010f*random(),7.f,.115f*(1+air.frost),-.18f});
            }
        }
    }
    if(frost && dt>0 && m_spray.size()<sprayLimit-200) {
        // Thousands breathe on the stands: whoever is near the camera has a small cloud in front of the mouth.
        if(m_present>0)for(int i=often(1100);i>0;--i) {
            const auto &p=m_people[std::min(m_present-1,int(random()*float(m_present)))];const QVector3D face(std::cos(p.turn),0,std::sin(p.turn)),mouth=QVector3D(p.x,p.y+1.56f*p.size,p.z)+face*.16f,to=mouth-eye;
            if(to.lengthSquared()<46*46 && QVector3D::dotProduct(to,forward)>0)for(int k=0;k<3;++k)m_spray.append({mouth+scatter(.06f),face*(.35f+.3f*random())+scatter(.2f)+storm*.35f,0,.9f+1.0f*random(),.035f+.02f*random(),5.5f+2.5f*air.frost,.075f*(1-.15f*air.frost),-.10f});
        }
        // A gust shakes old snow off a spruce: a thin veil drifts away below the branches.
        const float gust=std::min(6.f,windAt(frame.position.x()).length());
        if(m_snowShown>.5f && !m_chosenTrees[0].isEmpty())for(int i=often(.35f+1.6f*std::max(0.f,gust-1.2f));i>0;--i) {
            const auto &t=m_chosenTrees[0][std::min(int(m_chosenTrees[0].size())-1,int(random()*float(m_chosenTrees[0].size())))];const float at=.30f+.45f*random(),around=6.283f*random();
            const QVector3D branch(t.x+std::cos(around)*t.scale*.13f*(1-at),t.y+t.scale*at,t.z+std::sin(around)*t.scale*.13f*(1-at));
            for(int k=0;k<34;++k)m_spray.append({branch+scatter(t.scale*.09f),QVector3D(0,-.4f-1.2f*random(),0)+scatter(.9f),0,1.4f+1.6f*random(),.05f+.10f*random(),3.2f,.07f+.07f*random(),1.1f+.9f*random()});
        }
    }
    if(air.pour>=1 && dt>0 && m_spray.size()<sprayLimit-300)for(int i=often(2600);i>0;--i) { // drops burst on the ground
        const float reach=3+19*std::sqrt(random()),aside=(random()-.5f)*1.5f;const QVector3D flat=QVector3D(forward.x(),0,forward.z()).normalized(),at=eye+(flat*std::cos(aside)+QVector3D(-flat.z(),0,flat.x())*std::sin(aside))*reach;
        const float x=at.x(),z=at.z();if(x<0)continue;
        const bool hill=x<float(m_geometry.xEnd()) && std::abs(z)<m_hill->halfWidth(x)+.6f;const float ground=hill?float(m_geometry.landingY(x)):m_hill->height(x,z);if(std::abs(ground-eye.y())>16)continue;
        for(int k=0;k<2;++k)m_spray.append({QVector3D(x,ground+.02f,z),QVector3D((random()-.5f)*1.5f,.9f+1.1f*random(),(random()-.5f)*1.5f),0,.10f+.10f*random(),.004f+.005f*random(),1.4f,.50f,9.8f});
    }
    for(int i=0;i<m_spray.size();) {
        auto &s=m_spray[i];s.age+=dt;
        if(s.age>s.life){s=m_spray.last();m_spray.removeLast();continue;}
        const QVector3D wind=windAt(s.position.x());
        s.velocity+=(wind-s.velocity)*std::min(1.f,dt*2.6f);s.velocity.setY(s.velocity.y()-s.weight*dt);s.position+=s.velocity*dt;
        const float ground=float(m_geometry.landingY(std::max(0.f,s.position.x())))+.015f;if(s.position.y()<ground){s.position.setY(ground);s.velocity*=.5f;}
        const float f=s.age/s.life;add(s.position,-s.size*(1+s.grow*f),s.velocity-cameraVelocity,s.opacity*(1-f)*std::min(1.f,s.age*25));
        ++i;
    }
    // Crows that the roar of the stands after the landing lifts from the forest.
    const double flown=m_animation && scene.ceremony<0 && scene.crowd>=15 && !scene.reducedMotion?frame.time-m_animation->landing()-.45:-1;
    if(flown>0 && flown<11) {
        const quint64 seed=m_animation->script().seed;const auto any=[&](int bird,int n){quint64 x=(seed+quint64(bird)*131+quint64(n)*7919+17)*0x9E3779B97F4A7C15ull;x^=x>>31;x*=0xBF58476D1CE4E5B9ull;x^=x>>29;return float(x>>40)/float(1<<24);};
        const float low=float(m_geometry.xEnd()),middle=float(m_geometry.xU())*.45f,shutter=rain?.022f:air.blow>10?.014f:.009f;
        for(int flock=0;flock<2;++flock) {
            // one above the forest beside the hill, one at the end of the valley
            const float side=(any(900,3)<.5f)==(flock==1)?1.f:-1.f,x0=flock?low+22+12*any(901,1):middle+20*any(900,1),z0=flock?side*(6+16*any(901,2)):side*(m_hill->halfWidth(x0)+24+8*any(900,2)),y0=m_hill->height(x0,z0)+16;
            for(int i=0;i<13;++i) {
                const int b=i+flock*40;const float t=float(flown)-.9f*any(b,1)*any(b,2);if(t<=0)continue;
                const float speed=7.5f+2.5f*any(b,3),turn=.35f*std::sin(t*.5f+any(b,4))+.5f*(any(b,5)-.5f),way=(flock?1.9f:.9f)+turn;
                const QVector3D ahead(std::cos(way),.30f*std::exp(-t*.28f)+.05f*std::sin(t*1.3f+any(b,6)*6),-side*std::sin(way)*.55f);
                const QVector3D at=QVector3D(x0+9*(any(b,7)-.5f),y0+5*any(b,8)-2,z0+8*(any(b,9)-.5f))+ahead.normalized()*speed*(t-.5f*(1-std::exp(-t*2)));
                const QVector3D across=QVector3D::crossProduct(ahead,QVector3D(0,1,0)).normalized();const float rhythm=3.6f+1.1f*any(b,10),beat=std::sin(6.283f*(rhythm*t+any(b,11)))*(t>3.5f && std::sin(t*.9f+any(b,12)*6)>.55f?.15f:1.f);
                const float seen=std::min(1.f,t*3)*std::min(1.f,float(11-flown))*.97f;if(seen<=0)continue;
                for(float wing:{-1.f,1.f}){const QVector3D reach=across*(wing*.46f*(1-.25f*std::abs(beat)))+QVector3D(0,.34f*beat,0)-ahead*.10f;add(at+reach,.055f,reach/shutter,-(20+seen));}
                add(at+ahead*.20f,.075f,ahead*.42f/shutter,-(20+seen));
            }
        }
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
    bind(0,m_noise);bind(1,m_lightShadow,GL_TEXTURE_2D_ARRAY);bind(2,m_skierShadow,GL_TEXTURE_2D_ARRAY);bind(3,m_sunShadow);bind(4,m_atlas);bind(5,m_bib);
    bind(8,m_bounce.colour);bind(9,m_tracks);bind(13,m_skierCover.colour);bind(18,m_noise);glBindSampler(18,m_softNoise);
    if(m_detail>0){bind(10,m_lightShadow,GL_TEXTURE_2D_ARRAY);bind(11,m_skierShadow,GL_TEXTURE_2D_ARRAY);bind(12,m_sunShadow);for(GLuint i=10;i<13;++i)glBindSampler(i,m_plainDepth);}
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    // The jumper first: everything behind is rejected early.
    STAGE("jumper small");const GLenum places[]{GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};glDrawBuffers(3,places);const float still[4]{};glClearBufferfv(GL_COLOR,2,still); // only what moves on its own writes its way
    use(m_skierSmall);drawFigures(m_skierSmall,scene,true);
    if(scene.ceremony>=0 && m_ceremony){drawCeremony(scene);}
    if(!scene.stylePortrait)drawHill(scene);
    glColorMaski(2,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    STAGE("sky");use(m_sky);bind(4,m_panorama);
    glUniform1i(uniform(m_sky,"stylePortrait"),scene.stylePortrait);
    set(m_sky,"panoramaRange",{HillScene::panoramaLow,HillScene::panoramaHigh,m_scenery.veil,m_scenery.air.gloom});
    glUniform1f(uniform(m_sky,"panoramaShaded"),m_valleyArea.z()>0 && m_panoramaSun?1.f:0.f);
    glDepthMask(GL_FALSE);screen();glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
}

void Renderer::drawHill(const Scene &scene)
{
    // Lamps make each point of the buildings expensive: first only the nearest walls are found.
    STAGE("structures");for(auto *b:{&m_beam,&m_structures,&m_landing,&m_terrain})look(*b);
    // Decide before a mast enters the shot, then keep it that way until it is
    // completely off screen. Light sources and the shadow passes stay intact.
    if(!m_animation || scene.ceremony>=0 || scene.view.firstPerson)m_mastVisibility.clear();
    else {
        const auto &masts=m_hill->masts;
        if(scene.view.cut || m_mastVisibility.size()!=masts.size())m_mastVisibility.fill(0,masts.size());
        const auto w=m_steadyView.row(3);
        const auto x=m_steadyView.row(0),y=m_steadyView.row(1);
        const QVector4D planes[]{w+x,w-x,w+y,w-y,w+m_steadyView.row(2)};
        for(int n=0;n<masts.size();++n) {
            const auto &mast=masts[n];
            int &state=m_mastVisibility[n];
            // Capsule around the whole pole, including the lamp housing and a margin for jitter.
            bool outside=false;
            for(const auto &plane:planes) {
                QVector3D tip=mast.top;
                if(plane.y()<0)tip.setY(mast.ground-1);
                if(QVector4D::dotProduct(plane,QVector4D(tip,1)) < -3.f*plane.toVector3D().length()){
                    outside=true;break;
                }
            }
            if(outside){state=0;continue;}
            if(!state) {
                // Leave the far bank visible. Clear the near bank for the full
                // run of the jumper, even when the camera leads or trails him.
                const float side=mast.top.z()<0?-1.f:1.f;
                state=side*(scene.view.eye.z()-mast.top.z())>=-4.f?-1:1;
            }
            if(state>0)continue;
            for(int i=m_structures.seen.size()-1;i>=0;--i) {
                const auto range=m_structures.seen[i];
                const int start=range.first,end=start+range.second;
                if(end<=mast.first || start>=mast.end)continue;
                m_structures.seen.removeAt(i);
                if(end>mast.end)m_structures.seen.insert(i,std::make_pair(mast.end,end-mast.end));
                if(start<mast.first)m_structures.seen.insert(i,std::make_pair(start,mast.first-start));
            }
        }
    }
    const auto build=[&]{for(const auto *b:{&m_beam,&m_structures})drawSeen(*b);};
    const auto moving=[&](bool on){const GLboolean write=on?GL_TRUE:GL_FALSE;glColorMaski(2,write,write,write,write);};
    use(m_depth);glUniformMatrix4fv(uniform(m_depth,"depthMatrix"),1,GL_FALSE,m_uniforms->viewProjection);glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);build();
    for(const auto *b:{&m_landing,&m_terrain})drawSeen(*b); // what a ridge hides is not drawn either
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    use(m_object);moving(false);glDepthMask(GL_FALSE);build();glDepthMask(GL_TRUE);moving(true);
    if(scene.held && !scene.held->indices.isEmpty()) {
        // What the viewer holds as a fan: new every picture, it moves with the head.
        release(m_heldThings);m_heldThings=upload(*scene.held);
        use(m_heldObject);glUniformMatrix4fv(uniform(m_heldObject,"heldBefore"),1,GL_FALSE,scene.heldBefore.constData());
        glBindVertexArray(m_heldThings.vao);glDrawElements(GL_TRIANGLES,m_heldThings.count,GL_UNSIGNED_INT,nullptr);
    }
    STAGE("flags");use(m_flag);glBindVertexArray(m_flags.vao);glDrawElementsInstanced(GL_TRIANGLES,m_flags.count,GL_UNSIGNED_INT,nullptr,m_flags.instanceCount);
    STAGE("crowd");drawCrowd(scene);
    // A crown is ten branches deep. First only their places are found, then each point of the picture gets
    // the colours of the nearest one; the few triangles of the far trees need no such care.
    bind(4,m_needles);
    const auto plant=[&](int from,int to){for(int i=from;i<to;++i){const auto &b=m_visibleTrees[i];if(b.instanceCount<1)continue;glBindVertexArray(b.vao);glDrawElementsInstanced(GL_TRIANGLES,b.count,GL_UNSIGNED_INT,nullptr,b.instanceCount);}};
    STAGE("tree places");use(m_treePlaces);glUniform1f(uniform(m_treePlaces,"bare"),bareTrees());glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);plant(0,4);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);moving(false);
    STAGE("trees");use(m_tree);glUniform1f(uniform(m_tree,"bare"),bareTrees());glDepthMask(GL_FALSE);glDepthFunc(GL_EQUAL);plant(0,4);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);STAGE("far trees");plant(4,6);
    // The ground is expensive, so whatever hides it comes first.
    GLint covered=0,photographed=0;glActiveTexture(GL_TEXTURE7);glGetIntegerv(GL_TEXTURE_BINDING_2D,&covered);if(m_land)bind(7,m_land);
    glActiveTexture(GL_TEXTURE5);glGetIntegerv(GL_TEXTURE_BINDING_2D,&photographed);if(m_photo)bind(5,m_photo);
    STAGE("ground");use(m_ground);set(m_ground,"coverArea",m_landArea);set(m_ground,"photoU",m_photo?m_photoU:QVector4D());set(m_ground,"photoV",m_photoV);set(m_ground,"trackArea",{1/HillScene::tracksWidth,1/m_hill->tracksLength,0,0});set(m_ground,"torn",tornSnow(scene));for(const auto *b:{&m_landing,&m_terrain})drawSeen(*b);
    bind(7,GLuint(covered));bind(5,GLuint(photographed));
}

// Snow, spray, fireworks and the trails of the wind are too small and too quick for a picture made of
// many: they are drawn onto the finished one, or into the glow when bright is set.
void Renderer::drawParticles(const Scene &scene,int width,int height,bool glow)
{
    const QVector4D picture(glow?1.f:-1.f,glow?0.f:m_scenery.exposure,m_uniforms->shift[0]*.5f,m_uniforms->shift[1]*.5f); // the rows of the finished picture run downwards
    glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,0x88F9,GL_ZERO,GL_ONE); // GL_SRC1_COLOR
    bind(0,m_noise);bind(15,m_distances[m_turn].colour);
    if(!glow && m_trails.count>0){use(m_ribbon);set(m_ribbon,"picture",picture);set(m_ribbon,"window",{1.f/width,1.f/height,0,0});glBindVertexArray(m_trails.vao);glDrawArrays(GL_TRIANGLES,0,m_trails.count);}
    use(m_particle);const float h=height*.5f;set(m_particle,"picture",picture);set(m_particle,"window",{1.f/width,1.f/height,m_between>0?m_blurTime/m_between:0.f,m_between});
    set(m_particle,"lens",{width*.5f,h,m_scenery.air.wet?.022f:m_scenery.air.blow>10?.014f:.009f,h/std::tan(scene.view.fieldOfView*.00872665f)});
    if(scene.ceremony>=0 && m_ceremony){const auto tints=m_ceremony->palette();glUniform4fv(uniform(m_particle,"tint"),Ceremony::tints,reinterpret_cast<const float *>(tints.constData()));}
    glBindVertexArray(m_flakes.vao);glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,m_flakes.instanceCount);
    glDisable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE); // a blend of two colours must not stay set: nothing is drawn into several textures then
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
    startTimer();const bool alone=wait && (m_first || scene.view.cut);draw(scene,size,seconds,o.target);
    if(alone) { // nothing to join it with: a single picture that somebody waits for is looked at a few times more
        Scene still=scene;still.view.cut=false;for(int i=0;i<9;++i)draw(still,size,0,o.target);
    }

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
    const auto &wanted=Scenery::byId(scene.scenery);const bool hour=wanted.id!=m_scenery.id || !m_sunReady;const QVector3D sun=m_scenery.sunDirection;
    // Flakes are spread anew only for another weather, or when a gale starts or stops carrying the snow.
    if(scene.environment.weather!=m_environment.weather || (scene.environment.felt().drift>0)!=(m_environment.felt().drift>0))weather(scene.environment);
    if(hour || scene.environment!=m_environment) {
        m_environment=scene.environment;m_scenery=wanted.in(m_environment);m_bounceReady=false;
        const auto &where=m_geometry.certificate();
        if(m_hill && m_hill->real)m_scenery.sunDirection=m_hill->real->sun(m_scenery.id,int(m_environment.season),m_scenery.sunDirection,m_environment.date,m_environment.solarMinute);
        else if(where.latitude)m_scenery.sunDirection=Surroundings::sunAt(*where.latitude,where.bearing,m_scenery.id,int(m_environment.season),m_scenery.sunDirection,m_environment.date,m_environment.solarMinute);
        else if(m_environment.solarMinute>=0)m_scenery.sunDirection=Surroundings::sunAt(47,where.bearing,wanted.id,m_environment.season,m_scenery.sunDirection,m_environment.date,m_environment.solarMinute);
        if(m_scenery.sunDirection.y()<=0 && wanted.id!="night"){
            // Polar night: keep the selected preset ID for the renderer cache.
            const auto below=m_scenery.sunDirection;
            m_scenery=Scenery::byId(below.y()<-.10f?"night":"dusk").in(m_environment);
            m_scenery.id=wanted.id;
            m_scenery.sunDirection=below;
        }
        shadeValley();
        if(hour || sun!=m_scenery.sunDirection){renderSunShadow();m_first=true;}
    }
    if(m_wantedDetail!=m_detail && m_wantedDetail!=m_refusedDetail){QString error;if(!compile(m_wantedDetail,error)){qWarning("3D detail: %s",qPrintable(error));m_refusedDetail=m_wantedDetail;}}
    resize(m_picture<.995f?QSize(std::max(16,int(std::lround(size.width()*m_picture))),std::max(16,int(std::lround(size.height()*m_picture)))):size);paintBib(scene.number);
    if(scene.partner.shown && (!m_partnerBib || scene.partner.number!=m_partnerBibNumber)){if(m_partnerBib)glDeleteTextures(1,&m_partnerBib);m_partnerBib=bib(scene.partner.number);m_partnerBibNumber=scene.partner.number;}
    placeBeam(m_animation?m_animation->script().gate:m_geometry.certificate().gates/2);
    m_dynamic.resize(Bone::Count*16);for(int i=0;i<Bone::Count;++i)store(m_dynamic.data()+i*16,scene.skier.bones[std::size_t(i)]);
    updateUniforms(scene,float(size.width())/size.height(),seconds);
    STAGE("jumper shadows");renderSkierShadows(scene);STAGE("other");
    if(!scene.stylePortrait) {
        selectTrees(scene);selectCrowd(scene,seconds);updateParticles(scene,seconds);updateTrails(scene,seconds);
    }
    glBindBuffer(GL_UNIFORM_BUFFER,m_uniformBuffer);glBufferSubData(GL_UNIFORM_BUFFER,0,sizeof(Uniforms),m_uniforms.get());glBindBufferBase(GL_UNIFORM_BUFFER,0,m_uniformBuffer);
    if(!m_bounceReady)renderBounce();

    const bool hazy=m_scenery.haze>.01f || m_detail>0;m_turn=1-m_turn;
    glBindFramebuffer(GL_FRAMEBUFFER,m_world);glViewport(0,0,m_renderSize.width(),m_renderSize.height());STAGE("clear");glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);
    drawWorld(scene);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    resolve(hazy);renderFigures(scene,hazy);
    // Glow around lamps and bright snow.
    const Target &picture=m_memory[m_turn];const float shutter=scene.reducedMotion || m_first || scene.view.cut?0.f:m_shutter;m_blurTime=shutter*float(std::min(seconds,.04));m_between=float(seconds);
    const QRectF around=share(m_figureArea);const QVector4D area(float(around.left()),float(around.top()),float(around.right()),float(around.bottom()));
    // The exposure settles within a second, at once after a cut.
    if(!m_measured.fbo)m_measured=target(1,1,GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT);
    glBindFramebuffer(GL_FRAMEBUFFER,m_measured.fbo);glViewport(0,0,1,1);use(m_meter);bind(4,picture.colour);bind(5,m_worldTextures[1]);set(m_meter,"fair",{m_scenery.sunShadows?std::max(0.f,1-2*m_scenery.veil):0.f,0,0,0});glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const int asked=int(m_uniforms->shift[3]);set(m_meter,"pace",{m_first || scene.view.cut?1.f:float(1-std::exp(-seconds*2.6)),.15f+.7f*std::fmod(asked*.618f,1.f),.15f+.7f*std::fmod(asked*.383f,1.f),m_scenery.usual});screen();glDisable(GL_BLEND);
    STAGE("bloom");use(m_shrink);bind(7,m_figure[m_turn].colour);set(m_shrink,"area",area);GLuint source=picture.colour;float sw=float(picture.width),sh=float(picture.height);
    for(int i=0;i<m_bloom.size();++i) {
        const auto &t=m_bloom[i];glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glViewport(0,0,t.width,t.height);bind(4,source);
        set(m_shrink,"texel",{1/sw,1/sh,i==0?1.f:0.f,0});screen();source=t.colour;sw=float(t.width);sh=float(t.height);
        if(i==0 && scene.ceremony>=0 && m_ceremony){drawParticles(scene,t.width,t.height,true);use(m_shrink);}
    }
    use(m_grow);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
    for(int i=int(m_bloom.size())-1;i>0;--i) {
        const auto &from=m_bloom[i],&to=m_bloom[i-1];glBindFramebuffer(GL_FRAMEBUFFER,to.fbo);glViewport(0,0,to.width,to.height);bind(4,from.colour);
        set(m_grow,"texel",{1.f/from.width,1.f/from.height,.92f,0});screen();
    }
    glDisable(GL_BLEND);
    STAGE("final");glBindFramebuffer(GL_FRAMEBUFFER,output.fbo);glViewport(0,0,output.width,output.height);use(m_final);
    bind(4,picture.colour);bind(5,m_distances[m_turn].colour);bind(7,m_figure[m_turn].colour);set(m_final,"area",area);bind(6,m_bloom.isEmpty()?0:m_bloom.first().colour);
    set(m_final,"settings",{shutter,m_scenery.exposure,.28f,.55f});set(m_final,"texel",{m_size.width()<output.width?1.f:0.f,0,float(m_size.width()),float(m_size.height())});
    // A long lens close to the jumper cannot keep the forest sharp as well, a wide one can.
    const float distance=(scene.skier.pelvis-scene.view.eye).length(),shownHeight=2*distance*std::tan(scene.view.fieldOfView*.00872665f);
    const bool focused=scene.broadcastLens && m_detail>0 && !scene.view.firstPerson && scene.ceremony<0 && !area.isNull() && around.width()>0;
    // Camera operator follows a change of range, but cuts always start in focus.
    if(!focused || scene.reducedMotion || scene.view.cut || m_first || m_focusDistance<=0)
        m_focusDistance=distance;
    else m_focusDistance=std::clamp(m_focusDistance+(distance-m_focusDistance)*float(1-std::exp(-seconds*15)),.93f*distance,1.07f*distance);
    const float tele=std::clamp((40.f-scene.view.fieldOfView)/35.f,0.f,1.f);
    set(m_final,"focus",{focused?std::min(.0052f*m_size.height(),.0105f*m_size.height()/std::max(.5f,shownHeight))*std::clamp((48-scene.view.fieldOfView)/13,0.f,1.f)*(.68f+.48f*tele):0.f,m_focusDistance,scene.broadcastLens?1.f:0.f,0});
    bind(9,m_measured.colour);screen();
    if(!scene.stylePortrait){STAGE("particles");drawParticles(scene,output.width,output.height,false);}
    glDepthMask(GL_TRUE);m_first=false;
}

}
