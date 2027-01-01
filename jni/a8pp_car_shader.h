#pragma once
// Independent ES 3.1 variants of the carparts_col family in re/shaders.jpk.
// Attribute 6 is the first row of the affine transform. The next seven
// vec4s are the unmodified native pass block, zero padded to 112 bytes.
static const char* carVS=R"GLSL(
precision highp float;
layout(location=0) in vec4 inPos;
layout(location=1) in vec4 inNormal;
layout(location=2) in vec2 inUV0;
layout(location=3) in vec2 inUV1;
layout(location=4) in vec2 inUV2;
layout(location=5) in vec4 inTangent;
layout(location=6) in vec4 w0;
layout(location=7) in vec4 w1;
layout(location=8) in vec4 w2;
layout(location=9) in vec4 B0;
layout(location=10) in vec4 B1;
layout(location=11) in vec4 B2;
layout(location=12) in vec4 B3;
layout(location=13) in vec4 B4;
layout(location=14) in vec4 B5;
layout(location=15) in vec4 B6;
uniform mat4 vp;
uniform vec3 camera, lamp;
out vec4 uv;
out vec4 extraUV;
out vec3 n, eye, sun;
out vec2 fresnel;
out vec3 posW;
#ifdef VERTEX_FRESNEL
out vec3 vf;
#endif
flat out vec4 paint[4];
flat out vec3 surface;
flat out vec3 correctionA, correctionB;
void main(){
    mat4 w=transpose(mat4(w0,w1,w2,vec4(0.,0.,0.,1.)));
    posW=(w*vec4(inPos.xyz,1.)).xyz;
    gl_Position=vp*vec4(posW,1.);
    n=normalize(mat3(w)*inNormal.xyz);
    eye=normalize(posW-camera);
    sun=normalize(posW-lamp);
    uv=vec4(inUV0,inUV1);
    vec3 refl=reflect(eye,n);
    extraUV=vec4(inUV2,0.5*refl.xy/(1.+refl.z)+0.5);
    float f=clamp(-dot(n,eye),0.,1.);
    vec3 gi=B0.xyz, rf=B4.yzw;
    fresnel=vec2(mix(rf.y,1.,pow(1.-f,rf.z))*rf.x,
                 mix(gi.y,1.,1.-pow(f,gi.z))*gi.x);
#ifdef NORMAL_MAP
    vec3 t=normalize(mat3(w)*inTangent.xyz);
    mat3 ts=mat3(t,cross(n,t)*(-inTangent.w),n);
    sun=sun*ts;
    eye=eye*ts;
#endif
#ifdef VERTEX_FRESNEL
    vf=vec3(f,1.-dot(n,sun),pow(f,B4.x));
#endif
    paint[0]=vec4(B0.w,B1.xy,B2.x);
    paint[1]=vec4(B2.zw,B3.x,B2.y);
    paint[2]=vec4(B3.yzw,B4.x);
    paint[3]=vec4(B1.zw,f,1.-dot(n,sun));
    surface=vec3(B5.x,DECAL_VALUE,0.);
    correctionA=CC_A;
    correctionB=CC_B;
}
)GLSL";
static const char* carFS=R"GLSL(
precision highp float;
in vec4 uv;
in vec4 extraUV;
in vec3 n, eye, sun;
in vec2 fresnel;
in vec3 posW;
#ifdef VERTEX_FRESNEL
in vec3 vf;
#endif
flat in vec4 paint[4];
flat in vec3 surface;
flat in vec3 correctionA, correctionB;
uniform sampler2D diffuseMap,maskMap,dirtMap,reflectionMap,reflectionMatteMap,decalMap,normalMap;
// jetAlphaTexture2D expands to base * vec4(vec3(1), companion.r).
// The companion can be a shared opaque texture even for RGBA assets.
#ifdef SPLIT_0
uniform sampler2D diffuseMap_a_l_p_h_a;
#endif
vec4 read_diffuseMap(vec2 atUV){
    vec4 c=texture(diffuseMap,atUV);
#ifdef SPLIT_0
    c.a*=texture(diffuseMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_1
uniform sampler2D maskMap_a_l_p_h_a;
#endif
vec4 read_maskMap(vec2 atUV){
    vec4 c=texture(maskMap,atUV);
#ifdef SPLIT_1
    c.a*=texture(maskMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_2
uniform sampler2D dirtMap_a_l_p_h_a;
#endif
vec4 read_dirtMap(vec2 atUV){
    vec4 c=texture(dirtMap,atUV);
#ifdef SPLIT_2
    c.a*=texture(dirtMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_3
uniform sampler2D reflectionMap_a_l_p_h_a;
#endif
vec4 read_reflectionMap(vec2 atUV){
    vec4 c=texture(reflectionMap,atUV);
#ifdef SPLIT_3
    c.a*=texture(reflectionMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_4
uniform sampler2D reflectionMatteMap_a_l_p_h_a;
#endif
vec4 read_reflectionMatteMap(vec2 atUV){
    vec4 c=texture(reflectionMatteMap,atUV);
#ifdef SPLIT_4
    c.a*=texture(reflectionMatteMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_5
uniform sampler2D decalMap_a_l_p_h_a;
#endif
vec4 read_decalMap(vec2 atUV){
    vec4 c=texture(decalMap,atUV);
#ifdef SPLIT_5
    c.a*=texture(decalMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
#ifdef SPLIT_6
uniform sampler2D normalMap_a_l_p_h_a;
#endif
vec4 read_normalMap(vec2 atUV){
    vec4 c=texture(normalMap,atUV);
#ifdef SPLIT_6
    c.a*=texture(normalMap_a_l_p_h_a,atUV).r;
#endif
    return c;
}
layout(location=0) out vec4 frag;
#ifdef LINEAR_DEPTH
uniform vec4 plane;
layout(location=1) out vec4 linearZ;
#endif
#ifdef GLOBAL_CC
uniform vec3 gammaCC,lumaCC;
#endif
void main(){
    vec3 df=read_diffuseMap(uv.xy).rgb;
    vec4 mask=read_maskMap(uv.xy);
    vec2 ruv=extraUV.zw;
#ifdef NORMAL_MAP
    vec3 norm=read_normalMap(uv.xy).xyz*2.-1.;
    ruv+=norm.xy*.8;
    float d=1.-dot(norm,sun);
#else
    vec3 norm=normalize(n);
    float d=1.-dot(norm,normalize(sun));
#endif
#ifdef VERTEX_FRESNEL
    float f=vf.x;
    d=vf.y;
    float tint=vf.z;
#else
    float f=clamp(-dot(norm,normalize(eye)),0.,1.);
    float tint=pow(f,paint[2].w);
#endif
    vec3 light=(d+paint[0].w*(1.-.5*d))*mix(vec3(.5),paint[0].xyz,fresnel.y);
    vec3 pt=paint[1].xyz+tint*paint[2].xyz;
    vec3 rgb=mix(df,df*pt,mask.g);
#ifdef DECAL
    vec4 decal=read_decalMap(extraUV.xy);
    rgb=rgb*(1.-decal.a)+decal.rgb*min(mask.r+surface.y,1.);
#endif
    rgb*=light;
#ifdef REFLECT
    vec3 rf=read_reflectionMap(ruv).rgb*(mask.r*fresnel.x);
#ifdef MATTE
    rf=mix(rf,read_reflectionMatteMap(ruv).rgb,surface.x*mask.r);
#endif
    rgb+=rf;
#endif
#ifdef SPEC
    rgb+=vec3(pow(f,paint[3].y)*paint[3].x*mask.r);
#endif
#ifdef DIRT
    vec4 dirt=read_dirtMap(uv.zw);
    rgb=mix(rgb,mask.b*light*dirt.rgb,min(1.,paint[1].w*dirt.a));
#endif
#ifdef LOCAL_CC
    rgb=rgb*correctionB+(1.-rgb)*correctionA;
#endif
#ifdef GLOBAL_CC
    rgb=rgb*lumaCC+(1.-rgb)*gammaCC;
#endif
#ifdef MASK_ALPHA
    frag=vec4(rgb,mask.a);
#elif defined(OPAQUE_ALPHA)
    frag=vec4(rgb,1.);
#else
    frag=vec4(rgb,0.);
#endif
#ifdef LINEAR_DEPTH
    linearZ=vec4(dot(vec4(posW,1.),plane));
#endif
}
)GLSL";
