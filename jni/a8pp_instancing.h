#pragma once
// Rigid asset decoding shared by the renderer and the native census.
#include <GLES3/gl31.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <time.h>
#include "arm64_hook.h"
#include "a8pp_config.h"

namespace a8audit {
#define CAR_LOG(...) a8diag::log("A8PP_1024", "CarAudit: " __VA_ARGS__)
static uintptr_t base;
static unsigned hooks;
// 43e4dc writes the base vptr only during construction. 43e478..a0
// replaces it with *(GOT+28c1ac8)+16 (RELA 2785cd0 + 16).
static constexpr uintptr_t CarVisualVT = 0x2785ce0;
static uint64_t now_us() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000 + t.tv_nsec/1000;
}

template<class T> static inline T at(const void* p, unsigned off) {
    T v;
    memcpy(&v,(const char*)p+off,sizeof(v));
    return v;
}

struct Slots {
    char* begin;
    unsigned count, lod;
    char* active(const char* s) const {
        if (!s[0x74] || !s[0x75]) return nullptr;
        char* mi = at<char*>(s,0x38+8*lod);
        return mi && mi[0x58] ? mi : nullptr;
    }
};
// Same LOD offset/clamp as 1bbd410. Index 6 aliases the node at +68.
static bool slots_for(void* model, Slots& out) {
    char* def = at<char*>(model,0x40);
    char* slots = at<char*>(model,0x90);
    if (!def || !slots) return false;
    uintptr_t b = at<uintptr_t>(def,0x128), e = at<uintptr_t>(def,0x130);
    if (!b || e<=b || (e-b)%32 || (e-b)/32 > 4096) return false;
    int64_t lod = at<int32_t>(model,0x88);
    int off = at<int32_t>(model,0x8c);
    if (off) {
        lod += off;
        if (lod < 1) lod = 1;
        int top = at<int32_t>(def,0x140);
        if (lod > top) lod = top;
    }
    if (lod < 1 || lod > 5) return false;
    out = {slots,(unsigned)((e-b)/32),(unsigned)lod};
    return true;
}

static inline uint64_t mix(uint64_t h, uint64_t x) {
    x ^= x>>30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x>>27;
    x *= 0x94d049bb133111ebULL;
    return (h^(x^(x>>31)))*0x9e3779b97f4a7c15ULL;
}
static uint64_t bytes(uint64_t h, const char* p, unsigned n) {
    while (n>=8) { h=mix(h,at<uint64_t>(p,0)); p+=8; n-=8; }
    if (n) { uint64_t tail=0; memcpy(&tail,p,n); h=mix(h,tail); }
    return h;
}
static inline unsigned bucket(uintptr_t k) {
    return (unsigned)mix(0,k)>>16;
}
static unsigned seq, overflow;
template<unsigned N> struct Set {
    uint64_t tab[N];
    unsigned count;
    void clear() { memset(tab,0,sizeof(tab)); count=0; }
    void add(uint64_t key) {
        if (!key) key=1;
        unsigned h=bucket(key);
        for (unsigned i=0; i<128; ++i) {
            auto& v=tab[(h+i)&(N-1)];
            if (v==key) return;
            if (!v) { v=key; ++count; return; }
        }
        ++overflow;
    }
};
static Set<8192> types, assets, geometries;
static Set<32768> k0,k1,k3,k4,k9,legacy;
struct Counts {
    unsigned cars, parts, rejected, items, opaque, transparent, rigid, single, lod5;
    unsigned mapped, exact, tested, eligible, invalidGeom, partial, badMat, paint;
    unsigned tasks, callbacks, flushes, tagged, riders;
    uint64_t triangles, vertices, indices, expandedTriangles, expandedVertices;
};
static Counts c;

// One owner per visual, including the player and bikes. A rider may also
// issue submissions, but must not count as a second vehicle.
struct Vehicle { void* vis; unsigned parts, rigid; };
struct Model {
    void* model;
    union { Vehicle* owner; void* trafficCar; };
    bool rider,traffic;
    unsigned epoch;
};
static Vehicle owners[32768];
static Model models[65536];
static unsigned modelEpoch;
static thread_local bool active, tracing;
static thread_local Model* current;
static uint64_t next_ms, started;
template<class T,unsigned N> static T* find_slot(T (&tab)[N], void* key) {
    unsigned h=bucket((uintptr_t)key);
    for (unsigned i=0;i<128;++i) {
        T* t=&tab[(h+i)&(N-1)];
        auto* stored=at<void*>(t,0);
        if (!stored || stored==key) return t;
    }
    ++overflow;
    return nullptr;
}
// Avoid clearing the entire 65536-entry table on every render. Probe
// chains are local to one render, so a stale entry terminates the lookup.
static Model* find_model(void* key,bool insert=false) {
    unsigned h=bucket((uintptr_t)key);
    for(unsigned i=0;i<128;i++) {
        auto& m=models[(h+i)&65535];
        if(m.epoch!=modelEpoch) {
            if(!insert) return nullptr;
            m={}; m.epoch=modelEpoch;
            return &m;
        }
        if(m.model==key) return &m;
    }
    ++overflow;return nullptr;
}
static void mark_vehicle(void* vis, bool bike) {
    auto* v=active?find_slot(owners,vis):nullptr;
    if (active && !v) return;
    if (v) v->vis=vis;
    for (unsigned k=0;k<=(unsigned)bike;++k) {
        void* p=at<void*>(vis,k ? 0x380 : 0x40);
        if (!p) continue;
        Model* m=find_model(p,true);
        if (m && !m->model) { *m={p,{v},k!=0,false,modelEpoch}; if(active) ++c.tagged; }
    }
}
// TrafficCar::Render registers the model with Scene. Route only when
// Scene subsequently renders this very model in the main opaque pass.
static void mark_traffic(void* car,void* model) {
    if(!model || !tracing) return;
    auto* m=find_model(model,true);
    if(!m) return;
    if(!m->model) {
        m->model=model; m->trafficCar=car; m->traffic=true;
    } else if(m->traffic && m->trafficCar!=car) m->trafficCar=nullptr;
}
struct ModelScope {
    Model* saved;
    explicit ModelScope(void* model, int pass) : saved(current) {
        if (!tracing) return;
        Model* m=pass==0 ? find_model(model) : nullptr;
        current=m && m->model ? m : nullptr;
    }
    ~ModelScope() { if (tracing) current=saved; }
};
static inline bool sampling_model() { return tracing && current; }

struct Part {
    char* node;
    char* def;
    unsigned lod;
    bool rigid;
    unsigned slot, part;
};
// 1bba74c..1bba8fc: x1 = mi->partState[p]+18. Use identity, never
// assume submission order, visibility, a particular material or a bone.
static Part match_part(void* model, void* gi) {
    Slots s{};
    if (!slots_for(model,s)) return {};
    for (unsigned i=0;i<s.count;++i) {
        char* slot=s.begin+i*0x78;
        char* mi=s.active(slot);
        if (!mi) continue;
        auto* md=at<char*>(mi,0x10);
        uintptr_t data=at<uintptr_t>(mi,0x50);
        if (!md || !data || (uintptr_t)gi<data+0x18) continue;
        uintptr_t delta=(uintptr_t)gi-data-0x18;
        unsigned n=at<unsigned>(md,0xc);
        if (delta%0xb8 || delta/0xb8>=n || n>4096) continue;
        auto** defs=at<char**>(md,0x10);
        if (!defs || !defs[delta/0xb8]) return {};
        return {at<char*>(slot,0x68),defs[delta/0xb8],s.lod,!md[8],i,(unsigned)(delta/0xb8)};
    }
    return {};
}
static bool build_matrix(const Part& p, float* out) {
    if (!p.rigid || !p.node || !p.def || !(hooks&1)) return false;
    memcpy(out,p.node+0x78,64);
    if (at<unsigned>(p.def,0x10)&3u) {
        using Apply = void(*)(float*,const void*);
        ((Apply)(base+0x1bb6364))(out,p.def+0x50);
        ((Apply)(base+0x602090))(out,p.def+0x5c);
    }
    return true;
}

// Vertex and index counts are independent. Mirror 1c04e50..90 and
// 1c0d104..12c, including the implicit full range and non-indexed case.
// Vertices = geometry vertex records per part, not index references or
// a claim about the number of post-transform cache misses.
struct Size { unsigned v,tri,idx,count; };
static Size geometry(char* gi) {
    void* geom=at<void*>(gi,0x58);
    if (!geom) { ++c.invalidGeom; return {}; }
    geometries.add((uintptr_t)geom);
    auto** vt=at<void**>(geom,0);
    if (!vt || !vt[4] || !vt[6] || !vt[8] || !at<uint8_t>(geom,0x3a)) {
        ++c.invalidGeom;
        return {};
    }
    using Get=unsigned(*)(void*);
    unsigned v=((Get)vt[6])(geom);
    unsigned idx=((Get)vt[8])(geom);
    unsigned mode=((Get)vt[4])(geom)&255;
    unsigned first=at<unsigned>(gi,4), n=at<unsigned>(gi,8);
    unsigned max=idx ? idx : v;
    if (!(first|n)) n=max;
    if (first>max || n>max-first || mode>5) { ++c.invalidGeom; return {}; }
    if (first || n!=max) ++c.partial;
    unsigned tris=mode==3 ? n/3 : (mode==4 || mode==5) && n>=3 ? n-2 : 0;
    return {idx?v:n,tris,idx?n:0,n};
}

// P+80 holds 0x70-byte uniform descriptors. P+c8 holds their byte
// offsets (1c39470). Recognize the regular car layout by BOTH offset
// and descriptor type. Unknown variants stay strict, including glass.
static bool paint_layout(char* p, unsigned size) {
    if (size<64) return false;
    uintptr_t v=at<uintptr_t>(p,0x80), e=at<uintptr_t>(p,0x88);
    uintptr_t o=at<uintptr_t>(p,0xc8), z=at<uintptr_t>(p,0xd0);
    if (!v || !o || e<v || z<o || e-v<7*0x70 || z-o<7*4) return false;
    static constexpr unsigned offsets[]={0,12,24,32,36,40,52};
    static constexpr unsigned kinds[]={6,6,5,1,1,6,6}; // 22755a4 size table
    for (unsigned i=0;i<7;++i) {
        auto* d=(char*)(v+0x70*i);
        unsigned kind=at<uint8_t>(d,9);
        if (at<unsigned>((void*)o,4*i)!=offsets[i] || at<unsigned>(d,12)!=1 ||
            (kind!=kinds[i] && !(kinds[i]==1 && kind==2))) return false;
    }
    return true;
}

// Controlled opaque-only ablation. K9 is the geometry/range lower
// bound. K4 adds pipeline, target, pass, state and texture bindings.
// K3 leaves out GI, dirt and two paints. K1 leaves out only the paints.
// K0 retains all uniform bytes. Log v1's native pass hash separately.
static void keys(char* item, unsigned count) {
    auto* m=item+0xc8;
    uint32_t pass=at<unsigned>(item,0x21c);
    auto* states=at<char*>(m,0x130);
    auto* material=at<char*>(m,8);
    if (!material || !states || pass>=at<unsigned>(m,0x138) || pass>=64) {
        ++c.badMat; return;
    }
    auto** entries=at<char**>(material,0x30);
    uintptr_t end=at<uintptr_t>(material,0x38);
    if (!entries || end<(uintptr_t)(entries+pass+1) || !entries[pass]) {
        ++c.badMat; return;
    }
    auto* p=entries[pass];
    auto* s=states+pass*0x40;
    unsigned len=at<unsigned>(p,0xf8), offset=at<uint16_t>(s,0x34);
    auto* data=at<char*>(m,0x60);
    auto* textures=at<char*>(m,0xd8);
    unsigned t0=at<uint16_t>(s,0x36), nt=at<uint16_t>(s,0x38);
    if ((len && (!data || len>16384 || offset+len>at<size_t>(m,0x68))) ||
        (nt && (!textures || nt>64 || t0+nt>at<size_t>(m,0xe0)))) {
        ++c.badMat; return;
    }
    uint64_t range=mix(at<uintptr_t>(item,0x88),((uint64_t)at<unsigned>(item,0x34)<<32)|count);
    k9.add(range);
    uint64_t h=mix(range,at<uintptr_t>(item,0x220));
    h=mix(h,((uint64_t)at<unsigned>(item,0x250)<<32)|pass);
    legacy.add(mix(h,at<uint64_t>(s,0)));
    h=mix(h,at<uintptr_t>(item,0x28));
    h=bytes(h,item,12);
    h=mix(h,(uintptr_t)material);
    h=mix(h,at<unsigned>(m,0));
    h=mix(h,at<unsigned>(m,0x144));
    // 1c38020..dc copies +08..1c and +20..33. Ignore the padding.
    h=bytes(h,s+8,0x1d-8);
    h=bytes(h,s+0x20,0x14);
    h=mix(h,nt);
    for (unsigned i=0;i<nt;++i) {
        const char* binding=textures+0x30*(t0+i);
        h=mix(h,at<uintptr_t>(binding,0));
        h=mix(h,at<uintptr_t>(binding,0x10));
        h=bytes(h,binding+0x28,7);
        auto* extra=at<char*>(binding,0x20);
        if (binding[0x28] && extra) h=bytes(h,extra,64);
    }
    k4.add(h);
    auto* b=len ? data+offset : nullptr;
    h=mix(h,len);
    if (!paint_layout(p,len)) {
        h=bytes(h,b,len);
        k3.add(h); k1.add(h); k0.add(h);
        return;
    }
    ++c.paint;
    h=bytes(h,b,12);
    h=bytes(h,b+24,12);
    h=bytes(h,b+64,len-64);
    k3.add(h);
    h=bytes(h,b+12,12);
    h=bytes(h,b+36,4);
    k1.add(h);
    k0.add(bytes(h,b+40,24));
}

static inline size_t vector_size(void* obj,unsigned offset) {
    uintptr_t b=at<uintptr_t>(obj,offset), e=at<uintptr_t>(obj,offset+8);
    return b && e>=b && !((e-b)&7) && (e-b)/8<=262144 ? (e-b)/8 : 0;
}
static void submitted(void* rend, void* info, size_t opq, size_t trn, unsigned ok, float alpha) {
    if (!ok || !info) { ++c.rejected; return; }
    auto* gi=(char*)info;
    auto& owner=*current->owner;
    if (!owner.parts++) {
        ++c.cars;
        auto type=at<uintptr_t>(owner.vis,8);
        if (type) types.add(type);
    }
    ++c.parts;
    if (current->rider) ++c.riders;
    else assets.add(at<uintptr_t>(current->model,0x40));
    Part part=match_part(current->model,gi);
    if (part.def) ++c.mapped;
    if (part.lod==5) ++c.lod5;
    if (part.rigid) { ++c.rigid; ++owner.rigid; }
    Size sz=geometry(gi);
    c.triangles+=sz.tri;
    c.vertices+=sz.v;
    c.indices+=sz.idx;
    alignas(16) float matrix[16];
    bool compare=build_matrix(part,matrix);
    for (unsigned q=0;q<2;++q) {
        unsigned offset=q ? 0x3400 : 0x33d0;
        size_t first=q ? trn : opq, last=vector_size(rend,offset);
        if (last<first || last-first>64) { ++overflow; continue; }
        auto** arr=at<char**>(rend,offset);
        for (size_t i=first;i<last;++i) {
            auto* item=arr[i];
            if (!item) { ++overflow; continue; }
            ++c.items;
            c.expandedTriangles+=sz.tri;
            c.expandedVertices+=sz.v;
            const bool transparent=q || alpha<0.995f;
            if (at<uint16_t>(item,0xc4)>=2) ++c.eligible;
            if (compare) {
                ++c.tested;
                if (!memcmp(matrix,item+0x48,64)) ++c.exact;
            }
            if (transparent) ++c.transparent;
            else { ++c.opaque; keys(item,sz.count); }
        }
    }
}

static void reset_gt() {
    active=tracing=false;
    current=nullptr;
    next_ms=0;
}
static void begin_gt(uint64_t ms, bool enabled, bool capture) {
    active=enabled && ms>=next_ms;
    tracing=capture || active;
    if (!tracing) return;
    current=nullptr;
    if(!++modelEpoch) { memset(models,0,sizeof(models)); ++modelEpoch; }
    if (!active) return;
    memset(owners,0,sizeof(owners));
    next_ms=ms+3000;
    ++seq;
    started=now_us();
    overflow=0;
    c={};
    types.clear(); assets.clear(); geometries.clear();
    k0.clear(); k1.clear(); k3.clear(); k4.clear(); k9.clear(); legacy.clear();
    current=nullptr;
    active=true;
}
static double pct(unsigned n,unsigned total) { return total ? 100.0*n/total : 0.0; }
static void end_gt() {
    tracing=false;
    if (!active) return;
    active=false;
    current=nullptr;
    for (auto& v:owners) if (v.parts==1 && v.rigid==1) ++c.single;
    CAR_LOG("id=%u GT=%d pass=0 cars=%u parts=%u items=%u opq=%u trn=%u rejected=%u "
            "types=%u assets=%u geom=%u tris=%llu vertices=%llu indices=%llu "
            "itemTris=%llu itemVertices=%llu invalidGeom=%u partial=%u tagged=%u riderParts=%u",
            seq,gettid(),c.cars,c.parts,c.items,c.opaque,c.transparent,c.rejected,
            types.count,assets.count,geometries.count,(unsigned long long)c.triangles,
            (unsigned long long)c.vertices,(unsigned long long)c.indices,
            (unsigned long long)c.expandedTriangles,(unsigned long long)c.expandedVertices,
            c.invalidGeom,c.partial,c.tagged,c.riders);
    CAR_LOG("id=%u mapped=%u/%u lod5=%u rigid=%u singleRigid=%u/%u(%.2f%%) "
            "matrix64=%u/%u(%.3f%%) C4ge2=%u/%u(%.2f%%) "
            "opaqueK K0=%u K1=%u K3=%u K4=%u K9=%u legacy=%u paintLayout=%u badMat=%u "
            "overflow=%u flushes=%u tasks=%u callbacks=%u hooks=0x%x sampleFrameMs=%.2f",
            seq,c.mapped,c.parts,c.lod5,c.rigid,c.single,c.cars,pct(c.single,c.cars),
            c.exact,c.tested,pct(c.exact,c.tested),c.eligible,c.items,pct(c.eligible,c.items),
            k0.count,k1.count,k3.count,k4.count,k9.count,legacy.count,c.paint,c.badMat,
            overflow,c.flushes,c.tasks,c.callbacks,hooks,(now_us()-started)*.001);
}
// The census covers only the residual native path when InstPass is active.
#undef CAR_LOG
} // namespace a8audit
#include "a8pp_car_pipeline.h"
