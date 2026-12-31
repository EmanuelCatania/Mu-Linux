// Verificación del backend BMD real en un contexto oculto, sin assets ni red.
#define NOMINMAX
#include "platform/GL/glad.h"
// Cargar GL antes de los aliases ABI Win32 de la prueba POSIX.
#include "platform/PlatformHeaders.h"
#include "platform/GLFunctions.h"
#include "platform/ITimer.h"
#include "render/BMDDevice.h"
#include "render/BufferedDraw.h"
#include "render/Gfx.h"
#include "render/MeshDraw.h"
#include "render/RenderProfile.h"
#include "render/RenderState.h"
#include "render/ResourceTables.h"
#include "render/Skinning.h"
#include "rhi/GfxDevice.h"
#include <SDL3/SDL.h>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

int AlphaBlendType=0;
char CullFaceEnable=0,AlphaTestEnable=0,TextureEnable=0,DepthTestEnable=0,FogEnable=0;
DWORD DepthMaskEnable=0,CachTexture=0xffffffffu;
char* g_BitmapsRaw=ResourceTables::TextureBase();
static std::vector<std::string> diagnostics;
extern "C" void DbgLogPublic(const char* text){
    if(std::strstr(text,"PerfilR4 BMD:")){diagnostics.emplace_back(text);std::puts(text);}
}
// La ruta de materiales no puede invocar estos respaldos de estado.
void GL_SetBlendAdditive(){std::abort();}
void GL_SetBlendSrcAlpha(){std::abort();}
void GL_SetBlendSrcOver(char){std::abort();}
void GL_ResetState(){std::abort();}
void GL_EnableLightMap(){std::abort();}
void GL_SetAlphaTest(char){std::abort();}
void GL_DisableDepthWrites(){std::abort();}
void GL_EnableDepthWrites(){std::abort();}
void GL_BindTextureSlot(int slot){assert(Materials::BindTexture({slot}));}

namespace TerrainDraw {void InvalidateBoundTexture(){} void InvalidateTexture(std::uint32_t){}}
namespace Platform {
class ProbeTimer final:public ITimer {
    std::chrono::steady_clock::time_point origin=std::chrono::steady_clock::now();
public:
    double offset=0;
    double Now(){return offset+std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-origin).count();}
    int64_t CounterFrequency()override{return 1000000;}
    bool ReadCounter(int64_t& value)override{value=static_cast<int64_t>(Now()*1000);return true;}
    LocalDateTime LocalTime()override{return {};}
    uint32_t Ticks()override{return static_cast<uint32_t>(Now());}
    uint32_t MultimediaTicks()override{return Ticks();}
    void SleepMilliseconds(uint32_t)override{}
    TimerStart Start()override{return {static_cast<int64_t>(Now()*1000),Ticks()};}
    double Wait(const TimerStart& start,double)override{return Now()-double(start.counter)/1000;}
    void Shutdown()override{}
};
static ProbeTimer timer;
ITimer& GetTimer(){return timer;}
}
namespace {
Platform::GLProc Resolve(const char* name){return reinterpret_cast<Platform::GLProc>(SDL_GL_GetProcAddress(name));}
using Matrix=std::array<float,16>;
Matrix CurrentMatrix(){Matrix value{};Gfx::GetMatrix(Gfx::Matrix::ModelView,value.data());return value;}
void MatrixCases(){
    if(!Materials::Enabled())Materials::Toggle();
    Gfx::MatrixMode(Gfx::Matrix::ModelView);Gfx::LoadIdentity();Gfx::Translate(.1f,.2f,.3f);
    for(int sample=0;sample<32;++sample){
        const auto initial=CurrentMatrix();BMDDevice::BeginModel();
        Gfx::Translate(.01f*sample,.02f,.03f);const auto parent=CurrentMatrix();
        BMDDevice::BeginModel();Gfx::Rotate(float(sample+1),0,0,1);BMDDevice::EndModel();assert(parent==CurrentMatrix());
        BMDDevice::EndModel();assert(initial==CurrentMatrix());
    }
    for(int physical=0;physical<2;++physical)for(int cache=0;cache<2;++cache){
        Gfx::SetEnabled(Gfx::Cap::CullFace,physical!=0);CullFaceEnable=char(cache);
        {BMDDevice::MeshScope scope(true);BMDDevice::Select({BMDDevice::Pass::Color});assert(!Gfx::IsEnabled(Gfx::Cap::CullFace)&&CullFaceEnable==0);{BMDDevice::MeshScope nestedScope(true);BMDDevice::Select({BMDDevice::Pass::Glow});assert(!Gfx::IsEnabled(Gfx::Cap::CullFace));}}
        assert(Gfx::IsEnabled(Gfx::Cap::CullFace)==(physical!=0)&&CullFaceEnable==physical);
        assert((glIsEnabled(GL_CULL_FACE)!=0)==(physical!=0));
    }
    assert(glGetError()==GL_NO_ERROR);std::puts("BMD: pila de matrices en CPU y culling anidado correctos");
}
struct Image {std::array<unsigned char,128*128*4> color{};std::array<float,128*128> depth{};};
void SetupView(int view,bool alpha,unsigned texture){
    using C=Gfx::Cap;
    BufferedDraw::Suspend();
    Gfx::Disable(C::ScissorTest);Gfx::Disable(C::StencilTest);Gfx::Disable(C::Fog);Gfx::Enable(C::DepthTest);
    Gfx::DepthFunc(Gfx::Compare::LessEqual);Gfx::DepthMask(true);
    if(alpha){Gfx::Enable(C::Blend);Gfx::BlendFunc(Gfx::Factor::SrcAlpha,Gfx::Factor::OneMinusSrcAlpha);Gfx::Enable(C::AlphaTest);Gfx::Disable(C::CullFace);}
    else{Gfx::Disable(C::Blend);Gfx::Disable(C::AlphaTest);Gfx::Enable(C::CullFace);}
    Gfx::AlphaFunc(Gfx::Compare::Greater,.25f);Gfx::Enable(C::Texture2D);Gfx::BindTexture(texture);Gfx::TexEnvMode(Gfx::TexEnv::Modulate);Gfx::Viewport(0,0,128,128);
    Gfx::MatrixMode(Gfx::Matrix::Projection);Gfx::LoadIdentity();
    if(view>=2)Gfx::Perspective(90,1,1,8);else RenderState::Ortho(-1,1,-1,1,-2,2);
    Gfx::MatrixMode(Gfx::Matrix::ModelView);Gfx::LoadIdentity();if(view>=2)Gfx::Translate(0,0,-2);if(view%2){Gfx::Translate(.1f,.05f,.03f);Gfx::Rotate(17,0,0,1);}
    Gfx::MatrixMode(Gfx::Matrix::Texture);Gfx::LoadIdentity();
    if(view%2){Gfx::Translate(.07f,.12f,0);const float scale[16]{.8f,0,0,0, 0,.7f,0,0, 0,0,1,0, 0,0,0,1};RenderState::MultiplyMatrix(scale);}
    Gfx::MatrixMode(Gfx::Matrix::ModelView);
    Gfx::ClearColor(.1f,.2f,.3f,.4f);Gfx::Clear(Gfx::ClearColorBuffer|Gfx::ClearDepthBuffer);
    AlphaBlendType=alpha?2:0;CullFaceEnable=alpha?0:1;AlphaTestEnable=alpha?1:0;TextureEnable=1;DepthTestEnable=1;DepthMaskEnable=1;FogEnable=0;
}
void CheckCoreProgram(){
    int program=0;glGetIntegerv(GL_CURRENT_PROGRAM,&program);assert(program);unsigned shaders[2]{};int count=0;glGetAttachedShaders(unsigned(program),2,&count,shaders);assert(count==2);
    for(int i=0;i<count;++i){char source[8192]{};glGetShaderSource(shaders[i],sizeof(source),nullptr,source);std::string text(source);assert(text.find("#version 330 core")!=std::string::npos);for(const char* legacy:{"gl_Vertex","gl_Color","gl_ModelView","gl_TextureMatrix","gl_TexCoord","gl_FogFragCoord","gl_Fog"})assert(text.find(legacy)==std::string::npos);}
}
Image DrawCase(int view,bool alpha,int path){
    const unsigned texture=Gfx::CreateTexture();Gfx::BindTexture(texture);
    const unsigned char pixels[16]{200,150,100,20,100,200,150,80,150,100,200,180,220,180,120,250};
    glTexImage2D(GL_TEXTURE_2D,0,alpha?GL_RGBA8:GL_RGB8,2,2,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    Gfx::TexParameter(Gfx::TexParam::MinFilter,Gfx::TexValue::Linear);Gfx::TexParameter(Gfx::TexParam::MagFilter,Gfx::TexValue::Linear);
    SetupView(view,alpha,texture);ResourceTables::EnsureTextures(36);std::memcpy(g_BitmapsRaw+35*0x38+0x2c,&texture,4);g_BitmapsRaw[35*0x38+0x28]=alpha?4:3;CachTexture=0xffffffffu;
    unsigned char face[36]{},raw[48]{},normal[60]{};face[0]=3;float local[9]{-.7f,-.7f,.1f,.7f,-.7f,-.1f,0,.7f,.2f};float world[9];std::memcpy(world,local,sizeof(world));float colors[9]{.8f,.6f,.4f,.4f,.8f,.6f,.6f,.4f,.8f},uv[6]{0,0,1,0,.5f,1},body[3]{1,1,1},lighting[3]{1,1,1};
    for(int i=0;i<3;++i){short index=short(i);for(int offset:{2,10,18})std::memcpy(face+offset+i*2,&index,2);std::memcpy(raw+i*16+4,local+i*3,12);float n[3]{0,0,1};std::memcpy(normal+i*20+4,n,12);}
    int model=0;float bones[12]{1,0,0,0,0,1,0,0,0,0,1,0},direction[3]{0,0,1},coefficients[3]{.5f,.5f,.25f},origin[3]{};
    if(path){Skinning::Source source{face,raw,normal,world,lighting,3,3};Skinning::Capture(&model,bones,1,1,1,origin,direction,coefficients,&source,1);if(path==2)world[0]+=.125f;}
    else Skinning::Invalidate();
    Image image;
    {
        RenderProfile::Frame frame(true,7);
        BMDDevice::BeginModel();
        {
            BMDDevice::MeshScope scope(false);
            BMDDevice::Select({BMDDevice::Pass::Surface,0,35,alpha});
            auto attributes=BufferedDraw::CaptureAttributes();
            MeshDraw::Input input{face,face,1,3,3,3,world,colors,uv,uv,2,true,false,.75f,0,0,body,path?&model:nullptr,&attributes};assert(MeshDraw::Draw(input));
            CheckCoreProgram();BMDDevice::Select({BMDDevice::Pass::Exit});
        }
        BMDDevice::EndModel();
        BufferedDraw::Flush();
        glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,image.color.data());glReadPixels(0,0,128,128,GL_DEPTH_COMPONENT,GL_FLOAT,image.depth.data());
        Platform::timer.offset+=2101;
    }
    BufferedDraw::Suspend();Gfx::DeleteTexture(texture);CachTexture=0xffffffffu;assert(glGetError()==GL_NO_ERROR);return image;
}
void Images(){
    if(!Materials::Enabled())Materials::Toggle();
    RenderProfile::Toggle();unsigned cases=0;
    for(int view=0;view<4;++view)for(int alpha=0;alpha<2;++alpha){
        const auto cpu=DrawCase(view,alpha,0);
        unsigned covered=0;for(float d:cpu.depth)if(d<1)++covered;
        assert(covered>0);
        // La pose en GPU y la deformada (que vuelve a la CPU) deben dar la misma imagen.
        for(int path=1;path<3;++path){
            const auto other=DrawCase(view,alpha,path);
            for(std::size_t i=0;i<cpu.depth.size();++i){
                if(cpu.depth[i]!=other.depth[i]&&path==1){std::fprintf(stderr,"Profundidad: vista=%d alpha=%d ruta=%d pixel=%zu cpu=%.9g gpu=%.9g\n",view,alpha,path,i,cpu.depth[i],other.depth[i]);assert(false);}
            }
            if(path==1)assert(cpu.color==other.color);
            ++cases;
        }
    }
    RenderProfile::Toggle();
    for(const auto& line:diagnostics)assert(line.find("error_ambito_matriz")==std::string::npos);
    std::printf("BMD: %u escenas CPU/GPU/deformacion con programas 3.3 core\n",cases);
}
// Brillo (chrome): la malla residente calcula la UV en el shader; tiene que dar
// la misma imagen que la ruta que arma los vértices en CPU.
Image ChromeCase(int view,bool resident,int variant){
    MeshDraw::Release();
    const unsigned texture=Gfx::CreateTexture();Gfx::BindTexture(texture);
    const unsigned char pixels[16]{200,150,100,255,100,200,150,255,150,100,200,255,220,180,120,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,2,2,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    Gfx::TexParameter(Gfx::TexParam::MinFilter,Gfx::TexValue::Linear);Gfx::TexParameter(Gfx::TexParam::MagFilter,Gfx::TexValue::Linear);
    SetupView(view,false,texture);
    static unsigned char face[36]{},raw[48]{},normal[60]{};face[0]=3;
    const float local[9]{-.7f,-.7f,.1f,.7f,-.7f,-.1f,0,.7f,.2f};
    const float normals[9]{0,0,1,.6f,0,.8f,0,.8f,.6f};
    for(int i=0;i<3;++i){short index=short(i);for(int offset:{2,10,18})std::memcpy(face+offset+i*2,&index,2);std::memcpy(raw+i*16+4,local+i*3,12);std::memcpy(normal+i*20+4,normals+i*3,12);}
    // Hueso girado 90 grados en Z: la normal tiene que rotar con la pose.
    const float bones[12]{0,-1,0,0, 1,0,0,0, 0,0,1,0};
    float world[9],turned[9];
    for(int i=0;i<3;++i){world[i*3]=-local[i*3+1];world[i*3+1]=local[i*3];world[i*3+2]=local[i*3+2];turned[i*3]=-normals[i*3+1];turned[i*3+1]=normals[i*3];turned[i*3+2]=normals[i*3+2];}
    const float maps[2][8]{{0,0,.5f,.2f, 0,.5f,0,.5f},{.8f,0,.8f,-.3f, 1,1,0,.45f}};
    const float* map=maps[variant];float uv[6];
    for(int i=0;i<3;++i)for(int k=0;k<2;++k){const float* m=map+k*4;uv[i*2+k]=m[0]*turned[i*3]+m[1]*turned[i*3+1]+m[2]*turned[i*3+2]+m[3];}
    float lighting[3]{1,1,1},body[3]{.9f,.7f,.5f},direction[3]{0,0,1},coefficients[3]{.5f,.5f,.25f},origin[3]{};
    static int model;Skinning::Source source{face,raw,normal,world,lighting,3,3};
    Skinning::Capture(&model,bones,1,1,1,origin,direction,coefficients,&source,1);
    MeshDraw::Input input{face,face,1,3,3,3,world,nullptr,nullptr,uv,4,false,false,1.f,0,0,body,&model,nullptr,raw,normal,resident?map:nullptr};
    assert(MeshDraw::Draw(input));
    int colorArray=1;glGetVertexAttribiv(1,GL_VERTEX_ATTRIB_ARRAY_ENABLED,&colorArray);
    assert((colorArray==0)==resident);   // la residente usa color constante
    BufferedDraw::Flush();Image image;
    glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,image.color.data());glReadPixels(0,0,128,128,GL_DEPTH_COMPONENT,GL_FLOAT,image.depth.data());
    BufferedDraw::Suspend();Gfx::DeleteTexture(texture);assert(glGetError()==GL_NO_ERROR);return image;
}
void ChromeImages(){
    unsigned cases=0;
    for(int view=0;view<4;++view)for(int variant=0;variant<2;++variant){
        const auto cpu=ChromeCase(view,false,variant),gpu=ChromeCase(view,true,variant);
        assert(cpu.depth==gpu.depth);unsigned covered=0;for(float d:cpu.depth)if(d<1)++covered;assert(covered>0);
        for(std::size_t i=0;i<cpu.color.size();++i)if(std::abs(int(cpu.color[i])-int(gpu.color[i]))>1){std::fprintf(stderr,"Brillo: vista=%d variante=%d byte=%zu cpu=%d gpu=%d\n",view,variant,i,cpu.color[i],gpu.color[i]);assert(false);}
        ++cases;
    }
    std::printf("BMD: %u escenas de brillo, malla residente igual a la CPU\n",cases);
}
// Sombras: la malla indexada y el envío inmediato de los mismos triángulos
// proyectan lo mismo, también con varias texturas intercaladas.
Image ShadowCase(int view,bool indexed,bool shadows){
    MeshDraw::Release();
    unsigned textures[2]{Gfx::CreateTexture(),Gfx::CreateTexture()};
    const unsigned char solid[16]{255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255},holed[16]{255,255,255,255,255,255,255,0,255,255,255,0,255,255,255,255};
    for(int i=0;i<2;++i){Gfx::BindTexture(textures[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,2,2,0,GL_RGBA,GL_UNSIGNED_BYTE,i?holed:solid);Gfx::TexParameter(Gfx::TexParam::MinFilter,Gfx::TexValue::Nearest);Gfx::TexParameter(Gfx::TexParam::MagFilter,Gfx::TexValue::Nearest);}
    SetupView(0,false,textures[0]);Gfx::Disable(Gfx::Cap::CullFace);
    Gfx::MatrixMode(Gfx::Matrix::Projection);Gfx::LoadIdentity();RenderState::Ortho(-300,300,-300,300,-1000,1000);Gfx::MatrixMode(Gfx::Matrix::ModelView);
    if(view)Gfx::Rotate(35,1,0,0);
    const float focus[3]{0,0,0};GfxDevice::ShadowScene(true,focus,shadows?.5f:0.f);
    using V=BufferedDraw::Vertex;auto vertex=[](float x,float y,float z,float s,float t){V v{};v.position[0]=x;v.position[1]=y;v.position[2]=z;for(float& c:v.color)c=1;v.uv[0]=s;v.uv[1]=t;v.uv[3]=1;return v;};
    auto emit=[](unsigned mode,const V* v,int n){BufferedDraw::Begin(mode);BufferedDraw::Color4f(1,1,1,1);for(int i=0;i<n;++i){BufferedDraw::TexCoord2f(v[i].uv[0],v[i].uv[1]);BufferedDraw::Vertex3fv(v[i].position);}BufferedDraw::End();BufferedDraw::Flush();};
    const V floor[4]{vertex(-280,-280,0,0,0),vertex(280,-280,0,1,0),vertex(280,280,0,1,1),vertex(-280,280,0,0,1)};
    emit(7,floor,4);
    static unsigned char faces[6][72]{};
    for(int m=0;m<6;++m){
        Gfx::BindTexture(textures[m&1]);
        const float x=-200.f+m*70,y=-100.f+m*30,z=60.f+m*10;
        const float world[12]{x,y,z,x+60,y,z,x+60,y+60,z,x,y+60,z},uv[8]{0,0,1,0,1,1,0,1};
        const short corner[6]{0,1,2,0,2,3};
        for(int f=0;f<2;++f){faces[m][f*36]=3;for(int offset:{2,10,18})std::memcpy(faces[m]+f*36+offset,corner+f*3,6);}
        if(indexed){const V white=vertex(0,0,0,0,0);MeshDraw::Input input{faces[m],faces[m],2,4,0,4,world,nullptr,uv,nullptr,2,false,false,1.f,0,0,nullptr,nullptr,&white};assert(MeshDraw::Draw(input));}
        else{V v[6];for(int i=0;i<6;++i){const int c=corner[i];v[i]=vertex(world[c*3],world[c*3+1],world[c*3+2],uv[c*2],uv[c*2+1]);}emit(4,v,6);}
    }
    GfxDevice::ShadowScene(false,nullptr,0);
    Image image;glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,image.color.data());glReadPixels(0,0,128,128,GL_DEPTH_COMPONENT,GL_FLOAT,image.depth.data());
    BufferedDraw::Suspend();for(unsigned t:textures)Gfx::DeleteTexture(t);assert(glGetError()==GL_NO_ERROR);return image;
}
void ShadowImages(){
    for(int view=0;view<2;++view){
        const auto none=ShadowCase(view,true,false),mesh=ShadowCase(view,true,true),immediate=ShadowCase(view,false,true);
        assert(mesh.depth==immediate.depth&&mesh.color==immediate.color);
        unsigned darker=0;for(std::size_t i=0;i<mesh.color.size();i+=4)if(mesh.color[i]+20<none.color[i])++darker;
        assert(darker>50);
        std::printf("Sombras: vista %d, malla igual a inmediato, %u pixeles en sombra\n",view,darker);
    }
}
int Unavailable(const char* reason){std::fprintf(stderr,"Contexto GL de prueba no disponible: %s\n",reason);return std::getenv("MU_REQUIRE_GL_TEST")?1:77;}
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);
    if(!SDL_Init(SDL_INIT_VIDEO))return Unavailable(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window* window=SDL_CreateWindow("BMD backend",128,128,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window)return Unavailable(SDL_GetError());auto context=SDL_GL_CreateContext(window);if(!context)return Unavailable(SDL_GetError());if(!Platform::LoadGL33(Resolve))return Unavailable(Platform::GL33Error());
    std::printf("Driver: %s | %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    for(int restart=0;restart<3;++restart){assert(BufferedDraw::Initialize());MatrixCases();Images();ChromeImages();ShadowImages();RenderProfile::ResetContext();MeshDraw::Release();BufferedDraw::Release();assert(glGetError()==GL_NO_ERROR);}
    SDL_GL_DestroyContext(context);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
