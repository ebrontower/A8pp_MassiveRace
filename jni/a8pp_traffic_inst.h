#pragma once
// Included inside a8car. Traffic is resolved AFTER scene culling, later
// than the racer upload. Use a second stream so no in-flight racer bytes
// need to be reallocated or copied again.
// 618888..c0 stores (2794038 + 10) at [this]. Both 9ee6a0
// and TrafficPath::Render (620054) dispatch through this address point.
static constexpr uintptr_t TrafficCarVT=0x02794048, TrafficRenderSlot=0x100;
static constexpr unsigned MaxTraffic=4096, MaxTrafficParts=MaxTraffic*4;
static_assert(TrafficCarVT+TrafficRenderSlot==0x02794148);
static_assert(MaxTrafficParts<=MaxParts && MaxParts<=sizeof(packed)/sizeof(Instance));
static_assert(MaxParts*sizeof(Instance)<=0x7fffffff);
static char* trafficRejectItem;
static GLuint lastTrafficReject;
static void dump_uniforms(GLuint native,bool traffic) {
    GLint total=0;
    gl.GetProgramiv(native,GL_ACTIVE_UNIFORMS,&total);
    for(int i=0;i<total;i++) {
        char name[256]={}; GLint n=0; GLenum type=0;
        gl.GetActiveUniform(native,i,sizeof(name),nullptr,&n,&type,name);
        IC_LOG("program=%u traffic=%d uniform[%d/%d]=%s type=%x count=%d",native,traffic,i,total,name,type,n);
    }
}
struct TrafficRecord { void* model; unsigned first,count; };
struct TrafficPart { Instance value; char* state; unsigned batch; };
static TrafficRecord trafficCars[MaxTraffic];
static TrafficPart trafficParts[MaxTrafficParts];
static unsigned trafficOrder[MaxTrafficParts];
static bool trafficEnabled;
static char* trafficItem[MaxBatch];
static Asset* trafficProof[MaxBatch];
static uint64_t traffic_key(uint64_t key) { return mix(key,0x54524146464943ULL)|1; }
static bool upload_instances(GLuint buffer,unsigned n) {
    const unsigned limit=buffer==vbo ? MaxParts : buffer==trafficVbo ? MaxTrafficParts : 0;
    if(!buffer || !n || n>limit || gl.context()!=ctx) return false;
    GLint old=gl.get(GL_ARRAY_BUFFER_BINDING), bytes=0;
    const GLint size=sizeof(Instance)*n;
    gl.BindBuffer(GL_ARRAY_BUFFER,buffer);
    gl.BufferData(GL_ARRAY_BUFFER,size,packed,GL_STREAM_DRAW);
    gl.GetBufferParameteriv(GL_ARRAY_BUFFER,GL_BUFFER_SIZE,&bytes);
    gl.BindBuffer(GL_ARRAY_BUFFER,old);
    return size==bytes && gl.GetError()==GL_NO_ERROR;
}
static inline void pack_instance(Instance& out,const Mat& m,const char* data,unsigned len) {
    for(unsigned x=0;x<3;x++) for(unsigned y=0;y<4;y++) out.row[x][y]=m.x[4*y+x];
    memcpy(out.block,data,len);
    memset(out.block+len,0,sizeof(out.block)-len);
}
static bool finite_data(const char* ptr,unsigned len) {
    unsigned bad=0;
    for(unsigned j=0;j<len;j+=4) bad|=!isfinite(at<float>(ptr,j));
    return !bad;
}
struct TrafficTrace {
    unsigned calls,idle,disabled,finished,wrongVT,noModel;
};
static thread_local TrafficTrace trafficTrace;
static inline bool traffic_vptr(const void* car) {
    return car && at<uintptr_t>(car,0)==base+TrafficCarVT;
}
static void tag_traffic(void* car) {
    ++trafficTrace.calls;
    if(!collecting) { ++trafficTrace.idle; return; }
    if(!trafficEnabled) { ++trafficTrace.disabled; return; }
    if(st.finished) { ++trafficTrace.finished; return; }
    if(!traffic_vptr(car)) { ++trafficTrace.wrongVT; return; }
    // Capture physical/wreck state before the shimmer hook can briefly
    // clear +f2. Recheck the live flags once Scene dispatches the model.
    if(auto model=at<void*>(car,0x2d0)) {
        ++st.trafTagged;
        bool native=at<uint8_t>(car,0xf2) || at<uint8_t>(car,0xf4);
        a8audit::mark_traffic(native?nullptr:car,model);
    } else ++trafficTrace.noModel;
}
static bool traffic_safe(void* car,void* model) {
    return traffic_vptr(car) &&
        !at<uint8_t>(car,0xf2) && !at<uint8_t>(car,0xf4) &&
        at<void*>(car,0x2d0)==model;
}
static bool traffic_model(void* model, void(*origRender)(void*)=nullptr) {
    if(!collecting || !trafficEnabled || st.finished || !a8audit::current ||
       !a8audit::current->traffic || a8audit::current->model!=model) return false;
    ++st.trafTotal;
    if(!traffic_safe(a8audit::current->trafficCar,model)) { ++st.trafPhysical; return false; }
    // +2d8 only requests a separate Scene pass. That pass always goes
    // through the original model renderer, including shadows/reflections.
    if(!armed || abortFrame || st.trafPlanned>=MaxTraffic ||
       (at<unsigned>((void*)base,0x28d90f0)&5)!=5) { ++st.trafGate; return false; }
    a8audit::Slots slots{};
    auto root=at<char*>(model,0x70);
    if(!root || at<void*>(root,0xd8) || !a8audit::slots_for(model,slots) ||
       !slots.count || slots.count>128) { ++st.trafShape; return false; }
    main_scene();
    if(!renderer || !at<uint8_t>(renderer,0x2e1)) { ++st.trafGate; return false; }
    const unsigned tags=at<unsigned>(renderer,0x25c);
    if(!tags || (st.activeTags && tags!=st.activeTags)) { ++st.trafGate; return false; }
    unsigned first=st.trafParts,n=0;
    bool hasNativePart=false;
    char* takenStates[8]={};
    auto* def=at<void*>(model,0x40);
    for(unsigned i=0;i<slots.count;i++) {
        auto* slot=slots.begin+0x78*i;
        char* mi=slots.active(slot);
        if(!mi) continue;
        auto md=at<char*>(mi,0x10), data=at<char*>(mi,0x50), node=at<char*>(slot,0x68);
        if(!md || md[8] || !data || !node) { ++st.trafShape; return false; }
        unsigned count=at<unsigned>(md,0xc);
        auto** parts=at<char**>(md,0x10);
        if(!parts || !count || count>128) { ++st.trafShape; return false; }
        for(unsigned j=0;j<count;j++) {
            auto part=parts[j],state=data+0xb8*j,gi=state+0x18;
            // Native 1bba6f4..758 skips disabled/hidden parts at this LOD.
            if(!part) return false;
            if(!at<unsigned>(part,0x40) || !state[0] || !(state[0xae]&0x80)) continue;
            auto g=at<char*>(gi,0x58),live=at<char*>(gi,0x10);
            Material m{};
            if(!g || !g[0x3a] || !material(g,live,m,true)) {
                // Non-carpaint parts (e.g. glass.xml windows/lights) stay on the native
                // transparent/opaque path while opaque carpaint body parts are instanced.
                hasNativePart=true;
                continue;
            }
            if(n>=8 || first+n>=MaxTrafficParts) {
                ++st.trafFlags; return false;
            }
            auto reg=asset(asset_id(def,slots.lod,i,part,traffic_key(m.key)));
            if(!reg || !reg->batch) { ++st.trafWaiting;return false; }
            auto& b=batches[reg->batch];
            if(!b.traffic || !b.vao || b.blocked || reg->verified!=b.generation ||
               b.geom!=g || b.pass!=m.p ||
               b.len!=m.length || at<unsigned>(gi,4) ||
               (at<unsigned>(gi,8) && at<unsigned>(gi,8)!=b.indices) ||
               !(tags&b.requiredTag) || (tags&b.excludedTag) ||
               !(tags&at<unsigned>(live,0x144))) { ++st.trafWaiting;return false; }
            // Resolve the live animation exactly as 1bba848/868 does.
            // Check the root-to-slot product against node world + pivot.
            ((void(*)(void*))(base+0x1bbc5fc))(node);
            Mat w=at<Mat>(root,0x78),native{};
            a8audit::Part p{node,part,slots.lod,true,i,j};
            if(!a8audit::build_matrix(p,native.x) ||
               !world(root,node,part,w,bindings[reg->binding],false) ||
               memcmp(w.x,native.x,64) || !finite_data((char*)&w,64) ||
               !finite_data(m.b,m.length)) { ++st.trafMatrix;return false; }
            takenStates[n]=state;
            TrafficPart& out=trafficParts[first+n++];
            pack_instance(out.value,w,m.b,m.length);
            out.batch=reg->batch; out.state=state;
        }
    }
    if(!n) {
        if(hasNativePart) ++st.trafMaterial;
        return false;
    }
    if(hasNativePart && !origRender) return false;
    ++st.trafEligible;
    // Keep one native traffic reference each frame for live shader, VP
    // and GL state. No count/stream writes become visible before commit.
    if(!st.trafAnchors++) return false;
    st.activeTags=tags;
    trafficCars[st.trafPlanned++]={model,first,n};
    for(unsigned k=first;k<first+n;k++) {
        unsigned id=trafficParts[k].batch;
        if(!batches[id].count++) trafficOrder[st.trafBatches++]=id;
    }
    st.trafParts+=n;
    if(hasNativePart) {
        // Render only the remaining non-carpaint parts (e.g. glass windows) natively
        // while keeping the instanced carpaint body parts disabled for this call.
        for(unsigned k=0;k<n;k++) takenStates[k][0]=0;
        auto* savedCur=a8audit::current;
        a8audit::current=nullptr;
        origRender(model);
        a8audit::current=savedCur;
        for(unsigned k=0;k<n;k++) takenStates[k][0]=1;
    }
    return true;
}
static bool upload_traffic() {
    if(!st.trafPlanned) return true;
    if(gl.context()!=ctx || st.batches+st.trafBatches>MaxBatch ||
       st.trafParts>MaxTrafficParts || st.trafBatches>st.trafParts) return false;
    if(!trafficVbo) gl.GenBuffers(1,&trafficVbo);
    if(!trafficVbo || trafficVbo==vbo) return false;
    unsigned off=0;
    for(unsigned i=0;i<st.trafBatches;i++) {
        unsigned id=trafficOrder[i];
        auto& b=batches[id];
        if(!b.traffic || !b.vao || b.blocked || !b.count ||
           b.count>st.trafParts-off) return false;
        order[st.batches+i]=id;
        b.cursor=b.start=off; off+=b.count;
    }
    if(off!=st.trafParts) return false;
    unsigned stamp=at<unsigned>(renderer,0xf8);
    for(unsigned i=0;i<off;i++) {
        auto& t=trafficParts[i];
        auto& b=batches[t.batch];
        if(b.cursor>=b.start+b.count || b.cursor>=off) return false;
        packed[b.cursor++]=t.value;
        memcpy(t.state+0xb4,&stamp,4);
    }
    // Racer stream was consumed synchronously by BufferData before
    // Scene::RenderPass. Only its CPU staging buffer is shared here.
    return upload_instances(trafficVbo,off);
}
