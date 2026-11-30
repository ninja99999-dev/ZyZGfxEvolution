#include "color_grade_gl.h"

namespace zyzgfx {
namespace {
GLuint g_extractProgram=0, g_blurProgram=0, g_finalProgram=0, g_vao=0;
GLuint g_bloomTexture=0, g_blurTexture=0, g_bloomFbo=0, g_blurFbo=0;
int g_halfW=0, g_halfH=0;

const char* kVS=R"(
#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    vUV=p;
    gl_Position=vec4(p*2.0-1.0,0.0,1.0);
})";

const char* kExtractFS=R"(
#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform float uThreshold;
in vec2 vUV;
out vec4 FragColor;
void main() {
    vec3 c=texture(uScene,vUV).rgb;
    float l=max(max(c.r,c.g),c.b);
    float contribution=max(l-uThreshold,0.0)/max(l,0.0001);
    FragColor=vec4(c*contribution,1.0);
})";

const char* kBlurFS=R"(
#version 300 es
precision highp float;
uniform sampler2D uImage;
uniform vec2 uTexel;
uniform vec2 uDirection;
in vec2 vUV;
out vec4 FragColor;
void main() {
    vec3 c=texture(uImage,vUV).rgb*0.227027;
    c+=texture(uImage,vUV+uDirection*uTexel*1.384615).rgb*0.316216;
    c+=texture(uImage,vUV-uDirection*uTexel*1.384615).rgb*0.316216;
    c+=texture(uImage,vUV+uDirection*uTexel*3.230769).rgb*0.070270;
    c+=texture(uImage,vUV-uDirection*uTexel*3.230769).rgb*0.070270;
    FragColor=vec4(c,1.0);
})";

const char* kFinalFS=R"(
#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform vec2 uTexel;
uniform float uExposure;
uniform float uSaturation;
uniform float uContrast;
uniform float uBloomIntensity;
uniform float uSharpen;
in vec2 vUV;
out vec4 FragColor;

vec3 ACESFilm(vec3 x) {
    const float a=2.51,b=0.03,c=2.43,d=0.59,e=0.14;
    return clamp((x*(a*x+b))/(x*(c*x+d)+e),0.0,1.0);
}
vec3 combinedAt(vec2 uv) {
    vec2 q=clamp(uv,vec2(0.0),vec2(1.0));
    return texture(uScene,q).rgb+
           texture(uBloom,q).rgb*uBloomIntensity;
}
void main() {
    vec4 original=texture(uScene,vUV);
    vec3 center=combinedAt(vUV);
    vec3 n=combinedAt(vUV+vec2(uTexel.x,0.0));
    vec3 s=combinedAt(vUV-vec2(uTexel.x,0.0));
    vec3 e=combinedAt(vUV+vec2(0.0,uTexel.y));
    vec3 w=combinedAt(vUV-vec2(0.0,uTexel.y));
    vec3 color=max(center+uSharpen*(4.0*center-n-s-e-w),vec3(0.0));
    color*=uExposure;
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    color=mix(vec3(lum),color,uSaturation);
    color=(color-0.5)*uContrast+0.5;
    color=ACESFilm(max(color,vec3(0.0)));
    FragColor=vec4(color,original.a);
})";

GLuint compile(GLenum type,const char* src) {
    GLuint s=glCreateShader(type); if(!s) return 0;
    glShaderSource(s,1,&src,nullptr); glCompileShader(s);
    GLint ok=GL_FALSE; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(ok!=GL_TRUE){ glDeleteShader(s); return 0; }
    return s;
}
GLuint program(const char* fs) {
    GLuint vs=compile(GL_VERTEX_SHADER,kVS); if(!vs) return 0;
    GLuint f=compile(GL_FRAGMENT_SHADER,fs);
    if(!f){glDeleteShader(vs);return 0;}
    GLuint p=glCreateProgram();
    if(!p){glDeleteShader(vs);glDeleteShader(f);return 0;}
    glAttachShader(p,vs); glAttachShader(p,f); glLinkProgram(p);
    glDeleteShader(vs); glDeleteShader(f);
    GLint ok=GL_FALSE; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(ok!=GL_TRUE){glDeleteProgram(p);return 0;}
    return p;
}
bool makeTarget(GLuint& tex,GLuint& fbo,int w,int h) {
    if(!tex) glGenTextures(1,&tex);
    if(!fbo) glGenFramebuffers(1,&fbo);
    if(!tex||!fbo) return false;
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
}
void draw(GLuint p) { glUseProgram(p); glBindVertexArray(g_vao); }
void setTex(GLuint p,const char* name,GLuint tex,int unit) {
    glActiveTexture(GL_TEXTURE0+unit); glBindTexture(GL_TEXTURE_2D,tex);
    GLint loc=glGetUniformLocation(p,name); if(loc>=0) glUniform1i(loc,unit);
}
void set1(GLuint p,const char* name,float v) {
    GLint l=glGetUniformLocation(p,name); if(l>=0) glUniform1f(l,v);
}
}
bool PostProcess_Init() {
    if(PostProcess_IsReady()) return true;
    g_extractProgram=program(kExtractFS);
    g_blurProgram=program(kBlurFS);
    g_finalProgram=program(kFinalFS);
    glGenVertexArrays(1,&g_vao);
    if(!g_extractProgram||!g_blurProgram||!g_finalProgram||!g_vao) {
        PostProcess_Shutdown(); return false;
    }
    return true;
}
bool PostProcess_IsReady() {
    return g_extractProgram&&g_blurProgram&&g_finalProgram&&g_vao;
}
bool PostProcess_Render(GLuint scene,int width,int height,const PostProcessSettings& s) {
    if(!PostProcess_IsReady()||!scene||width<=0||height<=0) return false;
    const int hw=(width+1)/2, hh=(height+1)/2;
    if(hw!=g_halfW||hh!=g_halfH||!g_bloomTexture||!g_blurTexture) {
        if(!makeTarget(g_bloomTexture,g_bloomFbo,hw,hh)) return false;
        if(!makeTarget(g_blurTexture,g_blurFbo,hw,hh)) return false;
        g_halfW=hw; g_halfH=hh;
    }
    glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE); glDisable(GL_RASTERIZER_DISCARD);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glViewport(0,0,hw,hh);
    if(s.bloomEnabled) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,g_bloomFbo);
        draw(g_extractProgram); setTex(g_extractProgram,"uScene",scene,0);
        set1(g_extractProgram,"uThreshold",s.bloomThreshold);
        glDrawArrays(GL_TRIANGLES,0,3);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,g_blurFbo);
        draw(g_blurProgram); setTex(g_blurProgram,"uImage",g_bloomTexture,0);
        GLint t=glGetUniformLocation(g_blurProgram,"uTexel");
        GLint d=glGetUniformLocation(g_blurProgram,"uDirection");
        if(t>=0) glUniform2f(t,1.0f/hw,1.0f/hh);
        if(d>=0) glUniform2f(d,1.0f,0.0f);
        glDrawArrays(GL_TRIANGLES,0,3);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,g_bloomFbo);
        draw(g_blurProgram); setTex(g_blurProgram,"uImage",g_blurTexture,0);
        if(t>=0) glUniform2f(t,1.0f/hw,1.0f/hh);
        if(d>=0) glUniform2f(d,0.0f,1.0f);
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    glViewport(0,0,width,height);
    draw(g_finalProgram);
    setTex(g_finalProgram,"uScene",scene,0);
    setTex(g_finalProgram,"uBloom",g_bloomTexture,1);
    GLint texel=glGetUniformLocation(g_finalProgram,"uTexel");
    if(texel>=0) glUniform2f(texel,1.0f/width,1.0f/height);
    set1(g_finalProgram,"uExposure",s.exposure);
    set1(g_finalProgram,"uSaturation",s.saturation);
    set1(g_finalProgram,"uContrast",s.contrast);
    set1(g_finalProgram,"uBloomIntensity",s.bloomEnabled?s.bloomIntensity:0.0f);
    set1(g_finalProgram,"uSharpen",s.sharpen);
    glDrawArrays(GL_TRIANGLES,0,3);
    return true;
}
void PostProcess_Shutdown() {
    if(g_bloomTexture) glDeleteTextures(1,&g_bloomTexture);
    if(g_blurTexture) glDeleteTextures(1,&g_blurTexture);
    if(g_bloomFbo) glDeleteFramebuffers(1,&g_bloomFbo);
    if(g_blurFbo) glDeleteFramebuffers(1,&g_blurFbo);
    if(g_vao) glDeleteVertexArrays(1,&g_vao);
    if(g_extractProgram) glDeleteProgram(g_extractProgram);
    if(g_blurProgram) glDeleteProgram(g_blurProgram);
    if(g_finalProgram) glDeleteProgram(g_finalProgram);
    PostProcess_ForgetContext();
}
void PostProcess_ForgetContext() {
    g_extractProgram=g_blurProgram=g_finalProgram=g_vao=0;
    g_bloomTexture=g_blurTexture=g_bloomFbo=g_blurFbo=0;
    g_halfW=g_halfH=0;
}
}
