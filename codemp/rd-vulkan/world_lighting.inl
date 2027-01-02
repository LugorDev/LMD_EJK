// CPU light transport for the Vulkan preview. The static scene is independent
// of the draw list and the camera frustum. All coordinates are in map units.
#include <algorithm>
#include <vector>
#include <limits>
#include <future>
#include <chrono>
#include "vk_sprite_clock.h"
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define LMD_SPLIT_SSE2
#endif
namespace WorldLight {
struct Vec {
    float x,y,z;
    float at(int i) const {return i==0?x:i==1?y:z;}
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float f)const{return {x*f,y*f,z*f};}
    Vec operator*(Vec b)const{return {x*b.x,y*b.y,z*b.z};}
};
static Vec load(const float *p){return {p[0],p[1],p[2]};}
static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static Vec unit(Vec v){return v*(1.f/sqrtf(fmaxf(dot(v,v),1.e-14f)));}
static Vec low(Vec a,Vec b){return {fminf(a.x,b.x),fminf(a.y,b.y),fminf(a.z,b.z)};}
static Vec high(Vec a,Vec b){return {fmaxf(a.x,b.x),fmaxf(a.y,b.y),fmaxf(a.z,b.z)};}
struct Tri {
    Vec a,b,c,albedo;
    float center(int n)const{return (a.at(n)+b.at(n)+c.at(n))/3.f;}
};
struct Node {
    Vec lo,hi;
    int first,last,left,right,axis;
};
struct Tree {
    std::vector<Tri> tris;
    std::vector<Node> nodes;
    int build(int begin,int end) {
        int id=int(nodes.size());
        Vec lo=tris[begin].a,hi=lo;
#ifdef LMD_SPLIT_SSE2
        // The build revisits every face at each tree level. Track all three
        // coordinates together and never load beyond the end of a Vec.
        auto xyz=[](const Vec &p){return _mm_setr_ps(p.x,p.y,p.z,0.f);};
        __m128 lower=xyz(lo),upper=lower;
        for(int i=begin;i<end;i++) {
            const Tri &t=tris[i];
            const __m128 a=xyz(t.a),b=xyz(t.b),c=xyz(t.c);
            lower=_mm_min_ps(lower,_mm_min_ps(a,_mm_min_ps(b,c)));
            upper=_mm_max_ps(upper,_mm_max_ps(a,_mm_max_ps(b,c)));
        }
        alignas(16) float l[4],h[4];
        _mm_store_ps(l,lower); _mm_store_ps(h,upper);
        lo=load(l);hi=load(h);
#else
        for(int i=begin;i<end;i++) {
            const Tri &t=tris[i];
            lo=low(lo,low(t.a,low(t.b,t.c)));
            hi=high(hi,high(t.a,high(t.b,t.c)));
        }
#endif
        nodes.push_back({lo,hi,begin,end,-1,-1,0});
        if(end-begin>8) {
            Vec d=hi-lo;
            int k=d.x>d.y?0:1;
            if(d.z>d.at(k)) k=2;
            int mid=begin+(end-begin)/2;
            std::nth_element(tris.begin()+begin,tris.begin()+mid,tris.begin()+end,
                [k](const Tri&a,const Tri&b){return a.center(k)<b.center(k);});
            int l=build(begin,mid),r=build(mid,end);
            nodes[id].left=l; nodes[id].right=r; nodes[id].axis=k;
        }
        return id;
    }
    const Tri *trace(Vec p,Vec d,float &distance,bool any=false) const {
        if(nodes.empty()) return nullptr;
        Vec inv={1.f/(fabsf(d.x)<1.e-8f?1.e-8f:d.x),1.f/(fabsf(d.y)<1.e-8f?1.e-8f:d.y),1.f/(fabsf(d.z)<1.e-8f?1.e-8f:d.z)};
        int stack[48],n=1;
        stack[0]=0;
        const Tri *hit=nullptr;
        while(n) {
            const Node &node=nodes[stack[--n]];
            // The reciprocal is finite even on axis-aligned rays. Select
            // the near and far slabs directly for the common finite case.
            const Vec a=(node.lo-p)*inv,b=(node.hi-p)*inv;
            float enter=0.f,leave=distance;
            for(int axis=0;axis<3;++axis) {
                const float x=a.at(axis),y=b.at(axis);
                const float nearT=x<y?x:y,farT=x<y?y:x;
                enter=nearT>enter?nearT:enter;
                leave=farT<leave?farT:leave;
            }
            if(enter>leave)continue;
            if(node.left>=0) {
                // Visit the nearer child first so its hit prunes the far side.
                bool forward=d.at(node.axis)>=0;
                stack[n++]=forward?node.right:node.left;
                stack[n++]=forward?node.left:node.right;
                continue;
            }
            for(int i=node.first;i<node.last;i++) {
                const auto &t=tris[i];
                Vec e=t.b-t.a,f=t.c-t.a,h=cross(d,f);
                float det=dot(e,h);
                if(fabsf(det)<1.e-7f)continue;
                Vec s=p-t.a;
                float u=dot(s,h)/det;
                if(u<0 || u>1)continue;
                Vec q=cross(s,e);
                float v=dot(d,q)/det;
                if(v<0 || v+u>1)continue;
                float z=dot(f,q)/det;
                if(z>0.15f && z<distance){if(any)return &t;hit=&t; distance=z;}
            }
        }
        return hit;
    }
};
static Vec reflectance(const shader_t *sh) {
    for(int i=0;i<sh->numUnfoggedPasses;i++) {
        const shaderStage_t *s=sh->stages[i];
        if(!s || s->bundle[0].isLightmap || !s->bundle[0].image[0]) continue;
        const byte *c=s->bundle[0].image[0]->diffuseMean;
        if(c[0]+c[1]+c[2]>0)
            return Vec{float(c[0]),float(c[1]),float(c[2])}*(0.78f/255.f)+Vec{.05f,.05f,.05f};
    }
    switch(sh->surfaceFlags&MATERIAL_MASK) {
    case MATERIAL_SOLIDMETAL: case MATERIAL_HOLLOWMETAL: return {.26f,.29f,.33f};
    case MATERIAL_ROCK: case MATERIAL_DIRT: return {.44f,.34f,.23f};
    default:return {.4f,.4f,.4f};
    }
}
static void geometry(Tree &dst,const bmodel_t &model,const refEntity_t *entity,bool waterOnly=false) {
    const size_t cap=entity?64000:1500000;
    auto transform=[entity](Vec v){
        if(!entity)return v;
        return load(entity->origin)+load(entity->axis[0])*v.x+load(entity->axis[1])*v.y+load(entity->axis[2])*v.z;
    };
    for(int i=0;i<model.numSurfaces && dst.tris.size()<cap;++i) {
        const auto &s=model.firstSurface[i];
        if(!s.data || !s.shader || s.shader->isSky)continue;
        if(waterOnly) {
            if(!(s.shader->contentFlags & CONTENTS_WATER) &&
               (s.shader->surfaceFlags & MATERIAL_MASK)!=MATERIAL_WATER)continue;
            if(*s.data==SF_FACE && ((const srfSurfaceFace_t *)s.data)->plane.normal[2]<0.55f)continue;
        } else if(s.shader->sort!=SS_OPAQUE)continue;
        Vec color=waterOnly ? Vec{} : reflectance(s.shader);
        auto add=[&](Vec a,Vec b,Vec c) {
            a=transform(a);b=transform(b);c=transform(c);
            Vec n=cross(b-a,c-a);
            if(!(dot(n,n)>1.e-9f) || !std::isfinite(dot(n,n)) || dst.tris.size()>=cap) return;
            if(waterOnly && n.z*n.z<0.36f*dot(n,n))return;
            dst.tris.push_back({a,b,c,color});
        };
        if(*s.data==SF_FACE) {
            const auto &f=*(const srfSurfaceFace_t *)s.data;
            auto idx=(const int *)((const byte*)&f+f.ofsIndices);
            for(int j=0;j+2<f.numIndices;j+=3,idx+=3)
                if((unsigned)idx[0]<(unsigned)f.numPoints && (unsigned)idx[1]<(unsigned)f.numPoints && (unsigned)idx[2]<(unsigned)f.numPoints)
                    add(load(f.points[idx[0]]),load(f.points[idx[1]]),load(f.points[idx[2]]));
        } else if(*s.data==SF_TRIANGLES) {
            const auto &t=*(const srfTriangles_t *)s.data;
            for(int j=0;j+2<t.numIndexes;j+=3) {
                auto k=t.indexes+j;
                if((unsigned)k[0]<(unsigned)t.numVerts && (unsigned)k[1]<(unsigned)t.numVerts && (unsigned)k[2]<(unsigned)t.numVerts)
                    add(load(t.verts[k[0]].xyz),load(t.verts[k[1]].xyz),load(t.verts[k[2]].xyz));
            }
        } else if(*s.data==SF_GRID) {
            const auto &g=*(const srfGridMesh_t *)s.data;
            for(int y=1;y<g.height;y++)for(int x=1;x<g.width;x++) {
                const auto *v=g.verts+(y-1)*g.width+x-1;
                Vec a=load(v[0].xyz),b=load(v[1].xyz),c=load(v[g.width].xyz),d=load(v[g.width+1].xyz);
                add(a,b,c);add(b,d,c);
            }
        }
    }
}

// Storage layout shared with world_light.glsl. Three nested orthographic maps
// use the same light basis. Values are world heights along the sun vector.
constexpr int side=12, layers=8, probes=side*side*layers, spacing=80;
constexpr int cells=512*512*2+1024*1024;
struct Four {Vec v;float w;};
struct Data {
    Four eye,right,down,forward,U,V,Z,grid,cascade[3],controls;
    Four previous[4];
    Four energy[probes][6];
    Four lampOrigin[2],lampTint[2];
    float lampDepth[2][256];
    float depth[cells];
    float water[256*256];
};
static_assert(sizeof(Four)==16 && sizeof(Data)==(16+probes*6+4)*16+(512+cells+256*256)*4,"world lighting ABI");
// The static cascade is identical until its origin or map changes. For each
// command buffer restore both the new caster footprints and the old ones
// that may still be visible in that particular buffer. Never read GPU memory.
struct ShadowRows {
    // One bit per 64 pixels. Disjoint caster groups should not force
    // uploads of the static terrain between them.
    unsigned short rows[1024]={};
    void mark(int y,int first,int last) {
        const unsigned end=1u<<((last>>6)+1);
        rows[y]|=(unsigned short)(end-(1u<<(first>>6)));
    }
};
struct ShadowUpload {
    ShadowRows current,previous[2];
    bool initialized[2]={};
    // CPU staging retains the preceding frame. Restore only tiles it
    // dirtied, before resetting current for the new dynamic casters.
    // GPU slots have a separate, potentially older set of dirty tiles.
    size_t copyBands(float *out,const float *src,int width,const ShadowRows *extra) const {
        size_t bytes=0;
        for(int y=0;y<width;y++) {
            unsigned bits=current.rows[y]|(extra?extra->rows[y]:0);
            int x=0;
            while(bits) {
                while(!(bits&1u)) { x+=64; bits>>=1; }
                const int first=x;
                do { x+=64;bits>>=1; } while(bits&1u);
                const int start=y*width+first;
                const size_t length=((std::min)(width,x)-first)*sizeof(float);
                memcpy(out+start,src+start,length);
                bytes+=length;
            }
        }
        return bytes;
    }
    void restore(float *out,const float *src,int width,bool refresh) const {
        if(refresh || width>1024 || (!initialized[0] && !initialized[1]))
            memcpy(out,src,size_t(width)*width*sizeof(float));
        else
            copyBands(out,src,width,nullptr);
    }
    void begin(bool rebuild) {
        memset(&current,0,sizeof(current));
        if(rebuild)initialized[0]=initialized[1]=false;
    }
    size_t copy(float *out,const float *src,int width,int slot) {
        const size_t full=size_t(width)*width*sizeof(float);
        if(unsigned(slot)>=2 || width>1024) {
            memcpy(out,src,full);
            return full;
        }
        size_t bytes=0;
        if(!initialized[slot]) {
            memcpy(out,src,full);
            initialized[slot]=true;
            bytes=full;
        } else {
            bytes=copyBands(out,src,width,&previous[slot]);
        }
        previous[slot]=current;
        return bytes;
    }
};
struct Split {
    int width=0,base=0;
    float scale=0,x=0,y=0;
    std::vector<float> z;
    void raster(float *target,Vec a,Vec b,Vec c,bool moving=false,const unsigned short *mask=nullptr,bool upper=false,ShadowRows *dirty=nullptr)const {
        // Reject out-of-range casters before the cascade transform.
        if((a.x<x && b.x<x && c.x<x) || (a.y<y && b.y<y && c.y<y))return;
        const float maxX=x+width*scale,maxY=y+width*scale;
        if((a.x>=maxX && b.x>=maxX && c.x>=maxX) ||
           (a.y>=maxY && b.y>=maxY && c.y>=maxY))return;
        int x0,x1,y0,y1;
#ifdef LMD_SPLIT_SSE2
        // Map A,B together and C separately without reading past a face.
        // Keep division in the same order as the scalar projection.
        const __m128 origin=_mm_setr_ps(x,y,x,y),pixel=_mm_set1_ps(scale);
        const __m128 half=_mm_set1_ps(.5f);
        const __m128 ab=_mm_sub_ps(_mm_div_ps(_mm_sub_ps(
            _mm_setr_ps(a.x,a.y,b.x,b.y),origin),pixel),half);
        const __m128 cc=_mm_sub_ps(_mm_div_ps(_mm_sub_ps(
            _mm_setr_ps(c.x,c.y,c.x,c.y),origin),pixel),half);
        const __m128 bb=_mm_movehl_ps(ab,ab);
        const __m128 lo=_mm_min_ps(ab,_mm_min_ps(bb,cc));
        const __m128 hi=_mm_max_ps(ab,_mm_max_ps(bb,cc));
        const __m128 zero=_mm_setzero_ps();
        const __m128i last=_mm_cvttps_epi32(_mm_min_ps(_mm_set1_ps(float(width-1)),hi));
        // No integer pixel center on either axis means zero possible samples.
        if((_mm_movemask_ps(_mm_and_ps(_mm_cmpge_ps(hi,zero),
            _mm_cmple_ps(lo,_mm_cvtepi32_ps(last))))&3)!=3)return;
        const __m128 left=_mm_max_ps(zero,lo);
        const __m128i first=_mm_cvttps_epi32(left);
        const __m128i start=_mm_sub_epi32(first,_mm_castps_si128(
            _mm_cmplt_ps(_mm_cvtepi32_ps(first),left)));
        x0=_mm_cvtsi128_si32(start); y0=_mm_cvtsi128_si32(_mm_srli_si128(start,4));
        x1=_mm_cvtsi128_si32(last); y1=_mm_cvtsi128_si32(_mm_srli_si128(last,4));
        alignas(16) float xy[4],third[4];
        _mm_store_ps(xy,ab); _mm_store_ps(third,cc);
        a.x=xy[0];a.y=xy[1];b.x=xy[2];b.y=xy[3];c.x=third[0];c.y=third[1];
#else
        auto map=[this](Vec v){return Vec{(v.x-x)/scale-.5f,(v.y-y)/scale-.5f,v.z};};
        a=map(a);b=map(b);c=map(c);
        if(!shadowSpan(a.x,b.x,c.x,width,x0,x1) || !shadowSpan(a.y,b.y,c.y,width,y0,y1))return;
#endif
        Vec e=b-a,f=c-a;
        float area=e.x*f.y-e.y*f.x;
        if(!std::isfinite(area) || fabsf(area)<1.e-7f)return;
        float du=f.y/area,dv=-e.y/area;
        for(int j=y0;j<=y1;j++) {
            float u=(x0-a.x)*du-(j-a.y)*f.x/area;
            float v=(x0-a.x)*dv+(j-a.y)*e.x/area;
            if(dirty && width<=1024)dirty->mark(j,x0,x1);
            float *row=target+j*width;
            for(int i=x0;i<=x1;i++,u+=du,v+=dv)
                if(u>=-1.e-5f && v>=-1.e-5f && u+v<=1.00001f)
                    {
                    if(mask) {
                        // Lower triangle starts at the bottom left, upper at top right.
                        int col=int(Com_Clamp(0,15,16*(upper?1-u:u)));
                        int rowIndex=int(Com_Clamp(0,15,16*(upper?v:1-v)));
                        if(!(mask[rowIndex]&(1u<<col)))continue;
                    }
                    float depth=a.z+u*e.z+v*f.z;
                    if(depth<=row[i])continue;
                    // Low mantissa bit marks additional blockers absent from baked lightmaps.
                    unsigned bits;
                    memcpy(&bits,&depth,sizeof(bits));
                    bits=(bits&~1u)|unsigned(moving);
                    memcpy(row+i,&bits,sizeof(bits));
                }
        }
    }
};
// A small view-space reciprocal depth mask for translucent world water.
// Reuse the shadow rasterizer: greater 1/z means the nearest water surface.
// Clip at the near plane before division, including triangles straddling
// the eye. No mesh pointers survive a map change.
static void waterMask(Data &data,const std::vector<Tri> &surfaces,float scaleX,float scaleY) {
    std::fill_n(data.water,256*256,0.f);
    Split mask;
    mask.width=256;
    mask.scale=1.f;
    auto view=[&](Vec p) {
        const Vec d=p-data.eye.v;
        return Vec{dot(d,data.right.v),dot(d,data.down.v),dot(d,data.forward.v)};
    };
    auto project=[&](Vec p) {
        const float iz=1.f/p.z;
        return Vec{128.f*(1.f+p.x*iz*scaleX),128.f*(1.f+p.y*iz*scaleY),iz};
    };
    for(const auto &t:surfaces) {
        if(data.eye.v.z<=(std::min)(t.a.z,(std::min)(t.b.z,t.c.z)))continue;
        const Vec in[]={view(t.a),view(t.b),view(t.c)};
        Vec clipped[4];
        int n=0;
        for(int i=0;i<3;i++) {
            Vec a=in[i],b=in[(i+1)%3];
            if(a.z>=2.f)clipped[n++]=a;
            if((a.z>=2.f)!=(b.z>=2.f)) {
                Vec hit=a+(b-a)*((2.f-a.z)/(b.z-a.z));
                hit.z=2.f;
                clipped[n++]=hit;
            }
        }
        for(int i=2;i<n;i++)
            mask.raster(data.water,project(clipped[0]),project(clipped[i-1]),project(clipped[i]));
    }
}
// Static BSP water is immutable for one Transport lifetime. Only the
// projection controls the depth mask. Leave animation time out of the key.
struct WaterView {
    struct Key { Vec eye,right,down,forward; float sx,sy; };
    static_assert(sizeof(Key)==14*sizeof(float),"water view key has padding");
    Key key={};
    bool valid=false, covered=false;
    bool refresh(Data &data,const std::vector<Tri> &surfaces,float sx,float sy) {
        const Key now={data.eye.v,data.right.v,data.down.v,data.forward.v,sx,sy};
        if(valid && !memcmp(&now,&key,sizeof(Key)))return covered;
        key=now;
        valid=true;
        waterMask(data,surfaces,sx,sy);
        covered=std::any_of(data.water,data.water+256*256,[](float z){return z>0;});
        return covered;
    }
};
// Immutable during probe tracing. Keep original light order and division
// rounding so worker count and blade movement cannot change the result.
struct ProbeLights {
    struct Light {
        Vec origin,edge,color;
        float radius2,edge2;
        bool ceiling;
    };
    Light list[MAX_REAL_DLIGHTS];
    int count=0;
    void prepare(const dlight_t *lights,int n) {
        count=0;
        for(int i=0;i<n && count<MAX_REAL_DLIGHTS;i++) {
            const auto &l=lights[i];
            if(!(l.radius>0))continue;
            auto &dst=list[count++];
            dst.origin=load(l.origin);
            dst.color=load(l.color);
            dst.radius2=l.radius*l.radius;
            dst.ceiling=l.ceiling;
            dst.edge2=0;
            if(l.linear) {
                dst.edge=load(l.origin2)-dst.origin;
                dst.edge2=fmaxf(1,dot(dst.edge,dst.edge));
            }
        }
    }
};
struct Probe {
    // Primary rays are fixed in the world. Store only static intersections;
    // a nearer door or prop is tested again for every refresh.
    struct Hit { const Tri *tri; float distance; bool sunKnown,shadowed; } primary[40]={};
    Vec pos={};
    bool valid=false;
    Four result[6]={};
    Vec extra[2][6]={};
};
// A downward ray has z=-1, so its hit parameter is axial depth in
// map units. The cache belongs to one map and follows lamp identities
// even when their distance order flips.
struct BeamCache {
    Vec origin={};
    float radius=0;
    float depth[256]={};
    static Vec ray(int i) {
        return {((i%16)-7.5f)*0.15625f,((i/16)-7.5f)*0.15625f,-1.f};
    }
    bool matches(Vec p,float r)const {
        return radius==r && origin.x==p.x && origin.y==p.y && origin.z==p.z;
    }
    void update(Vec p,float r,const Tree &world,const Tree &movers,float *out) {
        if(!matches(p,r)) {
            origin=p;radius=r;
            for(int i=0;i<256;i++) {
                depth[i]=radius;
                world.trace(origin,ray(i),depth[i]);
            }
        }
        memcpy(out,depth,sizeof(depth));
        if(movers.nodes.empty())return;
        for(int i=0;i<256;i++)movers.trace(origin,ray(i),out[i]);
    }
};
// Tree::build permutes the triangles. Keep the original order separately,
// both for exact comparisons and for the order-sensitive shadow raster.
struct MoverCache {
    Tree input;
    std::vector<Tri> original;
    bool refresh(Tree &tree) {
        const auto &v=input.tris;
        if(v.empty()) {
            original.clear();
            tree.nodes.clear();
            tree.tris.clear();
            return false;
        }
        if(original.size()==v.size() && !tree.nodes.empty() &&
           !memcmp(v.data(),original.data(),v.size()*sizeof(Tri)))return true;
        tree.nodes.clear();
        tree.tris=v;
        tree.build(0,int(v.size()));
        original.swap(input.tris);
        return false;
    }
};
// Nodes follow the world tree in preorder. Skipping a complete outside
// subtree preserves the original face order and pixel rounding for ties.
struct SunBounds {
    float x0,y0,x1,y1;
    int next,first,last;
};
static void indexSun(std::vector<SunBounds> &bounds,const std::vector<Node> &nodes,
                     const std::vector<Tri> &faces,int id) {
    const auto &n=nodes[id];
    auto &b=bounds[id];
    b.first=n.first;
    b.last=n.last;
    if(n.left<0) {
        Vec lo=faces[n.first].a,hi=lo;
        for(int i=n.first;i<n.last;i++) {
            const auto &t=faces[i];
            lo=low(lo,low(t.a,low(t.b,t.c)));
            hi=high(hi,high(t.a,high(t.b,t.c)));
        }
        b.x0=lo.x;b.y0=lo.y;b.x1=hi.x;b.y1=hi.y;
        b.next=id+1;
    } else {
        indexSun(bounds,nodes,faces,n.left);
        indexSun(bounds,nodes,faces,n.right);
        const auto &a=bounds[n.left],&c=bounds[n.right];
        b.x0=fminf(a.x0,c.x0);b.y0=fminf(a.y0,c.y0);
        b.x1=fmaxf(a.x1,c.x1);b.y1=fmaxf(a.y1,c.y1);
        b.next=c.next;
    }
}
static void rasterSun(Split &s,const std::vector<SunBounds> &bounds,const std::vector<Tri> &faces) {
    const float right=s.x+s.width*s.scale,top=s.y+s.width*s.scale;
    for(int id=0;id<int(bounds.size());) {
        const auto &b=bounds[id];
        if(!(b.x1<s.x || b.y1<s.y || b.x0>=right || b.y0>=top)) {
            if(b.last-b.first>32 && (b.x0<s.x || b.y0<s.y || b.x1>=right || b.y1>=top)) {
                ++id;
                continue;
            }
            for(int i=b.first;i<b.last;i++) {
                const auto &a=faces[i];
                s.raster(s.z.data(),a.a,a.b,a.c);
            }
        }
        id=b.next;
    }
}
// One in-flight static map per moving split. The job reads immutable CPU
// geometry only. It never uses Vulkan handles, scene data, or shader masks.
struct SunJob {
    std::future<Split> result;
    void drain() { if(result.valid())result.wait(); }
    bool advance(Split &active,float x,float y,const std::vector<SunBounds> &bounds,
                 const std::vector<Tri> &faces,bool &ready) {
        const float limit=active.width*active.scale*.25f;
        const bool changed=x!=active.x || y!=active.y;
        const bool jump=fabsf(x-active.x)>limit || fabsf(y-active.y)>limit;
        if(result.valid()) {
            if(result.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
                try {
                    auto next=result.get();
                    if(changed && next.x==x && next.y==y) {
                        active.z.swap(next.z);
                        ready=true;
                        return true;
                    }
                } catch(...) {return changed;}
            } else return jump;
        }
        if(!changed || jump)return changed;
        const int width=active.width;
        const float scale=active.scale;
        try {
            result=std::async(std::launch::async,[x,y,width,scale,&bounds,&faces]{
                Split next;
                next.width=width;next.scale=scale;next.x=x;next.y=y;
                next.z.assign(width*width,-1.e8f);
                rasterSun(next,bounds,faces);
                return next;
            });
        } catch(...) {return true;}
        return false;
    }
};
struct Transport {
    MoverCache moverCache;
    BeamCache beams[2];
    unsigned id=0;
    Tree world,movers,water;
    WaterView waterView;
    bool waterScanned=false;
    Vec sun={},u={},v={},mid={};
    float span=0;
    Split clip[3];
    ShadowUpload uploads[3];
    struct Plant {Vec p,w,h;float phase,sway;const unsigned short *mask;};
    std::vector<Plant> plants,stillPlants;
    static void plantShadow(const Split &s,float *dst,const Plant &g,Vec tip,ShadowRows *dirty) {
        Vec b=g.p+g.w,c=g.p+tip;
        s.raster(dst,g.p,b,c,true,g.mask,false,dirty);
        s.raster(dst,b+tip,c,b,true,g.mask,true,dirty);
    }
    std::vector<Vec> windTips;
    // Near cascades cover only a small fraction of an outdoor map. Projected
    // wind displacement on either unit axis cannot exceed the sway amplitude.
    std::vector<size_t> windCandidates[2];
    void collectWind(int index) {
        const auto &s=clip[index];
        auto &ids=windCandidates[index];
        ids.clear();
        const float span=s.width*s.scale;
        for(size_t k=0;k<plants.size();++k) {
            const auto &g=plants[k];
            Vec b=g.p+g.w,c=g.p+g.h,d=b+g.h;
            Vec lo=low(low(g.p,b),low(c,d)),hi=high(high(g.p,b),high(c,d));
            const float pad=fabsf(g.sway)+1.f;
            if(hi.x+pad<s.x || hi.y+pad<s.y ||
               lo.x-pad>=s.x+span || lo.y-pad>=s.y+span)continue;
            ids.push_back(k);
        }
    }
    bool refresh[3]={};
    bool foliage=false;
    std::vector<LampMap::Face> dynamicCasters;
    std::vector<Tri> projected;
    std::vector<SunBounds> sunBounds;
    // Destroy jobs before either input vector. Drain before move assignment.
    SunJob sunJobs[2];
    bool staticReady[3]={};
    void drainSun() {for(auto &job:sunJobs)job.drain();}
    ProbeLights lights;
    std::vector<Probe> cache;
    int passes=1;
    // The CPU staging array retains the last complete grid. Each frame still
    // uploads it to the active command buffer, including after a buffer swap.
    bool gridComplete=false;
    Vec gridBase={};
    float gridGain=0;
    float returned[2]={};
    int cursor=0;
    unsigned rays=0,hits=0,lit=0;
    Vec project(Vec a)const{return {dot(a,u),dot(a,v),dot(a,sun)};}
    void init() {
        id=tr.world->transportId;
        sun=unit(load(tr.sunDirection));
        if(dot(sun,sun)<.9f || sun.z<.02f)sun=unit({.45f,.3f,.9f});
        u=unit(cross(fabsf(sun.z)>.94f?Vec{1,0,0}:Vec{0,0,1},sun));v=cross(sun,u);
        geometry(world,tr.world->bmodels[0],nullptr);
        for(int i=0;i<tr.world->numsurfaces;i++) {
            const auto &ss=tr.world->surfaces[i].surface_sprites;
            if(!ss.stage)continue;
            for(unsigned j=0;j<ss.num_stages;j++) {
                const auto &s=ss.stage[j];
                if(!s.shadowInstances || !s.shadowImage)continue;
                for(int k=0;k<s.instanceCount;k++) {
                    const auto &blade=s.shadowInstances[k];
                    Vec right=unit({sun.y,-sun.x,0});
                    if(s.sprite->type==SURFSPRITE_FLATTENED || dot(right,right)<.01f)
                        right=unit(load(blade.normal));
                    Vec w=right*blade.widthHeight[0];
                    Vec h={blade.skew[0],blade.skew[1],blade.widthHeight[1]};
                    if(r_vkWorldStats->integer==3 && (plants.size()+stillPlants.size())%80==0)
                        ri.Printf(PRINT_ALL,"Plant %.0f %.0f %.0f size %.0f %.0f %s\n",blade.position[0],blade.position[1],blade.position[2],blade.widthHeight[0],blade.widthHeight[1],s.shadowImage->imgName);
                    const float sway=blade.widthHeight[1]*s.sprite->windIdle*.075f;
                    auto &casters=sway==0.f?stillPlants:plants;
                    casters.push_back({project(load(blade.position)-w*.5f),project(w),project(h),
                        (blade.position[0]+blade.position[1])*.02f,sway,s.shadowImage->shadowMask});
                }
            }
        }
        if(r_vkWorldStats->integer)ri.Printf(PRINT_ALL,"World vegetation: %u shadow casters\n",unsigned(plants.size()+stillPlants.size()));
        if(world.tris.empty())return;
        world.build(0,(int)world.tris.size());
        Vec lo=project(world.tris[0].a),hi=lo;
        projected.reserve(world.tris.size());
        for(const auto &tri:world.tris) {
            Vec a=project(tri.a),b=project(tri.b),c=project(tri.c);
            lo=low(lo,low(a,low(b,c))); hi=high(hi,high(a,high(b,c)));
            projected.push_back({a,b,c,{}});
        }
        sunBounds.resize(world.nodes.size());
        indexSun(sunBounds,world.nodes,projected,0);
        mid=(lo+hi)*.5f;
        span=fmaxf(4096, fmaxf(hi.x-lo.x,hi.y-lo.y)+128);
        ri.Printf(PRINT_ALL,"World lighting: %u BSP triangles, %u nodes, sun %.2f %.2f %.2f, span %.0f\n",
            unsigned(world.tris.size()),unsigned(world.nodes.size()),sun.x,sun.y,sun.z,span);
    }
    void cascades(Data &data,Vec eye) {
        const bool enabled=r_vkFoliage->integer && r_surfaceSprites->integer;
        if(enabled!=foliage) {
            foliage=enabled;
            for(auto &s:clip)s.z.clear();
        }
        const Vec p=project(eye);
        int start=0;
        for(int i=0;i<3;i++) {
            auto &s=clip[i];s.width=i==2?1024:512;s.base=start;
            float size=i==2?span:(i==1?3072.f:768.f);
            s.scale=size/s.width;
            // Keep the near maps stable through subpixel camera motion.
            float step=size/8;
            float x=(i==2?mid.x:floorf(p.x/step+.5f)*step)-size*.5f;
            float y=(i==2?mid.y:floorf(p.y/step+.5f)*step)-size*.5f;
            refresh[i]=s.z.empty() || x!=s.x || y!=s.y;
            staticReady[i]=false;
            if(i<2 && r_vkSunAsync->integer && !s.z.empty()) {
                refresh[i]=sunJobs[i].advance(s,x,y,sunBounds,projected,staticReady[i]);
                if(!refresh[i]) {x=s.x;y=s.y;}
            }
            s.x=x;s.y=y;
            // Allocate on the render thread before workers take ownership.
            if(refresh[i]) {
                s.z.resize(s.width*s.width);
                if(foliage && i<2)collectWind(i);
            }
            data.cascade[i]={{x,y,s.scale},float(start)};
            start+=s.width*s.width;
        }
        // Match surface_sprite_vert.tmpl in map time. Move the two tips
        // together, leaving the roots and static terrain depth unchanged.
        if(foliage) {
            windTips.clear();
            windTips.reserve(plants.size());
            float time=VK_SpriteTime(backEnd.refdef.floatTime)*1000.f*.0015f;
            for(const auto &g:plants) {
                float a=g.phase+time;
                windTips.push_back(g.h+project({cosf(a)*g.sway,sinf(a)*g.sway,0}));
            }
            if(r_vkWorldStats->integer && tr.frameCount%60==0 && !plants.empty())
                ri.Printf(PRINT_ALL,"Wind shadows: %u moving, phase %.3f, near %u, middle %u, static %u\n",
                    unsigned(plants.size()),time,unsigned(windCandidates[0].size()),
                    unsigned(windCandidates[1].size()),unsigned(stillPlants.size()));
        }
    }
    void lampMist(Data &data,Vec eye,const viewParms_t &view) {
        const dlight_t *pick[3]={};
        float dist[3]={810000.f,810000.f,810000.f};
        for(int i=0;i<view.num_dlights;i++) {
            const auto &l=view.dlights[i];
            if(!l.ceiling || !(l.radius>1.f))continue;
            Vec delta=load(l.origin)-eye;
            float d=dot(delta,delta);
            for(int j=0;j<3;j++)if(d<dist[j]){
                for(int k=2;k>j;k--){pick[k]=pick[k-1];dist[k]=dist[k-1];}
                pick[j]=&l;dist[j]=d;break;
            }
        }
        if(!pick[0])return;
        if(beams[1].matches(load(pick[0]->origin),pick[0]->radius) ||
           (pick[1] && beams[0].matches(load(pick[1]->origin),pick[1]->radius)))
            std::swap(beams[0],beams[1]);
        float fades[2]={};
        for(int i=0;i<2 && pick[i];i++)
            fades[i]=Com_Clamp(0,1,(dist[2]-dist[i])/fmaxf(1,0.12f*dist[2]));
        // Three equidistant lights would fade both selected beams to zero.
        // Share the deficit and preserve the fade at the outer range.
        if(pick[2]) {
            float range=Com_Clamp(0,1,(810000.f-dist[0])/97200.f);
            float extra=0.5f*fmaxf(0,range-fades[0]-fades[1]);
            fades[0]+=extra;
            fades[1]+=extra;
        }
        for(int i=0;i<2 && pick[i];i++) {
            const auto &l=*pick[i];
            Vec p=load(l.origin);
            const float fade=fades[i];
            data.lampOrigin[i]={p,l.radius};
            data.lampTint[i]={load(l.color),fade};
            beams[i].update(p,l.radius,world,movers,data.lampDepth[i]);
            data.down.w=float(i+1);
        }
        data.forward.w=r_vkLampMist->value;
    }
    void cast(Vec a,Vec b,Vec c) {
        auto projectedPoint=[this](Vec p) {
            Vec q=project(p);
            return LampMap::Point{q.x,q.y,q.z};
        };
        dynamicCasters.push_back({projectedPoint(a),projectedPoint(b),projectedPoint(c)});
    }
    void renderSplit(Data &data,int index) {
        Split &s=clip[index];
        if(refresh[index]) {
            if(!staticReady[index]) {
                std::fill(s.z.begin(),s.z.end(),-1.e8f);
                rasterSun(s,sunBounds,projected);
            }
            // Keep the unbaked-blocker depth bit even for motionless foliage.
            // Changing the foliage option invalidates every cached split.
            if(foliage)for(const auto &g:stillPlants)
                plantShadow(s,s.z.data(),g,g.h,nullptr);
        }
        auto &upload=uploads[index];
        float *dst=data.depth+s.base;
        upload.restore(dst,s.z.data(),s.width,refresh[index]);
        upload.begin(refresh[index]);
        if(foliage) {
            if(index<2) {
                for(size_t k:windCandidates[index])
                    plantShadow(s,dst,plants[k],windTips[k],&upload.current);
            } else {
                for(size_t k=0;k<plants.size();++k)
                    plantShadow(s,dst,plants[k],windTips[k],&upload.current);
            }
        }
        auto vec=[](LampMap::Point p){return Vec{p.x,p.y,p.z};};
        for(const auto &t:dynamicCasters)
            s.raster(dst,vec(t.a),vec(t.b),vec(t.c),true,nullptr,false,&upload.current);
    }
    struct RaySample {
        Vec point,normal,albedo,flux;
        float distance;
        unsigned rays,hits,lit;
    };
    struct ProbeBatch {
        Vec pos;
        Probe *probe;
        bool fresh;
        RaySample samples[40];
    };
    std::vector<ProbeBatch> batches;
    Vec directions[40]={};
    bool blocked(Vec a,Vec d,float distance,RaySample &sample) {
        ++sample.rays;
        return world.trace(a,d,distance,true) || movers.trace(a,d,distance,true);
    }
    // Estimate outgoing diffuse light at an actual surface hit. A second
    // shadow ray tests each source. A miss in the first ray adds no bounce.
    static int wrap(int x,int n){return (x%n+n)%n;}
    static int address(int x,int y,int z) {
        return wrap(x,side)+side*(wrap(y,side)+side*wrap(z,layers));
    }
    // Gather only the preceding order of light at the hit. No feedback from
    // the final composite. Cached distances reject probes beyond a wall.
    void scatter(Vec hit,Vec n,Vec albedo,Vec *out) {
        Vec point=hit+n*4.f;
        Vec g=point*(1.f/spacing);
        int x=int(floorf(g.x)),y=int(floorf(g.y)),z=int(floorf(g.z));
        Vec f=g-Vec{float(x),float(y),float(z)};
        float total=0;
        for(int i=0;i<8;i++) {
            int dx=i&1,dy=(i>>1)&1,dz=i>>2;
            const Probe &q=cache[address(x+dx,y+dy,z+dz)];
            if(!q.valid)continue;
            Vec delta=q.pos-point;
            float ds=dot(delta,delta);
            if(ds>3.01f*spacing*spacing)continue;
            float dist=sqrtf(ds);
            Vec dir=delta*(1.f/fmaxf(.001f,dist));
            float w=(dx?f.x:1-f.x)*(dy?f.y:1-f.y)*(dz?f.z:1-f.z);
            w*=Com_Clamp(0,1,.48f+1.6f*dot(dir,n));
            if(w<.001f)continue;
            float reach=0;
            for(int j=0;j<3;j++) {
                float d=dir.at(j);
                reach+=q.result[2*j+(d>0)].w*d*d;
            }
            w*=Com_Clamp(0,1,(reach+20-dist)/16.f);
            if(w<=0)continue;
            total+=w;
            for(int j=0;j<3;j++) {
                float a=n.at(j);
                int k=2*j+(a<0);
                out[0]=out[0]+q.result[k].v*(w*a*a);
                if(passes>2)out[1]=out[1]+q.extra[0][k]*(w*a*a);
            }
        }
        for(int i=0;i<passes-1;i++) {
            out[i]=out[i]*albedo*(.86f/fmaxf(total,.22f));
            returned[i]+=out[i].x+out[i].y+out[i].z;
        }
    }
    Vec incoming(Vec origin,Vec dir,float &dist,Probe::Hit &hit,bool fresh,RaySample &sample) {
        if(fresh) {
            hit.tri=world.trace(origin,dir,dist);
            hit.distance=dist;
            hit.sunKnown=false;
            ++sample.rays;
        } else dist=hit.distance;
        const Tri *t=hit.tri;
        if(!movers.nodes.empty()) {
            ++sample.rays;
            if(auto *m=movers.trace(origin,dir,dist))t=m;
        }
        if(!t)return {};
        ++sample.hits;
        Vec n=unit(cross(t->b-t->a,t->c-t->a));
        if(dot(n,dir)>0)n=n*(-1.f);
        Vec p=origin+dir*dist+n*.8f;
        float distance=131072.f;
        Vec Li={};
        float cosine=dot(sun,n);
        bool shadowed=true;
        if(cosine>0) {
            if(t==hit.tri) {
                if(!hit.sunKnown) {
                    hit.shadowed=world.trace(p,sun,distance,true)!=nullptr;
                    hit.sunKnown=true;
                    ++sample.rays;
                }
                shadowed=hit.shadowed || movers.trace(p,sun,distance,true);
            } else shadowed=blocked(p,sun,distance,sample);
        }
        if(!shadowed) {
            Li=Vec{1.15f,1.04f,.88f}*cosine;
            ++sample.lit;
        }
        // The BSP light grid supplies static emissive and skylight energy.
        if(tr.world->lightGridData && tr.world->lightGridArray && tr.world->numGridArrayElements>0) {
            vec3_t point={p.x,p.y,p.z},amb,direct,d;
            R_LightForProbe(point,amb,direct,d);
            Li=Li+(load(amb)*.48f+load(direct)*fmaxf(0,dot(n,load(d))))*(1.f/255.f);
        }
        for(int i=0;i<lights.count;i++) {
            const auto &l=lights.list[i];
            Vec delta=l.origin-p;
            if(l.edge2>0)
                delta=delta+l.edge*Com_Clamp(0,1,-dot(delta,l.edge)/l.edge2);
            float ds=dot(delta,delta);
            if(ds<1 || ds>l.radius2)continue;
            float len=sqrtf(ds);
            Vec light=delta*(1.f/len);
            float nl=dot(n,light);
            if(nl<=0 || (l.ceiling && light.z<.28f))continue;
            distance=len-.5f;
            if(blocked(p,light,distance,sample))continue;
            float fall=1-ds/l.radius2;
            Li=Li+l.color*(nl*fall*fall*1.6f);
        }
        sample.point=p; sample.normal=n; sample.albedo=t->albedo;
        return low(high(Li*t->albedo,{}),{1.8f,1.8f,1.8f});
    }
    // Only ray intersections and direct light are independent. Scatter
    // must read probes in their original order for identical bounce data.
    void sampleBatch(ProbeBatch &batch) {
        for(int i=0;i<40;i++) {
            RaySample &s=batch.samples[i];
            s.rays=s.hits=s.lit=0;
            s.distance=960;
            s.flux=incoming(batch.pos,directions[i],s.distance,batch.probe->primary[i],batch.fresh,s);
        }
    }
    void update(Probe &q,Vec pos,bool fresh,const RaySample *samples) {
        Vec rgb[6]={},higher[2][6]={};float weights[6]={},lengths[6]={};
        constexpr int raysPerProbe=40;
        for(int i=0;i<raysPerProbe;i++) {
            const auto &s=samples[i];
            rays+=s.rays;hits+=s.hits;lit+=s.lit;
            Vec d=directions[i],flux=s.flux;
            float dist=s.distance;
            Vec extra[2]={};
            if(s.hits && passes>1)scatter(s.point,s.normal,s.albedo,extra);
            for(int j=0;j<3;j++) {
                float c=d.at(j);
                int k=2*j+(c<0);
                float w=fabsf(c);
                weights[k]+=w;
                lengths[k]+=fminf(dist,160.f)*w*w*w*w;
                rgb[k]=rgb[k]+flux*w;
                for(int l=0;l<passes-1;l++)higher[l][k]=higher[l][k]+extra[l]*w;
            }
        }
        for(int j=0;j<6;j++) {
            Vec avg=rgb[j]*(1.f/fmaxf(weights[j],.001f));
            q.result[j].v=fresh?avg:q.result[j].v*.36f+avg*.64f;
            q.result[j].w=lengths[j]*(10.f/raysPerProbe);
            for(int l=0;l<passes-1;l++) {
                Vec c=higher[l][j]*(1.f/fmaxf(weights[j],.001f));
                Vec &v=q.extra[l][j];
                v=fresh?c:v*.36f+c*.64f;
            }
        }
        q.pos=pos;q.valid=true;
    }
    void volume(Data &data,Vec eye) {
        Vec base={floorf(eye.x/spacing)-5,floorf(eye.y/spacing)-5,floorf(eye.z/spacing)-3};
        data.grid={base*spacing,float(spacing)};
        // Toroidal cache. Scrolling only invalidates the newly exposed slice.
        if(cache.empty()) {
            cache.resize(probes);
            batches.resize(32);
            for(int i=0;i<40;i++) {
                float z=(i+.5f)*(2.f/40)-1.f;
                float r=sqrtf(fmaxf(0,1-z*z)),a=i*2.39996323f;
                directions[i]={cosf(a)*r,sinf(a)*r,z};
            }
        }
        int requested=int(Com_Clamp(1,3,r_vkBounces->integer));
        const bool reuse=gridComplete && requested==passes && gridGain==r_vkBounceGain->value
            && gridBase.x==base.x && gridBase.y==base.y && gridBase.z==base.z;
        gridBase=base;
        gridGain=r_vkBounceGain->value;
        if(requested>passes)
            for(auto &q:cache)for(int l=passes-1;l<requested-1;l++)for(auto &v:q.extra[l])v={};
        passes=requested;
        returned[0]=returned[1]=0;
        // Spread warm-up across frames in a busy view.
        const int budget=poseScratch.used>16000?12:32;
        int remaining=budget;
        // A full grid maps bijectively to the ring buffer, so each worker
        // writes a different set of primary hits. No worker reads bounce data.
        // A complete stationary grid has no fresh cells. Only the first
        // eight cyclic entries can change, even when a door or light moves.
        const int scanCount=reuse?8:probes;
        for(int k=0;k<scanCount && remaining;k++) {
            int i=(cursor+k)%probes;
            Vec coord=base+Vec{float(i%side),float(i/side%side),float(i/(side*side))};
            Vec pos=coord*spacing;
            Probe &q=cache[address(int(coord.x),int(coord.y),int(coord.z))];
            bool fresh=!q.valid || dot(q.pos-pos,q.pos-pos)>1;
            if(!fresh && k>=8)continue;
            auto &b=batches[budget-remaining--];
            b.pos=pos;b.probe=&q;b.fresh=fresh;
        }
        int count=budget-remaining;
        static const unsigned cores=std::thread::hardware_concurrency();
        int lanes=cores>=8?4:(cores>=6?2:1);
        auto traceLane=[this,count,lanes](int l) {
            for(int j=l;j<count;j+=lanes)sampleBatch(batches[j]);
        };
        std::future<void> workers[3];
        for(int l=1;l<lanes;l++) {
            try {workers[l-1]=std::async(std::launch::async,traceLane,l);}
            catch(...) {traceLane(l);}
        }
        traceLane(0);
        for(auto &w:workers)if(w.valid())w.get();
        for(int j=0;j<count;j++) {
            const auto &b=batches[j];
            update(*b.probe,b.pos,b.fresh,b.samples);
        }
        gridComplete=true;
        for(int k=0;k<scanCount;k++) {
            int i=(cursor+k)%probes;
            int x=i%side,y=i/side%side,z=i/(side*side);
            Vec coord=base+Vec{float(x),float(y),float(z)};
            Vec pos=coord*spacing;
            int index=address(int(coord.x),int(coord.y),int(coord.z));
            Probe &q=cache[index];
            if(!q.valid || dot(q.pos-pos,q.pos-pos)>1) {
                gridComplete=false;
                Com_Memset(data.energy[i],0,sizeof(data.energy[i]));
            }
            else {
                Com_Memcpy(data.energy[i],q.result,sizeof(q.result));
                // Apply the gain once at display time. Never feed boosted
                // radiance back into the probe volume. Roll off strong peaks.
                if(passes>1)for(int j=0;j<6;j++) {
                    Vec bounce=q.extra[0][j];
                    if(passes==3)bounce=bounce+q.extra[1][j];
                    float gain=r_vkBounceGain->value;
                    float peak=fmaxf(bounce.x,fmaxf(bounce.y,bounce.z));
                    // Expand low-energy returns more than broad bright patches.
                    float boost=fmaxf(0,gain-1.f);
                    gain+=boost*boost*.8f;
                    gain/=1.f+fmaxf(0,gain-1.f)*peak*2.f;
                    data.energy[i][j].v=data.energy[i][j].v+bounce*gain;
                }
            }
        }
        cursor=(cursor+budget-remaining)%probes;
    }
};

// Only adjacent main views can share history. Keep projection coefficients
// from the actual capture, including its individually computed far plane.
struct TemporalCamera {
    Four eye,right,down,forward;
    unsigned map,frame;
    int time;
    bool follows(const TemporalCamera &old) const {
        const auto dt=int64_t(time)-old.time;
        const Vec delta=eye.v-old.eye.v;
        return map && map==old.map && frame==old.frame+1 && dt>=0 && dt<=125 &&
            dot(delta,delta)<96.f*96.f && dot(forward.v,old.forward.v)>.94f &&
            dot(right.v,old.right.v)>.94f && dot(down.v,old.down.v)>.94f &&
            eye.w>0 && old.eye.w>0 && fabsf(eye.w-old.eye.w)<old.eye.w*.035f;
    }
};
// Trace from the eye so hidden corners behind thin walls stay hidden. This
// avoids splitting the main render pass to sample its live depth attachment.
static float smokeCoverage(const Tree &world,const Tree &movers,Vec eye,Vec p,float range) {
    Vec ray=p-eye;
    const float distance=sqrtf(dot(ray,ray));
    if(!(distance>0.15f) || !(range>0))return 0;
    ray=ray*(1.f/distance);
    float hit=distance+range;
    world.trace(eye,ray,hit);
    movers.trace(eye,ray,hit);
    const float gap=Com_Clamp(0,1,(hit-distance)/range);
    const float nearEye=Com_Clamp(0,1,(distance-3.f)/range);
    const float coverage=fminf(gap,nearEye);
    return coverage*coverage*(3.f-2.f*coverage);
}
// Only track the two strongest contributors per sample. A blocker can
// remove a contribution, but cannot create extra rays in a crowded scene.
// All nine samples lie inside this sphere. Include the whole blade length
// from its origin and keep a unit of slack for world-coordinate rounding.
// Preserve iteration order so equally strong lights retain their tie break.
static int smokeCandidates(const ProbeLights &lights,Vec center,Vec left,Vec up,int *indices) {
    const float extent=sqrtf(dot(left,left))+sqrtf(dot(up,up))+1.f;
    int count=0;
    for(int i=0;i<lights.count;i++) {
        const auto &l=lights.list[i];
        if(!l.ceiling && !l.edge2)continue;
        Vec d=l.origin-center;
        float reach=extent+sqrtf(l.radius2)+sqrtf(l.edge2);
        if(dot(d,d)<=reach*reach)indices[count++]=i;
        // A packed cluster has little to gain from a second traversal.
        if(i==7 && count==8)return -1;
    }
    return count;
}
struct SmokePaths { int world, mover, clear; };
static Vec smokeTint(const Tree &world,const Tree &movers,const ProbeLights &lights,Vec p,SmokePaths *paths=nullptr,const int *indices=nullptr,int count=0) {
    struct Choice { float score,distance; Vec delta,color; } top[2]={};
    for(int i=0;i<(indices?count:lights.count);i++) {
        const auto &l=lights.list[indices?indices[i]:i];
        if(!l.ceiling && !l.edge2)continue;
        Vec d=l.origin-p;
        if(l.edge2)d=d+l.edge*Com_Clamp(0,1,-dot(d,l.edge)/l.edge2);
        float ds=dot(d,d);
        if(ds>=l.radius2)continue;
        float len=sqrtf(ds);
        float fall=1.f-ds/l.radius2;
        float scale=fall*fall;
        if(l.ceiling)scale*=.55f*Com_Clamp(0,1,(d.z/fmaxf(1.f,len)-.28f)*2.f);
        Vec color=low(high(l.color,{}),{1,1,1})*scale;
        float score=fmaxf(color.x,fmaxf(color.y,color.z));
        if(score<=top[1].score)continue;
        int k=score>top[0].score?0:1;
        if(!k)top[1]=top[0];
        top[k]={score,len,d,color};
    }
    Vec result={};
    for(const auto &c:top)if(c.score>0) {
        if(c.distance>.5f) {
            Vec ray=c.delta*(1.f/c.distance);
            float reach=c.distance-.5f;
            if(world.trace(p,ray,reach,true)) {
                if(paths)++paths->world;
                continue;
            }
            if(movers.trace(p,ray,reach,true)) {
                if(paths)++paths->mover;
                continue;
            }
        }
        if(paths)++paths->clear;
        result=result+c.color;
    }
    return low(result,{1,1,1});
}
static TemporalCamera priorView;
static Transport state;
static Data staging;
static vk_storage_buffer_t &slot() {
    auto &s=vk.worldLight[vk.cmd_index];
    if(!s.buffer) {
        for(auto &upload:state.uploads)upload.initialized[0]=upload.initialized[1]=false;
        vk_create_storage_buffer(&s,sizeof(Data),"World lighting",true);
        VkDescriptorSetAllocateInfo alloc={};
        alloc.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        alloc.descriptorPool=vk.descriptor_pool;
        alloc.descriptorSetCount=1;
        alloc.pSetLayouts=&vk.set_layout_storage;
        VK_REQUIRE_SUCCESS(qvkAllocateDescriptorSets(vk.device,&alloc,&s.descriptor));
        VkDescriptorBufferInfo info={s.buffer,0,sizeof(Data)};
        VkWriteDescriptorSet desc={};
        desc.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        desc.dstSet=s.descriptor;desc.descriptorCount=1;
        desc.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        desc.pBufferInfo=&info;
        qvkUpdateDescriptorSets(vk.device,1,&desc,0,NULL);
    }
    return s;
}
// Include solid MD3 props even when their caster lies outside the viewport.
static void mesh(Tree &dst,const mdvModel_t &m,const refEntity_t &e) {
    if(!m.surfaces || m.numFrames<1 || e.customSkin)return;
    const int frame=unsigned(e.frame)<unsigned(m.numFrames)?e.frame:0;
    const int old=unsigned(e.oldframe)<unsigned(m.numFrames)?e.oldframe:frame;
    float back=Com_Clamp(0,1,e.backlerp);
    for(int i=0;i<m.numSurfaces;++i) {
        const auto &s=m.surfaces[i];
        if(!s.indexes || !s.verts || s.numVerts<3 || s.numIndexes<3)continue;
        if(dst.tris.size()+size_t(s.numIndexes/3)>64000)continue;
        int handle=e.customShader;
        if(!handle && s.shaderIndexes && s.numShaderIndexes>0)
            handle=s.shaderIndexes[unsigned(e.skinNum)%s.numShaderIndexes];
        if(handle<=0 || handle>=tr.numShaders)continue;
        auto *sh=tr.shaders[handle];
        if(!sh || sh->isSky || sh->sort!=SS_OPAQUE)continue;
        const Vec color=reflectance(sh);
        auto vertex=[&](size_t k) {
            Vec p=load(s.verts[frame*size_t(s.numVerts)+k].xyz)*(1.f-back)
                +load(s.verts[old*size_t(s.numVerts)+k].xyz)*back;
            return load(e.origin)+load(e.axis[0])*p.x+load(e.axis[1])*p.y+load(e.axis[2])*p.z;
        };
        for(int j=0;j+2<s.numIndexes;j+=3) {
            const auto *idx=s.indexes+j;
            if(unsigned(idx[0])>=unsigned(s.numVerts)||unsigned(idx[1])>=unsigned(s.numVerts)
                ||unsigned(idx[2])>=unsigned(s.numVerts))continue;
            Vec a=vertex(idx[0]),b=vertex(idx[1]),c=vertex(idx[2]),n=cross(b-a,c-a);
            if(dot(n,n)>1.e-9f && std::isfinite(dot(n,n)))dst.tris.push_back({a,b,c,color});
        }
    }
}
static void prepare(const drawSurf_t *surfs,int count) {
    auto &scene=backEnd.refdef;
    const auto &view=backEnd.viewParms;
    if(vk.worldLightReady || !vk.aoActive || !tr.world || !tr.world->bmodels ||
        !tr.world->transportId || (!r_vkGI->value && !r_vkSun->value) ||
        (scene.rdflags&(RDF_NOWORLDMODEL|RDF_SKYBOXPORTAL)) || view.portalView!=PV_NONE ||
        view.viewportWidth!=glConfig.vidWidth || view.viewportHeight!=glConfig.vidHeight ||
        vk.renderPassIndex==RENDER_PASS_SCREENMAP) return;
    RuntimeProfileScope transportTiming(RuntimeStage::Transport);
    if(state.id!=tr.world->transportId) {
        state.drainSun();
        state=Transport{};
        state.init();
    }
    if(state.world.tris.empty())return;
    const int start=ri.Milliseconds();
    const auto &axis=view.ori.axis;
    const Vec eye=load(view.ori.origin);
    staging.eye={eye,r_vkSun->value};
    staging.right={load(axis[1])*(-1.f),r_vkGI->value};
    staging.down={load(axis[2])*(-1.f),0};
    staging.forward={load(axis[0]),0};
    staging.U={state.u,0}; staging.V={state.v,0}; staging.Z={state.sun,0};
    staging.controls={{float(r_vkWorldStats->integer),r_vkSunMist->value,r_vkOptics->value},1};
    if(r_vkWaterDepth->value>0 && !state.waterScanned) {
        geometry(state.water,tr.world->bmodels[0],nullptr,true);
        state.waterScanned=true;
    }
    if(r_vkWaterDepth->value>0 && !state.water.tris.empty() && !(ri.CM_PointContents(view.ori.origin,0)&CONTENTS_WATER)) {
        const float sy=fabsf(view.projectionMatrix[5]);
        RuntimeProfileScope waterTiming(RuntimeStage::WaterMask);
        if(state.waterView.refresh(staging,state.water.tris,sy*view.viewportHeight/view.viewportWidth,sy)) {
            staging.U.w=r_vkWaterDepth->value;
            staging.V.w=scene.floatTime;
        }
    }
    const auto geometryStart=vkRuntimeProfile.begin();
    Tree &input=state.moverCache.input;
    input.tris.clear();
    for(int i=0;i<scene.num_entities;i++) {
        const auto &ent=scene.entities[i].e;
        if(ent.reType!=RT_MODEL || ent.ghoul2 || !ent.hModel || (ent.renderfx&RF_DEPTHHACK))continue;
        const auto *model=R_GetModelByHandle(ent.hModel);
        if(!model || model->type!=MOD_BRUSH || !model->data.bmodel ||
            model->data.bmodel==tr.world->bmodels)continue;
        geometry(input,*model->data.bmodel,&ent);
    }
    // Give brushes (doors and platforms) priority over optional props.
    for(int i=0;i<scene.num_entities && input.tris.size()<64000;i++) {
        const auto &ent=scene.entities[i].e;
        if(ent.reType!=RT_MODEL || ent.ghoul2 || !ent.hModel ||
            (ent.renderfx&(RF_NOSHADOW|RF_DEPTHHACK|RF_FIRST_PERSON)))continue;
        const auto *m=R_GetModelByHandle(ent.hModel);
        if(m && m->type==MOD_MESH && m->data.mdv[0])mesh(input,*m->data.mdv[0],ent);
    }
    vkRuntimeProfile.end(RuntimeStage::MoverGeometry,geometryStart);
    LampMap actor={};
    state.dynamicCasters.clear();
    if(r_vkSun->value) {
        RuntimeProfileScope casterTiming(RuntimeStage::SunCasters);
        state.cascades(staging,eye);
        for(const auto &t:input.tris)state.cast(t.a,t.b,t.c);
        actor.sunlight=true;
        actor.pending=&state.dynamicCasters;
        VectorSet(actor.right,state.u.x,state.u.y,state.u.z);
        VectorSet(actor.up,state.v.x,state.v.y,state.v.z);
        VectorSet(actor.forward,state.sun.x,state.sun.y,state.sun.z);
        static LampMap::Point points[SHADER_MAX_VERTEXES];
        static ShadowActors list;
        list.collect(surfs,count,scene.vieworg,96000);
        for(int j=0;j<list.numActors;j++) {
            int id=list.ordered[j];
            if(list.actors[id].cost>96000-actor.triangles)continue;
            for(int i=list.actors[id].first;i>=0;i=list.nextSurface[i])
                actor.mesh(*(const CRenderableSurface*)surfs[i].surface,scene.entities[id].e,points,i);
        }
    }
    // Each job owns a disjoint slice of the depth atlas. Projected
    // triangles are immutable until all jobs finish. The main thread
    // updates the separate probe volume in the original order.
    std::future<void> jobs[3];
    if(r_vkSun->value) {
        static const unsigned cores=std::thread::hardware_concurrency();
        for(int i=0;i<3;i++) {
            if(cores>=4 && (state.dynamicCasters.size()>=3000 || state.refresh[i] || r_vkGI->value || (state.foliage && !state.plants.empty()))) {
                try {
                    jobs[i]=std::async(std::launch::async,[i]{state.renderSplit(staging,i);});
                    continue;
                } catch(...) { /* Fall back to the serial path. */ }
            }
            state.renderSplit(staging,i);
        }
    }
    const bool mist=r_vkLampMist->value>0 && r_vkAtmosphere->value>0 && r_vkCeilingLights->value>0;
    const auto treeStart=vkRuntimeProfile.begin();
    const size_t moverCount=input.tris.size();
    const bool reused=(mist || r_vkGI->value || r_vkSoftSmoke->value) &&
        state.moverCache.refresh(state.movers);
    vkRuntimeProfile.end(RuntimeStage::MoverTree,treeStart);
    if(r_vkWorldStats->integer && tr.frameCount%30==0)
        ri.Printf(PRINT_ALL,"Mover lighting tree: %s (%u triangles)\n",reused?"reused":"cold or inactive",unsigned(moverCount));
    if(mist) {
        RuntimeProfileScope mistTiming(RuntimeStage::LampMist);
        state.lampMist(staging,eye,view);
    }
    if(!r_vkGI->value && r_vkSoftSmoke->value && r_vkSmokeLight->value)
        state.lights.prepare(scene.dlights,scene.num_dlights);
    if(r_vkGI->value) {
        RuntimeProfileScope probeTiming(RuntimeStage::Irradiance);
        state.rays=state.hits=state.lit=0;
        state.lights.prepare(backEnd.refdef.dlights,backEnd.refdef.num_dlights);
        state.volume(staging,eye);
    }
    {
        RuntimeProfileScope waitTiming(RuntimeStage::CascadeWait);
        for(auto &job:jobs)if(job.valid())job.get();
    }
    const auto uploadStart=vkRuntimeProfile.begin();
    auto &s=slot();
    Com_Memcpy(s.buffer_ptr,&staging,offsetof(Data,depth));
    size_t sunBytes=0;
    if(r_vkSun->value) {
        auto *depth=(float*)((byte*)s.buffer_ptr+offsetof(Data,depth));
        for(int i=0;i<3;i++) {
            const auto &c=state.clip[i];
            sunBytes+=state.uploads[i].copy(depth+c.base,staging.depth+c.base,c.width,vk.cmd_index);
        }
    }
    if(r_vkWorldStats->integer && tr.frameCount%30==0)
        ri.Printf(PRINT_ALL,"Sun atlas upload: %u bytes\n",unsigned(sunBytes));
    if(staging.U.w>0)
        Com_Memcpy((byte*)s.buffer_ptr+offsetof(Data,water),staging.water,sizeof(staging.water));
    vkRuntimeProfile.end(RuntimeStage::TransportUpload,uploadStart);
    vk.worldLightReady=true;
    if(r_vkWorldStats->integer && tr.frameCount%30==0)
        ri.Printf(PRINT_ALL,"Lighting: %d cached meshes, %d passes, returns %.3f %.3f\n",
            poseScratch.hits,state.passes,state.returned[0],state.returned[1]);
    if(r_vkWorldStats->integer && tr.frameCount%30==0)
        ri.Printf(PRINT_ALL,"World transport: sun %.2f GI %.2f, %u rays %u hits %u sunlit, %d actor tris %u mover tris, %d ms\n",
            r_vkSun->value,r_vkGI->value,state.rays,state.hits,state.lit,actor.triangles,
            unsigned(moverCount),ri.Milliseconds()-start);
}
} // namespace WorldLight

void RB_PrepareWorldLighting(const drawSurf_t *surfs,int count) {
    WorldLight::prepare(surfs,count);
}
bool RB_SmokeGrid(const float *origin,const float *left,const float *up,float radius,float *grid,vec3_t *tint) {
    using namespace WorldLight;
    const Vec center=load(origin), l=load(left), u=load(up);
    const Vec eye=staging.eye.v;
    const float dist2=dot(center-eye,center-eye);
    if(!(dist2<radius*radius*1600.f))return false;
    static unsigned lastFrame=0;
    static int samples=0,softened=0;
    static SmokePaths paths={};
    const bool diagnostic=r_vkWorldStats->integer==6;
    if(lastFrame!=unsigned(backEnd.viewParms.frameCount)) {
        if(r_vkWorldStats->integer && samples && lastFrame%30==0)
            ri.Printf(PRINT_ALL,"Smoke grid: %d softened of %d sampled\n",softened,samples);
        lastFrame=unsigned(backEnd.viewParms.frameCount);
        if(diagnostic && samples && lastFrame%6==0)
            ri.Printf(PRINT_ALL,"Smoke paths frame %u: world %d mover %d clear %d\n",lastFrame,paths.world,paths.mover,paths.clear);
        paths={};
        samples=softened=0;
    }
    if(samples>=128)return false;
    ++samples;
    bool changed=false;
    int candidates[MAX_REAL_DLIGHTS];
    const int count=(tint && state.lights.count>=8)
        ? smokeCandidates(state.lights,center,l,u,candidates) : -1;
    const int *indices=count>=0 && count<state.lights.count?candidates:nullptr;
    const float band=Com_Clamp(2.f,28.f,radius*.48f);
    for(int j=0;j<9;j++) {
        const Vec p=center+l*float(1-j%3)+u*float(1-j/3);
        grid[j]=smokeCoverage(state.world,state.movers,eye,p,band);
        if(grid[j]<.999f)changed=true;
        if(tint) {
            Vec rgb=grid[j]>0 ? smokeTint(state.world,state.movers,state.lights,p,diagnostic?&paths:nullptr,indices,count) : Vec{};
            tint[j][0]=rgb.x;tint[j][1]=rgb.y;tint[j][2]=rgb.z;
            if(dot(rgb,rgb)>0)changed=true;
        }
    }
    if(changed)++softened;
    return changed;
}
void RB_ClearWorldLighting() { WorldLight::state.drainSun(); WorldLight::state=WorldLight::Transport{}; }
void RB_BindWorldLighting() {
    auto &s=WorldLight::slot();
    using namespace WorldLight;
    if(!vk.worldLightReady)Com_Memset(s.buffer_ptr,0,16*sizeof(Four));
    else if(vk.previousDepth) {
        const auto &view=backEnd.viewParms;
        const float *p=view.projectionMatrix;
        const TemporalCamera now={{staging.eye.v,fabsf(p[5])*view.viewportHeight*.5f},
            {staging.right.v,p[10]},{staging.down.v,p[14]},{staging.forward.v,r_vkTemporal->value},
            tr.world->transportId,unsigned(view.frameCount),backEnd.refdef.time};
        Four old[]={priorView.eye,priorView.right,priorView.down,priorView.forward};
        if(!vk.temporalValid || !now.follows(priorView))old[3].w=0;
        Com_Memcpy((byte*)s.buffer_ptr+offsetof(Data,previous),old,sizeof(old));
        priorView=now;
    }
    const uint32_t offset=0;
    qvkCmdBindDescriptorSets(vk.cmd->command_buffer,VK_PIPELINE_BIND_POINT_GRAPHICS,
        vk.pipeline_layout_post_process,2,1,&s.descriptor,1,&offset);
}
