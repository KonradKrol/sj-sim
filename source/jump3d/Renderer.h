#pragma once
#include "Ceremony.h"
#include "HillScene.h"
#include "JumpAnimation.h"
#include "Scenery.h"
#include <QHash>
#include <QImage>
#include <QMatrix4x4>
#include <QOpenGLExtraFunctions>
#include <QSize>
#include <QStringList>
#include <QVariantMap>
#include <QVector>
#include <array>
#include <memory>

namespace Jump3D {

struct View {
    QVector3D eye,target{1,0,0},up{0,1,0};
    float fieldOfView=40,nearPlane=.15f; // vertical, degrees
    bool firstPerson=false;
    bool skisOnly=false;                 // the camera sits where the body would be
    bool cut=false;                      // do not blur across a change of camera
};

// What the jumper wears, in linear light. Given as #rrggbb by people; a missing or wrong colour stays
// that of the usual outfit of the game.
struct Outfit {
    QVector3D skis,boots,straps,legs,sleeves,gloves,helmet,legsBack,sleevesBack;
    QVector3D leaderBib{-1,-1,-1};
    bool ownSkis=false; // false: the printed top sheet of the usual skis
    Outfit():Outfit(from({})) {}
    struct Raw {};explicit Outfit(Raw) {} // the colours are filled in afterwards
    static const QStringList &keys();  // the colours above, in the same order
    static const QStringList &usual(); // #rrggbb of each
    static Outfit from(const QVariantMap &colours);
    static QString checked(const QString &colour); // #rrggbb in small letters, empty when it is not a colour
};

struct Scene {
    Frame frame;
    SkierTransforms skier;
    View view;
    double toBeat=-1,toAdvance=-1;
    bool windTrails=true;
    bool stylePortrait=false;
    bool showSkier=true;
    bool reducedMotion=false;
    QString scenery;
    Environment environment;
    QString number;                      // printed on the bib
    Outfit outfit;
    double clock=0;                      // seconds for flags and snow, also while the jumper waits
    double sky=-1;                       // second of the thunderstorm, negative: no lightning
    int crowd=60;                        // how many spectators came, see turnout()
    std::shared_ptr<const Audience> audience; // whose flags they carry
    int favourite=-1;                    // index of the jumper's country among these flags
    double ceremony=-1;                  // second of the ceremony with the podium, negative outside of it
    // The other athlete of a knockout pair, who waits at the bottom of the outrun.
    struct Partner {bool shown=false;SkierTransforms skier;QString number;Outfit outfit;};
    Partner partner;
    // Seen with the eyes of a fan: what the fan holds and where it was one picture ago, how near people are drawn, how loud the fan is.
    const Mesh *held=nullptr;QMatrix4x4 heldBefore;float peopleFrom=2.6f,fanSpirit=0;
    bool greeting=false; // the people nearby look at the camera and wave to it, lit by its lamp
    float joy=-1; // 0..1: how glad the people are whatever happens on the hill, as when a camera shows them; negative: they follow the jump
};

// A finished picture: either pixels, or a texture that another context of the same group can draw.
struct Picture {
    QImage image;
    GLuint texture=0;
    int slot=-1; // place of the texture, to be given back when it is no longer shown
    QSize size;
    bool isNull() const {return image.isNull() && !texture;}
};

// Small forward renderer on OpenGL 3.3 core. Needs a current context; owns every GL object.
class Renderer : protected QOpenGLExtraFunctions {
public:
    Renderer();
    ~Renderer(); // the context must be current
    bool initialize(QString &error);
    void setHill(const HillGeometry &hill,int stands=0);
    int spectators() const {return m_present;} // on the stands now
    const HillScene *hillScene() const {return m_hill.get();}
    void setAnimation(const JumpAnimation *animation) {m_animation=animation;m_trackStarted=false;m_spray.clear();}
    // The podium of a finished competition on the hill that is shown now; nothing removes it.
    void setCelebration(const Celebration *celebration);
    const Ceremony *ceremony() const {return m_ceremony.get();}
    // Renders and returns the newest finished picture. Read-back is asynchronous: the
    // picture is two frames old unless wait is set.
    QImage render(const Scene &scene,QSize size,double seconds,bool wait=false);
    // The same without copying the pixels: the picture stays on the graphics card. Slots that are
    // still shown or waiting to be shown are left alone. The picture is one frame old.
    Picture renderShared(const Scene &scene,QSize size,double seconds,int shown,int waiting);
    // Fraction of the resolution in which the world is drawn each time, adapted to the GPU: consecutive
    // pictures look between the points of each other and together show every point of the window.
    // picture: fraction in which they are joined and in which the jumper is drawn, for slow cards.
    void setQuality(float scale,float picture=1) {m_scale=scale;m_picture=picture;}
    float quality() const {return m_scale;}
    QSize renderSize() const {return m_renderSize;}
    // 0: the light of a fast picture, 1: soft shadows, contact shading, beams cut by trees, 2: the same with more care.
    void setDetail(int detail) {m_wantedDetail=detail;}
    int detail() const {return m_detail;}
    // Streaks of the background behind a following camera, 0 switches them off.
    void setMotionBlur(float shutter) {m_shutter=shutter;}
    // Time the graphics card needed for a recent picture, 0 when not measured yet.
    double gpuMilliseconds() const {return m_gpuMilliseconds;}
private:
    struct Piece {float low[3],high[3];}; // the box around some consecutive triangles of a large mesh
    struct Buffer {GLuint vao=0,vertices=0,indices=0,instances=0;int count=0,instanceCount=0;QVector<Piece> pieces;QVector<std::pair<int,int>> seen;}; // seen: first and number of the corners in the picture
    struct Target {GLuint fbo=0,colour=0;int width=0,height=0;};
    GLuint program(const QByteArray &vertex,const QByteArray &fragment,const QByteArray &defines,QString &error);
    GLuint texture(const QImage &image,bool repeat,bool mipmaps=true,float anisotropy=8);
    GLint uniform(GLuint program,const char *name);
    void findLights();
    bool compile(int detail,QString &error); // the programs that look different with more detail
    void renderBounce();
    void resolve(bool hazy);
    Buffer upload(const Mesh &mesh);
    Buffer upload(const SkinMesh &mesh);
    void look(Buffer &buffer);             // which pieces are in the picture
    void drawSeen(const Buffer &buffer);
    void describe(const Mesh *);
    void attachInstances(Buffer &buffer,const void *data,int count);
    Buffer withOwnInstances(const Buffer &mesh); // same triangles, separate dynamic placement
    void release(Buffer &buffer);
    void release(Target &target);
    Target target(int width,int height,GLenum internal,GLenum format,GLenum type);
    void resize(QSize size);
    void renderStaticShadows();
    void renderSunShadow();
    void renderSkierShadows(const Scene &scene);
    QVector4D tornSnow(const Scene &scene) const;
    void bodyForces(GLuint program,const Scene &scene); // air, bent joints and skis for the shaders of the jumper
    void dress(GLuint program,const Outfit &outfit);
    void drawWorld(const Scene &scene);
    void drawHill(const Scene &scene);
    void drawParticles(const Scene &scene,int width,int height,bool glow);
    void updateUniforms(const Scene &scene,float aspect,double seconds);
    void updateParticles(const Scene &scene,double seconds);
    void updateTrails(const Scene &scene,double seconds);
    void selectTrees(const Scene &scene);
    float bareTrees() const {return m_environment.season==Environment::Winter?1.f:m_environment.season==Environment::Autumn?.15f:0.f;} // broadleaved trees without leaves
    void selectCrowd(const Scene &scene,double seconds);
    void drawCrowd(const Scene &scene);
    void drawCeremony(const Scene &scene);
    GLuint bib(const QString &number);
    GLuint flagArray(const QVector<QImage> &flags);
    void bindFigure(GLuint program,const Scene &scene,const Ceremony::Figure &figure);
    void paintBib(const QString &number);
#ifdef JUMP3D_PROFILE
    void stage(const char *name);
#endif
    void use(GLuint program);
    void set(GLuint program,const char *name,const QVector4D &value);
    void bind(int unit,GLuint texture,GLenum kind=GL_TEXTURE_2D);
    void screen();

    struct Uniforms; // mirrors the std140 block of common.glsl
    std::unique_ptr<Uniforms> m_uniforms;
    std::unique_ptr<HillScene> m_hill;
    QHash<const TreeInstance *,bool> m_treeHidden, m_nextTreeHidden;
    QVector<int> m_mastVisibility; // 0 outside the frame, 1 visible, -1 hidden
    HillGeometry m_geometry;
    const JumpAnimation *m_animation=nullptr;
    Scenery m_scenery;
    Environment m_environment;
    float m_snowShown=1; // follows the chosen share of snow smoothly
    bool m_initialized=false,m_first=true,m_sunReady=false;
    GLuint m_uniformBuffer=0;
    QVector<std::pair<std::pair<GLuint,const char *>,GLint>> m_locations;
    GLuint m_ground=0,m_object=0,m_heldObject=0,m_tree=0,m_flag=0,m_skier=0,m_sky=0,m_particle=0,m_ribbon=0,m_depth=0,m_treeDepth=0,m_treePlaces=0,m_skierDepth=0,m_scatter=0,m_shrink=0,m_grow=0,m_final=0,m_meter=0;
    GLuint m_noise=0,m_atlas=0,m_needles=0,m_bib=0,m_panorama=0;
    QString m_bibNumber;QImage m_lettering;
    GLuint m_partnerBib=0;QString m_partnerBibNumber;QVector<float> m_partnerBefore; // of the other athlete of a pair
    // The podium: steps with their lettering, flags on the masts, bibs of the best.
    std::unique_ptr<Ceremony> m_ceremony;
    GLuint m_banner=0,m_places=0,m_hoisted=0;
    Buffer m_podium,m_banners;
    QVector<std::pair<QString,GLuint>> m_bibs;
    // The audience: everybody, then those in the picture near the camera, further away, far away, with flags, and those whose faces are seen: from close and from very close.
    GLuint m_crowd=0,m_crowdFlag=0,m_crowdFaces=0,m_nations=0;
    std::shared_ptr<const Audience> m_audience;
    QVector<Spectator> m_people,m_chosenPeople[7];int m_present=0;
    Buffer m_spectators[6],m_handFlags;
    QVector<QVector4D> m_teamColours;
    float m_cheer=.12f,m_applause=0;double m_cheerClock=0;float m_cheerStep=0;bool m_seated=false;
    void placeBeam(int gate);
    Buffer m_terrain,m_landing,m_structures,m_trees[6],m_visibleTrees[6],m_flags,m_skierMesh,m_distantSkier,m_flakes,m_trails,m_beam,m_heldThings;
    int m_beamGate=0;
    GLuint m_lightShadow=0,m_sunShadow=0,m_skierShadow=0,m_shadowFbo=0,m_emptyVao=0;
    // A small picture of the world: colours, facts about each point, way of the jumper, depth.
    GLuint m_world=0,m_worldTextures[4]{};
    Target m_small,m_distances[2],m_memory[2];int m_turn=0; // put together, the last two with distances, and what all so far have shown
    enum Memory {Nothing,Colours,Everything} m_known=Nothing;
    int m_shake=0;QVector2D m_shiftBefore;QMatrix4x4 m_steadyView,m_lensBefore;std::array<std::array<double,3>,3> m_axes{};QVector3D m_lastCamera;QVector<float> m_bonesBefore;
    // The jumper alone: twice what has been seen so far, then the newest picture with its way and depth.
    Target m_figure[3];GLuint m_figureExtra[2]{},m_skierSmall=0,m_join=0;QRect m_figureArea;int m_figureAge=0;
    QRect figureArea(const Scene &scene) const;
    QRectF share(const QRect &area) const;
    void drawFigures(GLuint program,const Scene &scene,bool reduced);
    void renderFigures(const Scene &scene,bool hazy);
    QSize m_size,m_renderSize;
    int m_detail=-1,m_wantedDetail=0,m_refusedDetail=-1,m_sizedDetail=-1;
    GLuint m_bounceProgram=0,m_distance=0,m_occlusion=0,m_soften=0,m_resolve=0,m_settle=0,m_cover=0,m_spread=0;
    GLuint m_tracks=0,m_plainDepth=0,m_softNoise=0,m_gather=0;
    GLuint m_land=0;QVector4D m_landArea; // what covers the land of a hill with a map
    GLuint m_photo=0;QVector4D m_photoU,m_photoV; // the aerial photograph of the land near a hill
    GLuint m_valley=0;QVector4D m_valleyArea;QVector3D m_valleySun; // shade of its mountains for this sun
    GLuint m_panoramaSun=0; // the same over the distant mountains of the panorama
    void shadeValley();
    Target m_bounce,m_near[3];                                   // distance, occlusion, occlusion without its pattern
    bool m_bounceReady=false;QVector4D m_sunAhead;
    Target m_measured; // brightness of the picture, for the exposure
    Target m_haze,m_rawHaze,m_coarse,m_skierCover;
    struct Output {Target target;GLsync done=nullptr;};
    static constexpr int outputs=4; // shown, waiting, being drawn and the next one
    Output m_outputs[outputs];int m_lastOutput=-1;
    void draw(const Scene &scene,QSize size,double seconds,Target &output);
    void startTimer();
    void stopTimer();
    bool m_measuring=false;
    QVector<Target> m_bloom;
    static constexpr int readbacks=3; // two frames may be in flight
    GLuint m_readback[readbacks]{};QSize m_readbackSize[readbacks];int m_readbackIndex=0;
    float m_scale=1,m_picture=1,m_shutter=0,m_fineness=0,m_blurTime=0,m_between=0;
    GLuint m_timer[4]{};bool m_timerUsed[4]{};int m_timerIndex=0;double m_gpuMilliseconds=0;

    struct Flake {QVector3D position;float size;};
    static constexpr int smokePuffs=14; // along the plume of one chimney
    QVector<Flake> m_veils;          // snow or spray carried low over the ground
    QVector3D m_blowing{-.35f,0,.94f};float m_storm=0,m_thick=0; // direction and strength of the wind that belongs to the weather, how thick the air is now
    struct Spray {QVector3D position,velocity;float age,life,size,grow=2.6f,opacity=.55f,weight=6.2f;};
    struct Trail {QVector<QVector3D> points;float age=0,life=0,height=0;QVector3D head;double distance=0,side=0;};
    QVector<Flake> m_snow; // or drops of rain
    void weather(const Environment &environment);
    QVector<Spray> m_spray;double m_sprayTime=0; // up to which second of the jump the snow was thrown
    QVector<Trail> m_wind;
    QVector<float> m_dynamic;
    QVector<TreeInstance> m_chosenTrees[6],m_trodden; // m_trodden: the fall line after the jumper
    QVector<std::pair<int,const TreeInstance *>> m_treeOrder[4]; // step of distance
    QVector3D m_lastEye;double m_drift=0;
    bool m_trackStarted=false;
    quint32 m_random=1;
    float random() {m_random=m_random*1664525u+1013904223u;return float(m_random>>8)/float(1<<24);}
};

}
