#pragma once
// Included inside namespace a8car right after a8pp_traffic_inst.h.
// Ultra-far 1-draw-call car proxy super-batch renderer:
// - All far non-physical cars (>= gpu_proxy_dist_m) across all 281+ models
//   collapse into ONE single glDrawElementsInstanced call with zero texture
//   fetches, a stylized 44-triangle racing-car silhouette scaled to each car's
//   true local AABB, and per-model diffuse+mask color matched via async PBOs.

static constexpr unsigned MaxProxyModels = 1024;
static constexpr unsigned ProxyPboCount  = 4;
static constexpr unsigned ProxyMaxVerts  = 128;
static constexpr unsigned ProxyMaxIdxs   = 192;

struct ProxyVertex {
    float px, py, pz;
    float nx, ny, nz;
    float zone; // 0=body paint, 1=glass, 2=underbody/wheels, 3=taillight, 4=headlight
};
static_assert(sizeof(ProxyVertex) == 28);

struct ProxyInstance {
    float   row[3][4]; // 48B: 3x4 affine world matrix (already includes car AABB center & scale)
    uint8_t color[4];  //  4B: UNORM8 body albedo * 0.5 (0..2 HDR range)
    uint8_t gi[4];     //  4B: UNORM8 GI RGB * 0.5, ambientIntensity * 0.5
    uint8_t add[4];    //  4B: UNORM8 paintAddColor RGB * 0.5, flags
    uint8_t pad[4];    //  4B: 64-byte alignment
};
static_assert(sizeof(ProxyInstance) == 64);

struct ProxyModelInfo {
    void*    def;
    float    center[3]; // (cx, cy, minZ) in car-root local space
    float    size[3];   // (width X, length Y, height Z)
    float    c0[3];     // E[(1 - mask.g) * diffuse]  (unpainted/livery)
    float    c1[3];     // E[mask.g * diffuse]        (painted base)
    GLuint   diffTex;
    GLuint   maskTex;
    uint8_t  aabbReady;
    uint8_t  texState;  // 0=none, 1=queued, 2=probing, 3=sampled
};

struct ProxyProbeJob {
    unsigned modelIdx;
    unsigned submittedFrame;
    GLuint   pbo;
    bool     active;
};

static ProxyModelInfo proxyModels[MaxProxyModels];
static unsigned       proxyModelCount;
static unsigned       proxyModelsProbed;
static ProxyInstance  proxyPacked[MaxCars];
static unsigned       proxyBackup[MaxCars];
static int            proxyDist;

static GLuint proxyVao, proxyMeshVbo, proxyMeshIbo, proxyInstVbo;
static unsigned proxyIndexCount;
static GLuint proxyBikeVao, proxyBikeMeshVbo, proxyBikeMeshIbo;
static unsigned proxyBikeIndexCount;
static unsigned proxyCarBackup[MaxCars], proxyBikeBackup[MaxCars];
static GLuint proxyProg[4]; // bit0=GLOBAL_CC, bit1=LINEAR_DEPTH
static GLint  proxyLoc[4][6]; // vp, camera, lamp, plane, gammaCC, lumaCC

// Async 2x1 FBO+PBO diffuse/mask color prober (zero glFinish stalls)
static GLuint proxyProbeFbo, proxyProbeTex, proxyProbeProg, proxyProbeVao;
static GLint  proxyProbeLocDiff = -1, proxyProbeLocMask = -1;
static ProxyProbeJob proxyProbes[ProxyPboCount];
static bool   proxyGlTried, proxyGlReady, proxyProbeInitTried, proxyProbeReady;

static const char* proxyVS = R"GLSL(
precision highp float;
layout(location=0) in vec3 inPos;
layout(location=1) in vec3 inNorm;
layout(location=2) in float inZone;
layout(location=3) in vec4 w0;
layout(location=4) in vec4 w1;
layout(location=5) in vec4 w2;
layout(location=6) in vec4 iColor;
layout(location=7) in vec4 iGI;
layout(location=8) in vec4 iAdd;
uniform mat4 vp;
uniform vec3 camera, lamp;
out vec3 vNorm, vEye, vSun, vPosW;
flat out vec3 vAlbedo, vGI, vAdd;
flat out float vAmbient, vGiWeight, vRefl, vZone;
void main() {
    mat4 w = transpose(mat4(w0, w1, w2, vec4(0., 0., 0., 1.)));
    vPosW = (w * vec4(inPos, 1.)).xyz;
    gl_Position = vp * vec4(vPosW, 1.);
    vec3 c0 = vec3(w0.x, w1.x, w2.x);
    vec3 c1 = vec3(w0.y, w1.y, w2.y);
    vec3 c2 = vec3(w0.z, w1.z, w2.z);
    vec3 nW = c0 * (inNorm.x / max(dot(c0, c0), 1e-4))
            + c1 * (inNorm.y / max(dot(c1, c1), 1e-4))
            + c2 * (inNorm.z / max(dot(c2, c2), 1e-4));
    vNorm = normalize(nW);
    vEye = normalize(vPosW - camera);
    vSun = normalize(vPosW - lamp);
    vAlbedo = iColor.rgb * 2.0;
    vRefl = iColor.a * 2.0;
    vGI = iGI.rgb * 2.0;
    vAmbient = iGI.a * 2.0;
    vAdd = iAdd.rgb * 2.0;
    vGiWeight = iAdd.a;
    vZone = inZone;
}
)GLSL";

static const char* proxyFS = R"GLSL(
precision highp float;
in vec3 vNorm, vEye, vSun, vPosW;
flat in vec3 vAlbedo, vGI, vAdd;
flat in float vAmbient, vGiWeight, vRefl, vZone;
layout(location=0) out vec4 frag;
#ifdef LINEAR_DEPTH
uniform vec4 plane;
layout(location=1) out vec4 linearZ;
#endif
#ifdef GLOBAL_CC
uniform vec3 gammaCC, lumaCC;
#endif
void main() {
    vec3 n = normalize(vNorm);
    vec3 eye = normalize(vEye);
    vec3 sun = normalize(vSun);
    float f = clamp(-dot(n, eye), 0.0, 1.0);
    float d = 1.0 - dot(n, sun);
    float giMix = clamp(vGiWeight * mix(0.35, 1.0, 1.0 - f * f), 0.0, 1.0);
    vec3 light = (d + vAmbient * (1.0 - 0.5 * d)) * mix(vec3(0.5), vGI, giMix);
    vec3 reflDir = reflect(eye, n);
    float skyT = clamp(reflDir.z * 0.5 + 0.5, 0.0, 1.0);
    vec3 sky = mix(vec3(0.46, 0.42, 0.38), vec3(0.76, 0.84, 0.96), skyT);
    float fres = mix(0.18, 0.72, pow(1.0 - f, 2.5));
    vec3 rgb;
    if (vZone < 0.5) {
        vec3 base = vAlbedo + (f * f) * vAdd * 0.55;
        float spec = pow(clamp(dot(reflect(sun, n), -eye), 0.0, 1.0), 14.0) * 0.42;
        rgb = base * light + sky * (fres * clamp(vRefl, 0.25, 1.35) * 0.48) + vec3(spec);
    } else if (vZone < 1.5) {
        rgb = vec3(0.14, 0.17, 0.22) * light + sky * (0.36 + 0.42 * pow(1.0 - f, 2.0));
    } else if (vZone < 2.5) {
        rgb = vec3(0.07, 0.075, 0.085) * light;
    } else if (vZone < 3.5) {
        rgb = vec3(0.98, 0.14, 0.08);
    } else {
        rgb = vec3(1.0, 0.96, 0.88);
    }
#ifdef GLOBAL_CC
    rgb = rgb * lumaCC + (1.0 - rgb) * gammaCC;
#endif
    frag = vec4(rgb, 1.0);
#ifdef LINEAR_DEPTH
    linearZ = vec4(dot(vec4(vPosW, 1.0), plane));
#endif
}
)GLSL";

static const char* proxyProbeVS = R"GLSL(
precision highp float;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    gl_Position = vec4(p, 0.0, 1.0);
}
)GLSL";

static const char* proxyProbeFS = R"GLSL(
precision highp float;
uniform sampler2D uDiff;
uniform sampler2D uMask;
layout(location=0) out vec4 outColor;
void main() {
    // Isolate actual car body panels from dark tires, grilles, vents & UV gutters.
    // Painted body panels carry mask.g > 0.25; baked liveries carry brighter RGB where mask.g <= 0.25.
    vec3 paintSum = vec3(0.0);
    float paintW  = 0.0;
    vec3 bodySum  = vec3(0.0);
    float bodyW   = 0.0;
    for (int iy = 0; iy < 8; ++iy) {
        for (int ix = 0; ix < 8; ++ix) {
            vec2 uv = (vec2(float(ix), float(iy)) + 0.5) * 0.125;
            vec3 df = textureLod(uDiff, uv, 2.0).rgb;
            float mg = textureLod(uMask, uv, 2.0).g;
            float peak = max(df.r, max(df.g, df.b));
            if (mg > 0.25) {
                float w = mg * (0.25 + 0.75 * peak);
                paintSum += df * w;
                paintW   += w;
            } else if (peak > 0.18) {
                float w = peak * peak;
                bodySum += df * w;
                bodyW   += w;
            }
        }
    }
    vec3 paintAvg = (paintW > 0.01) ? (paintSum / paintW) : vec3(0.82);
    vec3 bodyAvg  = (bodyW  > 0.01) ? (bodySum  / bodyW)  : vec3(0.45);
    float paintFrac = (paintW + bodyW > 0.01)
        ? clamp(paintW / (paintW + bodyW * 0.65), 0.0, 1.0)
        : 0.85;
    vec3 c0 = (1.0 - paintFrac) * bodyAvg;
    vec3 c1 = paintFrac * paintAvg;
    vec3 avg = (gl_FragCoord.x < 1.0) ? c0 : c1;
    outColor = vec4(clamp(avg, 0.0, 1.0), 1.0);
}
)GLSL";

static inline uint8_t proxy_u8_hdr2(float v) {
    if (!isfinite(v) || v <= 0.0f) return 0u;
    float s = v * 0.5f;
    if (s >= 1.0f) return 255u;
    return (uint8_t)(s * 255.0f + 0.5f);
}

static inline void proxy_pack_mat(ProxyInstance& out, const Mat& m) {
    for (unsigned r = 0; r < 3; ++r)
        for (unsigned c = 0; c < 4; ++c)
            out.row[r][c] = m.x[4 * c + r];
}

// Lock-free read-only lookup (safe from MT worker threads)
static inline const ProxyModelInfo* proxy_model_get(const void* def) {
    if (!def) return nullptr;
    unsigned h = bucket((uintptr_t)def);
    for (unsigned i = 0; i < 64; ++i) {
        const auto& m = proxyModels[(h + i) & (MaxProxyModels - 1)];
        if (!m.def) return nullptr;
        if (m.def == def) return &m;
    }
    return nullptr;
}

// GT-only insert/find (called only before MT workers start or on GL thread after workers join)
static ProxyModelInfo* proxy_model_slot(void* def, bool add, bool isBike = false, unsigned* outIdx = nullptr) {
    if (!def) return nullptr;
    unsigned h = bucket((uintptr_t)def);
    for (unsigned i = 0; i < 64; ++i) {
        unsigned idx = (h + i) & (MaxProxyModels - 1);
        auto& m = proxyModels[idx];
        if (!m.def) {
            if (!add || proxyModelCount + 1 >= MaxProxyModels) return nullptr;
            m = {};
            m.def = def;
            m.center[0] = 0.0f; m.center[1] = 0.0f; m.center[2] = 0.0f;
            if (isBike) {
                m.size[0] = 0.76f; m.size[1] = 2.15f; m.size[2] = 1.15f;
            } else {
                m.size[0] = 1.98f; m.size[1] = 4.55f; m.size[2] = 1.24f;
            }
            m.c0[0] = 0.06f; m.c0[1] = 0.06f; m.c0[2] = 0.07f;
            m.c1[0] = 0.84f; m.c1[1] = 0.84f; m.c1[2] = 0.86f;
            ++proxyModelCount;
            if (outIdx) *outIdx = idx;
            return &m;
        }
        if (m.def == def) {
            if (outIdx) *outIdx = idx;
            return &m;
        }
    }
    return nullptr;
}

static void proxy_register_textures(void* def, GLuint diffTex, GLuint maskTex) {
    if (!def || !diffTex || !maskTex) return;
    auto* info = proxy_model_slot(def, true);
    if (!info || info->texState >= 1) return;
    info->diffTex = diffTex;
    info->maskTex = maskTex;
    info->texState = 1;
}

static void proxy_purge(bool canDelete) {
    if (canDelete) {
        if (proxyVao)      gl.DeleteVertexArrays(1, &proxyVao);
        if (proxyMeshVbo)  gl.DeleteBuffers(1, &proxyMeshVbo);
        if (proxyMeshIbo)  gl.DeleteBuffers(1, &proxyMeshIbo);
        if (proxyBikeVao)     gl.DeleteVertexArrays(1, &proxyBikeVao);
        if (proxyBikeMeshVbo) gl.DeleteBuffers(1, &proxyBikeMeshVbo);
        if (proxyBikeMeshIbo) gl.DeleteBuffers(1, &proxyBikeMeshIbo);
        if (proxyInstVbo)  gl.DeleteBuffers(1, &proxyInstVbo);
        for (int i = 0; i < 4; ++i) if (proxyProg[i]) gl.DeleteProgram(proxyProg[i]);
        if (gl.probeReady) {
            if (proxyProbeFbo)  gl.DeleteFramebuffers(1, &proxyProbeFbo);
            if (proxyProbeTex)  gl.DeleteTextures(1, &proxyProbeTex);
            if (proxyProbeVao)  gl.DeleteVertexArrays(1, &proxyProbeVao);
            if (proxyProbeProg) gl.DeleteProgram(proxyProbeProg);
            for (unsigned i = 0; i < ProxyPboCount; ++i)
                if (proxyProbes[i].pbo) gl.DeleteBuffers(1, &proxyProbes[i].pbo);
        }
    }
    proxyVao = proxyMeshVbo = proxyMeshIbo = proxyInstVbo = 0;
    proxyBikeVao = proxyBikeMeshVbo = proxyBikeMeshIbo = 0;
    proxyIndexCount = proxyBikeIndexCount = 0;
    memset(proxyProg, 0, sizeof(proxyProg));
    memset(proxyLoc, -1, sizeof(proxyLoc));
    proxyProbeFbo = proxyProbeTex = proxyProbeProg = proxyProbeVao = 0;
    proxyProbeLocDiff = proxyProbeLocMask = -1;
    memset(proxyProbes, 0, sizeof(proxyProbes));
    proxyGlTried = proxyGlReady = proxyProbeInitTried = proxyProbeReady = false;
    memset(proxyModels, 0, sizeof(proxyModels));
    proxyModelCount = proxyModelsProbed = 0;
}

static void proxy_build_mesh(ProxyVertex* verts, unsigned& nv, uint16_t* idxs, unsigned& ni) {
    nv = ni = 0;
    struct V3 { float x, y, z; };
    auto sub = [](V3 a, V3 b) -> V3 { return {a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto cross = [](V3 a, V3 b) -> V3 {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    auto dot = [](V3 a, V3 b) -> float { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const V3 refCenter{0.0f, 0.0f, 0.42f};

    auto add_quad = [&](V3 a, V3 b, V3 c, V3 d, float zone) {
        if (nv + 4 > ProxyMaxVerts || ni + 6 > ProxyMaxIdxs) return;
        V3 n = cross(sub(b, a), sub(c, a));
        float len = sqrtf(dot(n, n));
        if (len < 1e-6f) return;
        n = {n.x / len, n.y / len, n.z / len};
        V3 mid{(a.x + b.x + c.x + d.x) * 0.25f,
               (a.y + b.y + c.y + d.y) * 0.25f,
               (a.z + b.z + c.z + d.z) * 0.25f};
        if (dot(n, sub(mid, refCenter)) < 0.0f) {
            V3 tmp = b; b = d; d = tmp;
            n = {-n.x, -n.y, -n.z};
        }
        uint16_t baseV = (uint16_t)nv;
        verts[nv++] = {a.x, a.y, a.z, n.x, n.y, n.z, zone};
        verts[nv++] = {b.x, b.y, b.z, n.x, n.y, n.z, zone};
        verts[nv++] = {c.x, c.y, c.z, n.x, n.y, n.z, zone};
        verts[nv++] = {d.x, d.y, d.z, n.x, n.y, n.z, zone};
        idxs[ni++] = baseV; idxs[ni++] = (uint16_t)(baseV + 1); idxs[ni++] = (uint16_t)(baseV + 2);
        idxs[ni++] = baseV; idxs[ni++] = (uint16_t)(baseV + 2); idxs[ni++] = (uint16_t)(baseV + 3);
    };

    // Coordinate frame verified from LookDirQuat (0x438044):
    // X = left/right [-0.5..+0.5], -Y = front nose (-0.5), +Y = rear tail (+0.5), +Z = up [0..1]

    // 1) Dark underbody / wheel skirt (zone 2)
    V3 ubFL{-0.45f, -0.46f, 0.00f}, ubFR{ 0.45f, -0.46f, 0.00f};
    V3 ubRL{-0.46f,  0.46f, 0.00f}, ubRR{ 0.46f,  0.46f, 0.00f};
    V3 utFL{-0.46f, -0.48f, 0.17f}, utFR{ 0.46f, -0.48f, 0.17f};
    V3 utRL{-0.48f,  0.48f, 0.18f}, utRR{ 0.48f,  0.48f, 0.18f};
    add_quad(ubFL, ubFR, utFR, utFL, 2.0f); // front chin
    add_quad(ubRR, ubRL, utRL, utRR, 2.0f); // rear diffuser
    add_quad(ubRL, ubFL, utFL, utRL, 2.0f); // left skirt
    add_quad(ubFR, ubRR, utRR, utFR, 2.0f); // right skirt
    add_quad(ubFL, ubRL, ubRR, ubFR, 2.0f); // bottom

    // 2) Main sculpted painted body hull (zone 0)
    // Stations: 0=front nose (-0.50), 1=hood/windshield (-0.20), 2=rear deck (+0.36), 3=tail (+0.50)
    V3 bL[4] = {{-0.45f, -0.50f, 0.16f}, {-0.50f, -0.20f, 0.16f}, {-0.50f,  0.36f, 0.16f}, {-0.47f,  0.50f, 0.18f}};
    V3 bR[4] = {{ 0.45f, -0.50f, 0.16f}, { 0.50f, -0.20f, 0.16f}, { 0.50f,  0.36f, 0.16f}, { 0.47f,  0.50f, 0.18f}};
    V3 tL[4] = {{-0.43f, -0.50f, 0.35f}, {-0.48f, -0.20f, 0.56f}, {-0.48f,  0.36f, 0.62f}, {-0.46f,  0.50f, 0.57f}};
    V3 tR[4] = {{ 0.43f, -0.50f, 0.35f}, { 0.48f, -0.20f, 0.56f}, { 0.48f,  0.36f, 0.62f}, { 0.46f,  0.50f, 0.57f}};

    add_quad(bL[0], bR[0], tR[0], tL[0], 0.0f); // front nose fascia
    add_quad(tL[0], tR[0], tR[1], tL[1], 0.0f); // sloped hood
    add_quad(tL[2], tR[2], tR[3], tL[3], 0.0f); // rear deck
    add_quad(bR[3], bL[3], tL[3], tR[3], 0.0f); // rear tail fascia
    for (int s = 0; s < 3; ++s) {
        add_quad(bL[s + 1], bL[s], tL[s], tL[s + 1], 0.0f); // left body side
        add_quad(bR[s], bR[s + 1], tR[s + 1], tR[s], 0.0f); // right body side
    }

    // 3) Tapered coupe greenhouse / cabin (glass = zone 1, roof = zone 0)
    // Proportions tuned so overhead views show vivid hood/roof/rear-deck body paint.
    V3 cBL0{-0.44f, -0.15f, 0.58f}, cBR0{ 0.44f, -0.15f, 0.58f};
    V3 cBL1{-0.43f,  0.32f, 0.63f}, cBR1{ 0.43f,  0.32f, 0.63f};
    V3 rL0 {-0.38f, -0.02f, 0.98f}, rR0 { 0.38f, -0.02f, 0.98f};
    V3 rL1 {-0.37f,  0.22f, 1.00f}, rR1 { 0.37f,  0.22f, 1.00f};

    add_quad(cBL0, cBR0, rR0,  rL0,  1.0f); // front windshield
    add_quad(rL0,  rR0,  rR1,  rL1,  0.0f); // painted roof
    add_quad(cBR1, cBL1, rL1,  rR1,  1.0f); // rear window
    add_quad(cBL1, cBL0, rL0,  rL1,  1.0f); // left side glass
    add_quad(cBR0, cBR1, rR1,  rR0,  1.0f); // right side glass

    // 4) Taillight & headlight accent strips (slightly proud of fascia, zero Z-fighting)
    add_quad({ 0.40f,  0.506f, 0.42f}, {-0.40f,  0.506f, 0.42f},
             {-0.40f,  0.506f, 0.52f}, { 0.40f,  0.506f, 0.52f}, 3.0f); // rear taillight bar
    add_quad({-0.38f, -0.506f, 0.24f}, { 0.38f, -0.506f, 0.24f},
             { 0.38f, -0.506f, 0.32f}, {-0.38f, -0.506f, 0.32f}, 4.0f); // front headlight bar
}

// Compact sleek sportbike silhouette in unit AABB [-0.5..0.5] x [-0.5..0.5] x [0..1]
// (-Y = front wheel/fairing nose, +Y = rear wheel/tail cowl, +Z = windscreen/top)
static void proxy_build_bike_mesh(ProxyVertex* verts, unsigned& nv, uint16_t* idxs, unsigned& ni) {
    nv = ni = 0;
    struct V3 { float x, y, z; };
    auto sub = [](V3 a, V3 b) -> V3 { return {a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto cross = [](V3 a, V3 b) -> V3 {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    auto dot = [](V3 a, V3 b) -> float { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const V3 refCenter{0.0f, 0.0f, 0.44f};

    auto add_quad = [&](V3 a, V3 b, V3 c, V3 d, float zone) {
        if (nv + 4 > ProxyMaxVerts || ni + 6 > ProxyMaxIdxs) return;
        V3 n = cross(sub(b, a), sub(c, a));
        float len = sqrtf(dot(n, n));
        if (len < 1e-6f) return;
        n = {n.x / len, n.y / len, n.z / len};
        V3 mid{(a.x + b.x + c.x + d.x) * 0.25f,
               (a.y + b.y + c.y + d.y) * 0.25f,
               (a.z + b.z + c.z + d.z) * 0.25f};
        if (dot(n, sub(mid, refCenter)) < 0.0f) {
            V3 tmp = b; b = d; d = tmp;
            n = {-n.x, -n.y, -n.z};
        }
        uint16_t baseV = (uint16_t)nv;
        verts[nv++] = {a.x, a.y, a.z, n.x, n.y, n.z, zone};
        verts[nv++] = {b.x, b.y, b.z, n.x, n.y, n.z, zone};
        verts[nv++] = {c.x, c.y, c.z, n.x, n.y, n.z, zone};
        verts[nv++] = {d.x, d.y, d.z, n.x, n.y, n.z, zone};
        idxs[ni++] = baseV; idxs[ni++] = (uint16_t)(baseV + 1); idxs[ni++] = (uint16_t)(baseV + 2);
        idxs[ni++] = baseV; idxs[ni++] = (uint16_t)(baseV + 2); idxs[ni++] = (uint16_t)(baseV + 3);
    };

    // 1) Lower dark wheels & engine chassis block (zone 2)
    V3 wBL{-0.26f, -0.48f, 0.00f}, wBR{ 0.26f, -0.48f, 0.00f};
    V3 wRL{-0.28f,  0.48f, 0.00f}, wRR{ 0.28f,  0.48f, 0.00f};
    V3 wTL{-0.30f, -0.46f, 0.34f}, wTR{ 0.30f, -0.46f, 0.34f};
    V3 wUL{-0.30f,  0.46f, 0.36f}, wUR{ 0.30f,  0.46f, 0.36f};
    add_quad(wBL, wBR, wTR, wTL, 2.0f);
    add_quad(wRR, wRL, wUL, wUR, 2.0f);
    add_quad(wRL, wBL, wTL, wUL, 2.0f);
    add_quad(wBR, wRR, wUR, wTR, 2.0f);

    // 2) Painted fairing, fuel tank & sporty raised tail cowl (zone 0)
    // Stations: 0=nose (-0.48), 1=tank peak (-0.12), 2=seat dip (+0.16), 3=tail tip (+0.48)
    V3 bL[4] = {{-0.32f, -0.48f, 0.32f}, {-0.46f, -0.12f, 0.32f}, {-0.34f,  0.16f, 0.36f}, {-0.24f,  0.48f, 0.56f}};
    V3 bR[4] = {{ 0.32f, -0.48f, 0.32f}, { 0.46f, -0.12f, 0.32f}, { 0.34f,  0.16f, 0.36f}, { 0.24f,  0.48f, 0.56f}};
    V3 tL[4] = {{-0.28f, -0.46f, 0.66f}, {-0.38f, -0.10f, 0.84f}, {-0.28f,  0.16f, 0.68f}, {-0.22f,  0.48f, 0.78f}};
    V3 tR[4] = {{ 0.28f, -0.46f, 0.66f}, { 0.38f, -0.10f, 0.84f}, { 0.28f,  0.16f, 0.68f}, { 0.22f,  0.48f, 0.78f}};

    add_quad(bL[0], bR[0], tR[0], tL[0], 0.0f); // front nose fairing
    add_quad(tL[0], tR[0], tR[1], tL[1], 0.0f); // upper fairing / tank top
    add_quad(tL[1], tR[1], tR[2], tL[2], 2.0f); // dark saddle / seat
    add_quad(tL[2], tR[2], tR[3], tL[3], 0.0f); // raised tail cowl
    add_quad(bR[3], bL[3], tL[3], tR[3], 0.0f); // rear tail end
    for (int s = 0; s < 3; ++s) {
        add_quad(bL[s + 1], bL[s], tL[s], tL[s + 1], 0.0f);
        add_quad(bR[s], bR[s + 1], tR[s + 1], tR[s], 0.0f);
    }

    // 3) Tinted bubble windscreen (zone 1)
    add_quad({-0.28f, -0.44f, 0.66f}, { 0.28f, -0.44f, 0.66f},
             { 0.22f, -0.18f, 1.00f}, {-0.22f, -0.18f, 1.00f}, 1.0f);

    // 4) Rear taillight & front headlight accents
    add_quad({ 0.18f,  0.486f, 0.62f}, {-0.18f,  0.486f, 0.62f},
             {-0.18f,  0.486f, 0.74f}, { 0.18f,  0.486f, 0.74f}, 3.0f);
    add_quad({-0.22f, -0.486f, 0.46f}, { 0.22f, -0.486f, 0.46f},
             { 0.22f, -0.486f, 0.58f}, {-0.22f, -0.486f, 0.58f}, 4.0f);
}

static void proxy_setup_vao(GLuint vao, GLuint meshVbo, GLuint meshIbo,
                            const ProxyVertex* verts, unsigned nv,
                            const uint16_t* idxs, unsigned ni) {
    gl.BindVertexArray(vao);
    gl.BindBuffer(GL_ARRAY_BUFFER, meshVbo);
    gl.BufferData(GL_ARRAY_BUFFER, nv * sizeof(ProxyVertex), verts, GL_STATIC_DRAW);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, meshIbo);
    gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, ni * sizeof(uint16_t), idxs, GL_STATIC_DRAW);

    gl.VertexAttribFormat(0, 3, GL_FLOAT, GL_FALSE, 0);
    gl.VertexAttribBinding(0, 0);
    gl.EnableVertexAttribArray(0);
    gl.VertexAttribFormat(1, 3, GL_FLOAT, GL_FALSE, 12);
    gl.VertexAttribBinding(1, 0);
    gl.EnableVertexAttribArray(1);
    gl.VertexAttribFormat(2, 1, GL_FLOAT, GL_FALSE, 24);
    gl.VertexAttribBinding(2, 0);
    gl.EnableVertexAttribArray(2);
    gl.BindVertexBuffer(0, meshVbo, 0, sizeof(ProxyVertex));

    gl.VertexAttribFormat(3, 4, GL_FLOAT, GL_FALSE, 0);
    gl.VertexAttribFormat(4, 4, GL_FLOAT, GL_FALSE, 16);
    gl.VertexAttribFormat(5, 4, GL_FLOAT, GL_FALSE, 32);
    gl.VertexAttribFormat(6, 4, GL_UNSIGNED_BYTE, GL_TRUE, 48);
    gl.VertexAttribFormat(7, 4, GL_UNSIGNED_BYTE, GL_TRUE, 52);
    gl.VertexAttribFormat(8, 4, GL_UNSIGNED_BYTE, GL_TRUE, 56);
    for (unsigned a = 3; a <= 8; ++a) {
        gl.VertexAttribBinding(a, 1);
        gl.EnableVertexAttribArray(a);
    }
    gl.VertexBindingDivisor(1, 1);
}

static bool proxy_ensure_gl() {
    if (proxyGlReady) {
        return proxyVao && proxyBikeVao && proxyInstVbo &&
               gl.IsVertexArray(proxyVao) && gl.IsVertexArray(proxyBikeVao) && gl.IsBuffer(proxyInstVbo);
    }
    if (proxyGlTried) return false;
    proxyGlTried = true;

    ProxyVertex verts[ProxyMaxVerts], bverts[ProxyMaxVerts];
    uint16_t    idxs[ProxyMaxIdxs],   bidxs[ProxyMaxIdxs];
    unsigned nv = 0, ni = 0, bnv = 0, bni = 0;
    proxy_build_mesh(verts, nv, idxs, ni);
    proxy_build_bike_mesh(bverts, bnv, bidxs, bni);
    if (!nv || !ni || !bnv || !bni) return false;
    proxyIndexCount = ni;
    proxyBikeIndexCount = bni;

    GLint oldVao = gl.get(GL_VERTEX_ARRAY_BINDING);
    GLint oldArr = gl.get(GL_ARRAY_BUFFER_BINDING);
    GLint oldIdx = gl.get(GL_ELEMENT_ARRAY_BUFFER_BINDING);

    gl.GenVertexArrays(1, &proxyVao);
    gl.GenBuffers(1, &proxyMeshVbo);
    gl.GenBuffers(1, &proxyMeshIbo);
    gl.GenVertexArrays(1, &proxyBikeVao);
    gl.GenBuffers(1, &proxyBikeMeshVbo);
    gl.GenBuffers(1, &proxyBikeMeshIbo);
    gl.GenBuffers(1, &proxyInstVbo);
    if (!proxyVao || !proxyMeshVbo || !proxyMeshIbo ||
        !proxyBikeVao || !proxyBikeMeshVbo || !proxyBikeMeshIbo || !proxyInstVbo) {
        gl.BindVertexArray(oldVao);
        gl.BindBuffer(GL_ARRAY_BUFFER, oldArr);
        gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, oldIdx);
        return false;
    }

    proxy_setup_vao(proxyVao, proxyMeshVbo, proxyMeshIbo, verts, nv, idxs, ni);
    proxy_setup_vao(proxyBikeVao, proxyBikeMeshVbo, proxyBikeMeshIbo, bverts, bnv, bidxs, bni);

    gl.BindVertexArray(oldVao);
    gl.BindBuffer(GL_ARRAY_BUFFER, oldArr);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, oldIdx);

    if (gl.GetError() != GL_NO_ERROR) {
        proxy_purge(true);
        proxyGlTried = true;
        return false;
    }
    proxyGlReady = true;
    IC_LOG("ProxyMesh ready: car(v=%u,t=%u) bike(v=%u,t=%u)", nv, ni / 3, bnv, bni / 3);
    return true;
}

static GLuint proxy_program(bool mrt, bool globalCC, int& outVariant) {
    outVariant = (mrt ? 2 : 0) | (globalCC ? 1 : 0);
    if (proxyProg[outVariant]) return proxyProg[outVariant];
    char flags[128] = {};
    if (mrt) strcat(flags, "#define LINEAR_DEPTH\n");
    if (globalCC) strcat(flags, "#define GLOBAL_CC\n");
    GLuint vs = compile(GL_VERTEX_SHADER, flags, proxyVS);
    GLuint fs = compile(GL_FRAGMENT_SHADER, flags, proxyFS);
    GLuint id = (vs && fs) ? gl.CreateProgram() : 0;
    if (id) {
        gl.AttachShader(id, vs);
        gl.AttachShader(id, fs);
        gl.LinkProgram(id);
    }
    if (vs) gl.DeleteShader(vs);
    if (fs) gl.DeleteShader(fs);
    if (!id) return 0;
    GLint ok = 0;
    gl.GetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char msg[256] = {};
        gl.GetProgramInfoLog(id, sizeof(msg), nullptr, msg);
        IC_LOG("proxy link=%s", msg);
        gl.DeleteProgram(id);
        return 0;
    }
    static const char* names[6] = {"vp", "camera", "lamp", "plane", "gammaCC", "lumaCC"};
    for (int i = 0; i < 6; ++i) proxyLoc[outVariant][i] = gl.GetUniformLocation(id, names[i]);
    proxyProg[outVariant] = id;
    IC_LOG("ProxyProg variant=%d (mrt=%d cc=%d) id=%u", outVariant, (int)mrt, (int)globalCC, id);
    return id;
}

static bool proxy_ensure_probe_gl() {
    if (proxyProbeReady) return true;
    if (proxyProbeInitTried || !gl.probeReady) return false;
    proxyProbeInitTried = true;

    GLuint vs = compile(GL_VERTEX_SHADER, "", proxyProbeVS);
    GLuint fs = compile(GL_FRAGMENT_SHADER, "", proxyProbeFS);
    GLuint id = (vs && fs) ? gl.CreateProgram() : 0;
    if (id) {
        gl.AttachShader(id, vs);
        gl.AttachShader(id, fs);
        gl.LinkProgram(id);
    }
    if (vs) gl.DeleteShader(vs);
    if (fs) gl.DeleteShader(fs);
    if (!id) return false;
    GLint ok = 0;
    gl.GetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) { gl.DeleteProgram(id); return false; }

    GLint oldFbo = gl.get(GL_DRAW_FRAMEBUFFER_BINDING);
    GLint oldTex = gl.get(GL_TEXTURE_BINDING_2D);
    GLint oldPbo = gl.get(GL_PIXEL_PACK_BUFFER_BINDING);
    GLint oldProg = gl.get(GL_CURRENT_PROGRAM);

    gl.GenTextures(1, &proxyProbeTex);
    gl.BindTexture(GL_TEXTURE_2D, proxyProbeTex);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    gl.GenFramebuffers(1, &proxyProbeFbo);
    gl.BindFramebuffer(GL_FRAMEBUFFER, proxyProbeFbo);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, proxyProbeTex, 0);
    GLenum status = gl.CheckFramebufferStatus(GL_FRAMEBUFFER);

    gl.GenVertexArrays(1, &proxyProbeVao);
    for (unsigned i = 0; i < ProxyPboCount; ++i) {
        gl.GenBuffers(1, &proxyProbes[i].pbo);
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, proxyProbes[i].pbo);
        gl.BufferData(GL_PIXEL_PACK_BUFFER, 8, nullptr, GL_STREAM_READ);
    }

    gl.UseProgram(id);
    proxyProbeLocDiff = gl.GetUniformLocation(id, "uDiff");
    proxyProbeLocMask = gl.GetUniformLocation(id, "uMask");
    if (proxyProbeLocDiff >= 0) gl.Uniform1i(proxyProbeLocDiff, 0);
    if (proxyProbeLocMask >= 0) gl.Uniform1i(proxyProbeLocMask, 1);
    proxyProbeProg = id;

    gl.UseProgram(oldProg);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, oldPbo);
    gl.BindTexture(GL_TEXTURE_2D, oldTex);
    gl.BindFramebuffer(GL_FRAMEBUFFER, oldFbo);

    if (status != GL_FRAMEBUFFER_COMPLETE || gl.GetError() != GL_NO_ERROR) {
        return false;
    }
    proxyProbeReady = true;
    return true;
}

// Run inside a8car::draw() while Restore holds base raster/program/tex0-1 state.
// Explicitly preserves FBO, viewport, depth/cull/colorMask, PBO and samplers 0/1.
static void proxy_step_probes() {
    if (!gl.probeReady || !proxyModelCount) return;

    // 1) Harvest completed PBOs (>= 3 frames old -> zero GPU stall)
    GLint oldPbo = -1;
    for (unsigned i = 0; i < ProxyPboCount; ++i) {
        auto& job = proxyProbes[i];
        if (!job.active || frame - job.submittedFrame < 3) continue;
        if (oldPbo < 0) oldPbo = gl.get(GL_PIXEL_PACK_BUFFER_BINDING);
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, job.pbo);
        auto* px = (const uint8_t*)gl.MapBufferRange(GL_PIXEL_PACK_BUFFER, 0, 8, GL_MAP_READ_BIT);
        if (px) {
            auto& m = proxyModels[job.modelIdx];
            m.c0[0] = px[0] * (1.0f / 255.0f);
            m.c0[1] = px[1] * (1.0f / 255.0f);
            m.c0[2] = px[2] * (1.0f / 255.0f);
            m.c1[0] = px[4] * (1.0f / 255.0f);
            m.c1[1] = px[5] * (1.0f / 255.0f);
            m.c1[2] = px[6] * (1.0f / 255.0f);
            m.texState = 3;
            ++proxyModelsProbed;
            gl.UnmapBuffer(GL_PIXEL_PACK_BUFFER);
        } else {
            proxyModels[job.modelIdx].texState = 3;
        }
        job.active = false;
    }
    if (oldPbo >= 0) gl.BindBuffer(GL_PIXEL_PACK_BUFFER, oldPbo);

    // 2) Dispatch up to 2 pending model texture probes per frame
    unsigned freeSlot = ProxyPboCount;
    for (unsigned i = 0; i < ProxyPboCount; ++i) {
        if (!proxyProbes[i].active) { freeSlot = i; break; }
    }
    if (freeSlot == ProxyPboCount) return;

    unsigned candIdx[2];
    unsigned candCnt = 0;
    for (unsigned i = 0; i < MaxProxyModels && candCnt < 2; ++i) {
        auto& m = proxyModels[i];
        if (!m.def || m.texState != 1) continue;
        if (!gl.IsTexture(m.diffTex) || !gl.IsTexture(m.maskTex)) {
            m.texState = 0;
            continue;
        }
        candIdx[candCnt++] = i;
    }
    if (!candCnt || !proxy_ensure_probe_gl()) return;

    GLint savedDrawFbo = gl.get(GL_DRAW_FRAMEBUFFER_BINDING);
    GLint savedReadFbo = gl.get(GL_READ_FRAMEBUFFER_BINDING);
    GLint savedVp[4] = {}; gl.GetIntegerv(GL_VIEWPORT, savedVp);
    GLint savedPbo = gl.get(GL_PIXEL_PACK_BUFFER_BINDING);
    GLint savedProg = gl.get(GL_CURRENT_PROGRAM);
    GLint savedVao = gl.get(GL_VERTEX_ARRAY_BINDING);
    GLint savedAct = gl.get(GL_ACTIVE_TEXTURE);
    gl.ActiveTexture(GL_TEXTURE0); GLint savedT0 = gl.get(GL_TEXTURE_BINDING_2D); GLint savedS0 = gl.get(GL_SAMPLER_BINDING);
    gl.ActiveTexture(GL_TEXTURE1); GLint savedT1 = gl.get(GL_TEXTURE_BINDING_2D); GLint savedS1 = gl.get(GL_SAMPLER_BINDING);
    GLboolean savedDepth = gl.IsEnabled(GL_DEPTH_TEST);
    GLboolean savedCull  = gl.IsEnabled(GL_CULL_FACE);
    GLboolean savedBlend = gl.IsEnabled(GL_BLEND);
    GLboolean savedSciss = gl.IsEnabled(GL_SCISSOR_TEST);
    GLboolean savedCmask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
    gl.GetBooleanv(GL_COLOR_WRITEMASK, savedCmask);

    gl.BindFramebuffer(GL_FRAMEBUFFER, proxyProbeFbo);
    GLenum att0 = GL_COLOR_ATTACHMENT0;
    gl.DrawBuffers(1, &att0);
    gl.Viewport(0, 0, 2, 1);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_CULL_FACE);
    gl.Disable(GL_BLEND);
    gl.Disable(GL_SCISSOR_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.UseProgram(proxyProbeProg);
    gl.BindVertexArray(proxyProbeVao);

    for (unsigned c = 0; c < candCnt; ++c) {
        unsigned slot = ProxyPboCount;
        for (unsigned j = 0; j < ProxyPboCount; ++j)
            if (!proxyProbes[j].active) { slot = j; break; }
        if (slot == ProxyPboCount) break;
        auto& m = proxyModels[candIdx[c]];
        gl.ActiveTexture(GL_TEXTURE0); gl.BindTexture(GL_TEXTURE_2D, m.diffTex); gl.BindSampler(0, 0);
        gl.ActiveTexture(GL_TEXTURE1); gl.BindTexture(GL_TEXTURE_2D, m.maskTex); gl.BindSampler(1, 0);
        gl.DrawArrays(GL_TRIANGLES, 0, 3);
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, proxyProbes[slot].pbo);
        gl.ReadPixels(0, 0, 2, 1, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        proxyProbes[slot].modelIdx = candIdx[c];
        proxyProbes[slot].submittedFrame = frame;
        proxyProbes[slot].active = true;
        m.texState = 2;
    }

    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, savedPbo);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, savedDrawFbo);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, savedReadFbo);
    gl.Viewport(savedVp[0], savedVp[1], savedVp[2], savedVp[3]);
    gl.ActiveTexture(GL_TEXTURE0); gl.BindTexture(GL_TEXTURE_2D, savedT0); gl.BindSampler(0, savedS0);
    gl.ActiveTexture(GL_TEXTURE1); gl.BindTexture(GL_TEXTURE_2D, savedT1); gl.BindSampler(1, savedS1);
    gl.ActiveTexture(savedAct);
    gl.BindVertexArray(savedVao);
    gl.UseProgram(savedProg);
    gl.toggle(GL_DEPTH_TEST, savedDepth != GL_FALSE);
    gl.toggle(GL_CULL_FACE, savedCull != GL_FALSE);
    gl.toggle(GL_BLEND, savedBlend != GL_FALSE);
    gl.toggle(GL_SCISSOR_TEST, savedSciss != GL_FALSE);
    gl.ColorMask(savedCmask[0], savedCmask[1], savedCmask[2], savedCmask[3]);
    (void)gl.GetError();
}

static bool upload_proxy(unsigned n) {
    if (!n) return true;
    if (n > MaxCars || gl.context() != ctx) return false;
    if (!proxy_ensure_gl()) return false;
    GLint old = gl.get(GL_ARRAY_BUFFER_BINDING), bytes = 0;
    const GLint size = (GLint)(sizeof(ProxyInstance) * n);
    gl.BindBuffer(GL_ARRAY_BUFFER, proxyInstVbo);
    gl.BufferData(GL_ARRAY_BUFFER, size, proxyPacked, GL_STREAM_DRAW);
    gl.GetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
    gl.BindBuffer(GL_ARRAY_BUFFER, old);
    return size == bytes && gl.GetError() == GL_NO_ERROR;
}

static bool draw_proxy(unsigned carCount, unsigned bikeCount, int depthFunc) {
    if (!carCount && !bikeCount) return true;
    if (!proxy_ensure_gl()) return false;
    int var = 0;
    GLuint prog = proxy_program(target.mrt(), view.globalCC, var);
    if (!prog) return false;

    gl.UseProgram(prog);
    gl.UniformMatrix4fv(proxyLoc[var][0], 1, GL_FALSE, view.vp);
    gl.Uniform3fv(proxyLoc[var][1], 1, view.camera);
    gl.Uniform3fv(proxyLoc[var][2], 1, view.lamp);
    if (target.mrt() && proxyLoc[var][3] >= 0) gl.Uniform4fv(proxyLoc[var][3], 1, view.plane);
    if (view.globalCC) {
        if (proxyLoc[var][4] >= 0) gl.Uniform3fv(proxyLoc[var][4], 1, view.gamma);
        if (proxyLoc[var][5] >= 0) gl.Uniform3fv(proxyLoc[var][5], 1, view.luma);
    }
    gl.DepthFunc(depthFunc);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.FrontFace(GL_CCW);
    gl.Enable(GL_CULL_FACE);
    gl.CullFace(GL_BACK);
    if (carCount) {
        gl.BindVertexArray(proxyVao);
        gl.BindVertexBuffer(1, proxyInstVbo, 0, sizeof(ProxyInstance));
        gl.DrawElementsInstanced(GL_TRIANGLES, (GLsizei)proxyIndexCount, GL_UNSIGNED_SHORT, nullptr, (GLsizei)carCount);
        ++st.commands;
        st.tris += (proxyIndexCount / 3) * carCount;
    }
    if (bikeCount) {
        gl.BindVertexArray(proxyBikeVao);
        gl.BindVertexBuffer(1, proxyInstVbo, (GLintptr)(carCount * sizeof(ProxyInstance)), sizeof(ProxyInstance));
        gl.DrawElementsInstanced(GL_TRIANGLES, (GLsizei)proxyBikeIndexCount, GL_UNSIGNED_SHORT, nullptr, (GLsizei)bikeCount);
        ++st.commands;
        st.tris += (proxyBikeIndexCount / 3) * bikeCount;
    }
    return true;
}
