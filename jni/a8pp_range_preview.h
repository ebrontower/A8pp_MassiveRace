#pragma once
// Real-time 3D holographic sphere (and 3D forward-corridor capsule) range preview renderer
// for distance tuning in the floating overlay.
// - True 3D spherical geometry (exact world-space radius R, strictly monotonic with slider!).
// - Respects EngineConfig::range_ring_player_center ([79]):
//     ON  -> always centers the 3D sphere on the player/focused vehicle (ideal for FreeCam!).
//     OFF -> centers on each parameter's live engine reference point (camera in FreeCam, etc.).
// - Screen-space derivative-stabilized lat/lon grid + bold equator + 3D Fresnel silhouette rim
//   + two-pass depth-aware X-ray rendering so spheres stay unmistakable from 5m to 4000m.
// - Zero overhead when inactive (single atomic check). Zero libGLES DT_NEEDED linkage.

#include <GLES3/gl31.h>
#include <android/log.h>
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "a8pp_config.h"

#define RP_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_RANGE", __VA_ARGS__)
#define RP_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_RANGE", __VA_ARGS__)

namespace a8range {

struct Vec3 { float x, y, z; };

struct FrameContext {
    float vp[16];
    Vec3  cam_pos;
    Vec3  cam_fwd;
    bool  has_cam_fwd;
    Vec3  player_pos;
    bool  has_player_pos;
    bool  freecam_on;
    Vec3  freecam_pos;
    bool  fade_has_dir;
    Vec3  fade_dir;
    float fade_lead_m;
    float fade_cam_back_m;
    float fade_speed_scale;
    EngineConfig ec;
};

static inline uint64_t now_ns() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline bool is_distance_param(int idx) {
    switch (idx) {
        case 3:  // far_horizon_m
        case 4:  // rail_min_vis_m
        case 5:  // rail_max_vis_m
        case 12: // phys_wake_dist_m
        case 13: // phys_demote_dist_m
        case 14: // behind_demote_dist_m
        case 18: // lod1_dist_m
        case 20: // lod2_dist_m
        case 21: // wheel_anim_dist_m
        case 39: // traffic_wake_dist_m
        case 46: // vis_rail_far_m
        case 57: // rail_fade_dist_m
        case 76: // gpu_inst_min_dist_m
            return true;
        default:
            return false;
    }
}

// ============================================================================
// Thread-safe preview state (UI thread writes, GL render thread reads)
// ============================================================================
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static volatile int32_t g_active_flag = 0; // fast-path atomic check for 0 overhead when idle
static int      g_param_idx   = -1;
static bool     g_dragging    = false;
static uint64_t g_start_ns    = 0;
static uint64_t g_release_ns  = 0;

static constexpr uint64_t HOLD_AFTER_RELEASE_NS = 1800000000ULL; // 1.8s hold after finger lift
static constexpr uint64_t FADE_OUT_NS           =  500000000ULL; // 0.5s smooth fade-out
static constexpr uint64_t FADE_IN_NS            =  100000000ULL; // 0.10s smooth fade-in

static inline void set_preview(int param_idx, bool dragging) {
    const uint64_t t = now_ns();
    pthread_mutex_lock(&g_mu);
    if (!is_distance_param(param_idx)) {
        g_param_idx  = -1;
        g_dragging   = false;
        g_start_ns   = 0;
        g_release_ns = 0;
        __atomic_store_n(&g_active_flag, 0, __ATOMIC_RELEASE);
    } else {
        if (g_param_idx != param_idx || __atomic_load_n(&g_active_flag, __ATOMIC_RELAXED) == 0) {
            g_start_ns = t;
        }
        g_param_idx  = param_idx;
        g_dragging   = dragging;
        g_release_ns = dragging ? 0 : t;
        __atomic_store_n(&g_active_flag, 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_mu);
}

static inline void clear() {
    pthread_mutex_lock(&g_mu);
    g_param_idx  = -1;
    g_dragging   = false;
    g_start_ns   = 0;
    g_release_ns = 0;
    __atomic_store_n(&g_active_flag, 0, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_mu);
}

static inline bool is_active() {
    return __atomic_load_n(&g_active_flag, __ATOMIC_ACQUIRE) != 0;
}

static bool sample_preview(int& out_param, float& out_alpha, float& out_time_sec) {
    if (!is_active()) return false;
    const uint64_t t = now_ns();
    pthread_mutex_lock(&g_mu);
    if (g_param_idx < 0) {
        __atomic_store_n(&g_active_flag, 0, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_mu);
        return false;
    }
    int param = g_param_idx;
    bool drag = g_dragging;
    uint64_t t_start = g_start_ns;
    uint64_t t_rel   = g_release_ns;
    float alpha = 1.0f;
    if (!drag && t_rel > 0 && t > t_rel) {
        uint64_t elapsed = t - t_rel;
        if (elapsed >= HOLD_AFTER_RELEASE_NS + FADE_OUT_NS) {
            g_param_idx  = -1;
            g_dragging   = false;
            g_release_ns = 0;
            __atomic_store_n(&g_active_flag, 0, __ATOMIC_RELEASE);
            pthread_mutex_unlock(&g_mu);
            return false;
        }
        if (elapsed > HOLD_AFTER_RELEASE_NS) {
            float u = (float)(elapsed - HOLD_AFTER_RELEASE_NS) / (float)FADE_OUT_NS;
            alpha = 1.0f - clampf(u, 0.0f, 1.0f);
            alpha = alpha * alpha * (3.0f - 2.0f * alpha);
        }
    }
    pthread_mutex_unlock(&g_mu);

    if (t_start > 0 && t > t_start && (t - t_start) < FADE_IN_NS) {
        float fi = (float)(t - t_start) / (float)FADE_IN_NS;
        alpha *= clampf(fi, 0.0f, 1.0f);
    }
    out_param    = param;
    out_alpha    = alpha;
    out_time_sec = (float)((t / 1000000ULL) % 3600000ULL) * 0.001f;
    return alpha > 0.005f;
}

// ============================================================================
// Self-contained dynamic GLES 3.0+ loader (zero DT_NEEDED dependency!)
// ============================================================================
struct GL {
    void* (*eglGetCurrentContext)();
    decltype(&glGetIntegerv) GetIntegerv;
    decltype(&glGetBooleanv) GetBooleanv;
    decltype(&glGetError) GetError;
    decltype(&glIsEnabled) IsEnabled;
    decltype(&glEnable) Enable;
    decltype(&glDisable) Disable;
    decltype(&glCheckFramebufferStatus) CheckFramebufferStatus;
    decltype(&glDrawBuffers) DrawBuffers;
    decltype(&glCreateShader) CreateShader;
    decltype(&glShaderSource) ShaderSource;
    decltype(&glCompileShader) CompileShader;
    decltype(&glGetShaderiv) GetShaderiv;
    decltype(&glGetShaderInfoLog) GetShaderInfoLog;
    decltype(&glDeleteShader) DeleteShader;
    decltype(&glCreateProgram) CreateProgram;
    decltype(&glAttachShader) AttachShader;
    decltype(&glLinkProgram) LinkProgram;
    decltype(&glGetProgramiv) GetProgramiv;
    decltype(&glGetProgramInfoLog) GetProgramInfoLog;
    decltype(&glDeleteProgram) DeleteProgram;
    decltype(&glUseProgram) UseProgram;
    decltype(&glGetUniformLocation) GetUniformLocation;
    decltype(&glUniformMatrix4fv) UniformMatrix4fv;
    decltype(&glUniform4f) Uniform4f;
    decltype(&glUniform3f) Uniform3f;
    decltype(&glUniform2f) Uniform2f;
    decltype(&glUniform1f) Uniform1f;
    decltype(&glGenVertexArrays) GenVertexArrays;
    decltype(&glDeleteVertexArrays) DeleteVertexArrays;
    decltype(&glBindVertexArray) BindVertexArray;
    decltype(&glGenBuffers) GenBuffers;
    decltype(&glDeleteBuffers) DeleteBuffers;
    decltype(&glBindBuffer) BindBuffer;
    decltype(&glBufferData) BufferData;
    decltype(&glVertexAttribPointer) VertexAttribPointer;
    decltype(&glEnableVertexAttribArray) EnableVertexAttribArray;
    decltype(&glBlendFuncSeparate) BlendFuncSeparate;
    decltype(&glBlendEquationSeparate) BlendEquationSeparate;
    decltype(&glDepthMask) DepthMask;
    decltype(&glDepthFunc) DepthFunc;
    decltype(&glColorMask) ColorMask;
    decltype(&glDrawElements) DrawElements;

    bool tried = false;
    bool ready = false;

    bool load() {
        if (tried) return ready;
        tried = true;
        void* egl = dlopen("libEGL.so", RTLD_LAZY);
        void* gles = dlopen("libGLESv3.so", RTLD_LAZY);
        if (!egl || !gles) return false;
        eglGetCurrentContext = (decltype(eglGetCurrentContext))dlsym(egl, "eglGetCurrentContext");
        if (!eglGetCurrentContext) return false;
#define RP_GL(fn) if (!(fn = (decltype(fn))dlsym(gles, "gl" #fn))) return false
        RP_GL(GetIntegerv);
        RP_GL(GetBooleanv);
        RP_GL(GetError);
        RP_GL(IsEnabled);
        RP_GL(Enable);
        RP_GL(Disable);
        RP_GL(CheckFramebufferStatus);
        RP_GL(DrawBuffers);
        RP_GL(CreateShader);
        RP_GL(ShaderSource);
        RP_GL(CompileShader);
        RP_GL(GetShaderiv);
        RP_GL(GetShaderInfoLog);
        RP_GL(DeleteShader);
        RP_GL(CreateProgram);
        RP_GL(AttachShader);
        RP_GL(LinkProgram);
        RP_GL(GetProgramiv);
        RP_GL(GetProgramInfoLog);
        RP_GL(DeleteProgram);
        RP_GL(UseProgram);
        RP_GL(GetUniformLocation);
        RP_GL(UniformMatrix4fv);
        RP_GL(Uniform4f);
        RP_GL(Uniform3f);
        RP_GL(Uniform2f);
        RP_GL(Uniform1f);
        RP_GL(GenVertexArrays);
        RP_GL(DeleteVertexArrays);
        RP_GL(BindVertexArray);
        RP_GL(GenBuffers);
        RP_GL(DeleteBuffers);
        RP_GL(BindBuffer);
        RP_GL(BufferData);
        RP_GL(VertexAttribPointer);
        RP_GL(EnableVertexAttribArray);
        RP_GL(BlendFuncSeparate);
        RP_GL(BlendEquationSeparate);
        RP_GL(DepthMask);
        RP_GL(DepthFunc);
        RP_GL(ColorMask);
        RP_GL(DrawElements);
#undef RP_GL
        ready = true;
        return true;
    }

    GLint geti(GLenum k) const { GLint v = 0; GetIntegerv(k, &v); return v; }
    void toggle(GLenum cap, bool on) const { if (on) Enable(cap); else Disable(cap); }
};

static GL g_gl;

static const char* kVertSrc = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 inPos;
layout(location=1) in vec3 inNorm;
layout(location=2) in vec2 inUV;
uniform mat4 uVP;
uniform vec3 uObjCenter;
uniform float uObjScale;
out vec3 vWorldPos;
out vec3 vNorm;
out vec2 vUV;
void main() {
    vec3 wp = uObjCenter + inPos * uObjScale;
    vec4 clip = uVP * vec4(wp, 1.0);
    // Keep very large far-horizon spheres (up to 4000m) visible right on the horizon
    if (clip.w > 0.0 && clip.z > clip.w * 0.9985) {
        clip.z = clip.w * 0.9985;
    }
    gl_Position = clip;
    vWorldPos = wp;
    vNorm = inNorm;
    vUV = inUV;
}
)GLSL";

static const char* kFragSrc = R"GLSL(#version 300 es
precision highp float;
in vec3 vWorldPos;
in vec3 vNorm;
in vec2 vUV;
uniform vec4 uColor;       // rgb + master alpha
uniform vec3 uCamPos;
uniform vec3 uSphereCenter;
uniform vec2 uSectorDir;
uniform vec2 uGridDivs;    // x = longitude meridians, y = latitude bands (pole-to-pole)
uniform float uOccluded;   // 0.0 = visible (GL_LEQUAL), 1.0 = X-ray behind geometry (GL_GREATER)
uniform float uCamInside;  // 0.0 = camera outside sphere, 1.0 = camera inside sphere
uniform float uSectorMode; // 0.0 = full sphere, 1.0 = behind-camera hemisphere emphasis
uniform float uBeaconMode; // 0.0 = holographic wireframe sphere, 1.0 = solid glowing center orb
uniform float uTime;
layout(location=0) out vec4 fragColor;
void main() {
    vec3 baseCol = uColor.rgb;
    vec3 N = normalize(vNorm);
    vec3 V = normalize(uCamPos - vWorldPos);
    float ndv = dot(N, V);
    float fresnel = pow(1.0 - clamp(abs(ndv), 0.0, 1.0), 2.1);

    if (uBeaconMode > 0.5) {
        // Compact glowing 3D center marker orb
        float core = 0.55 + 0.45 * clamp(abs(ndv), 0.0, 1.0);
        float a = (uOccluded > 0.5 ? 0.55 : 0.92) * uColor.a;
        vec3 col = mix(baseCol * 1.25, vec3(1.0), core * 0.65);
        fragColor = vec4(col, a);
        return;
    }

    // Continuous grid coordinates -> derivative-stabilized minimum pixel thickness at ANY radius!
    float lonScaled = vUV.x * uGridDivs.x;
    float latScaled = vUV.y * (uGridDivs.y * 0.5); // vUV.y in [-1..+1]
    float fwLon = clamp(fwidth(lonScaled), 0.0005, 0.38);
    float fwLat = clamp(fwidth(latScaled), 0.0005, 0.38);
    float fwEq  = clamp(fwidth(vUV.y),     0.0005, 0.25);

    // Bold horizontal equator ring (z == sphereCenter.z, vUV.y == 0)
    float eqCore = smoothstep(fwEq * 3.6 + 0.015, fwEq * 0.45, abs(vUV.y));
    float eqEdge = smoothstep(fwEq * 6.2 + 0.032, fwEq * 2.2 + 0.012, abs(vUV.y)) * (1.0 - eqCore);

    // Latitude parallels
    float latDist = abs(fract(latScaled + 0.5) - 0.5);
    float latLine = smoothstep(fwLat * 2.1 + 0.016, fwLat * 0.35, latDist);

    // Longitude meridians (fade smoothly near poles so poles stay clean)
    float lonDist = abs(fract(lonScaled - uTime * 0.06 + 0.5) - 0.5);
    float poleFade = smoothstep(0.95, 0.76, abs(vUV.y));
    float lonLine = smoothstep(fwLon * 2.1 + 0.016, fwLon * 0.35, lonDist) * poleFade;

    float grid = max(eqCore, max(latLine, lonLine) * 0.78);

    // Subtle animated latitude scan pulse sweeping upward
    float scan = smoothstep(0.86, 1.0, sin((vUV.y * 2.0 - uTime * 0.55) * 6.2831853)) * 0.14;

    // Front vs back hemisphere depth cue when camera is OUTSIDE the sphere
    float faceWeight = 1.0;
    float rimGlow = 0.0;
    if (uCamInside < 0.5) {
        faceWeight = (ndv >= 0.0) ? 1.0 : 0.36;
        rimGlow = (ndv >= 0.0) ? (fresnel * 0.88) : (fresnel * 0.30);
    } else {
        // Inside sphere: looking at inner dome surface (ndv <= 0)
        faceWeight = (ndv <= 0.0) ? 1.0 : 0.25;
        rimGlow = fresnel * 0.22;
    }

    float shellFill = (uCamInside < 0.5 ? 0.18 : 0.11) + scan;
    float a;
    vec3 col;

    if (uOccluded > 0.5) {
        // X-ray occluded pass (underground / behind buildings & hills):
        // Keep wireframe grid + equator + Fresnel silhouette rim crisp and clear, keep fill light
        float wire = max(max(eqCore * 0.82, grid * 0.62), rimGlow * 0.55);
        a = clamp(max(wire, shellFill * 0.32) * faceWeight, 0.0, 0.82);
        col = mix(baseCol * 1.15, vec3(1.0), eqCore * 0.40 + rimGlow * 0.25);
    } else {
        // Unoccluded visible pass: vivid holographic shell + dark contrast shoulder around equator
        float bright = clamp(max(max(grid * 0.96, rimGlow), shellFill) * faceWeight, 0.0, 1.0);
        float outline = eqEdge * 0.68 * faceWeight;
        a = clamp(max(bright, outline), 0.0, 1.0);
        vec3 neon = mix(baseCol * 1.22, vec3(1.0), eqCore * 0.48 + rimGlow * 0.32 + grid * 0.12);
        col = mix(baseCol * 0.12, neon, clamp(bright / max(a, 0.001), 0.0, 1.0));
    }

    if (uSectorMode > 0.5) {
        vec2 rel = vWorldPos.xy - uSphereCenter.xy;
        float len = length(rel);
        if (len > 0.01) {
            float fwdDot = dot(rel / len, uSectorDir);
            float frontFactor = smoothstep(0.22, 0.46, fwdDot);
            float dash = step(0.45, fract(lonScaled * 0.5));
            float weight = mix(1.0, 0.22 * (0.45 + 0.55 * dash), frontFactor);
            a *= weight;
        }
    }

    a *= uColor.a;
    if (a < 0.008) discard;
    fragColor = vec4(col, a);
}
)GLSL";

struct SphereVert {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
};

// Static unit sphere topology: 40 latitude bands x 72 longitude columns
static constexpr int SPH_LAT = 40;
static constexpr int SPH_LON = 72;
static constexpr int SPH_VERTS = (SPH_LAT + 1) * (SPH_LON + 1); // 2993
static constexpr int SPH_IDXS  = SPH_LAT * SPH_LON * 6;         // 17280

// Dynamic 3D forward-corridor capsule topology: 34 axial bands x 72 radial columns
static constexpr int CAP_REAR_RINGS  = 14;
static constexpr int CAP_BARREL_RINGS = 6;
static constexpr int CAP_FRONT_RINGS = 14;
static constexpr int CAP_BANDS = CAP_REAR_RINGS + CAP_BARREL_RINGS + CAP_FRONT_RINGS; // 34
static constexpr int CAP_LON   = 72;
static constexpr int CAP_VERTS = (CAP_BANDS + 1) * (CAP_LON + 1); // 2555
static constexpr int CAP_IDXS  = CAP_BANDS * CAP_LON * 6;         // 14688

static SphereVert g_sph_verts[SPH_VERTS];
static uint16_t   g_sph_idxs[SPH_IDXS];
static SphereVert g_cap_verts[CAP_VERTS];
static uint16_t   g_cap_idxs[CAP_IDXS];
static bool       g_meshes_built = false;

static void build_static_meshes() {
    if (g_meshes_built) return;
    g_meshes_built = true;
    static constexpr float PI     = 3.14159265359f;
    static constexpr float TWO_PI = 6.28318530718f;
    static constexpr float HALF_PI = 1.57079632679f;

    // 1. Unit sphere vertices + indices
    int v = 0;
    for (int iy = 0; iy <= SPH_LAT; ++iy) {
        float ty = (float)iy / (float)SPH_LAT;      // 0..1
        float v_norm = -1.0f + 2.0f * ty;           // -1 (south) .. 0 (equator) .. +1 (north)
        float lat = v_norm * HALF_PI;
        float cl = cosf(lat), sl = sinf(lat);
        for (int ix = 0; ix <= SPH_LON; ++ix) {
            float u = (float)ix / (float)SPH_LON;   // monotonic 0..1
            float lon = u * TWO_PI;
            float co = cosf(lon), so = sinf(lon);
            float x = cl * co, y = cl * so, z = sl;
            g_sph_verts[v++] = { x, y, z, x, y, z, u, v_norm };
        }
    }
    int k = 0;
    const int stride_s = SPH_LON + 1;
    for (int iy = 0; iy < SPH_LAT; ++iy) {
        for (int ix = 0; ix < SPH_LON; ++ix) {
            uint16_t a = (uint16_t)(iy * stride_s + ix);
            uint16_t b = (uint16_t)(a + 1);
            uint16_t c = (uint16_t)(a + stride_s);
            uint16_t d = (uint16_t)(c + 1);
            g_sph_idxs[k++] = a; g_sph_idxs[k++] = b; g_sph_idxs[k++] = c;
            g_sph_idxs[k++] = b; g_sph_idxs[k++] = d; g_sph_idxs[k++] = c;
        }
    }

    // 2. Capsule indices (fixed topology; vertices updated dynamically per capsule)
    k = 0;
    const int stride_c = CAP_LON + 1;
    for (int iy = 0; iy < CAP_BANDS; ++iy) {
        for (int ix = 0; ix < CAP_LON; ++ix) {
            uint16_t a = (uint16_t)(iy * stride_c + ix);
            uint16_t b = (uint16_t)(a + 1);
            uint16_t c = (uint16_t)(a + stride_c);
            uint16_t d = (uint16_t)(c + 1);
            g_cap_idxs[k++] = a; g_cap_idxs[k++] = b; g_cap_idxs[k++] = c;
            g_cap_idxs[k++] = b; g_cap_idxs[k++] = d; g_cap_idxs[k++] = c;
        }
    }
}

static void*  g_ctx = nullptr;
static GLuint g_prog = 0;
static GLuint g_sph_vao = 0, g_sph_vbo = 0, g_sph_ibo = 0;
static GLuint g_cap_vao = 0, g_cap_vbo = 0, g_cap_ibo = 0;
static GLint  g_loc_vp = -1, g_loc_obj_c = -1, g_loc_obj_s = -1;
static GLint  g_loc_col = -1, g_loc_cam = -1, g_loc_sc = -1, g_loc_sdir = -1;
static GLint  g_loc_divs = -1, g_loc_occ = -1, g_loc_inside = -1;
static GLint  g_loc_smode = -1, g_loc_beacon = -1, g_loc_time = -1;
static GLint  g_max_draw_bufs = 1;
static bool   g_init_failed = false;

static GLuint compile_shader(GLenum type, const char* src) {
    GLuint s = g_gl.CreateShader(type);
    if (!s) return 0;
    g_gl.ShaderSource(s, 1, &src, nullptr);
    g_gl.CompileShader(s);
    GLint ok = 0;
    g_gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (ok) return s;
    char msg[256] = {};
    g_gl.GetShaderInfoLog(s, sizeof(msg), nullptr, msg);
    RP_LOGW("Shader compile failed (%x): %s", type, msg);
    g_gl.DeleteShader(s);
    return 0;
}

static bool init_vao(GLuint& vao, GLuint& vbo, GLuint& ibo,
                     const void* vdata, GLsizeiptr vsize, GLenum vusage,
                     const void* idata, GLsizeiptr isize) {
    g_gl.GenVertexArrays(1, &vao);
    g_gl.GenBuffers(1, &vbo);
    g_gl.GenBuffers(1, &ibo);
    if (!vao || !vbo || !ibo) return false;
    g_gl.BindVertexArray(vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, vbo);
    g_gl.BufferData(GL_ARRAY_BUFFER, vsize, vdata, vusage);
    g_gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    g_gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, isize, idata, GL_STATIC_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SphereVert), (const void*)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SphereVert), (const void*)(3 * sizeof(float)));
    g_gl.EnableVertexAttribArray(2);
    g_gl.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SphereVert), (const void*)(6 * sizeof(float)));
    return true;
}

static bool ensure_gl_resources() {
    if (!g_gl.load()) return false;
    void* cur = g_gl.eglGetCurrentContext();
    if (!cur) return false;
    if (cur == g_ctx && g_prog && g_sph_vao && g_cap_vao) return true;
    if (cur == g_ctx && g_init_failed) return false;

    g_ctx = cur;
    g_init_failed = false;
    g_prog = g_sph_vao = g_sph_vbo = g_sph_ibo = g_cap_vao = g_cap_vbo = g_cap_ibo = 0;

    if (g_gl.geti(GL_MAJOR_VERSION) < 3) {
        g_init_failed = true;
        return false;
    }
    g_max_draw_bufs = g_gl.geti(GL_MAX_DRAW_BUFFERS);
    if (g_max_draw_bufs < 1) g_max_draw_bufs = 1;
    if (g_max_draw_bufs > 4) g_max_draw_bufs = 4;

    build_static_meshes();

    GLint saved_vao = g_gl.geti(GL_VERTEX_ARRAY_BINDING);
    GLint saved_vbo = g_gl.geti(GL_ARRAY_BUFFER_BINDING);

    GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertSrc);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kFragSrc);
    GLuint prog = (vs && fs) ? g_gl.CreateProgram() : 0;
    if (prog) {
        g_gl.AttachShader(prog, vs);
        g_gl.AttachShader(prog, fs);
        g_gl.LinkProgram(prog);
        GLint ok = 0;
        g_gl.GetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            char msg[256] = {};
            g_gl.GetProgramInfoLog(prog, sizeof(msg), nullptr, msg);
            RP_LOGW("Program link failed: %s", msg);
            g_gl.DeleteProgram(prog);
            prog = 0;
        }
    }
    if (vs) g_gl.DeleteShader(vs);
    if (fs) g_gl.DeleteShader(fs);
    if (!prog) {
        g_init_failed = true;
        return false;
    }

    bool ok1 = init_vao(g_sph_vao, g_sph_vbo, g_sph_ibo,
                        g_sph_verts, sizeof(g_sph_verts), GL_STATIC_DRAW,
                        g_sph_idxs, sizeof(g_sph_idxs));
    bool ok2 = ok1 && init_vao(g_cap_vao, g_cap_vbo, g_cap_ibo,
                               nullptr, sizeof(g_cap_verts), GL_STREAM_DRAW,
                               g_cap_idxs, sizeof(g_cap_idxs));
    g_gl.BindVertexArray(saved_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, saved_vbo);

    if (!ok2) {
        if (g_sph_vao) g_gl.DeleteVertexArrays(1, &g_sph_vao);
        if (g_sph_vbo) g_gl.DeleteBuffers(1, &g_sph_vbo);
        if (g_sph_ibo) g_gl.DeleteBuffers(1, &g_sph_ibo);
        if (g_cap_vao) g_gl.DeleteVertexArrays(1, &g_cap_vao);
        if (g_cap_vbo) g_gl.DeleteBuffers(1, &g_cap_vbo);
        if (g_cap_ibo) g_gl.DeleteBuffers(1, &g_cap_ibo);
        g_gl.DeleteProgram(prog);
        g_sph_vao = g_cap_vao = 0;
        g_init_failed = true;
        return false;
    }

    g_prog       = prog;
    g_loc_vp     = g_gl.GetUniformLocation(prog, "uVP");
    g_loc_obj_c  = g_gl.GetUniformLocation(prog, "uObjCenter");
    g_loc_obj_s  = g_gl.GetUniformLocation(prog, "uObjScale");
    g_loc_col    = g_gl.GetUniformLocation(prog, "uColor");
    g_loc_cam    = g_gl.GetUniformLocation(prog, "uCamPos");
    g_loc_sc     = g_gl.GetUniformLocation(prog, "uSphereCenter");
    g_loc_sdir   = g_gl.GetUniformLocation(prog, "uSectorDir");
    g_loc_divs   = g_gl.GetUniformLocation(prog, "uGridDivs");
    g_loc_occ    = g_gl.GetUniformLocation(prog, "uOccluded");
    g_loc_inside = g_gl.GetUniformLocation(prog, "uCamInside");
    g_loc_smode  = g_gl.GetUniformLocation(prog, "uSectorMode");
    g_loc_beacon = g_gl.GetUniformLocation(prog, "uBeaconMode");
    g_loc_time   = g_gl.GetUniformLocation(prog, "uTime");
    RP_LOGI("GLES 3.0 3D sphere preview initialized (prog=%u sphVao=%u capVao=%u)", g_prog, g_sph_vao, g_cap_vao);
    return true;
}

// ============================================================================
// Sphere / 3D Forward-Corridor Capsule description & builder
// ============================================================================
struct SphereSpec {
    Vec3  center;
    float radius;
    float r, g, b;
    float alpha;
    bool  primary;
    bool  beacon;
    bool  capsule;
    Vec3  cap_dir;
    float lead_m;
    float cam_back_m;
    float speed_scale;
    bool  sector_behind;
    float sector_fwd_x, sector_fwd_y;
};

static inline bool finite3(const Vec3& v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z) &&
           fabsf(v.x) < 1e6f && fabsf(v.y) < 1e6f && fabsf(v.z) < 1e6f;
}

static inline void norm_xy(float x, float y, float& ox, float& oy, bool& ok) {
    float l = sqrtf(x * x + y * y);
    if (l > 0.05f && isfinite(l)) {
        ox = x / l; oy = y / l; ok = true;
    } else {
        ox = 0.0f; oy = 1.0f; ok = false;
    }
}

static bool point_inside_spec(const Vec3& pt, const SphereSpec& s) {
    float dx = pt.x - s.center.x;
    float dy = pt.y - s.center.y;
    float dz = pt.z - s.center.z;
    float d2 = dx * dx + dy * dy + dz * dz;
    if (!s.capsule || (s.lead_m <= 0.25f && s.cam_back_m <= 0.25f && s.speed_scale <= 1.01f)) {
        return d2 < s.radius * s.radius;
    }
    float along = dx * s.cap_dir.x + dy * s.cap_dir.y + dz * s.cap_dir.z;
    float perp2 = d2 - along * along;
    if (perp2 < 0.0f) perp2 = 0.0f;
    float along_eff = 0.0f;
    if (along > s.lead_m) {
        along_eff = (along - s.lead_m) / fmaxf(s.speed_scale, 1.0f);
    } else if (along < -s.cam_back_m) {
        along_eff = -(along + s.cam_back_m);
    }
    return (perp2 + along_eff * along_eff) < s.radius * s.radius;
}

static void build_capsule_verts(const SphereSpec& s) {
    static constexpr float TWO_PI  = 6.28318530718f;
    static constexpr float HALF_PI = 1.57079632679f;
    const float R = s.radius;
    const float a_front = R * fmaxf(s.speed_scale, 1.0f);
    const float lead = s.lead_m;
    const float back = s.cam_back_m;

    // Orthonormal 3D basis (F = cap_dir, U = right-ish horizontal, W = up-ish perp)
    Vec3 F = s.cap_dir;
    float fl = sqrtf(F.x * F.x + F.y * F.y + F.z * F.z);
    if (fl > 1e-4f) { F.x /= fl; F.y /= fl; F.z /= fl; }
    else { F = { 0.0f, 1.0f, 0.0f }; }
    Vec3 refUp = (fabsf(F.z) < 0.92f) ? Vec3{ 0.0f, 0.0f, 1.0f } : Vec3{ 1.0f, 0.0f, 0.0f };
    // U = normalize(cross(F, refUp))
    Vec3 U = { F.y * refUp.z - F.z * refUp.y,
               F.z * refUp.x - F.x * refUp.z,
               F.x * refUp.y - F.y * refUp.x };
    float ul = sqrtf(U.x * U.x + U.y * U.y + U.z * U.z);
    if (ul > 1e-5f) { U.x /= ul; U.y /= ul; U.z /= ul; } else { U = { 1.0f, 0.0f, 0.0f }; }
    // W = cross(U, F)
    Vec3 W = { U.y * F.z - U.z * F.y,
               U.z * F.x - U.x * F.z,
               U.x * F.y - U.y * F.x };

    int v = 0;
    for (int r = 0; r <= CAP_BANDS; ++r) {
        float along = 0.0f, rho = R;
        float nf = 0.0f, nr = 1.0f; // normal components along F and radial
        if (r <= CAP_REAR_RINGS) {
            float t = (float)r / (float)CAP_REAR_RINGS; // 0 (rear pole) .. 1 (rear seam)
            float phi = -HALF_PI + t * HALF_PI;         // -pi/2 .. 0
            along = -back + R * sinf(phi);
            rho   = R * cosf(phi);
            nf    = sinf(phi);
            nr    = cosf(phi);
        } else if (r <= CAP_REAR_RINGS + CAP_BARREL_RINGS) {
            float t = (float)(r - CAP_REAR_RINGS) / (float)CAP_BARREL_RINGS;
            along = -back + (lead + back) * t;
            rho   = R;
            nf    = 0.0f;
            nr    = 1.0f;
        } else {
            float t = (float)(r - CAP_REAR_RINGS - CAP_BARREL_RINGS) / (float)CAP_FRONT_RINGS;
            float phi = t * HALF_PI;                    // 0 .. +pi/2 (front tip)
            along = lead + a_front * sinf(phi);
            rho   = R * cosf(phi);
            // Ellipsoid normal: (sin(phi)/a_front, cos(phi)/R) ~ (sin(phi)*R, cos(phi)*a_front)
            nf    = sinf(phi) * fmaxf(R, 0.5f);
            nr    = cosf(phi) * fmaxf(a_front, 0.5f);
            float nl = sqrtf(nf * nf + nr * nr);
            if (nl > 1e-5f) { nf /= nl; nr /= nl; }
        }

        // Axial coordinate mapped monotonically to [-1..+1] so lat bands wrap neatly along capsule!
        float v_ax = -1.0f + 2.0f * ((float)r / (float)CAP_BANDS);

        for (int ix = 0; ix <= CAP_LON; ++ix) {
            float u = (float)ix / (float)CAP_LON;
            float ang = u * TWO_PI;
            float ca = cosf(ang), sa = sinf(ang);
            float rx = U.x * ca + W.x * sa;
            float ry = U.y * ca + W.y * sa;
            float rz = U.z * ca + W.z * sa;

            float px = s.center.x + F.x * along + rx * rho;
            float py = s.center.y + F.y * along + ry * rho;
            float pz = s.center.z + F.z * along + rz * rho;

            float nx = F.x * nf + rx * nr;
            float ny = F.y * nf + ry * nr;
            float nz = F.z * nf + rz * nr;
            float nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl > 1e-5f) { nx /= nl; ny /= nl; nz /= nl; }

            // Use world-Z height relative to center as v so horizontal road-level equator stays bold!
            float v_eq = clampf((pz - s.center.z) / fmaxf(R, 1.0f), -1.0f, 1.0f);
            // Blend slight axial grid cue via u; keep v_eq for true horizontal equator at z == center.z
            (void)v_ax;
            g_cap_verts[v++] = { px, py, pz, nx, ny, nz, u, v_eq };
        }
    }
}

static void draw_sphere_spec(const SphereSpec& s, const Vec3& cam_pos, float master_alpha, float time_sec) {
    if (s.radius < 0.25f) return;

    const bool use_cap = s.capsule &&
        (s.lead_m > 0.25f || s.cam_back_m > 0.25f || s.speed_scale > 1.01f);
    const bool inside = !s.beacon && point_inside_spec(cam_pos, s);

    g_gl.Uniform3f(g_loc_cam, cam_pos.x, cam_pos.y, cam_pos.z);
    g_gl.Uniform3f(g_loc_sc, s.center.x, s.center.y, s.center.z);
    g_gl.Uniform2f(g_loc_sdir, s.sector_fwd_x, s.sector_fwd_y);
    g_gl.Uniform2f(g_loc_divs, s.primary ? 24.0f : 16.0f, s.primary ? 12.0f : 8.0f);
    g_gl.Uniform1f(g_loc_inside, inside ? 1.0f : 0.0f);
    g_gl.Uniform1f(g_loc_smode, s.sector_behind ? 1.0f : 0.0f);
    g_gl.Uniform1f(g_loc_beacon, s.beacon ? 1.0f : 0.0f);
    g_gl.Uniform1f(g_loc_time, time_sec);

    GLsizei idx_count = SPH_IDXS;
    if (use_cap) {
        build_capsule_verts(s);
        g_gl.BindVertexArray(g_cap_vao);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, g_cap_vbo);
        g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(g_cap_verts), g_cap_verts, GL_STREAM_DRAW);
        g_gl.Uniform3f(g_loc_obj_c, 0.0f, 0.0f, 0.0f);
        g_gl.Uniform1f(g_loc_obj_s, 1.0f);
        idx_count = CAP_IDXS;
    } else {
        g_gl.BindVertexArray(g_sph_vao);
        g_gl.Uniform3f(g_loc_obj_c, s.center.x, s.center.y, s.center.z);
        g_gl.Uniform1f(g_loc_obj_s, s.radius);
        idx_count = SPH_IDXS;
    }

    const float base_a = s.alpha * master_alpha;

    // Pass 1: Unoccluded 3D sphere (in front of terrain, buildings & cars)
    g_gl.Uniform1f(g_loc_occ, 0.0f);
    g_gl.DepthFunc(GL_LEQUAL);
    g_gl.Uniform4f(g_loc_col, s.r, s.g, s.b, base_a);
    g_gl.DrawElements(GL_TRIANGLES, idx_count, GL_UNSIGNED_SHORT, nullptr);

    // Pass 2: Occluded X-ray wireframe (clearly visible underground & behind buildings/hills)
    g_gl.Uniform1f(g_loc_occ, 1.0f);
    g_gl.DepthFunc(GL_GREATER);
    g_gl.Uniform4f(g_loc_col, s.r, s.g, s.b, base_a * 0.85f);
    g_gl.DrawElements(GL_TRIANGLES, idx_count, GL_UNSIGNED_SHORT, nullptr);
}

// ============================================================================
// Parameter -> True 3D Sphere mapping (zero distortion, strictly monotonic!)
// ============================================================================
static int build_spheres_for_param(int param_idx, const FrameContext& fc, SphereSpec out[3]) {
    int count = 0;
    const EngineConfig& ec = fc.ec;
    const bool lock_player = (ec.range_ring_player_center != 0) && fc.has_player_pos;

    const Vec3 pref = fc.has_player_pos ? fc.player_pos : fc.cam_pos;
    const Vec3 dref = lock_player ? pref : (fc.freecam_on ? fc.freecam_pos : pref);
    const Vec3 cref = lock_player ? pref : fc.cam_pos;

    float cam_fx = 0.0f, cam_fy = 1.0f;
    bool  cam_dir_ok = false;
    if (fc.has_cam_fwd) {
        norm_xy(fc.cam_fwd.x, fc.cam_fwd.y, cam_fx, cam_fy, cam_dir_ok);
    } else if (fc.fade_has_dir) {
        norm_xy(fc.fade_dir.x, fc.fade_dir.y, cam_fx, cam_fy, cam_dir_ok);
    }

    auto make_sphere = [&](const Vec3& center, float radius, float r, float g, float b, float a, bool prim) {
        SphereSpec s{};
        s.center      = center;
        s.radius      = radius;
        s.r           = r;
        s.g           = g;
        s.b           = b;
        s.alpha       = a;
        s.primary     = prim;
        s.speed_scale = 1.0f;
        return s;
    };

    auto apply_capsule = [&](SphereSpec& s) {
        // Apply exact 3D forward-corridor stretch when driving fast (player-referenced)
        if ((lock_player || !fc.freecam_on) && fc.fade_has_dir &&
            (fc.fade_lead_m > 0.25f || fc.fade_cam_back_m > 0.25f || fc.fade_speed_scale > 1.01f)) {
            s.capsule     = true;
            s.cap_dir     = fc.fade_dir;
            s.lead_m      = fc.fade_lead_m;
            s.cam_back_m  = fc.fade_cam_back_m;
            s.speed_scale = fc.fade_speed_scale;
        }
    };

    switch (param_idx) {
        case 3: { // far_horizon_m (Cyan #00E5FF) + companion rail_max_vis_m
            float r = fmaxf((float)ec.far_horizon_m, 2.5f);
            out[count++] = make_sphere(dref, r, 0.00f, 0.90f, 1.00f, 1.00f, true);
            if (ec.rail_max_vis_m > 0 && ec.rail_max_vis_m != ec.far_horizon_m) {
                out[count++] = make_sphere(dref, (float)ec.rail_max_vis_m, 0.22f, 0.74f, 0.97f, 0.65f, false);
            }
            break;
        }
        case 5: { // rail_max_vis_m (Sky Blue #38BDF8) + companion far_horizon_m
            float eff_r = (ec.rail_max_vis_m > 0) ? (float)ec.rail_max_vis_m : (float)ec.far_horizon_m;
            out[count++] = make_sphere(dref, fmaxf(eff_r, 2.5f), 0.22f, 0.74f, 0.97f, 1.00f, true);
            if (ec.rail_max_vis_m > 0 && ec.far_horizon_m > 0 && ec.rail_max_vis_m != ec.far_horizon_m) {
                out[count++] = make_sphere(dref, (float)ec.far_horizon_m, 0.00f, 0.90f, 1.00f, 0.60f, false);
            }
            break;
        }
        case 4: { // rail_min_vis_m (Rose Red #FF4D6D) + companion rail_fade_dist_m
            SphereSpec p = make_sphere(dref, (ec.rail_min_vis_m > 0) ? (float)ec.rail_min_vis_m : 2.5f,
                                       1.00f, 0.25f, 0.40f, 1.00f, true);
            if (ec.rail_min_vis_m > 0) apply_capsule(p);
            out[count++] = p;
            if (ec.rail_fade_enabled && ec.rail_fade_dist_m > ec.rail_min_vis_m) {
                SphereSpec comp = make_sphere(dref, (float)ec.rail_fade_dist_m, 1.00f, 0.72f, 0.01f, 0.68f, false);
                apply_capsule(comp);
                out[count++] = comp;
            }
            break;
        }
        case 57: { // rail_fade_dist_m (Amber Gold #FFB703) + companion rail_min_vis_m
            SphereSpec p = make_sphere(dref, (ec.rail_fade_dist_m > 0) ? (float)ec.rail_fade_dist_m : 2.5f,
                                       1.00f, 0.72f, 0.01f, 1.00f, true);
            if (ec.rail_fade_dist_m > 0) apply_capsule(p);
            out[count++] = p;
            if (ec.rail_min_vis_m > 0 && ec.rail_min_vis_m < ec.rail_fade_dist_m) {
                SphereSpec comp = make_sphere(dref, (float)ec.rail_min_vis_m, 1.00f, 0.25f, 0.40f, 0.70f, false);
                apply_capsule(comp);
                out[count++] = comp;
            }
            break;
        }
        case 46: { // vis_rail_far_m (Violet #A855F7) + 3x ultra-throttle sphere
            out[count++] = make_sphere(dref, (ec.vis_rail_far_m > 0) ? (float)ec.vis_rail_far_m : 2.5f,
                                       0.70f, 0.30f, 1.00f, 1.00f, true);
            if (ec.vis_rail_far_m > 0) {
                out[count++] = make_sphere(dref, (float)ec.vis_rail_far_m * 3.0f, 0.78f, 0.50f, 1.00f, 0.62f, false);
            }
            break;
        }
        case 12: { // phys_wake_dist_m (Emerald #22C55E) + companion phys_demote_dist_m
            out[count++] = make_sphere(dref, fmaxf((float)ec.phys_wake_dist_m, 2.5f), 0.10f, 0.88f, 0.40f, 1.00f, true);
            float dem = (float)(ec.phys_demote_dist_m > ec.phys_wake_dist_m + 15
                                ? ec.phys_demote_dist_m : ec.phys_wake_dist_m + 15);
            out[count++] = make_sphere(dref, dem, 1.00f, 0.55f, 0.18f, 0.68f, false);
            break;
        }
        case 13: { // phys_demote_dist_m (Orange #FB923C) + companion phys_wake_dist_m
            float dem = (float)(ec.phys_demote_dist_m > ec.phys_wake_dist_m + 15
                                ? ec.phys_demote_dist_m : ec.phys_wake_dist_m + 15);
            out[count++] = make_sphere(dref, dem, 1.00f, 0.55f, 0.18f, 1.00f, true);
            out[count++] = make_sphere(dref, fmaxf((float)ec.phys_wake_dist_m, 2.5f), 0.10f, 0.88f, 0.40f, 0.68f, false);
            break;
        }
        case 14: { // behind_demote_dist_m (Coral #F43F5E, rear hemisphere emphasized)
            SphereSpec p = make_sphere(dref, fmaxf((float)ec.behind_demote_dist_m, 2.5f), 1.00f, 0.22f, 0.35f, 1.00f, true);
            if (cam_dir_ok) {
                p.sector_behind = true;
                p.sector_fwd_x  = cam_fx;
                p.sector_fwd_y  = cam_fy;
            }
            out[count++] = p;
            out[count++] = make_sphere(dref, fmaxf((float)ec.phys_wake_dist_m, 2.5f), 0.10f, 0.88f, 0.40f, 0.52f, false);
            break;
        }
        case 18: { // lod1_dist_m (Lime #84CC16) + companion lod2_dist_m
            out[count++] = make_sphere(dref, fmaxf((float)ec.lod1_dist_m, 2.5f), 0.50f, 0.92f, 0.08f, 1.00f, true);
            if (ec.lod2_dist_m > ec.lod1_dist_m) {
                out[count++] = make_sphere(dref, (float)ec.lod2_dist_m, 1.00f, 0.82f, 0.05f, 0.68f, false);
            }
            break;
        }
        case 20: { // lod2_dist_m (Yellow #FACC15) + companion lod1_dist_m
            out[count++] = make_sphere(dref, fmaxf((float)ec.lod2_dist_m, 2.5f), 1.00f, 0.82f, 0.05f, 1.00f, true);
            if (ec.lod1_dist_m > 0 && ec.lod1_dist_m < ec.lod2_dist_m) {
                out[count++] = make_sphere(dref, (float)ec.lod1_dist_m, 0.50f, 0.92f, 0.08f, 0.68f, false);
            }
            break;
        }
        case 21: { // wheel_anim_dist_m (Teal #14B8A6)
            out[count++] = make_sphere(dref, (ec.wheel_anim_dist_m > 0) ? (float)ec.wheel_anim_dist_m : 2.5f,
                                       0.05f, 0.85f, 0.75f, 1.00f, true);
            break;
        }
        case 39: { // traffic_wake_dist_m (Warm Amber #F59E0B) + sleep hysteresis (+17m), player-centered
            float w = fmaxf((float)ec.traffic_wake_dist_m, 2.5f);
            out[count++] = make_sphere(pref, w, 1.00f, 0.65f, 0.02f, 1.00f, true);
            out[count++] = make_sphere(pref, w + 17.0f, 1.00f, 0.42f, 0.08f, 0.65f, false);
            break;
        }
        case 76: { // gpu_inst_min_dist_m (Magenta #E879F9)
            out[count++] = make_sphere(cref, (ec.gpu_inst_min_dist_m > 0) ? (float)ec.gpu_inst_min_dist_m : 2.5f,
                                       0.95f, 0.42f, 1.00f, 1.00f, true);
            break;
        }
        default:
            break;
    }

    // Add a compact glowing 3D center orb when viewing the sphere from outside / afar (e.g. FreeCam)
    if (count > 0 && count < 3) {
        const Vec3& oc = out[0].center;
        float dx = fc.cam_pos.x - oc.x;
        float dy = fc.cam_pos.y - oc.y;
        float dz = fc.cam_pos.z - oc.z;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist > 15.0f && out[0].radius > 6.0f) {
            SphereSpec orb = make_sphere(oc, clampf(dist * 0.015f, 1.6f, 10.0f),
                                         out[0].r, out[0].g, out[0].b, 0.92f, false);
            orb.beacon = true;
            out[count++] = orb;
        }
    }
    return count;
}

// ============================================================================
// Main render entry (called right after main-scene Renderer::FlushQueues)
// ============================================================================
static void render(const FrameContext& fc) {
    int param_idx = -1;
    float master_alpha = 0.0f;
    float time_sec = 0.0f;
    if (!sample_preview(param_idx, master_alpha, time_sec)) return;

    for (int i = 0; i < 16; ++i) {
        if (!isfinite(fc.vp[i])) return;
    }
    if (fc.vp[0] == 0.0f && fc.vp[1] == 0.0f && fc.vp[2] == 0.0f) return;
    if (!finite3(fc.cam_pos)) return;

    if (!ensure_gl_resources()) return;

    if (g_gl.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return;
    GLint vp_rect[4] = {};
    g_gl.GetIntegerv(GL_VIEWPORT, vp_rect);
    if (vp_rect[2] <= 0 || vp_rect[3] <= 0) return;

    SphereSpec spheres[3];
    int cnt = build_spheres_for_param(param_idx, fc, spheres);
    if (cnt <= 0) return;

    // Save ALL GL state we touch so Jet's GLContext shadow state remains 100% consistent
    GLint saved_prog     = g_gl.geti(GL_CURRENT_PROGRAM);
    GLint saved_vao      = g_gl.geti(GL_VERTEX_ARRAY_BINDING);
    GLint saved_vbo      = g_gl.geti(GL_ARRAY_BUFFER_BINDING);
    GLboolean saved_blend = g_gl.IsEnabled(GL_BLEND);
    GLint saved_srgb     = g_gl.geti(GL_BLEND_SRC_RGB);
    GLint saved_drgb     = g_gl.geti(GL_BLEND_DST_RGB);
    GLint saved_sa       = g_gl.geti(GL_BLEND_SRC_ALPHA);
    GLint saved_da       = g_gl.geti(GL_BLEND_DST_ALPHA);
    GLint saved_eq_rgb   = g_gl.geti(GL_BLEND_EQUATION_RGB);
    GLint saved_eq_a     = g_gl.geti(GL_BLEND_EQUATION_ALPHA);
    GLboolean saved_dtest = g_gl.IsEnabled(GL_DEPTH_TEST);
    GLboolean saved_dmask = GL_TRUE;
    g_gl.GetBooleanv(GL_DEPTH_WRITEMASK, &saved_dmask);
    GLint saved_dfunc    = g_gl.geti(GL_DEPTH_FUNC);
    GLboolean saved_cull = g_gl.IsEnabled(GL_CULL_FACE);
    GLboolean saved_cmask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    g_gl.GetBooleanv(GL_COLOR_WRITEMASK, saved_cmask);
    GLboolean saved_scissor  = g_gl.IsEnabled(GL_SCISSOR_TEST);
    GLboolean saved_stencil  = g_gl.IsEnabled(GL_STENCIL_TEST);
    GLboolean saved_poffset  = g_gl.IsEnabled(GL_POLYGON_OFFSET_FILL);
    GLboolean saved_atoc     = g_gl.IsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE);
    GLboolean saved_discard  = g_gl.IsEnabled(GL_RASTERIZER_DISCARD);

    // Protect MRT COLOR_ATTACHMENT1 (linearZ) if active on non-default FBO
    GLint fbo = g_gl.geti(GL_DRAW_FRAMEBUFFER_BINDING);
    GLenum saved_bufs[4] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE };
    int saved_buf_cnt = 0;
    bool changed_draw_bufs = false;
    if (fbo != 0 && g_max_draw_bufs > 1) {
        for (int i = 0; i < g_max_draw_bufs; ++i) {
            saved_bufs[i] = (GLenum)g_gl.geti(GL_DRAW_BUFFER0 + i);
            if (saved_bufs[i] != GL_NONE) saved_buf_cnt = i + 1;
        }
        if (saved_buf_cnt > 1 && saved_bufs[0] != GL_NONE) {
            GLenum single = saved_bufs[0];
            g_gl.DrawBuffers(1, &single);
            changed_draw_bufs = true;
        }
    }

    g_gl.Disable(GL_SCISSOR_TEST);
    g_gl.Disable(GL_STENCIL_TEST);
    g_gl.Disable(GL_POLYGON_OFFSET_FILL);
    g_gl.Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    g_gl.Disable(GL_RASTERIZER_DISCARD);
    g_gl.Disable(GL_CULL_FACE);
    g_gl.Enable(GL_DEPTH_TEST);
    g_gl.DepthMask(GL_FALSE);
    g_gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    g_gl.Enable(GL_BLEND);
    g_gl.BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    g_gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);

    g_gl.UseProgram(g_prog);
    g_gl.UniformMatrix4fv(g_loc_vp, 1, GL_FALSE, fc.vp);

    // Draw companion spheres & center orb first, primary sphere last
    for (int i = cnt - 1; i >= 0; --i) {
        draw_sphere_spec(spheres[i], fc.cam_pos, master_alpha, time_sec);
    }

    if (changed_draw_bufs) {
        g_gl.DrawBuffers(saved_buf_cnt, saved_bufs);
    }
    g_gl.BindVertexArray(saved_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, saved_vbo);
    g_gl.UseProgram(saved_prog);
    g_gl.BlendEquationSeparate(saved_eq_rgb, saved_eq_a);
    g_gl.BlendFuncSeparate(saved_srgb, saved_drgb, saved_sa, saved_da);
    g_gl.toggle(GL_BLEND, saved_blend != GL_FALSE);
    g_gl.DepthFunc(saved_dfunc);
    g_gl.DepthMask(saved_dmask);
    g_gl.toggle(GL_DEPTH_TEST, saved_dtest != GL_FALSE);
    g_gl.toggle(GL_CULL_FACE, saved_cull != GL_FALSE);
    g_gl.ColorMask(saved_cmask[0], saved_cmask[1], saved_cmask[2], saved_cmask[3]);
    g_gl.toggle(GL_SCISSOR_TEST, saved_scissor != GL_FALSE);
    g_gl.toggle(GL_STENCIL_TEST, saved_stencil != GL_FALSE);
    g_gl.toggle(GL_POLYGON_OFFSET_FILL, saved_poffset != GL_FALSE);
    g_gl.toggle(GL_SAMPLE_ALPHA_TO_COVERAGE, saved_atoc != GL_FALSE);
    g_gl.toggle(GL_RASTERIZER_DISCARD, saved_discard != GL_FALSE);
}

} // namespace a8range
