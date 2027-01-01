#pragma once
// Included inside a8eng after the native tween and visual hooks.
// Workers only touch private TRS copies, stable material memory and their
// own staging slots. The GT commits a whole car or sends it to native.
namespace InstancedCarRenderer {
using namespace a8car;
struct DrawPart {
    Mat matrix;
    const char* data;
    char* state;
    unsigned batch,rank;
};
static DrawPart extras[3][MaxCars];
struct Candidate {
    unsigned count;
    unsigned epoch,paintEpoch;
    bool committed,nativePose,checked;
    DrawPart one;
    DrawPart& part(unsigned index,unsigned j) { return j?extras[j-1][index]:one; }
};
static Candidate candidates[MaxCars];
static bool prepared;
static_assert(MAX_TRACKED_AI<=int(MaxCars) && MaxParts>=MaxCars*4);
static inline bool matches_inst_visual(const AiSlot& a,bool allow_near_bike=false,bool* out_bike=nullptr) {
    if(!a.racer || !a.vis_cached) return false;
    const uintptr_t rvt=at<uintptr_t>(a.racer,0);
    if(rvt==g_base+0x27e1390) {
        if(out_bike) *out_bike=false;
        return at<void*>(a.racer,0x490)==a.vis_cached &&
            at<void*>(a.vis_cached,0x1c8)==a.racer &&
            at<uintptr_t>(a.vis_cached,0)==g_base+a8audit::CarVisualVT;
    }
    if(rvt==g_base+0x27e05f8) {
        if(!allow_near_bike && a.dist2<140.0f*140.0f) return false;
        if(out_bike) *out_bike=true;
        return at<void*>(a.racer,0x4e8)==a.vis_cached &&
            at<void*>(a.vis_cached,0x1c8)==a.racer &&
            at<uintptr_t>(a.vis_cached,0)==g_base+OFF_BIKE_VT;
    }
    return false;
}
static bool available(const AiSlot& a,bool* nativePose=nullptr) {
    if(!a.selected_for_render || !a.visible_this_pass || !a.ever_visible ||
       !in_range(a.inst_dist2,minDist) || protected_racer(a.racer) || !a.vis_cached ||
       !a.want_rail || a.non_rail || !(a.fade_alpha>=.995f) || a.target_lod<3 ||
       a.allow_shadow || a.allow_refl || a.allow_fx || a.allow_lights ||
       a.eliminated || racer_is_physical(a.racer)) return false;
    const bool fullRate=visible_rail_div(a,g_frame_ecfg)<=1;
    if(nativePose) *nativePose=fullRate;
    if(fullRate ? (a.native_pose_tick!=g_sim_tick || !a.native_pose_model)
                : (!g_frame_ecfg.vis_rail_tween || a.tween_valid!=2)) return false;
    return matches_inst_visual(a,false);
}
// A generation is published only after a successful native/GL capture.
// Cached rigid factors are proven byte-exact against the general path.
using V4=float __attribute__((ext_vector_type(4)));
static inline V4 load4(const void* p) { V4 v; memcpy(&v,p,16); return v; }
static inline void store4(void* p,V4 v) { memcpy(p,&v,16); }
static inline Mat jet_trs(const Vec3f& t,const Quat4f& q,const Vec3f& s) {
#pragma clang fp contract(off)
    // 1bc43dc thresholds and 432458 sign/order. Jet's quaternion
    // convention is the transpose of the usual column rotation.
    constexpr float eps=0x1p-23f;
    bool rot=fabsf(q.x)>eps || fabsf(q.y)>eps || fabsf(q.z)>eps || fabsf(q.w-1.f)>eps;
    bool scale=fabsf(s.x-1.f)>eps || fabsf(s.y-1.f)>eps || fabsf(s.z-1.f)>eps;
    Mat m{};
    if(rot) {
        float x=q.x+q.x,y=q.y+q.y,z=q.z+q.z;
        float xx=q.x*x,yy=q.y*y,zz=q.z*z,xy=x*q.y,xz=x*q.z,yz=y*q.z;
        float xw=x*q.w,yw=y*q.w,zw=z*q.w;
        V4 a={1.f-yy-zz,xy-zw,xz+yw,0.f};
        V4 b={xy+zw,1.f-xx-zz,yz-xw,0.f};
        V4 c={xz-yw,yz+xw,1.f-yy-xx,0.f};
        if(scale) { a*=s.x; b*=s.y; c*=s.z; }
        a[3]=b[3]=c[3]=0.f; // 602090 scales XYZ only, including on mirrored transforms
        store4(m.x,a);store4(m.x+4,b);store4(m.x+8,c);
    } else {
        m.x[0]=scale?s.x:1.f; m.x[5]=scale?s.y:1.f; m.x[10]=scale?s.z:1.f;
    }
    m.x[12]=t.x; m.x[13]=t.y; m.x[14]=t.z; m.x[15]=1.f;
    return m;
}
static inline Mat jet_mul(const Mat& parent,const Mat& local) {
#pragma clang fp contract(off)
    V4 a=load4(parent.x),b=load4(parent.x+4),c=load4(parent.x+8),d=load4(parent.x+12);
    Mat out;
    // 1bbc9fc explicitly rounds FMUL and FADD separately per level.
    for(int j=0;j<4;j++) {
        auto* p=local.x+4*j;
        V4 v=a*p[0]+b*p[1]+c*p[2]+d*p[3];
        v[3]=float(j==3);
        store4(out.x+4*j,v);
    }
    return out;
}
static inline void jet_adjust(Mat& m,const Binding& b) {
#pragma clang fp contract(off)
    if(!b.flags) return;
    float p[6]; memcpy(p,b.adjustment,24);
    V4 x=load4(m.x),y=load4(m.x+4),z=load4(m.x+8);
    store4(m.x+12,load4(m.x+12)+(x*p[0]+y*p[1]+z*p[2]));
    store4(m.x,x*p[3]);store4(m.x+4,y*p[4]);store4(m.x+8,z*p[5]);
    m.x[3]=m.x[7]=m.x[11]=0.f;
}
static inline bool plausible(const Mat& m,const Binding& b) {
    for(int j=0;j<3;j++) {
        const float* v=m.x+j*4;
        if(!same_basis(v[0]*v[0]+v[1]*v[1]+v[2]*v[2],b.basis2[j])) return false;
    }
    return isfinite(m.x[12]) && isfinite(m.x[13]) && isfinite(m.x[14]);
}
// Keep two independent bindings. The uncommon second part lives in a
// separate array so single-part cars don't pull it into cache.
struct HotPart {
    char *node,*mi,*mesh,*part,*live;
    unsigned generation,binding,slot,nodeVersion,batch;
    unsigned short sub,parts;
    static constexpr unsigned Depth=3;
    Mat local[Depth];
    Mat transform(Mat m) const {
        auto& b=bindings[binding];
        for(unsigned i=0;i<b.count;i++) m=jet_mul(m,local[i]);
        jet_adjust(m,b);
        return m;
    }
};
struct Hot {
    void *model,*def;
    char *root,*slots;
    unsigned version,lod,count,n,roster,visual,paint,last,audit;
    bool matches(const AiSlot& a,void* current) const {
        return n && roster==g_roster_epoch && visual==a.visual_epoch &&
            current && current==model && at<void*>(current,0x40)==def &&
            at<unsigned>(current,0xa0)==version && at<void*>(current,0x70)==root &&
            !at<void*>(root,0xd8);
    }
};
static Hot hot[MaxCars];
static HotPart factors[2][MaxCars];
alignas(64) static char paint[2][MaxCars][112];

static bool refresh_paint(const HotPart& p,const Batch& b,char* block) {
    auto& snap=snapshots[p.batch];
    const char* data=snap.generation==b.generation?snap.get(p.live,b,false):nullptr;
    if(!data) {
        Material m{};
        if(!material(b.geom,p.live,m,false) || m.key!=b.key || m.p!=b.pass || m.length!=b.len) return false;
        data=m.b;
    }
    if(!finite_data(data,b.len)) return false;
    memcpy(block,data,b.len);
    return true;
}
static bool cached(Hot& h,Candidate& c,const AiSlot& a,unsigned index,const Vec3f& pos,const Quat4f& rot) {
    if(!h.n || !h.matches(a,at<void*>(a.vis_cached,0x40))) return false;
    a8audit::Slots slots{};
    if(!a8audit::slots_for(h.model,slots) || slots.lod!=h.lod ||
       slots.begin!=h.slots || slots.count!=h.count) return false;
    // A keyframe is a dirty boundary, not an eviction. Audit on return
    // and stagger the remaining full scans. Do not alias a 16-tick step.
    const bool deep=frame-h.last!=1 || ((frame+index*13u)&31u)==0 || frame-h.audit>=32;
    if(deep) {
        unsigned j=0;
        for(unsigned i=0;i<slots.count;i++) {
            auto* mi=slots.active(slots.begin+i*0x78);
            if(!mi) continue;
            if(j>=h.n) return false;
            auto& p=factors[j][index];
            if(i!=p.slot || mi!=p.mi) return false;
            j+=p.parts;
        }
        if(j!=h.n) return false;
    }
    Mat rootMatrix=jet_trs(pos,rot,a.tween_scale);
    for(unsigned j=0;j<h.n;j++) {
        auto& p=factors[j][index];
        auto& b=batches[p.batch];
        if(!p.generation || b.generation!=p.generation || b.blocked || !b.vao || b.traffic) return false;
        // Reacquire writable state from the live slot on EVERY hit. Never
        // dereference saved state, MI, node or material after an owner swap.
        auto* slot=slots.begin+p.slot*0x78;
        auto* mi=slots.active(slot);
        if(mi!=p.mi || at<void*>(slot,0x68)!=p.node || at<void*>(mi,0x10)!=p.mesh ||
           at<unsigned>(p.mesh,0xc)!=p.parts || p.mesh[8]) return false;
        auto* data=at<char*>(mi,0x50);
        if(!data) return false;
        auto* state=data+p.sub*0xb8;
        auto* gi=state+0x18;
        if(state!=c.part(index,j).state || !state[0] || !(state[0xae]&0x80) || at<void*>(gi,0x10)!=p.live ||
           at<void*>(gi,0x58)!=b.geom || at<unsigned>(gi,4) ||
           (at<unsigned>(gi,8) && at<unsigned>(gi,8)!=b.indices)) return false;
        if(p.node!=h.root && (at<unsigned>(p.node,0x28)!=p.nodeVersion ||
           at<unsigned>(p.node,0x2c)!=p.nodeVersion)) return false;
        auto& bind=bindings[p.binding];
        if(deep) {
            auto** parts=at<char**>(p.mesh,0x10);
            if(!parts || parts[p.sub]!=p.part || !at<unsigned>(p.part,0x40) || !b.geom[0x3a] ||
               (at<unsigned>(p.part,0x10)&3)!=bind.flags ||
               (bind.flags && memcmp(bind.adjustment,p.part+0x50,24))) return false;
        }
        auto* block=paint[j][index];
        if((deep || h.paint!=a.paint_epoch) && !refresh_paint(p,b,block)) return false;
        auto& out=c.part(index,j);
        out.matrix=p.transform(rootMatrix);
        if(!plausible(out.matrix,bind)) return false;
        out.batch=p.batch; out.state=state; out.data=block;
    }
    if(deep) h.audit=frame;
    h.last=frame; h.paint=a.paint_epoch;
    c.count=h.n; // publish only after every part succeeded
    return true;
}
static bool prepare_one(Candidate& c,const AiSlot& a,unsigned index,unsigned& hit) {
    Vec3f pos{}; Quat4f rot{};
    auto& h=hot[index];
    if(!c.nativePose) {
        rail_pose(a,pos,rot);
        if(!valid_pos(&pos) || !valid_quat(rot) || !valid_pos(&a.tween_scale) ||
           !in_range(distance2(pos,g_inst_eye),minDist)) return false;
        if(cached(h,c,a,index,pos,rot)) { ++hit;return true; }
    }
    h.n=0;
    bool cacheable=!c.nativePose;
    void* model=at<void*>(a.vis_cached,0x40);
    if(!model) return false;
    auto* root=at<char*>(model,0x70);
    a8audit::Slots slots{};
    if(!root || at<void*>(root,0xd8) || !a8audit::slots_for(model,slots) ||
       slots.lod<3 || slots.count>128) return false;
    Mat rootMatrix;
    if(c.nativePose) {
        // 1bbc6e0..728 copies root local to world only after both
        // generations are current. Never update the live hierarchy on MT.
        auto version=at<unsigned>(root,0x28);
        if(a.native_pose_model!=model || version!=at<unsigned>(root,0x2c) ||
           version!=at<unsigned>(root,0x30)) return false;
        rootMatrix=at<Mat>(root,0x78);
        pos={rootMatrix.x[12],rootMatrix.x[13],rootMatrix.x[14]};
        if(!in_range(distance2(pos,g_inst_eye),minDist)) return false;
    } else {
        // A private Node has no owner so SetTRSLocal cannot bump a live
        // model's version. 1bc4aa4 uses only +0c..+74, +e9 and +ea.
        alignas(16) char scratch[0xf0];
        memcpy(scratch,root,sizeof(scratch));
        memset(scratch,0,sizeof(void*));
        ((void(*)(void*,const Vec3f*,const Quat4f*,const Vec3f*))(g_base+OFF_NODE_SET_TRS_LOCAL))(
            scratch,&pos,&rot,&a.tween_scale);
        ((void(*)(void*))(g_base+0x1bc4aa4))(scratch);
        rootMatrix=at<Mat>(scratch,0x38);
    }
    auto def=at<void*>(model,0x40);
    for(unsigned i=0;i<slots.count;i++) {
        auto* slot=slots.begin+0x78*i;
        auto* mi=slots.active(slot); if(!mi) continue;
        auto* md=at<char*>(mi,0x10);
        auto* data=at<char*>(mi,0x50);
        auto* node=at<char*>(slot,0x68);
        if(!md || md[8] || !data || !node) return false;
        auto** parts=at<char**>(md,0x10);
        unsigned n=at<unsigned>(md,0xc);
        if(!parts || !n || n>4-c.count) return false;
        for(unsigned j=0;j<n;j++) {
            auto* part=parts[j];
            auto* state=data+0xb8*j;
            if(!part || !at<unsigned>(part,0x40) || !state[0] || !(state[0xae]&0x80)) return false;
            char* gi=state+0x18;
            auto* g=at<char*>(gi,0x58);
            Material m{};
            if(!g || !g[0x3a] || !material(g,at<char*>(gi,0x10),m,false)) return false;
            auto* reg=asset(asset_id(def,slots.lod,i,part,m.key));
            if(!reg || !reg->batch) return false;
            auto& b=batches[reg->batch];
            if(!b.vao || b.blocked || b.traffic || b.geom!=g || b.pass!=m.p || b.len!=m.length ||
               at<unsigned>(gi,4) || (at<unsigned>(gi,8) && at<unsigned>(gi,8)!=b.indices)) return false;
            auto& out=c.part(index,c.count++);
            out.matrix=rootMatrix;
            if(!world(root,node,part,out.matrix,bindings[reg->binding],false)) return false;
            if(!finite_data((char*)&out.matrix,64) || !finite_data(m.b,m.length)) return false;
            if(c.nativePose) {
                Mat native{};
                a8audit::Part source{node,part,slots.lod,true,i,j};
                if(!a8audit::build_matrix(source,native.x) || memcmp(&native,&out.matrix,64)) return false;
            }
            out.batch=reg->batch; out.data=m.b; out.state=state;
            auto& bind=bindings[reg->binding];
            if(cacheable && c.count<=2 && n<=2 && bind.count<=HotPart::Depth && b.generation) {
                auto& p=factors[c.count-1][index];
                auto* cursor=node;
                for(unsigned l=bind.count;l;l--) {
                    if(cursor!=node && at<void*>(cursor,0)!=model) cacheable=false;
                    p.local[l-1]=at<Mat>(cursor,0x38);
                    cursor=at<char*>(cursor,0xd8);
                }
                p.binding=reg->binding;
                Mat proof=p.transform(jet_trs(pos,rot,a.tween_scale));
                if(cursor!=root || memcmp(&proof,&out.matrix,64)) cacheable=false;
                p.nodeVersion=at<unsigned>(node,0x28);
                p.node=node; p.mi=mi; p.mesh=md; p.part=part; p.live=at<char*>(gi,0x10);
                p.slot=i; p.sub=j; p.parts=n; p.batch=out.batch; p.generation=b.generation;
                auto* block=paint[c.count-1][index];
                memcpy(block,m.b,b.len);
                out.data=block;
            } else cacheable=false;
        }
    }
    if(cacheable && c.count) {
        h={model,def,root,slots.begin,at<unsigned>(model,0xa0),slots.lod,slots.count,
           c.count,g_roster_epoch,a.visual_epoch,a.paint_epoch,frame,frame};
    }
    return c.count!=0;
}
static void sync_back(AiSlot& a) {
    if(!a.instanced_last) return;
    a.instanced_last=false;
    auto* v=a.vis_cached;
    bool is_bike=false;
    if (!v || !entity_is_live(a.racer) || !matches_inst_visual(a,true,&is_bike)) { a.refresh_transform=true; return; }
    if(!protected_racer(a.racer) && !racer_is_physical(a.racer) && a.tween_valid==2 &&
       g_frame_ecfg.vis_rail_tween && visible_rail_div(a,g_frame_ecfg)>1 && !a.refresh_transform)
        apply_rail_tween(v,a);
    // A queued refresh is handled by allow_render, including its keyframe.
    else if(orig_CarVisXform && (!a.refresh_transform || protected_racer(a.racer) ||
            !g_queue_active || !a.selected_for_render || !a.visible_this_pass))
        orig_CarVisXform(v,false);
    auto* m=at<char*>(v,0x40);
    auto* root=m?at<char*>(m,0x70):nullptr;
    if(root && !at<void*>(root,0xd8))
        ((void(*)(void*))(g_base+OFF_NODE_UPDATE_WORLD_MAT))(root);
    if(root && at<void*>(root,0xd0))
        ((void(*)(void*,void*))(g_base+OFF_MODEL_UPDATE_NODE_HIER))(m,root);
    if(is_bike) sync_bike_rider_hierarchy(v);
}
static bool anyPrevious;
static void release_previous(void* level) {
    if(!anyPrevious) return;
    prepared=anyPrevious=false;
    rebuild_live_entities(level);
    refresh_focused_racer();
    for(int i=0;i<g_ai_count;i++) if(g_ai[i].instanced_last) sync_back(g_ai[i]);
}
static void prepare(void* level) {
    prepared=false;
    const bool carVT=at<uintptr_t>((void*)g_base,0x27e1390+0x100)==g_base+OFF_CAR_ENTITY_RENDER &&
        at<uintptr_t>((void*)g_base,0x27e05f8+0x100)==g_base+OFF_BIKE_ENTITY_RENDER;
    const bool ready=carVT && racerEnabled && armed && collecting && !st.finished && !st.planned &&
        !at<unsigned char>(level,0x173) && g_inst_eye_valid;
    if(!ready && racerEnabled && collecting && g_inst_eye_valid && !st.planned && !st.finished)
        for(int i=0;i<g_ai_count;i++) st.eligible+=available(g_ai[i]);
    if(!ready && !anyPrevious) return;
    uint64_t ts=now_us();
    anyPrevious=false;
    if(ready) {
        // Keyframe ticks stay native. Sample GI/materials at the existing
        // 1/8 cadence even if their phase never coincides with a keyframe.
        auto* gfx=at<char*>((void*)g_base,OFF_GLOBAL_GFX_SETTINGS);
        const bool lights=gfx && orig_CarVisUpdateLight;
        if(lights) for(int i=0;i<g_ai_count;i++) {
            auto& a=g_ai[i];
            if(((g_sim_tick+a.ordinal)&7u) || a.refresh_transform) continue;
            auto& c=candidates[i];
            c.checked=available(a,&c.nativePose);
            c.epoch=a.visual_epoch;
            if(!c.checked) continue;
            auto* model=at<char*>(a.vis_cached,0x40);
            if(model && at<unsigned>(model,0x20)!=1) {
                // The index and 1/8 phase have already been established.
                // Preserve all native GI side effects on the game thread.
                a.light_inited=1;
                ++a.paint_epoch;
                orig_CarVisUpdateLight(a.vis_cached,at<unsigned>(gfx,0x74));
            }
        }
        uint64_t lightEnd=now_us();
        g_prof_light_us+=lightEnd-ts;
        struct alignas(64) Counts { unsigned hit,eligible,attempt; };
        Counts totals[a8mt::MAX_THREADS]={};
        auto range=[&](int tid,int lo,int hi) {
            auto& sum=totals[tid];
            for(int i=lo;i<hi;i++) {
                // Warm only live racer fields. Cached engine-owned pointers
                // cannot be preloaded before their owners have been checked.
                if(i+12<hi) {
                    auto& next=g_ai[i+12];
                    if(next.selected_for_render && next.visible_this_pass && next.racer) {
                        __builtin_prefetch(next.racer);
                        __builtin_prefetch((char*)next.racer+0x1b0);
                        __builtin_prefetch((char*)next.racer+0x490);
                    }
                }
                auto& c=candidates[i];
                auto& a=g_ai[i];
                c.count=0; c.committed=false;
                const bool sampled=lights && !a.refresh_transform && !((g_sim_tick+a.ordinal)&7u);
                if(sampled ? (!c.checked || c.epoch!=a.visual_epoch) : !available(a,&c.nativePose)) {
                    hot[i].n=0;
                    continue;
                }
                c.epoch=a.visual_epoch;
                c.paintEpoch=a.paint_epoch;
                ++sum.eligible;
                if(a.refresh_transform || a.rail_stepped) continue;
                ++sum.attempt;
                if(!prepare_one(c,a,i,sum.hit)) c.count=0;
            }
        };
        if(g_frame_ecfg.mt_worker_enabled) a8mt::parallel_for(g_ai_count,32,range);
        else range(0,0,g_ai_count);
        for(auto& sum:totals) {
            st.eligible+=sum.eligible; st.cacheHits+=sum.hit;
            st.cacheMiss+=sum.attempt-sum.hit;
        }
        st.mt+=now_us()-lightEnd;
        prepared=true;
    }
    const unsigned keep=cameraMode==CameraMode::Free ? 4u : 1u;
    unsigned anchors=0;
    for(int i=0;i<g_ai_count;i++) {
        auto& c=candidates[i];
        if(ready && c.count) {
            // A handful of ordinary draws supply THIS frame's camera.
            if(anchors++<keep || (unsigned(i)+frame)%256==0) c.count=0;
            else { anyPrevious=true;continue; }
        }
        if(g_ai[i].instanced_last) sync_back(g_ai[i]);
    }
    st.prep+=now_us()-ts;
    st.scan=st.prep-st.mt;
}
static bool skip_tween(int i) { return prepared && candidates[i].count; }
static bool route(int i) {
    if(!skip_tween(i)) return false;
    auto& c=candidates[i];
    if(c.committed) return true;
    if(c.epoch!=g_ai[i].visual_epoch || c.paintEpoch!=g_ai[i].paint_epoch ||
       st.parts+c.count>MaxParts || st.planned>=MaxCars) { sync_back(g_ai[i]);return false; }
    c.committed=true;
    st.nativePose+=c.nativePose;
    backup[st.planned++]=i;
    g_ai[i].instanced_last=true;
    if(!g_ai[i].rendered) {g_ai[i].rendered=true; ++g_rendered;}
    st.parts+=c.count;
    // Reserve an unambiguous per-batch offset in native entity order.
    // Workers later scatter without shared cursors, locks or atomics.
    for(unsigned j=0;j<c.count;j++) {
        auto& part=c.part(i,j);
        part.rank=batches[part.batch].count++;
    }
    return true;
}
static void upload() {
    if(!prepared || !st.planned) return;
    uint64_t ts=now_us();
    unsigned byPipe[MaxPipe]={},sum=0;
    for(unsigned i=1;i<=nb;i++) if(batches[i].count && !batches[i].traffic) ++byPipe[batches[i].pipe];
    for(unsigned& n:byPipe) { unsigned t=n; n=sum; sum+=t; }
    st.batches=sum;
    for(unsigned i=1;i<=nb;i++) if(batches[i].count && !batches[i].traffic) order[byPipe[batches[i].pipe]++]=i;
    unsigned offset=0;
    for(unsigned j=0;j<sum;j++) {
        auto& b=batches[order[j]];
        b.start=b.cursor=offset; offset+=b.count;
    }
    auto* global=at<char**>((void*)g_base,0x28c35a8);
    const unsigned stamp=global && *global?at<unsigned>(*global,0xf8):0;
    bool stale[a8mt::MAX_THREADS]={};
    auto scatter=[&](int tid,int lo,int hi) {
        for(int k=lo;k<hi;k++) {
            unsigned index=backup[k];
            auto& c=candidates[index];
            // A later native entity callback may have replaced this car.
            // Never stamp its previous MeshInstance or pack a stale block.
            auto& a=g_ai[index];
            if(!a.racer || a.visual_epoch!=c.epoch || a.paint_epoch!=c.paintEpoch) {
                stale[tid]=true;
                continue;
            }
            for(unsigned j=0;j<c.count;j++) {
                const auto& d=c.part(index,j);
                const auto& b=batches[d.batch];
                if(b.traffic || d.rank>=b.count || b.start+d.rank>=MaxParts ||
                   b.len>sizeof(Instance::block)) { stale[tid]=true; continue; }
                pack_instance(packed[b.start+d.rank],d.matrix,d.data,b.len);
                // Native state belongs to this MeshInstance. The stamp
                // is naturally aligned and identical for shared aliases.
                if(stamp) __atomic_store_n((unsigned*)(d.state+0xb4),stamp,__ATOMIC_RELAXED);
            }
        }
    };
    if(g_frame_ecfg.mt_worker_enabled) a8mt::parallel_for(st.planned,128,scatter);
    else scatter(0,0,st.planned);
    auto packedAt=now_us();
    st.pack+=packedAt-ts;
    bool valid=offset==st.parts;
    for(bool changed:stale) if(changed) valid=false;
    bool ok=valid && upload_instances(vbo,offset);
    if(!ok) {
        // Still inside RenderEntityQueue, so use the full native path.
        st.reason=1; st.fallback=st.planned; prepared=false;
        for(unsigned j=0;j<st.planned;j++) {
            auto& a=g_ai[backup[j]];
            if(!a.racer) continue;
            sync_back(a);
            const uintptr_t rfn=(at<uintptr_t>(a.racer,0)==g_base+0x27e05f8)
                ? (g_base+OFF_BIKE_ENTITY_RENDER) : (g_base+OFF_CAR_ENTITY_RENDER);
            ((void(*)(void*))rfn)(a.racer);
        }
        st.planned=st.batches=0;
        abortFrame=true;
    }
    auto end=now_us();
    st.up+=end-packedAt;
    st.prep+=end-ts;
}
// GT rollback after native opaque dispatch. Submit whole models into the
// now empty primary queue, not Scene::AddObject for a future frame.
static unsigned replay_native(unsigned* ids,unsigned n) {
    if(!renderer || !orig_ModelRender || !at<uint8_t>(renderer,0x2e1)) {
        st.trafDrops=st.trafPlanned;
        return 0;
    }
    unsigned done=0;
    bool prev=collecting; collecting=false;
    for(unsigned j=0;j<n;j++) {
        auto& a=g_ai[ids[j]];
        sync_back(a);
        void* model=a.vis_cached?at<void*>(a.vis_cached,0x40):nullptr;
        if(!model) continue;
        auto count=vector_size(renderer,0x33d0);
        orig_ModelRender(model);
        if(vector_size(renderer,0x33d0)>=count+candidates[ids[j]].count) ++done;
    }
    for(unsigned j=0;j<st.trafPlanned;j++) {
        const auto& t=trafficCars[j];
        auto count=vector_size(renderer,0x33d0);
        orig_ModelRender(t.model);
        if(vector_size(renderer,0x33d0)>=count+t.count) ++done;
        else ++st.trafDrops;
    }
    collecting=prev;
    return done;
}
} // namespace InstancedCarRenderer
