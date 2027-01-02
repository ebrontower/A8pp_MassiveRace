#pragma once
// 4.0.0 SP only. These are implementations of the already verified Step 1
// call sites, no additional inline hooks. Keep timing around both paths.
namespace FastUpdate {
using a8audit::at;
static unsigned setupCount, soundCount, inactiveCount;
static bool on() {
    // CPU equivalence does not depend on GL support, camera or selection budget.
    return g_race_started && !g_in_restart && is_large_race() && g_ai_count>=256 &&
        g_cur_race_mode==0 && a8cheat::is_singleplayer_allowed();
}
static bool layout() {
    // b2e52c RTTI returns the +480 interface (Car); b2cebc returns +4d8 (Bike).
    return at<unsigned>((void*)g_base,0xb2e52c)==0x91120280 &&
        at<unsigned>((void*)g_base,0xb2f738)==0xf9400808 &&
        at<unsigned>((void*)g_base,0x446330)==0x3943a009;
}
static bool bike_fast_ok() {
    return at<unsigned>((void*)g_base,0xb2cebc)==0x91136280 &&
        at<uintptr_t>((void*)g_base,0x27e05f8+8)==g_base+0xb2ce64 &&
        at<uintptr_t>((void*)g_base,0x27e05f8+0xa0)==g_base+0x4d81fc &&
        at<uintptr_t>((void*)g_base,0x27e1138+0x48)==g_base+0xb2e044 &&
        at<uintptr_t>((void*)g_base,0x27e1138+0xe0)==g_base+0xb2e0f8 &&
        at<uintptr_t>((void*)g_base,0x27e1138+0x190)==g_base+0xb2e214;
}
template<class R,class... Args> static inline R call(void* obj,unsigned off,Args... args) {
    return ((R(*)(void*,Args...))at<void*>(at<void*>(obj,0),off))(obj,args...);
}
static char* visual_interface(void* racer) {
    return call<char*>(racer,8,(void*)(g_base+0x28e6790));
}
// A model distance is a live native field, not necessarily equal to the
// scheduler's free-camera distance. Retain its exact threshold check even
// between far-rail identity audits. Workers never call engine code.
struct SoundRow {
    char *racer,*vis;
    int idx;
    unsigned visual;
    bool far,noop;
};
static SoundRow soundRows[MAX_TRACKED_AI+16];
static void sound() {
    if(!on() || !layout()) return orig_sound_scan();
    auto level=at<char*>((void*)g_base,OFF_GLOBAL_GAMELEVEL);
    auto mgr=level ? at<void*>(level,0x570):nullptr;
    // RaceSetupSP::count/at (afde78/afde94) expose a vector of
    // 24-byte records, with the Racer pointer in the first word.
    if(!mgr || at<uintptr_t>(mgr,0)!=g_base+OFF_RACESETUP_SP_VT ||
       at<uintptr_t>((void*)g_base,OFF_RACESETUP_SP_VT+0x70)!=g_base+0xafde78 ||
       at<uintptr_t>((void*)g_base,OFF_RACESETUP_SP_VT+0x78)!=g_base+0xafde94 ||
       at<uintptr_t>((void*)g_base,0x27e1390+8)!=g_base+0xb2e4d4 ||
       at<uintptr_t>((void*)g_base,0x27e1e70+0xe0)!=g_base+0xb2f738 ||
       at<uintptr_t>((void*)g_base,0x27e1e70+0x48)!=g_base+0xb2f684)
        return orig_sound_scan();
    auto focus=get_focused_racer();
    constexpr unsigned stride=0x18;
    auto begin=at<uintptr_t>(mgr,0x10),end=at<uintptr_t>(mgr,0x18);
    if(!begin || (begin&7) || end<begin || (end-begin)%stride ||
       end-begin>stride*(MAX_TRACKED_AI+16)) return orig_sound_scan();
    unsigned n=(end-begin)/stride, skipped=0;
    static unsigned lastN,epoch,lastTick;
    static uintptr_t lastBegin;
    static void* lastFocus;
    const bool full=lastBegin!=begin || n!=lastN || epoch!=g_roster_epoch ||
        lastFocus!=focus || g_sim_tick-lastTick!=1;
    lastBegin=begin; lastN=n; epoch=g_roster_epoch; lastFocus=focus; lastTick=g_sim_tick;
    const bool bikeOk=bike_fast_ok();
    auto scan=[&](int,int lo,int hi) {
        for(int i=lo;i<hi;i++) {
            auto& item=soundRows[i];
            char* r=at<char*>((void*)begin,stride*i);
            item.noop=false;
            bool reuse=!full && item.far && item.racer==r && ((i+g_sim_tick)&7u) &&
                item.idx>=0 && item.idx<g_ai_count && g_ai[item.idx].racer==r &&
                g_ai[item.idx].visual_epoch==item.visual;
            item.far=false;
            if(protected_racer(r) || r==focus) continue;
            char* v=nullptr;
            if(reuse) {
                const bool isBike=g_ai[item.idx].is_bike!=0;
                v=at<char*>(r,isBike?0x4e8:0x490);
                if(!v || v!=item.vis) continue;
            } else {
                const uintptr_t rvt=at<uintptr_t>(r,0);
                if(rvt==g_base+0x27e1390 && at<uintptr_t>(r,0x480)==g_base+0x27e1e70) {
                    v=at<char*>(r,0x490);
                    if(!v || at<uintptr_t>(v,0)!=g_base+a8audit::CarVisualVT || at<void*>(v,0x1c8)!=r) continue;
                } else if(bikeOk && rvt==g_base+0x27e05f8 && at<uintptr_t>(r,0x4d8)==g_base+0x27e1138) {
                    v=at<char*>(r,0x4e8);
                    if(!v || at<uintptr_t>(v,0)!=g_base+OFF_BIKE_VT || at<void*>(v,0x1c8)!=r) continue;
                } else continue;
            }
            if(at<uint8_t>(v,0xe8)) continue;
            auto* m=at<char*>(v,0x40);
            if(!m) continue;
            const float d=at<float>(m,0x18);
            if(!(d>=60.f)) continue;
            item.noop=true; item.racer=r;
            if(!(d>=120.f)) continue;
            if(!reuse) {
                item.idx=find_by_racer(r);
                if(item.idx<0) continue;
                auto& a=g_ai[item.idx];
                if(!a.want_rail || a.non_rail || a.eliminated || racer_is_physical(r)) continue;
                item.vis=v; item.visual=a.visual_epoch;
            }
            item.far=true;
        }
    };
    if(g_frame_ecfg.mt_worker_enabled) a8mt::parallel_for(n,128,scan);
    else scan(0,0,n);
    bool direct=true;
    for(unsigned i=0;i<n;i++) {
        auto* r=direct ? at<char*>((void*)begin,stride*i) : call<char*>(mgr,0x78,i);
        if(!r) continue;
        if(direct && soundRows[i].noop && r==soundRows[i].racer) { ++skipped; continue; }
        // Keep the complete native path for close cars and transitions.
        auto* iface=visual_interface(r);
        if(iface) {
            auto* model=call<char*>(iface,0xe0);
            if(model) call<void>(iface,0x48,unsigned(at<float>(model,0x18)<60.f));
        }
        // A callback may have moved the vector. Continue at the next
        // index with the virtual getter without replaying earlier setters.
        if(direct && (g_roster_epoch!=epoch || at<uintptr_t>(mgr,0x10)!=begin || at<uintptr_t>(mgr,0x18)!=end ||
                      at<uintptr_t>(mgr,0)!=g_base+OFF_RACESETUP_SP_VT)) direct=false;
    }
    if(!direct) lastBegin=0;
    soundCount+=skipped;
}
static void l110(void* level) {
    if(!on() || !level || at<unsigned>((void*)g_base,0x9eb7b8)!=0x97eda99d ||
       at<uint64_t>((void*)g_base,0x556184)!=0xd65f03c039404000ULL ||
       at<uint64_t>((void*)g_base,0x14e0ff4)!=0x360000e097c1d464ULL ||
       at<unsigned>((void*)g_base,0xb2ee78)!=0x9426c85c ||
       at<unsigned>((void*)g_base,0xb2d814)!=0x9426cdf5)
        return orig_l110(level);
    unsigned n=a8audit::vector_size(level,0x110);
    if(!n) return orig_l110(level);
    for(unsigned i=0;i<n;i++) {
        auto* ent=at<char**>(level,0x110)[i];
        if(!ent) continue;
        uintptr_t vt=at<uintptr_t>(ent,0);
        // Both concrete +148 vtables override +8. The thunks subtract
        // 148 then call b2ee64/b2d800 -> 14e0fe8 -> 556184. Bit 0
        // clear returns false BEFORE any effects, even on focused cars.
        if(((vt==g_base+0x27e1390 && at<uintptr_t>(ent,0x148)==g_base+0x27e1d78 &&
             at<uintptr_t>((void*)g_base,0x27e1d80)==g_base+0xb2f544) ||
            (vt==g_base+0x27e05f8 && at<uintptr_t>(ent,0x148)==g_base+0x27e1000 &&
             at<uintptr_t>((void*)g_base,0x27e1008)==g_base+0xb2dee0)) && !(ent[0x158]&1)) {
            ++inactiveCount; continue;
        }
        ((void(*)(void*))(g_base+0x555e2c))(ent+0x148);
    }
}
// TrafficCar registers in F8 + Post (9eaa30..4c, 9ea998..a4).
// Post insertion sets +170. Other E0 insertions set +171. The slow path
// would sort, then dispatch every parked/hidden racer without throttling.
// Execute exactly the native sort and comparator before our regular loop.
// No callbacks have run if we fall back to the original list function.
struct ListStats {
    unsigned sorted,slow,hits,lookups,traffic,sampled;
    uint64_t sortUs,trafficUs;
};
static ListStats e0Stats,postStats;
static bool sort_if_dirty(void* level,unsigned flag,unsigned vec,unsigned site,
                          unsigned instruction,unsigned sort,unsigned compare) {
    auto& dirty=*((uint8_t*)level+flag);
    if(!dirty) return true;
    if(!g_active_quickrace || g_race_cfg.traffic<=0 || g_in_restart ||
       !a8cheat::is_singleplayer_allowed() ||
       at<unsigned>((void*)g_base,site)!=instruction ||
       at<unsigned>((void*)g_base,sort)!=0xa9ba6ffc ||
       at<unsigned>((void*)g_base,compare)!=(flag==0x171?0xf81e0ff4u:
                                             flag==0x170?0xb9408c08u:0xb9409008u)) return false;
    auto begin=at<uintptr_t>(level,vec),end=at<uintptr_t>(level,vec+8);
    if(!begin || end<begin || ((begin|end)&7) || end-begin>65536*8) return false;
    uintptr_t cmp=g_base+compare;
    ((void(*)(void**,void**,uintptr_t*))(g_base+sort))((void**)begin,(void**)end,&cmp);
    dirty=0;
    return true;
}
template<bool E0> static bool update_order(void* level) {
    if(!at<uint8_t>(level,E0?0x171:0x170)) return true;
    auto& s=E0?e0Stats:postStats;
    uint64_t ts=mono_us();
    bool ok=E0?sort_if_dirty(level,0x171,0xe0,0x9eb660,0x9400b654,0xa18fb0,0x9ea7a8)
              :sort_if_dirty(level,0x170,0x128,0x9ec0d8,0x9400b5f2,0xa198a0,0x9ea794);
    s.sortUs+=mono_us()-ts;
    if(ok) ++s.sorted;
    return ok;
}
// 9eb6cc dispatches +30 on the +188 subobject. 9ec100 dispatches
// +98 on the complete entity. Retain positive hints across vector churn.
// Every hit must still match this slot, vptr, roster epoch and live racer.
struct EntryList {
    struct Entry { void* object; int idx; bool bike; };
    static constexpr unsigned Capacity=MAX_TRACKED_AI+a8car::MaxTraffic+4096;
    Entry entries[Capacity];
    uint32_t epoch;
    bool start(void** begin,void** end) {
        if(epoch!=g_roster_epoch) {
            memset(entries,0,sizeof(entries));
            epoch=g_roster_epoch;
        }
        // Only the tail past Capacity runs uncached.
        return !g_in_restart && begin && end>begin;
    }
    template<bool E0> inline int resolve(void* obj,size_t i,bool cache,uintptr_t& fn) {
        constexpr unsigned offset=E0?0x30:0x98;
        constexpr unsigned car=E0?OFF_CAR_E0_THUNK:OFF_CAR_ENTITY_POST_UPDATE;
        constexpr unsigned bike=E0?OFF_BIKE_E0_THUNK:OFF_BIKE_ENTITY_POST_UPDATE;
        auto vt=at<uintptr_t>(obj,0);
        auto* e=cache && epoch==g_roster_epoch && i<Capacity ? entries+i : nullptr;
        auto* racer=(char*)(uintptr_t(obj)-(E0?0x188:0));
        if(e && e->object==obj && e->idx>=0 && e->idx<g_ai_count && g_ai[e->idx].racer==racer &&
           vt==g_base+(e->bike?(E0?0x27e1070:0x27e05f8):(E0?0x27e1de8:0x27e1390))) {
            ++(E0?e0Stats:postStats).hits;
            fn=g_base+(e->bike?bike:car);
            return g_in_restart || protected_racer(racer) ? -1 : e->idx;
        }
        fn=vt?at<uintptr_t>((void*)vt,offset):0;
        if(fn!=g_base+car && fn!=g_base+bike) return -1;
        ++(E0?e0Stats:postStats).lookups;
        int idx=managed_idx(racer);
        if(e && idx>=0) *e={obj,idx,fn==g_base+bike};
        return idx;
    }
};
static EntryList e0List,postList;
// TrafficCar +b8 normally goes to F8. Count any unexpected E0 entries
// too, without applying any racer throttling. The thunk updates lights,
// velocities and audio. Post forwards live effects.
static unsigned traffic_f8_count(void* level) {
    if(!level) return 0;
    auto** begin=at<void**>(level,0xf8);
    auto** end=at<void**>(level,0x100);
    unsigned n=0;
    if(begin && end>begin && end-begin<=65536)
        for(auto** p=begin;p<end;p++)
            n+=*p && at<uintptr_t>(*p,0)==g_base+0x27942b8;
    return n;
}
template<bool E0> static inline void dispatch(void* obj,uintptr_t fn) {
    if(fn==g_base+(E0?0x61b470:0x61a29c) &&
       at<uintptr_t>(obj,0)==g_base+(E0?0x27942b8:a8car::TrafficCarVT)) {
        auto& s=E0?e0Stats:postStats;
        ++s.traffic;
        if(g_frame_ecfg.diag_log_enabled && !(g_sim_tick&31)) {
            const auto t=mono_us();
            ((void(*)(void*))fn)(obj);
            s.trafficUs+=mono_us()-t;
            ++s.sampled;
            return;
        }
    }
    ((void(*)(void*))fn)(obj);
}
// Normal mode emits 24-byte rows at gm+158 (a5c734..750).
// Racer identity, status and rank may all move when Normal sorts.
static char* normal_rows(void* gm,void* results,unsigned n) {
    if(!gm || !results || results!=(char*)gm+0x150 || n>MAX_TRACKED_AI+16 ||
       at<uintptr_t>(at<void*>(gm,0),0x180)!=g_base+0xa5d0ec) return nullptr;
    auto* vt=at<void*>(results,0);
    if(!vt) return nullptr;
    auto count=at<uintptr_t>(vt,0x20),get=at<uintptr_t>(vt,0x28);
    if(!((count==g_base+0xa707f4 && get==g_base+0xa70810) ||
         (count==g_base+0xa70c40 && get==g_base+0xa70c5c))) return nullptr;
    char* p=at<char*>(results,8);
    return p && !(uintptr_t(p)&7) && at<uintptr_t>(results,16)==uintptr_t(p)+24*n ? p : nullptr;
}
struct DotSet {
    void* owner;
    void* player;
    void* focus;
    unsigned count,limit,epoch;
    uint64_t time;
    bool overview;
    // Cheap negative filter, exact membership is always by live AI slot.
    uint64_t bits[HASH_CAP/64];
    bool selected[MAX_TRACKED_AI];
    bool may_contain(void* racer) const {
        unsigned key=ptr_hash(racer);
        return (bits[key/64]>>(key&63))&1;
    }
    void add(void* racer,int idx) {
        unsigned key=ptr_hash(racer);
        bits[key/64]|=1ULL<<(key&63);
        selected[idx]=true;
    }
};
static DotSet dots;
struct Row { char* racer; float distance; uint8_t front,padding[3]; };
static_assert(sizeof(Row)==16);
struct Ref {
    char *object,*vis;
    // For unchanged distant rows the GT can finish the decision without
    // reloading scattered visual, flags and racer pages after the MT join.
    uint8_t visible;
    bool standard;
    uint8_t shadow,refl;
    void sample(char* r,char* v,unsigned ifaceOff,unsigned lockS,unsigned lockR) {
        object=r+ifaceOff; vis=v; visible=r[0x96];
        shadow=lockS?2:at<uint8_t>(v,0xe9);
        refl=lockR?2:at<uint8_t>(v,0xf3);
        standard=!v[0x268] && !v[0x269] && !v[0x26a] && !v[0xea] && !v[0xeb] &&
            !at<void*>(v,0x270) && at<unsigned>(v,0x2a0)==1 &&
            (lockS || shadow<2) && (lockR || refl<2);
    }
};
static Ref refs[MAX_TRACKED_AI+16];
static unsigned prefixCount,sortCount;
// 549d7c/549e50 consume absolute ranks, 549e88 the first 4 front
// rows, 549ebc the first visible non-focus rows with non-default tiers.
// Keep input untouched until the prefix proves all three constraints.
static bool select_prefix(Row* rows,Ref* ref,unsigned n,char* focus,
                          unsigned lastFx,uint64_t tiers) {
    constexpr unsigned K=64;
    if(n<=K || lastFx>=K || tiers>K) return false;
    unsigned top[K+1],used=0,front=0;
    for(unsigned i=0;i<n;i++) {
        const float d=rows[i].distance;
        if(!isfinite(d)) return false;
        front+=rows[i].front!=0;
        if(used==K+1 && d>=rows[top[K]].distance) continue;
        unsigned j=used<K+1 ? used++ : K;
        while(j && d<rows[top[j-1]].distance) { top[j]=top[j-1]; --j; }
        top[j]=i;
    }
    unsigned lights=0,visible=0;
    for(unsigned i=0;i<K;i++) {
        auto& r=rows[top[i]];
        // The native introsort is unstable. Let it break ambiguous ties.
        if(r.distance==rows[top[i+1]].distance) return false;
        lights+=r.front!=0;
        visible+=r.racer!=focus && r.racer[0x96];
    }
    if((lights<4 && lights<front) || visible<tiers) return false;
    // Swap rows and their current pass references as a pair. At most K*K
    // small integer comparisons, with no sort or copies of the distant tail.
    for(unsigned i=0;i<K;i++) {
        unsigned j=top[i];
        if(i==j) continue;
        Row t=rows[i]; rows[i]=rows[j]; rows[j]=t;
        Ref u=ref[i]; ref[i]=ref[j]; ref[j]=u;
        for(unsigned l=i+1;l<K;l++) if(top[l]==i) { top[l]=j; break; }
    }
    return true;
}
static void camera_row(Row& row,const Vec3f& p,const Vec3f& origin,const Vec3f& forward) {
#pragma clang fp contract(off)
    float x=p.x-origin.x,y=p.y-origin.y,z=p.z-origin.z;
    row.distance=x*x+y*y+z*z;
    row.front=x*forward.x+y*forward.y+z*forward.z>0.f;
}
static char* plain_visual(char* r,char* focus,bool bikeOk,unsigned& ifaceOff) {
    if(r==focus || protected_racer(r)) return nullptr;
    const uintptr_t rvt=at<uintptr_t>(r,0);
    if(rvt==g_base+0x27e1390 && at<uintptr_t>(r,0x480)==g_base+0x27e1e70) {
        char* v=at<char*>(r,0x490);
        if(v && at<uintptr_t>(v,0)==g_base+a8audit::CarVisualVT &&
           at<void*>(v,0x1c8)==r && at<void*>(v,0xc8)) { ifaceOff=0x480; return v; }
        return nullptr;
    }
    if(bikeOk && rvt==g_base+0x27e05f8 && at<uintptr_t>(r,0x4d8)==g_base+0x27e1138) {
        char* v=at<char*>(r,0x4e8);
        if(v && at<uintptr_t>(v,0)==g_base+OFF_BIKE_VT &&
           at<void*>(v,0x1c8)==r && at<void*>(v,0xc8)) { ifaceOff=0x4d8; return v; }
        return nullptr;
    }
    return nullptr;
}
static void setup(void* manager) {
#pragma clang fp contract(off)
    if(!on() || !manager || !layout() ||
       at<uintptr_t>((void*)g_base,0x27e1390+0xa0)!=g_base+0x4d81fc ||
       at<uint64_t>((void*)g_base,0x4d81fc)!=0xd65f03c091012000ULL ||
       at<uintptr_t>((void*)g_base,0x27e1e70+0x190)!=g_base+0xb2f854 ||
       at<unsigned>((void*)g_base,0x549c18)!=0x940046d5 ||
       at<unsigned>((void*)g_base,0x549f8c)!=0xd10103ff ||
       at<unsigned>((void*)g_base,0x55b76c)!=0xd101c3ff)
        return orig_setup_vis(manager);
    Row* begin=at<Row*>(manager,0);
    Row* end=at<Row*>(manager,8);
    auto* cam=at<char*>(manager,0x18);
    auto* gfx=at<char*>((void*)g_base,OFF_GLOBAL_GFX_SETTINGS);
    if(!begin || (uintptr_t(begin)&7) || uintptr_t(end)<=uintptr_t(begin) ||
       (uintptr_t(end)-uintptr_t(begin))%sizeof(Row) ||
       uintptr_t(end)-uintptr_t(begin)>(MAX_TRACKED_AI+16)*sizeof(Row) || !cam || !gfx || !begin->racer)
        return orig_setup_vis(manager);
    auto n=unsigned(end-begin);
    // Preserve the first native camera refresh including 1baffc0. The
    // remaining rows use the resulting stable position and forward axis.
    ((void(*)(void*,Row*))(g_base+0x549f8c))(manager,begin);
    // Match separate FMUL/FADD in 549fdc..54a03c for ties and near-plane rows.
    const Vec3f origin=at<Vec3f>(cam,0x20), forward=at<Vec3f>(cam,0x40);
    auto* focus=at<char*>(manager,0x20);
    const bool bikeOk=bike_fast_ok();
    struct alignas(64) Counts { unsigned a,b,missing; };
    Counts sums[a8mt::MAX_THREADS]={};
    auto gather=[&](int tid,int lo,int hi) {
        auto& sum=sums[tid];
        for(int i=lo;i<hi;i++) {
            auto& row=begin[i];
            auto* r=row.racer;
            unsigned ifaceOff=0x480;
            auto* v=plain_visual(r,focus,bikeOk,ifaceOff);
            if(!v) { refs[i]={}; ++sum.missing; continue; }
            // 4d81fc is a pure address getter. All virtual calls stay on GT.
            if(i) camera_row(row,at<Vec3f>(r,0x48),origin,forward);
            auto* flags=at<char*>(v,0xc8);
            unsigned lockS=flags[0x2b9]&1, lockR=flags[0x2ba]&1;
            refs[i].sample(r,v,ifaceOff,lockS,lockR);
            sum.a+=lockS; sum.b+=lockR;
        }
    };
    if(g_frame_ecfg.mt_worker_enabled) a8mt::parallel_for(n,128,gather);
    else gather(0,0,n);
    unsigned a=0,b=0,missing=0;
    for(auto& sum:sums) { a+=sum.a; b+=sum.b; missing+=sum.missing; }
    if(missing) for(unsigned i=0;i<n;i++) if(!refs[i].vis) {
        auto* r=begin[i].racer;
        if(!r) return orig_setup_vis(manager);
        if(i) camera_row(begin[i],*call<const Vec3f*>(r,0xa0),origin,forward);
    }
    unsigned budgets[]={at<unsigned>(gfx,0x350),at<unsigned>(gfx,0x354),at<unsigned>(gfx,0x358)};
    unsigned reserved=3;
    while(reserved && !budgets[reserved-1]) --reserved;
    if(reserved) --budgets[reserved-1];
    unsigned lastFx=at<unsigned>(gfx,0x330);
    if(select_prefix(begin,refs,n,focus,lastFx,uint64_t(budgets[1])+budgets[2])) ++prefixCount;
    else {
        ++sortCount;
        ((void(*)(Row*,Row*))(g_base+0x55b76c))(begin,end);
        // Counts are order invariant, references are not.
        for(unsigned i=0;i<n;i++) {
            char* r=begin[i].racer;
            unsigned ifaceOff=0x480;
            char* v=plain_visual(r,focus,bikeOk,ifaceOff);
            refs[i]={};
            if(v) {
                auto* flags=at<char*>(v,0xc8);
                refs[i].sample(r,v,ifaceOff,flags[0x2b9]&1,flags[0x2ba]&1);
            }
        }
    }
    if(missing) for(unsigned i=0;i<n;i++) if(!refs[i].vis) {
        auto* obj=visual_interface(begin[i].racer);
        if(!obj) return orig_setup_vis(manager);
        refs[i].object=obj;
        a+=call<unsigned>(obj,0x78)&1;
        b+=call<unsigned>(obj,0x90)&1;
    }
    int tier=2;
    unsigned lit=0;
    for(unsigned i=0;i<n;i++) {
        auto& row=begin[i];
        char* obj=refs[i].object;
        char* v=refs[i].vis;
        bool isFocus=row.racer==focus, f=row.front!=0;
        unsigned high=i<5;
        unsigned shadow=isFocus || (a<=2 && f), refl=b<=1 && f;
        unsigned fx=isFocus || (i<=lastFx && f);
        unsigned light=lit<4 && f;
        lit+=light;
        unsigned value=1;
        if(v ? refs[i].visible : row.racer[0x96]) {
            if(isFocus) value=reserved;
            else {
                while(tier>=0 && !budgets[tier]) --tier;
                if(tier>=0) {--budgets[tier]; value=tier+1;}
            }
        }
        auto& s=refs[i];
        if(s.standard && !high && !fx && !light && value==1 &&
           (s.shadow==2 || s.shadow==shadow) && (s.refl==2 || s.refl==refl)) {
            ++setupCount;
            continue;
        }
        if(!v) {
            call<void>(obj,0x178,high); call<void>(obj,0x180,high); call<void>(obj,0x188,high);
            if(!(call<unsigned>(obj,0x78)&1)) call<void>(obj,0x68,shadow);
            if(!(call<unsigned>(obj,0x90)&1)) call<void>(obj,0x80,refl);
            call<void>(obj,0x58,fx); call<void>(obj,0x98,light);
        } else {
            // Verified leaf setters 446ca8/cb4/cc0, 446404/42c/418/638.
            auto* flags=at<char*>(v,0xc8);
            auto set=[v](unsigned off,unsigned value) {
                if((unsigned char)v[off]!=value) v[off]=(char)value;
            };
            set(0x268,high);set(0x269,high);set(0x26a,high);
            if(!(flags[0x2b9]&1)) set(0xe9,shadow);
            if(!(flags[0x2ba]&1)) set(0xf3,refl);
            set(0xea,fx);set(0xeb,light);
            ++setupCount;
        }
        // 446584 also calls an optional delegate. Preserve its side effects.
        if(!v || at<void*>(v,0x270) || at<unsigned>(v,0x2a0)!=value) call<void>(obj,0x190,value);
    }
}
} // namespace FastUpdate
