#include <algorithm>
#include <cmath>
#include <future>
#include <vector>

// Single downward-facing spotlight. CPU rasterization keeps the depth pass
// independent of the main view's depth and avoids a Vulkan render-pass break.
namespace {
// One entry per sorted draw surface. Reuse local skinned positions across
// lights within this view only, including the sun. Never retain bone pointers.
struct PoseScratch {
    vec3_t positions[131072];
    int offsets[MAX_DRAWSURFS];
    int used,hits;
    void reset(int count) {
        used=hits=0;
        if(count>0 && count<=MAX_DRAWSURFS)Com_Memset(offsets,0,count*sizeof(int));
    }
};
static PoseScratch poseScratch;
// Avoid scanning tiny triangles whose projected extent contains no pixel
// centre. Check each range before converting, including non-finite inputs.
static inline bool shadowSpan(float a,float b,float c,int width,int &first,int &last) {
    const float lo=(std::min)(a,(std::min)(b,c));
    const float hi=(std::max)(a,(std::max)(b,c));
    if(!(hi>=0 && lo<width))return false;
    last=int((std::min)(float(width-1),hi));
    if(lo>last)return false;
    const float left=(std::max)(0.f,lo);
    first=int(left);
    first+=first<left;
    return true;
}
struct LampMap {
	// First 64x64 bytes cover the whole cone. The remaining 108x108
	// samples follow the actor for a sharper silhouette. See light_frag.
	byte depth[VK_LAMP_SIZE*VK_LAMP_SIZE];
	static_assert(108*108 + 64*64 <= sizeof(depth), "lamp atlas overflow");
	int N, base;
	float scale;
	int touched, triangles, meshes, brushes;
	const dlight_t *lamp;
	vec3_t right, up, forward;
	struct Point { float x,y,z; };
	struct Face {Point a,b,c;};
	std::vector<Face> *pending=nullptr;
	// For the sun, transform each indexed vertex once before assembling
	// faces. Keep the lamp's relative origin and opposite depth convention.
	bool sunlight=false;
	static inline float axisDot(const float *a,const float *b) {
		return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
	}
	Point local(const refEntity_t &e, const float *v) const {
		vec3_t p;
		for(int j=0;j<3;j++) {
			float x=sunlight ? e.origin[j] : e.origin[j]-lamp->origin[j];
			for(int i=0;i<3;i++) x+=v[i]*e.axis[i][j];
			p[j]=x;
		}
		const float z=axisDot(p,forward);
		return {axisDot(p,right),axisDot(p,up),sunlight?z:-z};
	}
	Point project(Point p) const {
		const float iz = 1.0f / p.z;
		return {N*(0.5f+scale*p.x*iz)-0.5f, N*(0.5f+scale*p.y*iz)-0.5f,iz};
	}
	void raster(Point a,Point b,Point c) {
		a=project(a); b=project(b); c=project(c);
		float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
		if (!(fabsf(det)>1e-6f) || !std::isfinite(det)) return;
		int x0,x1,y0,y1;
		if(!shadowSpan(a.x,b.x,c.x,N,x0,x1) || !shadowSpan(a.y,b.y,c.y,N,y0,y1)) return;
		for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
			float u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))/det;
			float v=((y-a.y)*(b.x-a.x)-(x-a.x)*(b.y-a.y))/det;
			if (u<0 || v<0 || u+v>1) continue;
			float iz=a.z+u*(b.z-a.z)+v*(c.z-a.z);
			if (!(iz*lamp->radius>1)) continue;
			const float d=254.0f/(lamp->radius*iz);
			byte &old=depth[base+y*N+x];
			if(d+0.5f<old) { old=(byte)(d+0.5f); ++touched; }
		}
	}
	// Clip before dividing. A tall door may cross the plane of the lamp.
	void triangle(Point a,Point b,Point c) {
		++triangles;
		if(pending) {pending->push_back({a,b,c});return;}
		clipAndRaster(a,b,c);
	}
	void clipAndRaster(Point a,Point b,Point c) {
		if(a.z>=2 && b.z>=2 && c.z>=2) {raster(a,b,c);return;}
		if(a.z<2 && b.z<2 && c.z<2)return;
		const Point input[3]={a,b,c};
		Point clipped[4];
		int n=0;
		for(int i=0;i<3;++i) {
			Point p=input[i],q=input[(i+1)%3];
			if(p.z>=2) clipped[n++]=p;
			if((p.z>=2)!=(q.z>=2)) {
				const float f=(2-p.z)/(q.z-p.z);
				clipped[n++]={p.x+f*(q.x-p.x),p.y+f*(q.y-p.y),2};
			}
		}
		for(int j=2;j<n;++j) raster(clipped[0],clipped[j-1],clipped[j]);
	}
	void mesh(const CRenderableSurface &s,const refEntity_t &e,Point *vertices,int drawIndex) {
		const mdxmSurface_t *m=s.surfaceData;
		CBoneCache *bones=s.boneCache;
		if (!bones || !m || m->numVerts<=0 || m->numVerts>SHADER_MAX_VERTEXES ||
			m->numTriangles<=0 || m->numTriangles>SHADER_MAX_INDEXES/3) return;
		if(unsigned(drawIndex)>=MAX_DRAWSURFS)return;
		int &entry=poseScratch.offsets[drawIndex];
		int start=poseScratch.used;
		bool save=!entry && start+m->numVerts<=int(ARRAY_LEN(poseScratch.positions));
		if(entry)++poseScratch.hits;
		const int *refs=(const int *)((const byte *)m+m->ofsBoneReferences);
		const mdxmVertex_t *v=(const mdxmVertex_t *)((const byte *)m+m->ofsVerts);
		for(int i=0;i<m->numVerts;++i,++v) {
			if(entry) {
				vertices[i]=local(e,poseScratch.positions[entry-1+i]);
				continue;
			}
			vec3_t pos={};
			int weights=G2_GetVertWeights(v);
			float total=0;
			for(int k=0;k<weights;++k) {
				int j=G2_GetVertBoneIndex(v,k);
				if(j<0 || j>=m->numBoneReferences || (size_t)refs[j]>=bones->mBones.size()) return;
				const mdxaBone_t &bone=bones->EvalRender(refs[j]);
				float w=G2_GetVertBoneWeight(v,k,total,weights);
				for(int r=0;r<3;++r) pos[r]+=w*(axisDot(bone.matrix[r],v->vertCoords)+bone.matrix[r][3]);
			}
			if(save)VectorCopy(pos,poseScratch.positions[start+i]);
			vertices[i]=local(e,pos);
		}
		if(save) {
			entry=start+1;
			poseScratch.used+=m->numVerts;
		}
		const int *idx=(const int *)((const byte *)m+m->ofsTriangles);
		for(int t=0;t<m->numTriangles && triangles<(sunlight?96000:24000);++t,idx+=3) {
			for(int k=0;k<3;++k) if((unsigned)idx[k]>=(unsigned)m->numVerts) return;
			triangle(vertices[idx[0]],vertices[idx[1]],vertices[idx[2]]);
		}
		++meshes;
	}
	void brush(const bmodel_t &b,const refEntity_t &e) {
		for(int i=0;i<b.numSurfaces && triangles<12000;++i) {
			const auto &s=b.firstSurface[i];
			if(!s.data || *s.data!=SF_FACE || !s.shader || s.shader->sort!=SS_OPAQUE || s.shader->isSky) continue;
			const auto *f=(const srfSurfaceFace_t *)s.data;
			const int *idx=(const int *)((const byte *)f+f->ofsIndices);
			for(int j=0;j+2<f->numIndices && triangles<12000;j+=3,idx+=3) {
				for(int k=0;k<3;++k) if((unsigned)idx[k]>=(unsigned)f->numPoints) return;
				triangle(local(e,f->points[idx[0]]),local(e,f->points[idx[1]]),local(e,f->points[idx[2]]));
			}
		}
		++brushes;
	}
};
}

struct ShadowActors {
	struct Actor { int first, cost; float distance; };
	Actor actors[MAX_REFENTITIES];
	int ordered[MAX_REFENTITIES], nextSurface[MAX_DRAWSURFS];
	int numActors;
	void collect(const drawSurf_t *surfs,int count,const float *focus,int budget) {
		const auto &scene=backEnd.refdef;
		numActors=0;
		if(scene.num_entities>MAX_REFENTITIES || count>MAX_DRAWSURFS)return;
		for(int i=0;i<scene.num_entities;i++) actors[i].first=-1;
		for(int i=count-1;i>=0;i--) {
			if(!surfs[i].surface || *surfs[i].surface!=SF_MDX) continue;
			int id,fog,lit;
			shader_t *sh;
			R_DecomposeSort(surfs[i].sort,&id,&sh,&fog,&lit);
			if(id<0 || id>=scene.num_entities || !sh || sh->sort!=SS_OPAQUE) continue;
			const auto &e=scene.entities[id].e;
			const auto *m=((const CRenderableSurface *)surfs[i].surface)->surfaceData;
			if(!e.ghoul2 || (e.renderfx & RF_DEPTHHACK) || !m ||
				m->numTriangles<=0 || m->numTriangles>SHADER_MAX_INDEXES/3) continue;
			Actor &actor=actors[id];
			if(actor.first<0) {
				actor.cost=0;
				actor.distance=DistanceSquared(e.origin,focus);
				int index=numActors++;
				while(index>0 && actors[ordered[index-1]].distance>actor.distance) {
					ordered[index]=ordered[index-1];
					--index;
				}
				ordered[index]=id;
			}
			nextSurface[i]=actor.first;
			actor.first=i;
			actor.cost=MIN(budget+1,actor.cost+m->numTriangles);
		}
	}
};

// Keep the tie-breaker local to consecutive main views. A portal, a
// renderer reset or a new map cannot donate stale selection weights.
struct LampHistory {
    vec3_t origins[4]={};
    int count=0,time=0;
    unsigned map=0,frame=0;
    bool follows(unsigned id,unsigned next,int now) const {
        const int64_t dt=int64_t(now)-time;
        return id && id==map && next==frame+1 && dt>=0 && dt<150;
    }
    float preference(const float *origin) const {
        for(int i=0;i<count;i++)
            if(DistanceSquared(origins[i],origin)<0.01f)return 1.12f;
        return 1.f;
    }
};

void RB_BuildLampShadow(const drawSurf_t *surfs,int count) {
	poseScratch.reset(count);
	auto &view=backEnd.viewParms;
	const auto &scene=backEnd.refdef;
	vk_update_descriptor_offset(VK_DESC_UNIFORM_SHADOW_BINDING,0);
	for (unsigned i=0;i<view.num_dlights;++i) view.dlights[i].shadowMask=0;
	if(!tr.world || !r_vkLampShadow->integer || !view.num_dlights ||
		(scene.rdflags & (RDF_NOWORLDMODEL|RDF_SKYBOXPORTAL))) return;
	// Follow the nearest actor, rather than the orientation of the camera.
	const float *focus=scene.vieworg;
	float nearest=180*180;
	for(int i=0;i<scene.num_entities;i++) {
		const auto &e=scene.entities[i].e;
		if(!e.ghoul2 || e.reType!=RT_MODEL || (e.renderfx & RF_DEPTHHACK)) continue;
		float d=DistanceSquared(e.origin,scene.vieworg);
		if(d<nearest) {nearest=d;focus=e.origin;}
	}
	struct Pick { dlight_t *light; float score; };
	constexpr int maxLamps = 4;
	Pick best[maxLamps+1]={};
	static LampHistory history;
	static_assert(ARRAY_LEN(history.origins)==maxLamps,"lamp history capacity");
	const bool mainView = view.portalView==PV_NONE;
	const bool stable = mainView && history.follows(tr.world->transportId,view.frameCount,scene.time);
	for(unsigned i=0;i<view.num_dlights;i++) {
		auto &l=view.dlights[i];
		if(!l.ceiling || l.noShadow || !l.head || l.radius<=0) continue;
		float z=l.origin[2]-focus[2],d=DistanceSquared(focus,l.origin);
		if(z<8 || d>=l.radius*l.radius) continue;
		float score=(z*z/d)*(1-d/(l.radius*l.radius))*DotProduct(l.color,l.color);
		if(stable)score*=history.preference(l.origin);
		for(int j=0;j<=maxLamps;j++) if(score>best[j].score) {
			for(int k=maxLamps;k>j;k--) best[k]=best[k-1];
			best[j]={&l,score};
			break;
		}
	}
	if (!best[0].light || scene.num_entities>MAX_REFENTITIES || count>MAX_DRAWSURFS) return;
	// Collect once per view, before the per-lamp raster loop. The draw list
	// is shader-sorted and otherwise a crowded scene can lose every torso.
	static ShadowActors list;
	list.collect(surfs,count,focus,24000);
	const auto &actors=list.actors;
	const auto &ordered=list.ordered;
	const auto &nextSurface=list.nextSurface;
	const int numActors=list.numActors;
	const int limit=MIN(maxLamps,MAX(1,r_vkLampCount->integer));
	if(mainView) {
		history.map=tr.world->transportId;
		history.frame=view.frameCount;
		history.time=scene.time;
		history.count=0;
		for(int j=0;j<limit && best[j].light;j++) {
			VectorCopy(best[j].light->origin,history.origins[j]);
			++history.count;
		}
	}
	// Skin once on the render thread. A job only sees the immutable
	// light-space triangle list and its own atlas. Keep upload order stable.
	static std::vector<LampMap::Face> faces[maxLamps];
	static const bool parallel=std::thread::hardware_concurrency()>=4;
	LampMap maps[maxLamps]={};
	int brushSamples[maxLamps]={};
	std::future<void> workers[maxLamps];
	for(int slot=0;slot<limit && best[slot].light;slot++) {
		dlight_t *lamp=best[slot].light;
		// Keep a visible penumbra even between two equally bright fixtures.
		lamp->shadowStrength=Com_Clamp(0.55f,1,(best[slot].score-best[limit].score)/
			fmaxf(0.001f,0.28f*best[slot].score));
		if(lamp->shadowStrength<=0) continue;
		auto &map=maps[slot];
		map.lamp=lamp;
		map.N=64;
		map.scale=0.14f;
		VectorSet(map.right,1,0,0);
		VectorSet(map.up,0,1,0);
		VectorSet(map.forward,0,0,1);
		Com_Memset(map.depth,255,sizeof(map.depth));
		static LampMap::Point verts[SHADER_MAX_VERTEXES]; // render thread scratch
		for(int i=0;i<scene.num_entities && map.triangles<12000;++i) {
			const auto &e=scene.entities[i].e;
			if(e.reType!=RT_MODEL || e.ghoul2 || !e.hModel || (e.renderfx & RF_DEPTHHACK)) continue;
			const model_t *model=R_GetModelByHandle(e.hModel);
			if(!model || model->type!=MOD_BRUSH || model->bspInstance || !model->data.bmodel ||
				model->data.bmodel==tr.world->bmodels) continue;
			const auto &b=*model->data.bmodel;
			if(DistanceSquared(e.origin,lamp->origin)>Square(lamp->radius+RadiusFromBounds(b.bounds[0],b.bounds[1]))) continue;
			map.brush(b,e);
		}
		brushSamples[slot]=map.touched;
		if(parallel && numActors>1) {
			faces[slot].clear();
			map.pending=&faces[slot];
		}
		map.N=108;
		map.base=64*64;
		map.scale=0.78f;
		// Orthonormal light basis with positive world Z. Keep the lamp fixed;
		// only the cropped shadow frustum tracks the caster, never camera yaw.
		VectorSubtract(lamp->origin,focus,map.forward);
		VectorNormalize(map.forward);
		const float x=map.forward[0], y=map.forward[1], a=1.0f/(1.0f+map.forward[2]);
		VectorSet(map.right,1-x*x*a,-x*y*a,-x);
		VectorSet(map.up,-x*y*a,1-y*y*a,-y);
		VectorCopy(map.forward,lamp->mDirection);
		// Avoid chopping a distant figure into unrelated body parts when
		// the budget is hit. Prioritize the actor at the center of the crop.
		for(int j=0;j<numActors;j++) {
			int id=ordered[j];
			const auto &e=scene.entities[id].e;
			if(DistanceSquared(e.origin,lamp->origin)>Square(lamp->radius+96.0f)) continue;
			if(j && actors[id].cost>24000-map.triangles) continue;
			for(int i=actors[id].first;i>=0 && map.triangles<24000;i=nextSurface[i])
				map.mesh(*(const CRenderableSurface *)surfs[i].surface,e,verts,i);
		}
		if(map.pending) {
			auto render=[slot,&maps] {
				auto &m=maps[slot];
				for(const auto &f:faces[slot])m.clipAndRaster(f.a,f.b,f.c);
			};
			if(faces[slot].size()>=2000 && slot+1<limit && best[slot+1].light) {
				try {workers[slot]=std::async(std::launch::async,render);continue;}
				catch(...) { /* Synchronous fallback when dispatch fails. */ }
			}
			render();
		}
	}
	for(auto &w:workers)if(w.valid())w.get();
	for(int slot=0;slot<limit && best[slot].light;slot++) {
		auto &map=maps[slot];
		auto *lamp=best[slot].light;
		if(!map.lamp)continue;
		const int doorHits=brushSamples[slot];
		if(r_vkLampShadow->integer==2 && !(tr.frameCount%30))
			ri.Printf(PRINT_ALL,"Lamp shadow: %d meshes, %d brushes, %d triangles, %d samples, focus %.0f %.0f %.0f lamp %.0f %.0f %.0f\n",
				map.meshes,map.brushes,map.triangles,map.touched,focus[0],focus[1],focus[2],lamp->origin[0],lamp->origin[1],lamp->origin[2]);
		if(!map.touched) continue;
		const uint32_t offset=vk_append_uniform(map.depth,sizeof(map.depth),0);
		if(offset==~0U) return;
		lamp->shadowOffset=offset;
		lamp->shadowMask=byte((map.touched>doorHits ? 1 : 0) | (doorHits ? 2 : 0));
	}
}
