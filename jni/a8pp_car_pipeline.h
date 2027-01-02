#pragma once
// Included from a8pp_instancing.h. No libGLES or STL linkage.
namespace a8car {
using a8audit::at;
using a8audit::mix;
using a8audit::bytes;
using a8audit::bucket;
using a8audit::now_us;
using a8audit::vector_size;
using a8audit::base;
#define IC_LOG(...) a8diag::log("A8PP_1024","InstPass: " __VA_ARGS__)
#include "a8pp_car_shader.h"

struct GLES {
    void* (*context)();
    decltype(&glGetIntegerv) GetIntegerv;
    decltype(&glGetBooleanv) GetBooleanv;
    decltype(&glGetFloatv) GetFloatv;
    decltype(&glStencilFuncSeparate) StencilFuncSeparate;
    decltype(&glStencilMaskSeparate) StencilMaskSeparate;
    decltype(&glStencilOpSeparate) StencilOpSeparate;
    decltype(&glPolygonOffset) PolygonOffset;
    decltype(&glScissor) Scissor;
    decltype(&glIsEnabled) IsEnabled;
    decltype(&glEnable) Enable;
    decltype(&glDisable) Disable;
    decltype(&glGetError) GetError;
    decltype(&glGetAttachedShaders) GetAttachedShaders;
    decltype(&glGetShaderSource) GetShaderSource;
    decltype(&glGetProgramiv) GetProgramiv;
    decltype(&glGetShaderiv) GetShaderiv;
    decltype(&glGetShaderInfoLog) GetShaderInfoLog;
    decltype(&glGetProgramInfoLog) GetProgramInfoLog;
    decltype(&glGetUniformLocation) GetUniformLocation;
    decltype(&glGetUniformfv) GetUniformfv;
    decltype(&glGetUniformiv) GetUniformiv;
    decltype(&glGetActiveUniform) GetActiveUniform;
    decltype(&glGetAttribLocation) GetAttribLocation;
    decltype(&glGetVertexAttribiv) GetVertexAttribiv;
    decltype(&glGetVertexAttribPointerv) GetVertexAttribPointerv;
    decltype(&glGetFramebufferAttachmentParameteriv) GetFramebufferAttachmentParameteriv;
    decltype(&glCheckFramebufferStatus) CheckFramebufferStatus;
    decltype(&glGenVertexArrays) GenVertexArrays;
    decltype(&glDeleteVertexArrays) DeleteVertexArrays;
    decltype(&glBindVertexArray) BindVertexArray;
    decltype(&glGenBuffers) GenBuffers;
    decltype(&glDeleteBuffers) DeleteBuffers;
    decltype(&glBindBuffer) BindBuffer;
    decltype(&glBufferData) BufferData;
    decltype(&glGetBufferParameteriv) GetBufferParameteriv;
    decltype(&glVertexAttribPointer) VertexAttribPointer;
    decltype(&glEnableVertexAttribArray) EnableVertexAttribArray;
    decltype(&glVertexAttribFormat) VertexAttribFormat;
    decltype(&glVertexAttribBinding) VertexAttribBinding;
    decltype(&glVertexBindingDivisor) VertexBindingDivisor;
    decltype(&glBindVertexBuffer) BindVertexBuffer;
    decltype(&glActiveTexture) ActiveTexture;
    decltype(&glBindTexture) BindTexture;
    decltype(&glBindSampler) BindSampler;
    decltype(&glIsSampler) IsSampler;
    decltype(&glIsProgram) IsProgram;
    decltype(&glIsTexture) IsTexture;
    decltype(&glIsBuffer) IsBuffer;
    decltype(&glIsVertexArray) IsVertexArray;
    decltype(&glCreateShader) CreateShader;
    decltype(&glShaderSource) ShaderSource;
    decltype(&glCompileShader) CompileShader;
    decltype(&glCreateProgram) CreateProgram;
    decltype(&glAttachShader) AttachShader;
    decltype(&glLinkProgram) LinkProgram;
    decltype(&glDeleteShader) DeleteShader;
    decltype(&glDeleteProgram) DeleteProgram;
    decltype(&glUseProgram) UseProgram;
    decltype(&glUniformMatrix4fv) UniformMatrix4fv;
    decltype(&glUniform3fv) Uniform3fv;
    decltype(&glUniform4fv) Uniform4fv;
    decltype(&glUniform1i) Uniform1i;
    decltype(&glCullFace) CullFace;
    decltype(&glFrontFace) FrontFace;
    decltype(&glColorMask) ColorMask;
    decltype(&glDepthMask) DepthMask;
    decltype(&glDepthFunc) DepthFunc;
    decltype(&glDrawElementsInstanced) DrawElementsInstanced;
    // Optional GLES 3.0 probe functions for async 2x1 diffuse/mask average color sampling
    decltype(&glGenFramebuffers) GenFramebuffers;
    decltype(&glDeleteFramebuffers) DeleteFramebuffers;
    decltype(&glBindFramebuffer) BindFramebuffer;
    decltype(&glFramebufferTexture2D) FramebufferTexture2D;
    decltype(&glGenTextures) GenTextures;
    decltype(&glDeleteTextures) DeleteTextures;
    decltype(&glTexImage2D) TexImage2D;
    decltype(&glTexParameteri) TexParameteri;
    decltype(&glViewport) Viewport;
    decltype(&glReadPixels) ReadPixels;
    decltype(&glDrawArrays) DrawArrays;
    decltype(&glDrawBuffers) DrawBuffers;
    decltype(&glMapBufferRange) MapBufferRange;
    decltype(&glUnmapBuffer) UnmapBuffer;
    bool probeReady;
    bool load() {
        auto* egl=dlopen("libEGL.so",RTLD_LAZY);
        auto* gl=dlopen("libGLESv3.so",RTLD_LAZY);
        if (!egl || !gl) return false;
        context=(decltype(context))dlsym(egl,"eglGetCurrentContext");
        if (!context) return false;
#define IC_GL(name) if (!(name=(decltype(name))dlsym(gl,"gl" #name))) return false
        IC_GL(GetIntegerv);
        IC_GL(GetBooleanv);
        IC_GL(GetFloatv);
        IC_GL(StencilFuncSeparate);
        IC_GL(StencilMaskSeparate);
        IC_GL(StencilOpSeparate);
        IC_GL(PolygonOffset);
        IC_GL(Scissor);
        IC_GL(IsEnabled);
        IC_GL(Enable);
        IC_GL(Disable);
        IC_GL(GetError);
        IC_GL(GetAttachedShaders);
        IC_GL(GetShaderSource);
        IC_GL(GetProgramiv);
        IC_GL(GetShaderiv);
        IC_GL(GetShaderInfoLog);
        IC_GL(GetProgramInfoLog);
        IC_GL(GetUniformLocation);
        IC_GL(GetUniformfv);
        IC_GL(GetUniformiv);
        IC_GL(GetActiveUniform);
        IC_GL(GetAttribLocation);
        IC_GL(GetVertexAttribiv);
        IC_GL(GetVertexAttribPointerv);
        IC_GL(GetFramebufferAttachmentParameteriv);
        IC_GL(CheckFramebufferStatus);
        IC_GL(GenVertexArrays);
        IC_GL(DeleteVertexArrays);
        IC_GL(BindVertexArray);
        IC_GL(GenBuffers);
        IC_GL(DeleteBuffers);
        IC_GL(BindBuffer);
        IC_GL(BufferData);
        IC_GL(GetBufferParameteriv);
        IC_GL(VertexAttribPointer);
        IC_GL(EnableVertexAttribArray);
        IC_GL(VertexAttribFormat);
        IC_GL(VertexAttribBinding);
        IC_GL(VertexBindingDivisor);
        IC_GL(BindVertexBuffer);
        IC_GL(ActiveTexture);
        IC_GL(BindTexture);
        IC_GL(BindSampler);
        IC_GL(IsSampler);
        IC_GL(IsProgram);
        IC_GL(IsTexture);
        IC_GL(IsBuffer);
        IC_GL(IsVertexArray);
        IC_GL(CreateShader);
        IC_GL(ShaderSource);
        IC_GL(CompileShader);
        IC_GL(CreateProgram);
        IC_GL(AttachShader);
        IC_GL(LinkProgram);
        IC_GL(DeleteShader);
        IC_GL(DeleteProgram);
        IC_GL(UseProgram);
        IC_GL(UniformMatrix4fv);
        IC_GL(Uniform3fv);
        IC_GL(Uniform4fv);
        IC_GL(Uniform1i);
        IC_GL(CullFace);
        IC_GL(FrontFace);
        IC_GL(ColorMask);
        IC_GL(DepthMask);
        IC_GL(DepthFunc);
        IC_GL(DrawElementsInstanced);
#undef IC_GL
#define IC_GL_OPT(name) (name=(decltype(name))dlsym(gl,"gl" #name))
        probeReady = IC_GL_OPT(GenFramebuffers) && IC_GL_OPT(DeleteFramebuffers) &&
                     IC_GL_OPT(BindFramebuffer) && IC_GL_OPT(FramebufferTexture2D) &&
                     IC_GL_OPT(GenTextures) && IC_GL_OPT(DeleteTextures) &&
                     IC_GL_OPT(TexImage2D) && IC_GL_OPT(TexParameteri) &&
                     IC_GL_OPT(Viewport) && IC_GL_OPT(ReadPixels) &&
                     IC_GL_OPT(DrawArrays) && IC_GL_OPT(DrawBuffers) &&
                     IC_GL_OPT(MapBufferRange) && IC_GL_OPT(UnmapBuffer);
#undef IC_GL_OPT
        return true;
    }
    GLint get(GLenum k) const { GLint v=0; GetIntegerv(k,&v); return v; }
    void toggle(GLenum cap,bool v) const { if(v) Enable(cap); else Disable(cap); }
};
static GLES gl;
static const char* const samplers[]={
    "diffuseMap","maskMap","dirtMap","reflectionMap","reflectionMatteMap","decalMap","normalMap",
    "diffuseMap_a_l_p_h_a",
    "maskMap_a_l_p_h_a",
    "dirtMap_a_l_p_h_a",
    "reflectionMap_a_l_p_h_a",
    "reflectionMatteMap_a_l_p_h_a",
    "decalMap_a_l_p_h_a",
    "normalMap_a_l_p_h_a"
};
static constexpr int NS=sizeof(samplers)/sizeof(samplers[0]);
static_assert(NS==14);
static const char* const inputs[]={"inPos","inNormal","inUV0","inUV1","inUV2","inTangent"};
static constexpr unsigned MaxPipe=64, MaxBatch=8192, MaxCars=16384, MaxParts=4*MaxCars;
struct Instance {
    float row[3][4];
    char block[112];
};
static_assert(sizeof(Instance)==160);
struct Material {
    char *p,*b;
    uint64_t key;
    unsigned length;
};
// Hash the binding payload, never the address of a per-car MaterialInstance.
// Inline uniform bytes don't participate. The same key works on a live
// MaterialInstance and on the embedded copy in a queued item.
enum MatReason { BadGeometry, BadPass, BadData, BadTextures, BadPaint, AdditionalPass, Reasons };
static bool material(void* geom,char* m,Material& out,bool check,MatReason* why=nullptr) {
    auto fail=[why](MatReason r){if(why) *why=r; return false;};
    if (!geom || !m) return false;
    auto* s=at<char*>(m,0x130);
    auto* mat=at<char*>(m,8);
    // 1c01000..20 iterates min(declared passes, live states).
    // carparts_col_decal* declares a separate tagged GenerateDecal pass.
    size_t states=at<size_t>(m,0x138);
    if (!mat || !s || !states || states>64) return fail(BadPass);
    auto** entries=at<char**>(mat,0x30);
    uintptr_t end=at<uintptr_t>(mat,0x38);
    if (!entries || end<(uintptr_t)(entries+1) || !entries[0]) return fail(BadPass);
    size_t passes=(end-(uintptr_t)entries)/8;
    if(passes>states) passes=states;
    if(passes>2 || (passes==2 && !entries[1])) return fail(AdditionalPass);
    auto* p=entries[0];
    unsigned len=at<unsigned>(p,0xf8), offset=at<uint16_t>(s,0x34);
    auto* data=at<char*>(m,0x60);
    auto* textures=at<char*>(m,0xd8);
    unsigned first=at<uint16_t>(s,0x36), nt=at<uint16_t>(s,0x38);
    if (len<80 || len>112 || (len&3) || !data || offset+len>at<size_t>(m,0x68)) return fail(BadData);
    if (!textures || nt<2 || nt>16 || first+nt>at<size_t>(m,0xe0)) return fail(BadTextures);
    if (check && !a8audit::paint_layout(p,len)) return fail(BadPaint);
    uint64_t h=mix((uintptr_t)geom,(uintptr_t)mat);
    h=mix(h,at<uint64_t>(m,0)); // includes draw layer copied into item+250
    h=mix(h,passes);
    if(passes==2) {
        h=mix(h,(uintptr_t)entries[1]);
        h=mix(h,at<unsigned>(s,0x48)); // second pass tag mask
    }
    h=mix(h,at<unsigned>(m,0x144));
    h=bytes(h,s+8,0x15);
    h=bytes(h,s+0x20,0x14);
    h=mix(h,nt);
    for(unsigned i=0;i<nt;i++) {
        char* t=textures+0x30*(first+i);
        h=mix(h,at<uintptr_t>(t,0));
        h=mix(h,at<uintptr_t>(t,0x10));
        h=bytes(h,t+0x28,7);
        if (t[0x28] && at<char*>(t,0x20)) h=bytes(h,at<char*>(t,0x20),64);
    }
    out={p,data+offset,h?h:1,len};
    return true;
}
// Only framebuffer identity belongs here. Stencil, offset, coverage and
// scissor can legitimately change between a car and the end of the queue.
struct Probe {
    GLenum prior, status, queryError, depthError;
    const char* failure;
};
static GLint maxDrawBuffers;
struct Target {
    GLint fbo, color, depth, second, viewport[4], draw0, draw1, extra, bits;
    GLint colorType, depthType, secondType;
    bool mrt() const { return draw1==GL_COLOR_ATTACHMENT1; }
    bool read(Probe& q) {
        auto fail=[&](const char* why){ q.failure=why; return false; };
        q.prior=gl.GetError();
        fbo=gl.get(GL_DRAW_FRAMEBUFFER_BINDING);
        q.status=gl.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
        gl.GetIntegerv(GL_VIEWPORT,viewport);
        draw0=gl.get(GL_DRAW_BUFFER0);
        // EGL only exposes BACK/NONE. Some ES drivers return undefined
        // values for higher slots on the default framebuffer.
        if(fbo) {
            draw1=gl.get(GL_DRAW_BUFFER1);
            for(int i=2;i<maxDrawBuffers;i++) extra|=gl.get(GL_DRAW_BUFFER0+i);
        }
        q.queryError=gl.GetError();
        bits=gl.get(GL_DEPTH_BITS);
        q.depthError=gl.GetError();
        if(fbo && q.status==GL_FRAMEBUFFER_COMPLETE) {
            auto prop=[](GLenum a,GLenum k){
                GLint v=0;
                gl.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER,a,k,&v);
                return v;
            };
            auto name=[&](GLenum a,GLint& type){
                type=prop(a,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE);
                return type==GL_NONE ? 0 : prop(a,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME);
            };
            color=name(GL_COLOR_ATTACHMENT0,colorType);
            depth=name(GL_DEPTH_ATTACHMENT,depthType);
            if(mrt()) second=name(GL_COLOR_ATTACHMENT1,secondType);
            if(depth && (bits==0 || q.depthError))
                bits=prop(GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE);
            GLenum err=gl.GetError();
            if(!q.queryError && err) { q.queryError=err; return fail("attachment-query"); }
        }
        if(q.queryError) return fail("framebuffer-query");
        if(q.status!=GL_FRAMEBUFFER_COMPLETE) return fail("incomplete");
        if(viewport[2]<=0 || viewport[3]<=0) return fail("viewport");
        if(draw0!=(fbo?GL_COLOR_ATTACHMENT0:GL_BACK) || extra ||
           (draw1!=GL_NONE && (!fbo || !mrt()))) return fail("draw-buffers");
        if(fbo && (!color || !depth || (mrt() && !second))) return fail("missing-attachment");
        if(bits<16 || (q.depthError && !fbo)) return fail("depth");
        return true;
    }
};
struct StencilFace {
    GLint func,ref,mask,write,fail,zfail,pass;
    void read(bool back) {
        func=gl.get(back?GL_STENCIL_BACK_FUNC:GL_STENCIL_FUNC);
        ref=gl.get(back?GL_STENCIL_BACK_REF:GL_STENCIL_REF);
        mask=gl.get(back?GL_STENCIL_BACK_VALUE_MASK:GL_STENCIL_VALUE_MASK);
        write=gl.get(back?GL_STENCIL_BACK_WRITEMASK:GL_STENCIL_WRITEMASK);
        fail=gl.get(back?GL_STENCIL_BACK_FAIL:GL_STENCIL_FAIL);
        zfail=gl.get(back?GL_STENCIL_BACK_PASS_DEPTH_FAIL:GL_STENCIL_PASS_DEPTH_FAIL);
        pass=gl.get(back?GL_STENCIL_BACK_PASS_DEPTH_PASS:GL_STENCIL_PASS_DEPTH_PASS);
    }
    void apply(GLenum side) const {
        gl.StencilFuncSeparate(side,func,ref,mask);
        gl.StencilMaskSeparate(side,write);
        gl.StencilOpSeparate(side,fail,zfail,pass);
    }
};
// Capture the opaque car's live state each frame. At queue end save even
// disabled parameters if the private draw is going to overwrite them.
struct Raster {
    GLint stencil,offset,coverage,scissor,discard,box[4];
    GLfloat factor,units;
    StencilFace front,back;
    void read(const Raster* car=nullptr) {
        stencil=gl.IsEnabled(GL_STENCIL_TEST);
        offset=gl.IsEnabled(GL_POLYGON_OFFSET_FILL);
        coverage=gl.IsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE);
        scissor=gl.IsEnabled(GL_SCISSOR_TEST);
        discard=gl.IsEnabled(GL_RASTERIZER_DISCARD);
        if(car?car->stencil:stencil) { front.read(false); back.read(true); }
        if(car?car->offset:offset) {
            gl.GetFloatv(GL_POLYGON_OFFSET_FACTOR,&factor);
            gl.GetFloatv(GL_POLYGON_OFFSET_UNITS,&units);
        }
        if(car?car->scissor:scissor) gl.GetIntegerv(GL_SCISSOR_BOX,box);
    }
    void apply(const Raster& from,bool restoring=false) const {
        const Raster& car=restoring?from:*this;
        if(car.stencil) {
            if(memcmp(&front,&from.front,sizeof(front))) front.apply(GL_FRONT);
            if(memcmp(&back,&from.back,sizeof(back))) back.apply(GL_BACK);
        }
        if(car.offset && (factor!=from.factor || units!=from.units)) gl.PolygonOffset(factor,units);
        if(car.scissor && memcmp(box,from.box,sizeof(box))) gl.Scissor(box[0],box[1],box[2],box[3]);
        if(stencil!=from.stencil) gl.toggle(GL_STENCIL_TEST,stencil);
        if(offset!=from.offset) gl.toggle(GL_POLYGON_OFFSET_FILL,offset);
        if(coverage!=from.coverage) gl.toggle(GL_SAMPLE_ALPHA_TO_COVERAGE,coverage);
        if(scissor!=from.scissor) gl.toggle(GL_SCISSOR_TEST,scissor);
        if(discard!=from.discard) gl.toggle(GL_RASTERIZER_DISCARD,discard);
    }
};
struct View {
    float vp[16],camera[3],lamp[3],plane[4],gamma[3],luma[3];
    bool globalCC;
};
struct Pipe {
    GLuint native, program;
    GLint attr[6], units[NS], view[6], loc[6];
    unsigned mask;
    char* pass;
    GLint worldLoc;
    bool mrt, cc;
    bool fetch(View& v) const {
        float* dst[]={v.vp,v.camera,v.lamp,v.plane,v.gamma,v.luma};
        constexpr int width[]={16,3,3,4,3,3};
        for (int i=0;i<6;i++) if (view[i]>=0) {
            gl.GetUniformfv(native,view[i],dst[i]);
            for(int j=0;j<width[i];j++) if(!isfinite(dst[i][j])) return false;
        }
        v.globalCC=cc;
        return (v.vp[0]!=0.f || v.vp[1]!=0.f || v.vp[2]!=0.f);
    }
    void use(const View& v) const {
        gl.UseProgram(program);
        gl.UniformMatrix4fv(loc[0],1,GL_FALSE,v.vp);
        gl.Uniform3fv(loc[1],1,v.camera); gl.Uniform3fv(loc[2],1,v.lamp);
        if (mrt) gl.Uniform4fv(loc[3],1,v.plane);
        if (cc) { gl.Uniform3fv(loc[4],1,v.gamma); gl.Uniform3fv(loc[5],1,v.luma); }
    }
};
struct Stream {
    GLuint buffer;
    GLint size,type,norm,stride;
    void* offset;
    int index;
};
struct Batch {
    uint64_t key;
    char *geom,*pass,*prog;
    void *modelDef;
    GLuint vao,ibo,tex[NS],sam[NS];
    int cull,front,depthFunc;
    unsigned requiredTag,excludedTag;
    bool writeAlpha;
    Stream stream[6];
    unsigned pipe,indices,len,attempt,seen,count,start,cursor;
    uint64_t state;
    unsigned generation,checked;
    bool blocked,traffic;
};
// Compare the same binding fields as material(), without per-word hashing.
// Texture transforms are uncommon and use the full decoder when present.
struct Snapshot {
    struct Tex { uintptr_t texture,sampler; char flags[7]; };
    void* mat;
    uint64_t layer;
    unsigned mask,nt,generation;
    char props[0x15],settings[0x14];
    Tex tex[8];
    char* get(char* m,const Batch& b,bool build) {
        auto s=at<char*>(m,0x130),p=at<char*>(m,8),data=at<char*>(m,0x60),textures=at<char*>(m,0xd8);
        if(!s || !p || !data || !textures || !at<size_t>(m,0x138)) return nullptr;
        auto passes=at<char**>(p,0x30);
        if(!passes || at<char**>(p,0x38)<passes+1 || passes[0]!=b.pass ||
           at<unsigned>(b.pass,0xf8)!=b.len) return nullptr;
        size_t n=at<size_t>(m,0x138);
        if(n>64) return nullptr;
        bool two=n>1 && at<char**>(p,0x38)>passes+1;
        if(two && (!passes[1] || (n>2 && at<char**>(p,0x38)>passes+2))) return nullptr;
        unsigned off=at<uint16_t>(s,0x34),first=at<uint16_t>(s,0x36),num=at<uint16_t>(s,0x38);
        if(num>8 || !num || first+num>at<size_t>(m,0xe0) || off+b.len>at<size_t>(m,0x68)) return nullptr;
        if(build) {
            mat=p; layer=at<uint64_t>(m,0); mask=at<unsigned>(m,0x144); nt=num;
            second=two?passes[1]:nullptr; tag=two?at<unsigned>(s,0x48):0;
            memcpy(props,s+8,sizeof(props)); memcpy(settings,s+0x20,sizeof(settings));
        } else if(generation!=b.generation || mat!=p || nt!=num || layer!=at<uint64_t>(m,0) ||
            mask!=at<unsigned>(m,0x144) || (two?passes[1]:nullptr)!=second ||
            (two && tag!=at<unsigned>(s,0x48)) ||
            memcmp(props,s+8,sizeof(props)) || memcmp(settings,s+0x20,sizeof(settings))) return nullptr;
        for(unsigned i=0;i<num;i++) {
            auto t=textures+0x30*(i+first);
            if(t[0x28] && at<void*>(t,0x20)) return nullptr;
            auto& x=tex[i];
            if(build) {
                x.texture=at<uintptr_t>(t,0); x.sampler=at<uintptr_t>(t,0x10);
                memcpy(x.flags,t+0x28,7);
            } else if(x.texture!=at<uintptr_t>(t,0) || x.sampler!=at<uintptr_t>(t,0x10) ||
                      memcmp(x.flags,t+0x28,7)) return nullptr;
        }
        if(build) generation=b.generation;
        return data+off;
    }
    void* second;
    unsigned tag;
};
static Snapshot snapshots[MaxBatch];
struct Mat { float x[16]; };
struct Binding {
    unsigned count;
    float basis2[3];
    unsigned flags;
    char adjustment[24];
};
// Store the factored node-to-root transform. A pre-multiplied relative
// matrix would change the FP rounding order for multi-level nodes.
static Binding bindings[MaxBatch*2];
static unsigned bindingCount;
struct Asset {
    uint64_t id;
    unsigned batch;
    unsigned binding,verified;
};
static Batch batches[MaxBatch];
static unsigned bmap[MaxBatch*4], nb,np;
static Asset assets[MaxBatch*4];
static Pipe pipes[MaxPipe];
static GLuint vbo,trafficVbo;
static unsigned layoutSerial;
static bool racerEnabled;
static void* ctx;
static unsigned frame;
static unsigned find_batch(uint64_t key,bool add=false) {
    unsigned h=bucket(key);
    for(unsigned j=0;j<64;j++) {
        unsigned& i=bmap[(h+j)&(MaxBatch*4-1)];
        if (!i) {
            if (!add || nb+1>=MaxBatch) return 0;
            i=++nb; batches[i].key=key;
        }
        if(batches[i].key==key) return i;
    }
    return 0;
}
static Asset* asset(uint64_t id,bool add=false) {
    auto h=bucket(id);
    for(unsigned j=0;j<64;j++) {
        auto& a=assets[(h+j)&(MaxBatch*4-1)];
        if(!a.id) { if(!add) return nullptr; a.id=id; }
        if(a.id==id) return &a;
    }
    return nullptr;
}
static uint64_t asset_id(void* def,unsigned lod,unsigned slot,void* part,uint64_t key) {
    return mix(mix(mix(key,(uintptr_t)def),(uintptr_t)part),slot*8+lod)|1;
}
static Mat mul(const Mat& a,const void* b) {
    return ((Mat(*)(const Mat*,const void*))(base+0x1bbc9fc))(&a,b);
}
// A shared mesh does not imply identical local transforms on every car.
// Track the verified hierarchy and decoded basis lengths. Never substitute
// a different car's node data, even when its material and mesh match.
static bool same_basis(float a,float b) {
    return isfinite(a) && isfinite(b) && a>0 && b>0 && fabsf(a-b)<=b*.01f;
}
static bool same_binding(const Binding& a,const Binding& b) {
    if(a.count!=b.count || a.flags!=b.flags || memcmp(a.adjustment,b.adjustment,24)) return false;
    for(int i=0;i<3;i++) if(!same_basis(a.basis2[i],b.basis2[i])) return false;
    return true;
}
static bool world(void* root,char* node,char* part,Mat& m,Binding& bind,bool capture) {
    char* path[8]; unsigned n=0;
    while(node && node!=root && n<8) {
        if (at<unsigned>(node,0x28)!=at<unsigned>(node,0x2c)) return false;
        path[n++]=node;
        node=at<char*>(node,0xd8);
    }
    if (node!=root) return false;
    if(capture) {
        bind.count=n; bind.flags=at<unsigned>(part,0x10)&3;
        if(bind.flags) memcpy(bind.adjustment,part+0x50,24);
    } else if(n!=bind.count || (at<unsigned>(part,0x10)&3)!=bind.flags ||
              (bind.flags && memcmp(bind.adjustment,part+0x50,24))) return false;
    while(n) {
        char* local=path[--n]+0x38;
        m=mul(m,local); // 1bbc678..684, parent world times current local
    }
    if(bind.flags) {
        using Apply=void(*)(float*,const void*);
        ((Apply)(base+0x1bb6364))(m.x,bind.adjustment);
        ((Apply)(base+0x602090))(m.x,bind.adjustment+12);
    }
    for(int j=0;j<3;j++) {
        const float* v=m.x+4*j;
        float norm=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
        if(!isfinite(norm) || !(norm>0)) return false;
        if(capture) bind.basis2[j]=norm;
        else if(!same_basis(norm,bind.basis2[j])) return false;
    }
    return m.x[3]==0 && m.x[7]==0 && m.x[11]==0 && m.x[15]==1;
}
static void proxy_purge(bool canDelete);
static void purge(bool canDelete) {
    for(unsigned i=1;i<=nb;i++) if(canDelete && batches[i].vao) gl.DeleteVertexArrays(1,&batches[i].vao);
    for(unsigned i=0;i<np;i++) if(canDelete && pipes[i].program) gl.DeleteProgram(pipes[i].program);
    if (canDelete && vbo) gl.DeleteBuffers(1,&vbo);
    if (canDelete && trafficVbo) gl.DeleteBuffers(1,&trafficVbo);
    trafficVbo=0;
    proxy_purge(canDelete);
    memset(batches,0,(nb+1)*sizeof(Batch)); memset(bmap,0,sizeof(bmap));
    memset(assets,0,sizeof(assets)); memset(pipes,0,sizeof(pipes));
    bindingCount=np=nb=vbo=0;
}
static GLuint compile(GLenum type,const char* flags,const char* body) {
    GLuint sh=gl.CreateShader(type);
    if(!sh) return 0;
    const char* lines[]={"#version 310 es\n",flags,body};
    gl.ShaderSource(sh,3,lines,nullptr);
    gl.CompileShader(sh);
    GLint ok=0; gl.GetShaderiv(sh,GL_COMPILE_STATUS,&ok);
    if(ok) return sh;
    char msg[320]={}; gl.GetShaderInfoLog(sh,sizeof(msg),nullptr,msg);
    IC_LOG("compile=%x %s",type,msg); gl.DeleteShader(sh); return 0;
}
static bool make_pipe(Pipe& p,GLuint native,const Material& m) {
    p.native=native; p.pass=m.p;
    if(gl.get(GL_MAX_TEXTURE_IMAGE_UNITS)<NS) return false;
    auto loc=[&](const char* s){return gl.GetUniformLocation(native,s);};
    static const char* src[]={"inViewProjMatrix","inCameraPos","inPLightPos[0]","inLinearDepthPlane","CC_Gamma","CC_Luminance"};
    static const char* dst[]={"vp","camera","lamp","plane","gammaCC","lumaCC"};
    for(unsigned i=0;i<6;i++){
        p.attr[i]=gl.GetAttribLocation(native,inputs[i]);
        p.view[i]=loc(src[i]);
    }
    if(p.view[2]<0) p.view[2]=loc("inPLightPos");
    p.worldLoc=loc("inWorldMatrix");
    if(p.attr[0]<0 || p.attr[1]<0 || p.attr[2]<0 || p.worldLoc<0 ||
       p.view[0]<0 || p.view[1]<0 || p.view[2]<0 || loc("paintColor")<0 ||
       loc("paintAddColor")<0 || loc("giAreaColor")<0) return false;
    GLint total=0; gl.GetProgramiv(native,GL_ACTIVE_UNIFORMS,&total);
    static const char* known[]={"inWorldMatrix","giAreaParams","giAreaColor","specularParams",
        "ambientIntensity","dirtAmount","paintColor","paintAddColor","paintAddColorFalloff",
        "reflectionParams","inMatteFactor","decalAmbientIntensity","inPLightPos"};
    bool supported=true;
    for(int i=0;i<total;i++) {
        char name[96]={}; GLint n=0; GLenum type=0;
        gl.GetActiveUniform(native,i,sizeof(name),nullptr,&n,&type,name);
        bool ok=false;
        for(auto s:known) if(!strcmp(s,name)) ok=true;
        for(auto s:samplers) if(!strcmp(s,name) && type==GL_SAMPLER_2D) ok=true;
        for(int j=0;j<6;j++) if(!strcmp(src[j],name) || (j==2 && !strcmp(name,"inPLightPos"))) {
            if(type!=GLenum(!j?GL_FLOAT_MAT4:j==3?GL_FLOAT_VEC4:GL_FLOAT_VEC3)) return false;
            ok=true;
        }
        if(!ok) { IC_LOG("native program=%u unsupported uniform=%s",native,name); supported=false; }
    }
    if(!supported) return false;
    for(int i=0;i<NS;i++) {
        int k=loc(samplers[i]); if(k<0) continue;
        p.mask|=1u<<i;
        gl.GetUniformiv(native,k,p.units+i);
        if (p.units[i]<0 || p.units[i]>=gl.get(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS)) return false;
    }
    if((p.mask&3)!=3 || ((p.mask&4) && p.attr[3]<0) || ((p.mask&32) && p.attr[4]<0)
        || ((p.mask&64) && p.attr[5]<0)) return false;
    p.mrt=p.view[3]>=0;
    bool matte=loc("inMatteFactor")>=0, decal=loc("decalAmbientIntensity")>=0;
    if(matte!=!!(p.mask&16) || decal!=!!(p.mask&32)) return false;
    // CC may be global or embedded. Resolve the optional tail from the
    // descriptor offsets. Verify active values against this native draw.
    auto* off=at<unsigned*>(m.p,0xc8);
    auto* desc=at<char*>(m.p,0x80);
    auto* limit=at<unsigned*>(m.p,0xd0);
    if (!off || !desc || limit<off || limit-off<9 || limit-off>64 ||
        at<char*>(m.p,0x88)<desc+0x70*(limit-off) || off[7]!=64 || off[8]!=68) return false;
    // The optional matte coefficient precedes the two CC vec3s. Some
    // variants source CC from the view instead. Do not infer tail offsets
    // by subtracting from the padded byte count of the block.
    unsigned tail=9;
    auto kind=[&](unsigned k){return off+k<limit ? (int)desc[k*0x70+9]:-1;};
    bool hasMatte=tail<limit-off && off[tail]==80 && (kind(tail)==1 || kind(tail)==2) &&
        (matte || !decal || limit-off>10);
    if((matte && !hasMatte) || (hasMatte && m.length<84)) return false;
    if(hasMatte) ++tail;
    bool local=kind(tail)==6 && kind(tail+1)==6;
    unsigned ccOff=80+4*hasMatte;
    if(local) {
        if(off[tail]!=ccOff || off[tail+1]!=ccOff+12 || ccOff+24>m.length) return false;
        tail+=2;
    }
    unsigned decalOff=0;
    if(decal) {
        if(tail>=limit-off || (kind(tail)!=1 && kind(tail)!=2)) return false;
        decalOff=off[tail];
        if(decalOff+4>m.length || decalOff>108 || (decalOff&3)) return false;
    }
    auto equals=[&](const char* name,unsigned off,unsigned count) {
        int u=loc(name); if(u<0) return true;
        if(off+4*count>m.length) return false;
        float value[16]={}; gl.GetUniformfv(native,u,value);
        for (unsigned i=0;i<count;i++)
            if (!(fabsf(value[i]-at<float>(m.b,off+4*i))<=.003f)) return false;
        return true;
    };
    if(!equals("paintColor",40,3) || !equals("paintAddColor",52,3) ||
       !equals("paintAddColorFalloff",64,1) || !equals("reflectionParams",68,3) ||
       !equals("inMatteFactor",80,1) || !equals("decalAmbientIntensity",decalOff,1)) return false;
    if(local && (!equals("CC_Gamma",ccOff,3) || !equals("CC_Luminance",ccOff+12,3))) return false;
    p.cc=p.view[4]>=0 && p.view[5]>=0 && !local;
    char flags[1024];
    snprintf(flags,sizeof(flags),
        "#define DECAL_VALUE B%u.%c\n#define CC_A %s\n#define CC_B %s\n%s%s%s%s%s%s%s%s%s",
        decalOff/16,"xyzw"[(decalOff/4)%4],hasMatte?"B5.yzw":"B5.xyz",
        hasMatte?"B6.xyz":"vec3(B5.w,B6.xy)",
        (p.mask&4)?"#define DIRT\n":"",(p.mask&8)?"#define REFLECT\n":"",
        matte?"#define MATTE\n":"",decal?"#define DECAL\n":"",
        (p.mask&64)?"#define NORMAL_MAP\n":"",loc("specularParams")>=0?"#define SPEC\n":"",
        p.mrt?"#define LINEAR_DEPTH\n":"",p.cc?"#define GLOBAL_CC\n":"",
        local && p.view[4]>=0?"#define LOCAL_CC\n":"");
    // Some builds retain attached ES2 sources. Inspect only this program
    // without intercepting compilation. A stripped binary uses per-pixel
    // Fresnel and normal opaque alpha.
    GLuint shaders[4]; GLsizei count=0;
    gl.GetAttachedShaders(native,4,&count,shaders);
    static char source[65536];
    bool vertexFresnel=false, maskAlpha=false,opaqueAlpha=!hasMatte && !decal && !(p.mask&64);
    for(GLsizei j=0;j<count;j++) {
        GLsizei n=0;
        gl.GetShaderSource(shaders[j],sizeof(source)-1,&n,source);
        if(n<=0) continue;
        source[n]=0;
        vertexFresnel|=strstr(source,"#define USE_VERTEX_FRESNEL")!=nullptr;
        maskAlpha|=strstr(source,"vec4(color, MK.a)")!=nullptr;
        if(strstr(source,"vec4(color, 0.0)")) opaqueAlpha=false;
        if(strstr(source,"vec4(color, 1.0)")) opaqueAlpha=true;
    }
    if(p.mask&(2u<<7)) maskAlpha=true;
    if(!maskAlpha && opaqueAlpha) strcat(flags,"#define OPAQUE_ALPHA\n");
    for(int i=0;i<NS/2;i++) if(p.mask&(1u<<(i+NS/2))) {
        if(!(p.mask&(1u<<i))) return false;
        char def[32];
        snprintf(def,sizeof(def),"#define SPLIT_%d\n",i);
        strcat(flags,def);
    }
    if(vertexFresnel && !(p.mask&64)) strcat(flags,"#define VERTEX_FRESNEL\n");
    if(maskAlpha) strcat(flags,"#define MASK_ALPHA\n");
    auto vs=compile(GL_VERTEX_SHADER,flags,carVS),fs=compile(GL_FRAGMENT_SHADER,flags,carFS);
    GLuint id=vs && fs ? gl.CreateProgram():0;
    if (id) { gl.AttachShader(id,vs); gl.AttachShader(id,fs); gl.LinkProgram(id); }
    if(vs) gl.DeleteShader(vs);
    if(fs) gl.DeleteShader(fs);
    if(!id) return false;
    GLint ok=0; gl.GetProgramiv(id,GL_LINK_STATUS,&ok);
    if(!ok) {
        char msg[384]={}; gl.GetProgramInfoLog(id,sizeof(msg),nullptr,msg);
        IC_LOG("link %s",msg); gl.DeleteProgram(id); return false;
    }
    for(int j=0;j<6;j++) p.loc[j]=gl.GetUniformLocation(id,dst[j]);
    gl.UseProgram(id);
    for(int i=0;i<NS;i++) if(p.mask&(1u<<i)) gl.Uniform1i(gl.GetUniformLocation(id,samplers[i]),i);
    gl.UseProgram(native);
    p.program=id;
    return true;
}
// 1c0d2b8: resolve semantic and default stream, then follow the 0x68-byte
// stream aliases. GL supplies the final type and normalization, including
// packed shorts. Reject client arrays and mismatched buffer identities.
static char* resolve(char* g,int index) {
    for(int i=0;i<8 && g && index>=0 && index<64;i++) {
        auto* data=at<char*>(g,0x20); if(!data) break;
        char* s=data+index*0x68;
        index=at<int>(s,0); if(index<0) return s;
        if(auto* owner=at<char*>(s,8)) g=owner;
    }
    return nullptr;
}
static GLuint ibo(char* g) {
    for(int i=0;i<8 && g;i++) {
        if(at<int>(g,0x98)<0) return at<GLuint>(g,0xb0);
        g=at<char*>(g,0xa0);
    }
    return 0;
}
static int index_for(const Batch& b,int location) {
    auto* first=at<char*>(b.pass,0x330);
    auto* last=at<char*>(b.pass,0x338);
    auto* attrs=at<char*>(b.prog,0x40);
    if (!first || !attrs || last<first || last-first>32*64) return -1;
    for (auto* d=first;d+32<=last;d+=32) {
        unsigned k=at<unsigned>(d,4);
        if(!d[0] || k>=64) continue;
        auto* a=attrs+32*k;
        if(!a[0] || at<int>(a,4)!=location) continue;
        unsigned sem=at<uint8_t>(a,8);
        auto vt=at<void**>(b.geom,0);
        int idx=sem==13 ? ((int(*)(void*,void*))vt[16])(b.geom,a+16)
                        : ((int(*)(void*,unsigned))vt[17])(b.geom,sem);
        if((sem>=3 && sem<=5) || (sem>=8 && sem<=10)) {
            auto* t=idx>=0 ? ((char*(*)(void*,int))vt[25])(b.geom,idx):nullptr;
            if(!t || !t[10]) idx=at<int>(b.geom,sem>=8?0x13c:0x128);
        }
        return idx;
    }
    return -1;
}
static bool stream_matches(char* g,const Stream& v) {
    auto* s=resolve(g,v.index);
    return s && at<GLuint>(s,0x18)==v.buffer && at<unsigned>(s,0x28)==(uintptr_t)v.offset &&
        at<int>(s,0x5c)==v.size && at<int>(s,0x60)==v.stride;
}
static bool capture_layout(Batch& b,const Pipe& p) {
    b.ibo=gl.get(GL_ELEMENT_ARRAY_BUFFER_BINDING);
    if (!b.ibo || ibo(b.geom)!=b.ibo) return false;
    for(int j=0;j<6;j++) if(p.attr[j]>=0) {
        int a=p.attr[j];
        auto val=[&](GLenum what){int v=0;gl.GetVertexAttribiv(a,what,&v);return v;};
        if(!val(GL_VERTEX_ATTRIB_ARRAY_ENABLED) || val(GL_VERTEX_ATTRIB_ARRAY_DIVISOR) ||
            val(GL_VERTEX_ATTRIB_ARRAY_INTEGER)) return false;
        Stream& v=b.stream[j];
        v={GLuint(val(GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING)),val(GL_VERTEX_ATTRIB_ARRAY_SIZE),
           val(GL_VERTEX_ATTRIB_ARRAY_TYPE),val(GL_VERTEX_ATTRIB_ARRAY_NORMALIZED),
           val(GL_VERTEX_ATTRIB_ARRAY_STRIDE),nullptr,index_for(b,a)};
        gl.GetVertexAttribPointerv(a,GL_VERTEX_ATTRIB_ARRAY_POINTER,&v.offset);
        if(!v.buffer || !stream_matches(b.geom,v)) return false;
    }
    int active=gl.get(GL_ACTIVE_TEXTURE);
    bool ok=true;
    for(int j=0;j<NS;j++) if(p.mask&(1u<<j)) {
        gl.ActiveTexture(GL_TEXTURE0+p.units[j]);
        b.tex[j]=gl.get(GL_TEXTURE_BINDING_2D); b.sam[j]=gl.get(GL_SAMPLER_BINDING);
        if(!b.tex[j]) ok=false;
    }
    gl.ActiveTexture(active);
    if(!ok) return false;
    b.front=gl.get(GL_FRONT_FACE);
    b.cull=gl.IsEnabled(GL_CULL_FACE)?gl.get(GL_CULL_FACE_MODE):0;
    int old=gl.get(GL_VERTEX_ARRAY_BINDING), array=gl.get(GL_ARRAY_BUFFER_BINDING);
    GLuint vao=0; gl.GenVertexArrays(1,&vao); if(!vao) return false;
    gl.BindVertexArray(vao);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER,b.ibo);
    for(unsigned j=0;j<6;j++) if(p.attr[j]>=0) {
        auto& v=b.stream[j];
        gl.BindBuffer(GL_ARRAY_BUFFER,v.buffer);
        gl.VertexAttribPointer(j,v.size,v.type,v.norm,v.stride,v.offset);
        gl.EnableVertexAttribArray(j);
    }
    for(unsigned j=0;j<10;j++) {
        gl.VertexAttribFormat(6+j,4,GL_FLOAT,GL_FALSE,16*j);
        gl.VertexAttribBinding(6+j,6); gl.EnableVertexAttribArray(6+j);
    }
    gl.VertexBindingDivisor(6,1);
    gl.BindVertexArray(old);
    gl.BindBuffer(GL_ARRAY_BUFFER,array);
    if(gl.GetError()!=GL_NO_ERROR) { gl.DeleteVertexArrays(1,&vao); return false; }
    b.generation=++layoutSerial;
    b.vao=vao;
    return true;
}
struct Stats {
    unsigned eligible,cars,parts,batches,tris,fallback,dropped,ready,registered,matching;
    unsigned rejected[10],tasks,attempts,planned,mat[Reasons],twoPass,commands;
    unsigned badRoot,badPath,badMatrix,badBinding,activeTags;
    unsigned trafTagged,trafTotal,trafPhysical,trafEligible,trafAnchors,trafMaterial,trafWaiting,trafMatrix;
    unsigned trafPlanned,trafCars,trafParts,trafBatches,trafRegistered,trafGL,trafFallback,trafDrops;
    unsigned trafGate,trafShape,trafFlags,trafPipe,trafWorldGL,trafMat[Reasons];
    unsigned reused,cacheHits,cacheMiss,nativePose;
    unsigned proxyEligible,proxyPlanned,proxyCarPlanned,proxyBikePlanned,proxyCars,proxyBikes;
    uint64_t prep,draw,scan,mt,pack,up,trafUs;
    int reason,gt;
    bool sync,view,finished,needGlobalCC;
};
static Stats st;
static Target target;
static View view;
static int anchorDepthFunc=GL_LEQUAL;
static bool enabled,armed,resetPending,healthy,abortFrame;
static thread_local bool collecting,mainQueue,insideTask,insideFlush;
static void* renderer;
static unsigned pending;
static Instance packed[MaxParts];
static unsigned order[MaxBatch];
static unsigned backup[MaxCars];
static unsigned (*replay)(unsigned*,unsigned,unsigned*,unsigned);
static uint64_t reportTime, retryAt;
static unsigned misses;
static bool logFrame;
static Raster carRaster;
static void main_scene();
#include "a8pp_traffic_inst.h"
#include "a8pp_car_proxy.h"
static void report_target(const char* phase,const Target& t,const Probe& q,int shaderMrt) {
    IC_LOG("target %s %s fbo=%d status=%x color=%d depth=%d second=%d bits=%d draw=%x/%x extra=%x mrt=%d shaderMrt=%d vp=%d,%d,%d,%d stencil=%d polygon=%d atoc=%d scissor=%d discard=%d prior=%x error=%x depthError=%x",
        phase,q.failure?q.failure:"ok",t.fbo,q.status,t.color,t.depth,t.second,t.bits,
        t.draw0,t.draw1,t.extra,t.mrt(),shaderMrt,t.viewport[0],t.viewport[1],t.viewport[2],t.viewport[3],
        carRaster.stencil,carRaster.offset,carRaster.coverage,carRaster.scissor,carRaster.discard,
        q.prior,q.queryError,q.depthError);
}
static bool same_target(const char* phase) {
    Target now{};
    Probe q{};
    if(now.read(q) && !memcmp(&now,&target,sizeof(target))) return true;
    if(!q.failure) q.failure="changed";
    if(!st.rejected[7]++ && logFrame) report_target(phase,now,q,target.mrt());
    return false;
}
static uint64_t state_key(char* item) {
    // +28 is the live render target and +0..b come from renderer+264.
    // These can rotate across frames. They must agree WITHIN a queue.
    return bytes(at<uintptr_t>(item,0x28),item,12);
}
static void submitted(void* r,void* info,size_t o,size_t t,unsigned ok,float alpha) {
    const bool traffic=a8audit::current->traffic;
    if(a8audit::active && !traffic) a8audit::submitted(r,info,o,t,ok,alpha);
    if(traffic ? (!trafficEnabled || !traffic_safe(a8audit::current->trafficCar,a8audit::current->model)) :
       !racerEnabled) return;
    if(!collecting || st.finished || !info || !ok || alpha<.995f || a8audit::current->rider) return;
    if(!renderer) renderer=r;
    if(r!=renderer || vector_size(r,0x33d0)!=o+1 || vector_size(r,0x3400)!=t) return;
    auto* item=at<char**>(r,0x33d0)[o];
    if(!item || at<unsigned>(item,0x21c) || at<uint16_t>(item,0xc4)>=2) return;
    auto* g=at<char*>(info,0x58);
    Material m{};
    MatReason why=BadGeometry;
    auto* live=at<char*>(info,0x10);
    if(!g || at<char*>(item,0x88)!=g || !material(g,live,m,true,&why)) {
        ++st.rejected[0]; ++st.mat[why];
        if(traffic) {
            ++st.trafMat[why];
            if(logFrame && !trafficRejectItem) trafficRejectItem=item;
        }
        return;
    }
    // The queue delta above proves a single pass-0 submission. Never
    // absorb an active extra pass (1c01158..74), even on a tag change.
    auto* mat=at<char*>(live,8);
    unsigned excluded=0;
    if(at<size_t>(live,0x138)>1 && at<char**>(mat,0x38)>at<char**>(mat,0x30)+1) {
        char* second=at<char**>(mat,0x30)[1];
        if(at<unsigned>(second,0x43c)!=2) excluded=at<unsigned>(at<char*>(live,0x130),0x48);
        if(excluded&at<unsigned>(r,0x25c)) {
            ++st.rejected[0]; ++st.mat[AdditionalPass]; return;
        }
        ++st.twoPass;
    }
    auto* model=a8audit::current->model;
    auto part=a8audit::match_part(model,info);
    if(!part.rigid || !part.node || (!traffic && part.lod<3) || !part.def) return;
    auto* root=at<char*>(model,0x70);
    if(!root || at<void*>(root,0xd8)) { ++st.badRoot; ++st.rejected[2];return; }
    const auto key=traffic?traffic_key(m.key):m.key;
    unsigned id=find_batch(key,true);
    if(!id) return;
    auto& b=batches[id];
    if(b.blocked || (b.geom && b.traffic!=traffic)) return;
    uint64_t state=state_key(item);
    auto* prog=at<char*>(item,0x220);
    if(b.geom && (b.pass!=m.p || b.geom!=g || b.prog!=prog ||
                  (b.checked==frame && b.state!=state))) {
        // Only this batch is ambiguous. Retire it on the GL thread.
        b.blocked=true;
        if(b.count) abortFrame=true;
        ++st.rejected[1]; return;
    }
    b.state=state; b.checked=frame;
    auto aid=asset_id(at<void*>(model,0x40),part.lod,part.slot,part.def,key);
    if(b.seen==frame || (b.vao && !traffic && st.registered>=4 && ((frame+id)&63))) {
        auto* old=asset(aid);
        if(old && old->batch==id && b.excludedTag==excluded &&
           (!traffic || !b.vao || old->verified==b.generation ||
            (trafficProof[id] && trafficProof[id]->verified!=b.generation)) &&
           at<unsigned>(r,0x25c)==st.activeTags) { ++st.reused;return; }
    }
    alignas(16) Mat w=at<Mat>(root,0x78);
    Binding binding{};
    if(!world(root,part.node,part.def,w,binding,true)) {
        ++st.badPath; ++st.rejected[2];return;
    }
    if(memcmp(&w,item+0x48,64)) {
        ++st.badMatrix;
        ++st.rejected[2];return;
    }
    auto** vt=at<void**>(g,0);
    if (!vt || !g[0x3a]) return;
    using Get=unsigned(*)(void*);
    unsigned n=((Get)vt[8])(g);
    if(!n || n%3 || (((Get)vt[4])(g)&255)!=3 || at<unsigned>(info,4) ||
        (at<unsigned>(info,8) && at<unsigned>(info,8)!=n)) { ++st.rejected[3];return; }
    Material copy{};
    if(!material(g,item+0xc8,copy,false) || copy.key!=m.key) { ++st.rejected[4];return; }
    if(!b.geom) {
        b.traffic=traffic;
        b.geom=g; b.pass=m.p; b.prog=at<char*>(item,0x220);
        b.modelDef=traffic?nullptr:at<void*>(model,0x40);
        b.len=m.length; b.state=state; b.indices=n;
        b.requiredTag=at<unsigned>(at<char*>(live,0x130),8);
        b.excludedTag=excluded;
    }
    if(!b.prog || n!=b.indices) return;
    if(b.excludedTag!=excluded) { b.blocked=true; if(b.count) abortFrame=true; return; }
    auto* a=asset(aid,true); if(!a) return;
    if(!a->batch) {
        if(bindingCount==MaxBatch*2) return;
        *a={aid,id,bindingCount++,0};
        bindings[a->binding]=binding;
    } else if(!same_binding(binding,bindings[a->binding])) {
        ++st.badBinding;
        ++st.rejected[2]; return;
    }
    // Snapshot the pass tag while SubmitMesh is still in scope. The
    // renderer can restore its previous pass mask before flushing.
    unsigned tags=at<unsigned>(r,0x25c);
    if(st.activeTags && st.activeTags!=tags) { abortFrame=true;return; }
    st.activeTags=tags;
    if(traffic) {
        // Geometry can be shared by several model slots. Prove one new
        // slot per batch per frame against its own native draw.
        if(b.seen!=frame || (b.vao && trafficProof[id]->verified==b.generation &&
                             a->verified!=b.generation)) {
            trafficItem[id]=item;
            trafficProof[id]=a;
            if(b.vao && a->verified!=b.generation) ++pending;
        }
        ++st.trafRegistered;
    }
    if(!b.vao && b.seen!=frame) ++pending;
    b.seen=frame;
    ++st.registered;
}
// Called after the existing DrawMesh call, before the engine can change
// program or streams. Only inside the synchronous first opaque queue.
static void captured(void* g,void* info,void* mat,unsigned pass,void* prog) {
    if(!insideTask || !info || pass) return;
    // A non-paint traffic shader can be rejected before make_pipe. Sample
    // only its own opaque DrawRenderItem, once per diagnostic window.
    if(trafficRejectItem && trafficRejectItem+0x30==info && trafficRejectItem+0xc8==mat) {
        trafficRejectItem=nullptr;
        GLuint native=gl.get(GL_CURRENT_PROGRAM);
        if(native && native!=lastTrafficReject) {
            lastTrafficReject=native;
            dump_uniforms(native,true);
        }
    }
    if(st.view && (!st.needGlobalCC || view.globalCC) && (!pending || st.attempts>=48)) return;
    Material m{};
    if(!material(g,(char*)mat,m,false)) return;
    auto id=find_batch(m.key);
    // DrawRenderItem 1c02b50..54 passes item+30 and item+c8.
    // A traffic proof must belong to this exact item, not a racer
    // sharing its geometry and material.
    if(st.trafRegistered) {
        auto tid=find_batch(traffic_key(m.key));
        if(tid && batches[tid].traffic && batches[tid].seen==frame && trafficItem[tid] &&
           trafficItem[tid]+0x30==info &&
           trafficItem[tid]+0xc8==mat) id=tid;
    }
    if(!id) return;
    Batch& b=batches[id];
    if(b.seen!=frame || b.prog!=prog || b.blocked || b.attempt==frame) return;
    if(b.traffic && (!trafficItem[id] || !trafficProof[id] ||
       trafficItem[id]+0x30!=info || trafficItem[id]+0xc8!=mat)) return;
    b.attempt=frame;
    ++st.matching;
    GLint depthFunc=gl.get(GL_DEPTH_FUNC);
    // ONE/ZERO with ADD is equivalent to disabled blending on opaque
    // draws (compare the renderer's own classification at 1c01114).
    bool blended=gl.IsEnabled(GL_BLEND) &&
        (gl.get(GL_BLEND_SRC_RGB)!=GL_ONE || gl.get(GL_BLEND_DST_RGB)!=GL_ZERO ||
         gl.get(GL_BLEND_SRC_ALPHA)!=GL_ONE || gl.get(GL_BLEND_DST_ALPHA)!=GL_ZERO ||
         gl.get(GL_BLEND_EQUATION_RGB)!=GL_FUNC_ADD || gl.get(GL_BLEND_EQUATION_ALPHA)!=GL_FUNC_ADD);
    if(blended || !gl.IsEnabled(GL_DEPTH_TEST) || !gl.get(GL_DEPTH_WRITEMASK) ||
       (depthFunc!=GL_LESS && depthFunc!=GL_LEQUAL)) {
        if(!st.rejected[5]++ && logFrame)
            IC_LOG("opaque blend=%d depthTest=%d depthWrite=%d func=%x",gl.IsEnabled(GL_BLEND),
                   gl.IsEnabled(GL_DEPTH_TEST),gl.get(GL_DEPTH_WRITEMASK),depthFunc);
        return;
    }
    GLboolean mask[4];gl.GetBooleanv(GL_COLOR_WRITEMASK,mask);
    if(!mask[0] || !mask[1] || !mask[2]) { ++st.rejected[5];return; }
    GLuint native=gl.get(GL_CURRENT_PROGRAM);
    if(!native) return;
    unsigned k=0;
    while(k<np && (pipes[k].native!=native || pipes[k].pass!=m.p)) k++;
    if(k==np) {
        if(np==MaxPipe) return;
        ++np;
        bool ok=make_pipe(pipes[k],native,m);
        if(!ok) dump_uniforms(native,b.traffic);
        IC_LOG("shader=%u private=%u B=%u mask=%x mrt=%d valid=%d traffic=%d",native,pipes[k].program,m.length,pipes[k].mask,pipes[k].mrt,ok,b.traffic);
    }
    Pipe& p=pipes[k];
    if(!p.program) { if(b.traffic) ++st.trafPipe; ++st.rejected[6];return; }
    alignas(16) float actual[16]={};
    gl.GetUniformfv(native,p.worldLoc,actual);
    if(memcmp(actual,(char*)info+0x18,64)) {
        if(b.traffic) ++st.trafWorldGL;
        if(!st.rejected[9]++ && logFrame)
            IC_LOG("GL world mismatch id=%u xy=%.3f/%.3f nativeXY=%.3f/%.3f",id,
                actual[12],actual[13],at<float>(info,0x48),at<float>(info,0x4c));
        return;
    }
    bool anchor=!st.view;
    if(anchor) {
        target={}; carRaster={};
        Probe q{};
        target.read(q);
        carRaster.read();
        GLenum err=gl.GetError();
        if(!q.failure) {
            if(err) { q.failure="raster-query"; q.queryError=err; }
            else if(carRaster.discard) q.failure="discard";
            else if(target.mrt()!=p.mrt) q.failure="shader-mrt";
            else {
                bool camera=p.fetch(view);
                q.queryError=gl.GetError();
                if(q.queryError) q.failure="uniform-query";
                else if(!camera) q.failure="camera";
            }
        }
        if(q.failure) {
            if(!st.rejected[7]++ && logFrame) report_target("rejected",target,q,p.mrt);
            return;
        }
        if(logFrame) report_target("accepted",target,q,p.mrt);
        anchorDepthFunc=depthFunc;
        st.view=true;
    }
    if(p.mrt!=target.mrt()) { ++st.rejected[7];return; }
    // A traffic and a racer reference may use different CC layouts.
    // Only accept global values from the same frame, target and camera.
    if(!anchor && st.needGlobalCC && !view.globalCC && p.cc) {
        View other{};
        if(same_target("cc") && p.fetch(other) && gl.GetError()==GL_NO_ERROR &&
           !memcmp(view.vp,other.vp,sizeof(view.vp)) &&
           !memcmp(view.camera,other.camera,sizeof(view.camera))) {
            memcpy(view.gamma,other.gamma,sizeof(view.gamma));
            memcpy(view.luma,other.luma,sizeof(view.luma));
            view.globalCC=true;
        }
    }
    if(b.vao) {
        if(b.pipe!=k || b.depthFunc!=depthFunc || b.writeAlpha!=bool(mask[3])) {
            b.blocked=true;
            if(b.count) abortFrame=true;
            return;
        }
        if(!b.traffic || trafficProof[id]->verified==b.generation) return;
    }
    if(st.attempts>=48) return;
    ++st.attempts;
    if(!anchor) {
        if(!same_target("layout")) return;
        Raster state{};
        state.read();
        if(gl.GetError() || memcmp(&carRaster,&state,sizeof(state))) {
            if(!st.rejected[5]++ && logFrame) IC_LOG("different opaque raster id=%u",id);
            return;
        }
    }
    if(b.vao) {
        trafficProof[id]->verified=b.generation;
        ++st.trafGL;
        if(pending) --pending;
        return;
    }
    b.pipe=k; b.writeAlpha=mask[3]; b.depthFunc=depthFunc;
    if(!capture_layout(b,p)) {
        if(!st.rejected[8]++ && logFrame)
            IC_LOG("layout id=%u ibo=%u/%u pos=%u stride=%d index=%d tex=%u/%u",
                   id,b.ibo,ibo(b.geom),b.stream[0].buffer,b.stream[0].stride,b.stream[0].index,b.tex[0],b.tex[1]);
        return;
    }
    if(b.traffic) {
        trafficProof[id]->verified=b.generation;
        ++st.trafGL;
    } else {
        snapshots[id].get((char*)mat,b,true);
        if(b.modelDef && b.tex[0] && b.tex[1]) proxy_register_textures(b.modelDef,b.tex[0],b.tex[1]);
    }
    if(pending) --pending;
    ++st.ready;
}
struct Restore {
    GLint vao,program,active,front,face,depthFunc;
    GLboolean depthTest,depthMask;
    GLboolean blend,cull,color[4];
    GLint tex[NS],sam[NS];
    unsigned used;
    Raster tail{};
    explicit Restore(unsigned mask) : used(mask) {
        tail.read(&carRaster);
        carRaster.apply(tail);
        vao=gl.get(GL_VERTEX_ARRAY_BINDING); program=gl.get(GL_CURRENT_PROGRAM);
        active=gl.get(GL_ACTIVE_TEXTURE); front=gl.get(GL_FRONT_FACE); face=gl.get(GL_CULL_FACE_MODE);
        cull=gl.IsEnabled(GL_CULL_FACE); blend=gl.IsEnabled(GL_BLEND);
        gl.GetBooleanv(GL_COLOR_WRITEMASK,color);
        for(unsigned i=0;i<NS;i++) if(mask&(1u<<i)) {
            gl.ActiveTexture(GL_TEXTURE0+i);
            tex[i]=gl.get(GL_TEXTURE_BINDING_2D); sam[i]=gl.get(GL_SAMPLER_BINDING);
        }
        depthTest=gl.IsEnabled(GL_DEPTH_TEST); depthMask=gl.get(GL_DEPTH_WRITEMASK);
        depthFunc=gl.get(GL_DEPTH_FUNC);
        gl.Enable(GL_DEPTH_TEST); gl.DepthMask(GL_TRUE);
        gl.Disable(GL_BLEND); gl.ColorMask(1,1,1,1);
    }
    ~Restore(){
        tail.apply(carRaster,true);
        for(unsigned i=0;i<NS;i++) if(used&(1u<<i)) {
            gl.ActiveTexture(GL_TEXTURE0+i); gl.BindTexture(GL_TEXTURE_2D,tex[i]);
            gl.BindSampler(i,sam[i]);
        }
        gl.ActiveTexture(active); gl.UseProgram(program); gl.BindVertexArray(vao);
        gl.DepthFunc(depthFunc); gl.DepthMask(depthMask); gl.toggle(GL_DEPTH_TEST,depthTest);
        gl.FrontFace(front); gl.CullFace(face); gl.toggle(GL_CULL_FACE,cull);
        gl.toggle(GL_BLEND,blend); gl.ColorMask(color[0],color[1],color[2],color[3]);
    }
};
static bool valid_batch(Batch& b) {
    if(!b.vao || b.blocked || !b.geom[0x3a] || ibo(b.geom)!=b.ibo || !gl.IsBuffer(b.ibo)
       || !gl.IsVertexArray(b.vao)) return false;
    auto& p=pipes[b.pipe];
    if(p.mrt!=target.mrt() || !gl.IsProgram(p.program)) return false;
    for(int i=0;i<6;i++) if(p.attr[i]>=0 &&
        (!stream_matches(b.geom,b.stream[i]) || !gl.IsBuffer(b.stream[i].buffer))) return false;
    for(int i=0;i<NS;i++) if(p.mask&(1u<<i)) {
        if(!gl.IsTexture(b.tex[i]) || (b.sam[i] && !gl.IsSampler(b.sam[i]))) return false;
    }
    return true;
}
static bool draw() {
    if(!st.sync || !st.view || abortFrame || gl.context()!=ctx ||
       !same_target("submit")) { st.reason=2;return false; }
    unsigned mask=0;
    for(unsigned i=0;i<st.batches+st.trafBatches;i++) {
        auto& b=batches[order[i]];
        unsigned tags=st.activeTags;
        if(!(tags&b.requiredTag) || (tags&b.excludedTag)) { st.reason=8;return false; }
        // A per-material CC reference cannot supply another pipe's global CC.
        if(pipes[b.pipe].cc && !view.globalCC) { st.reason=2;return false; }
        if(!valid_batch(b)) { st.reason=3; resetPending=true; return false; }
        mask|=pipes[b.pipe].mask;
    }
    if(gl.GetError()!=GL_NO_ERROR) { st.reason=4;return false; }
    Restore restore(mask);
    if(GLenum err=gl.GetError()) {
        IC_LOG("raster setup error=%x",err); st.reason=4; return false;
    }
    GLuint textures[NS]={},sam[NS]={};
    int front=0,cull=-1,last=-1,alpha=1,depthFunc=restore.depthFunc;
    auto* global=at<char**>((void*)base,0x28c35a8);
    if(!global || !*global) return false;
    unsigned stamp=at<unsigned>(*global,0xf8);
    for(unsigned i=0;i<st.batches+st.trafBatches;i++) {
        Batch& b=batches[order[i]];
        auto& p=pipes[b.pipe];
        if(last!=(int)b.pipe) { p.use(view);last=b.pipe; }
        if(depthFunc!=b.depthFunc) gl.DepthFunc(depthFunc=b.depthFunc);
        if(alpha!=b.writeAlpha) { alpha=b.writeAlpha;gl.ColorMask(1,1,1,alpha); }
        if(front!=b.front) gl.FrontFace(front=b.front);
        if(cull!=b.cull) {
            cull=b.cull; gl.toggle(GL_CULL_FACE,cull!=0);
            if(cull) gl.CullFace(cull);
        }
        for(unsigned j=0;j<NS;j++) if(p.mask&(1u<<j)) {
            bool first=!textures[j];
            if(first || b.tex[j]!=textures[j]) {
                gl.ActiveTexture(GL_TEXTURE0+j);
                gl.BindTexture(GL_TEXTURE_2D,textures[j]=b.tex[j]);
            }
            if(first || b.sam[j]!=sam[j]) gl.BindSampler(j,sam[j]=b.sam[j]);
        }
        gl.BindVertexArray(b.vao);
        gl.BindVertexBuffer(6,b.traffic?trafficVbo:vbo,b.start*sizeof(Instance),sizeof(Instance));
        gl.DrawElementsInstanced(GL_TRIANGLES,b.indices,GL_UNSIGNED_SHORT,nullptr,b.count);
        ++st.commands;
        memcpy(b.geom+0x15c,&stamp,4);
        if(!b.traffic) st.tris+=(b.indices/3)*b.count;
    }
    GLenum err=gl.GetError();
    if(err) { IC_LOG("draw error=%x",err); st.reason=5;resetPending=true;return false; }
    proxy_step_probes();
    if(st.proxyPlanned) {
        if(!draw_proxy(st.proxyCarPlanned,st.proxyBikePlanned,anchorDepthFunc)) {
            st.reason=5; resetPending=true; return false;
        }
        err=gl.GetError();
        if(err) { IC_LOG("proxy draw error=%x",err); st.reason=5;resetPending=true;return false; }
    }
    return true;
}
using Queue=void(*)(void*,void*,void*,unsigned);
static Queue orig_queue;
static uint32_t (*orig_task)(void*);
static uint32_t task_execute(void* task) {
    if(a8audit::active && task && vector_size(task,0x18)) ++a8audit::c.tasks;
    if(!mainQueue || !task || at<void*>(task,0x10)!=renderer || !vector_size(task,0x18) ||
        gl.context()!=ctx || st.gt!=gettid() || insideTask) return orig_task(task);
    ++st.tasks;
    insideTask=true;
    unsigned result=orig_task(task);
    insideTask=false;
    st.sync=result && st.tasks==1;
    return result;
}
static void recover() {
    st.trafFallback=st.trafPlanned;
    const unsigned expected=st.planned+st.proxyPlanned+st.trafPlanned;
    st.fallback+=expected;
    unsigned n=replay(backup,st.planned,proxyBackup,st.proxyPlanned);
    st.dropped=expected>n?expected-n:0;
    st.finished=true;
    if(st.dropped) IC_LOG("URGENT replay expected=%u submitted=%u",expected,n);
}
// BL at 1c00818. Same-thread checkpoint, before 33e8, callbacks and
// transparent queue. No deferred task ever references our frame memory.
static void first_queue(void* r,void* q,void* cmp,unsigned sort) {
    if(!insideFlush || r!=renderer || q!=(char*)r+0x33d0 || mainQueue || st.finished)
        return orig_queue(r,q,cmp,sort);
    mainQueue=true;
    orig_queue(r,q,cmp,sort);
    mainQueue=false;
    healthy=st.sync && st.view && !abortFrame;
    uint64_t ts=now_us();
    if(st.planned || st.trafPlanned || st.proxyPlanned) {
        if(draw()) { st.cars=st.planned; st.proxyCars=st.proxyCarPlanned; st.proxyBikes=st.proxyBikePlanned; st.trafCars=st.trafPlanned; st.finished=true; }
        else {
            healthy=false;
            recover();
            if(vector_size(r,0x33d0)) orig_queue(r,q,cmp,sort);
        }
    } else {
        if(healthy && !same_target("warmup")) {
            healthy=false; st.reason=2;
        }
        st.finished=true;
    }
    st.draw=now_us()-ts;
}
static void main_scene() {
    if(!collecting || st.finished || renderer) return;
    auto** ptr=at<void**>((void*)base,0x28c35a8);
    if(ptr && *ptr && at<uintptr_t>(*ptr,0)==base+0x28a0278) renderer=*ptr;
}
static void emergency() {
    if(!(st.planned || st.trafPlanned || st.proxyPlanned) || st.finished) return;
    healthy=false;
    st.reason=7;
    main_scene();
    recover();
    if(renderer && vector_size(renderer,0x33d0)) orig_queue(renderer,(char*)renderer+0x33d0,nullptr,0);
}
struct FlushScope {
    bool previous;
    explicit FlushScope(void* r) : previous(insideFlush) {
        if(a8audit::active && r) {
            ++a8audit::c.flushes;
            a8audit::c.callbacks+=vector_size(r,0x80);
        }
        insideFlush=collecting && !st.finished && r && r==renderer;
        if(!insideFlush) return;
        if(vector_size(r,0x80)) abortFrame=true;
        if((st.planned || st.trafPlanned || st.proxyPlanned) && (vector_size(r,0x80) || !vector_size(r,0x33d0) ||
             (at<unsigned char>(r,0x33c8) && at<unsigned>(r,0x260)>1))) {
            st.reason=6; healthy=false;recover();
        } else if(st.trafPlanned) {
            const auto ts=now_us();
            if(!upload_traffic()) { st.reason=9; healthy=false;recover(); }
            st.trafUs+=now_us()-ts;
        }
        if(!st.finished) {
            for(unsigned i=0;i<st.batches+st.trafBatches;i++) {
                if(pipes[batches[order[i]].pipe].cc) { st.needGlobalCC=true; break; }
            }
            if(!st.needGlobalCC && st.proxyPlanned) {
                for(unsigned k=0;k<np;k++) if(pipes[k].cc) { st.needGlobalCC=true; break; }
            }
        }
    }
    ~FlushScope(){ if(insideFlush && !previous) emergency(); insideFlush=previous;}
};
static void reset() { resetPending=true; healthy=false; reportTime=retryAt=misses=0; }
enum class CameraMode { Game, Cinema, Free };
static CameraMode cameraMode;
static const char* camera_name(CameraMode mode) {
    return mode==CameraMode::Free?"free":mode==CameraMode::Cinema?"cinema":"game";
}
static int minDist;
static bool racer_request(const EngineConfig& ec,CameraMode mode,bool started,bool single,int ai) {
    // The caller is already in the large-race branch (tracked AiSlots).
    return ec.gpu_instancing && started && single && ai>=32 &&
        (mode==CameraMode::Free || ec.gpu_inst_game_cam);
}
static bool in_range(float d2,int meters) {
    return isfinite(d2) && d2>=float(meters)*float(meters);
}
static bool start(bool want,uint64_t ms,bool traffic,CameraMode mode,int meters,int proxyMeters=0) {
    collecting=armed=false;
    if(mode!=cameraMode || want!=racerEnabled || meters!=minDist || proxyMeters!=proxyDist) {
        // A different camera must prove its main pass before we divert entities.
        if(mode!=cameraMode) healthy=false;
        if(ctx && retryAt) retryAt=0; // keep capability failures (ctx == nullptr)
        misses=0; reportTime=0;
        cameraMode=mode; minDist=meters; proxyDist=proxyMeters;
    }
    if(racerEnabled && !want && !traffic)
        IC_LOG("cam=%s racers=0 minDist=%dm proxyDist=%dm native only",camera_name(mode),meters,proxyMeters);
    racerEnabled=want;
    trafficEnabled=traffic && base && at<unsigned>((void*)base,0x1bbc5fc)==0xd10183ff;
    if(!enabled || (!want && !trafficEnabled)) {
        if(healthy || misses || retryAt) reset();
        return false;
    }
    if(ms<retryAt || !gl.context()) { healthy=false;return false; }
    auto current=gl.context();
    if(ctx!=current || resetPending) {
        lastTrafficReject=0;
        purge(ctx==current);
        ctx=current; resetPending=healthy=false;
        int major=gl.get(GL_MAJOR_VERSION),minor=gl.get(GL_MINOR_VERSION);
        if(major<3 || (major==3 && minor<1) || gl.get(GL_MAX_VERTEX_ATTRIBS)<16 ||
           gl.get(GL_MAX_VERTEX_ATTRIB_BINDINGS)<16) { ctx=nullptr;retryAt=ms+30000;return false; }
        maxDrawBuffers=gl.get(GL_MAX_DRAW_BUFFERS);
        if(maxDrawBuffers<2) { ctx=nullptr;retryAt=ms+30000;return false; }
        gl.GenBuffers(1,&vbo);
    }
    if(!vbo) return false;
    trafficRejectItem=nullptr;
    ++frame;
    logFrame=ms>=reportTime;
    if(logFrame) reportTime=ms+3000;
    st={}; target={}; view={}; pending=0; renderer=nullptr;
    st.gt=gettid(); collecting=true; abortFrame=false;
    armed=healthy; healthy=false;
    for(unsigned i=1;i<=nb;i++) {
        auto& b=batches[i];
        if(b.blocked) {
            if(b.vao) gl.DeleteVertexArrays(1,&b.vao);
            auto key=b.key;
            b={}; b.key=key;
        }
        b.count=0;
    }
    return true;
}
static bool failed_work(const Stats& s,bool ok) {
    if(s.cars || s.proxyCars || s.proxyBikes || s.trafCars || s.ready || (ok && !s.planned && !s.proxyPlanned && !s.trafPlanned)) return false;
    // Empty views, fading packs, camera cuts and missing keyframes are
    // ordinary. Back off only after actual failures on candidate frames.
    if(!s.eligible && !s.planned && !s.proxyEligible && !s.proxyPlanned && !s.trafEligible && !s.trafPlanned && !s.trafRegistered) return false;
    return s.reason || s.rejected[5] || s.rejected[6] || s.rejected[7] ||
        s.rejected[8] || s.rejected[9] || (s.matching && !s.sync);
}
static void finish(unsigned total) {
    if(!collecting) return;
    emergency();
    if(!failed_work(st,healthy)) misses=0;
    else if(++misses>=12) {
        retryAt=now_us()/1000+30000; misses=0;
        resetPending=true; healthy=false; logFrame=true;
        IC_LOG("native cooldown=30s (no work accepted)");
    }
    if(logFrame || st.dropped || (st.fallback && frame%30==0)) {
        unsigned ready=0;for(unsigned i=1;i<=nb;i++)ready+=!!batches[i].vao && !batches[i].blocked;
        IC_LOG("prep(scan/mt/pack/up)=%.3f/%.3f/%.3f/%.3f cache(hit/cold)=%u/%u regReuse=%u traf(elig/inst/nat/bat)=%u/%u/%u/%u traf(reg/gl/phys/mat/wait/matrix/fallback/drop)=%u/%u/%u/%u/%u/%u/%u/%u trafUpMs=%.3f traf(tag/model)=%u/%u cam=%s racers=%d minDist=%dm proxyDist=%dm nativePose=%u misses=%u",
            st.scan*.001,st.mt*.001,st.pack*.001,st.up*.001,st.cacheHits,st.cacheMiss,st.reused,
            st.trafEligible,st.trafCars,st.trafTotal-st.trafCars,st.trafCars?st.trafBatches:0,
            st.trafRegistered,st.trafGL,st.trafPhysical,st.trafMaterial,st.trafWaiting,st.trafMatrix,
            st.trafFallback,st.trafDrops,st.trafUs*.001,st.trafTagged,st.trafTotal,
            camera_name(cameraMode),racerEnabled,minDist,proxyDist,st.nativePose,misses);
        if(trafficEnabled)
            IC_LOG("traffic reject(gate/shape/flags/pipe/worldGL)=%u/%u/%u/%u/%u mat(geom/pass/data/tex/layout/extra)=%u/%u/%u/%u/%u/%u parts=%u",
                   st.trafGate,st.trafShape,st.trafFlags,st.trafPipe,st.trafWorldGL,
                   st.trafMat[0],st.trafMat[1],st.trafMat[2],st.trafMat[3],st.trafMat[4],st.trafMat[5],st.trafParts);
        IC_LOG("drawCalls=%u twoPass=%u proxy(elig/cars/bikes/models/probed)=%u/%u/%u/%u/%u mat(geom/pass/data/tex/layout/extra)=%u/%u/%u/%u/%u/%u world(root/path/matrix/bind)=%u/%u/%u/%u",
               st.commands,st.twoPass,st.proxyEligible,st.proxyCars,st.proxyBikes,proxyModelCount,proxyModelsProbed,
               st.mat[0],st.mat[1],st.mat[2],st.mat[3],st.mat[4],st.mat[5],
               st.badRoot,st.badPath,st.badMatrix,st.badBinding);
        const unsigned totalProxy=st.proxyCars+st.proxyBikes;
        const unsigned totalInst=st.cars+totalProxy;
        IC_LOG("eligible=%u instCars=%u instParts=%u proxyVeh=%u(%u+%u) nativeCars=%u batches=%u tris=%u prepMs=%.3f drawMs=%.3f fallback=%u dropped=%u reason=%d GT=%d sync=%d tasks=%u view=%d FBO=%d color=%d depth=%d bits=%d mrt=%d ready=%u/%u reg=%u match=%u reject(mat/state/world/range/copy/gl/pipe/view/vao/worldGL)=%u/%u/%u/%u/%u/%u/%u/%u/%u/%u",
            st.eligible,st.cars,st.cars?st.parts:0,totalProxy,st.proxyCars,st.proxyBikes,total>=totalInst?total-totalInst:0,st.cars?st.batches:0,
            (st.cars||totalProxy)?st.tris:0,st.prep*.001,st.draw*.001,st.fallback,st.dropped,st.reason,st.gt,
            st.sync,st.tasks,st.view,target.fbo,target.color,target.depth,target.bits,target.mrt(),ready,nb,st.registered,st.matching,
            st.rejected[0],st.rejected[1],st.rejected[2],st.rejected[3],st.rejected[4],st.rejected[5],st.rejected[6],st.rejected[7],st.rejected[8],st.rejected[9]);
    }
    collecting=armed=false;
}
static void install(uintptr_t b,bool dependencies,bool flushHook,unsigned (*fallback)(unsigned*,unsigned,unsigned*,unsigned)) {
    base=b; replay=fallback;
    auto ins=[b](unsigned off,unsigned word){return at<unsigned>((void*)b,off)==word;};
    if(ins(0x1bb6364,0x2d400821) && ins(0x602090,0xbd400020)) a8audit::hooks=1;
    const unsigned pro[]={0xa9ba6ffc,0xa90167fa,0xa9025ff8,0xa90357f6};
    if(flushHook) a8audit::hooks|=2;
    if(dependencies && (a8audit::hooks&1) && gl.load() && ins(0x1bbc9fc,0xbd400000) &&
       ins(0x1bc433c,0xb9406809) && ins(0x1bc4aa4,0xd10103ff) && ins(0x1bc4ae0,0xd503201f) &&
       !memcmp((void*)(b+0x1c01b48),pro,sizeof(pro)) &&
       ins(0x1c00818,0x97fffeda) && ins(0x1c00834,0x97fffed3) &&
       a8hook::install_hook((void*)(b+0x1c01b48),(void*)task_execute,(void**)&orig_task)) {
        a8audit::hooks|=4;
        if(a8hook::install_short_call((void*)(b+0x1c00818),(void*)first_queue,(void**)&orig_queue)) {
            enabled=true;
            a8audit::hooks|=8;
        }
    }
    IC_LOG("installed=%d dependencies=%d hooks=0x%x",enabled,dependencies,a8audit::hooks);
}
#undef IC_LOG
} // namespace a8car
