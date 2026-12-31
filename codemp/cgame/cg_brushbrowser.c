// Local BSP model browser. Only an explicit Place submits a builder command.
#include "cg_local.h"
#include "qcommon/qfiles.h"
#include "game/surfaceflags.h"
#include "ui/keycodes.h"
#include <stdlib.h>
#include <math.h>

#define MAX_NAMES 4096
#define ROWS 12
#define TRI_LIMIT 8192

typedef struct {
	byte *data;
	int length;
	dmodel_t *models;
	dsurface_t *surfaces;
	drawVert_t *verts;
	dshader_t *shaders;
	int *indexes;
	int modelCount, surfaceCount, vertCount, shaderCount, indexCount;
} brushFile_t;

typedef struct {
	char classname[MAX_QPATH], target[MAX_QPATH];
} brushInfo_t;

static struct {
	enum { OFF, LISTING, PREVIEW, HOLDING } mode;
	char message[64];
	char names[MAX_NAMES][MAX_QPATH], filter[MAX_QPATH], map[MAX_QPATH];
	int count, matches[MAX_NAMES], total, row, top, loaded;
	qboolean allMaps;
	brushInfo_t info[MAX_BSP_INLINE_MODELS];
	char material[MAX_QPATH];
	brushFile_t file;
	int number, triangles;
	int visible[MAX_BSP_INLINE_MODELS], visibleCount, selected;
	qboolean probing;
	qboolean clipped, valid, pressed;
	float yaw, distance, radius;
	vec3_t center;
	polyVert_t mesh[TRI_LIMIT*3], world[TRI_LIMIT*3];
	qhandle_t shaders[TRI_LIMIT];
} b;

static qboolean RangeOK(int first, int count, int limit) {
	return first >= 0 && count >= 0 && first <= limit && count <= limit-first;
}

static void *Lump(int id, int stride, int *count) {
	lump_t l = ((dheader_t *)b.file.data)->lumps[id];
	if (!RangeOK(l.fileofs,l.filelen,b.file.length) || l.filelen%stride || l.fileofs%4)
		return NULL;
	*count = l.filelen/stride;
	return b.file.data+l.fileofs;
}

static void ReleaseFile(void) {
	free(b.file.data);
	memset(&b.file,0,sizeof(b.file));
}

static qboolean LoadFile(const char *name) {
	brushFile_t *f = &b.file;
	dheader_t *h;
	fileHandle_t handle = 0;
	ReleaseFile();
	f->length = trap->FS_Open(va("maps/%s.bsp",name),&handle,FS_READ);
	if (!handle) return qfalse;
	if (f->length >= (int)sizeof(*h) && f->length <= 128*1024*1024)
		f->data = malloc(f->length);
	if (!f->data || trap->FS_Read(f->data,f->length,handle) != f->length) {
		trap->FS_Close(handle);
		return qfalse;
	}
	trap->FS_Close(handle);
	h = (dheader_t *)f->data;
	if (LittleLong(h->ident)!=BSP_IDENT || LittleLong(h->version)!=BSP_VERSION) return qfalse;
	f->models = Lump(LUMP_MODELS,sizeof(dmodel_t),&f->modelCount);
	f->surfaces = Lump(LUMP_SURFACES,sizeof(dsurface_t),&f->surfaceCount);
	f->verts = Lump(LUMP_DRAWVERTS,sizeof(drawVert_t),&f->vertCount);
	f->indexes = Lump(LUMP_DRAWINDEXES,sizeof(int),&f->indexCount);
	f->shaders = Lump(LUMP_SHADERS,sizeof(dshader_t),&f->shaderCount);
	return f->models && f->modelCount>1 && f->modelCount<=MAX_BSP_INLINE_MODELS &&
		f->surfaces && f->verts && f->indexes && f->shaders;
}

// Read the original entity labels without spawning any of the map's entities.
static void ReadLabels(void) {
	int size=0;
	const char *data=Lump(LUMP_ENTITIES,1,&size);
	const char *cursor, *value;
	char *text;
	memset(b.info,0,sizeof(b.info));
	if (!data || size<=0 || size>MAX_MAP_ENTSTRING) return;
	text=malloc(size+1);
	if (!text) return;
	memcpy(text,data,size);
	text[size]=0;
	cursor=text;
	while (cursor && !strcmp(COM_Parse(&cursor),"{")) {
		brushInfo_t info={0};
		int number=0;
		while (cursor) {
			char key[MAX_QPATH];
			Q_strncpyz(key,COM_Parse(&cursor),sizeof(key));
			if (!strcmp(key,"}")) {
				if (number>0 && number<b.file.modelCount) b.info[number]=info;
				break;
			}
			value=COM_Parse(&cursor);
			if (!Q_stricmp(key,"model") && value[0]=='*' && strlen(value)<6)
				number=atoi(value+1);
			else if (!Q_stricmp(key,"classname"))
				Q_strncpyz(info.classname,value,sizeof(info.classname));
			else if (!Q_stricmp(key,"targetname") || (!info.target[0] && !Q_stricmp(key,"script_targetname")))
				Q_strncpyz(info.target,value,sizeof(info.target));
		}
	}
	free(text);
}

static qboolean MeshDone(void) {
	return b.clipped || (b.probing && b.triangles>0);
}

static void Triangle(qhandle_t shader, const drawVert_t *a, const drawVert_t *v, const drawVert_t *c) {
	const drawVert_t *points[3] = {a,v,c};
	int i,j;
	if (b.triangles>=TRI_LIMIT) { b.clipped=qtrue; return; }
	for (i=0;i<3;i++) {
		polyVert_t *p = &b.mesh[b.triangles*3+i];
		for (j=0;j<3;j++)
			if (!(fabs(points[i]->xyz[j])<1048576)) return;
		VectorSubtract(points[i]->xyz,b.center,p->xyz);
		memcpy(p->st,points[i]->st,sizeof(p->st));
		memset(p->modulate,255,4);
	}
	b.shaders[b.triangles++] = shader;
}

// Evaluate each quadratic patch on a small grid for interactive preview.
static void Patch(drawVert_t *v,int width,int height,qhandle_t shader) {
	int x,y,i,j,k,l,m;
	const float weights[3][3]={{1,0,0},{.25f,.5f,.25f},{0,0,1}};
	for (y=0;y+2<height && !MeshDone();y+=2) for (x=0;x+2<width && !MeshDone();x+=2) {
		drawVert_t grid[3][3]={0};
		for (i=0;i<3;i++) for (j=0;j<3;j++) {
			drawVert_t *p=&grid[i][j];
			for (k=0;k<3;k++) for (l=0;l<3;l++) {
				drawVert_t *src=&v[(y+k)*width+x+l];
				float w=weights[i][k]*weights[j][l];
				VectorMA(p->xyz,w,src->xyz,p->xyz);
				for (m=0;m<2;m++) p->st[m]+=w*src->st[m];
			}
			if (i && j) {
				Triangle(shader,&grid[i-1][j-1],&grid[i][j-1],p);
				Triangle(shader,p,&grid[i-1][j],&grid[i-1][j-1]);
			}
		}
	}
}

static void BuildBrush(int number) {
	brushFile_t *f=&b.file;
	dmodel_t *model;
	int i,j;
	b.number=number;
	model=&f->models[b.number];
	b.triangles=0;
	b.material[0]=0;
	b.clipped=b.valid=qfalse;
	if (!RangeOK(model->firstSurface,model->numSurfaces,f->surfaceCount)) return;
	for (i=0;i<3;i++)
		if (!(model->mins[i]>=-1048576 && model->maxs[i]<=1048576 && model->maxs[i]>=model->mins[i])) return;
	VectorAdd(model->mins,model->maxs,b.center);
	VectorScale(b.center,.5f,b.center);
	b.radius=Distance(model->maxs,b.center);
	if (!(b.radius>0)) return;
	b.valid=qtrue;
	for (i=0;i<model->numSurfaces && !MeshDone();i++) {
		dsurface_t *s=&f->surfaces[model->firstSurface+i];
		dshader_t *material;
		drawVert_t *v;
		qhandle_t shader;
		if (!RangeOK(s->shaderNum,1,f->shaderCount) ||
			!RangeOK(s->firstVert,s->numVerts,f->vertCount) ||
			!RangeOK(s->firstIndex,s->numIndexes,f->indexCount)) continue;
		material=&f->shaders[s->shaderNum];
		if ((material->surfaceFlags&SURF_NODRAW) || !memchr(material->shader,0,MAX_QPATH)) continue;
		if (!b.probing && !b.material[0])
			Q_strncpyz(b.material,material->shader,sizeof(b.material));
		shader=b.probing ? 0 : trap->R_RegisterShader(material->shader);
		if (!shader) shader=cgs.media.whiteShader;
		v=f->verts+s->firstVert;
		if (s->surfaceType==MST_PATCH && s->patchWidth>0 && s->patchWidth<=129 &&
			s->patchHeight>0 && s->patchHeight<=129 && s->patchHeight*s->patchWidth<=s->numVerts)
			Patch(v,s->patchWidth,s->patchHeight,shader);
		else if (s->surfaceType==MST_PLANAR || s->surfaceType==MST_TRIANGLE_SOUP)
			for (j=0;j+2<s->numIndexes && !MeshDone();j+=3) {
				int *idx=f->indexes+s->firstIndex+j;
				if (RangeOK(idx[0],1,s->numVerts) && RangeOK(idx[1],1,s->numVerts) && RangeOK(idx[2],1,s->numVerts))
					Triangle(shader,v+idx[0],v+idx[1],v+idx[2]);
			}
	}
}

static int CompareNames(const void *a,const void *other) {
	return Q_stricmp(a,other);
}

static int SourceSlot(const char *name) {
	for (int slot=0;slot<cgs.brushSourceCount;slot++)
		if (!Q_stricmp(name,cgs.brushSources[slot].name)) return slot;
	return -1;
}

// Do not translate with the visible ordinal. Hidden brushes and each BSP's
// world model consume real indices even though they never appear in the UI.
static int PlacementModel(void) {
	int slot=SourceSlot(b.map), index;
	if (slot<0 || b.number<=0 || b.number>=b.file.modelCount ||
		cgs.brushSources[slot].count!=b.file.modelCount) return 0;
	if (slot) {
		const char *source=CG_ConfigString(CS_BSP_MODELS+cgs.brushSources[slot].configSlot);
		if (source[0]!='#' || Q_stricmp(source+1,b.map)) return 0;
	}
	index=cgs.brushSources[slot].first+b.number;
	if (index<=0 || index>=cgs.numInlineModels || !cgs.inlineDrawModel[index]) return 0;
	return index;
}

static void Filter(void) {
	int i;
	b.message[0]=0;
	b.row=b.top=b.total=0;
	for (i=0;i<(b.allMaps?b.count:b.loaded);i++)
		if (strstr(b.names[i],b.filter)) b.matches[b.total++]=i;
}

static void ListMaps(void) {
	static char list[MAX_NAMES*MAX_QPATH];
	char *name=list;
	int i,n=trap->FS_GetFileList("maps",".bsp",list,sizeof(list));
	b.count=0;
	for (i=0;i<cgs.brushSourceCount;i++) {
		Q_strncpyz(b.names[b.count],cgs.brushSources[i].name,MAX_QPATH);
		Q_strlwr(b.names[b.count++]);
	}
	b.loaded=b.count;
	for (i=0;i<n && b.count<MAX_NAMES;i++) {
		int len=(int)strlen(name);
		char *next=name+len+1;
		if (len>4 && len<60 && !Q_stricmp(name+len-4,".bsp")) {
			name[len-4]=0;
			Q_strlwr(name);
			if (SourceSlot(name)<0 && strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789_-/")==strlen(name) &&
				*name!='/' && !strstr(name,"//") && name[len-5]!='/')
				Q_strncpyz(b.names[b.count++],name,MAX_QPATH);
		}
		name=next;
	}
	qsort(b.names+b.loaded,b.count-b.loaded,MAX_QPATH,CompareNames);
	b.filter[0]=0;
	Filter();
}

// Use the same geometry checks as rendering, stopping after the first
// triangle and deferring shader registration until the model is selected.
static int IndexVisibleBrushes(void) {
	b.visibleCount=0;
	b.probing=qtrue;
	for (int number=1;number<b.file.modelCount;number++) {
		BuildBrush(number);
		if (b.triangles) b.visible[b.visibleCount++]=number;
	}
	b.probing=qfalse;
	return b.visibleCount;
}

static void OpenMap(const char *name,int number) {
	if (!LoadFile(name) || !IndexVisibleBrushes()) {
		ReleaseFile();
		Q_strncpyz(b.message,"No usable models. Choose another map.",sizeof(b.message));
		Com_Printf("Cannot preview %s (no usable inline models).\n",name);
		return;
	}
	ReadLabels();
	Q_strncpyz(b.map,name,sizeof(b.map));
	b.yaw=0;
	b.distance=192;
	b.message[0]=0;
	b.mode=PREVIEW;
	// Direct jumps use BSP numbers. Skip forward over hidden brushes.
	b.selected=0;
	while (b.selected<b.visibleCount && b.visible[b.selected]<number) b.selected++;
	if (b.selected==b.visibleCount) b.selected=0;
	BuildBrush(b.visible[b.selected]);
	if (number!=b.number && number!=1)
		Com_Printf("No preview for *%d. Showing *%d instead.\n",number,b.number);
}

void CG_BrushBrowserClose(void) {
	if (!b.mode) return;
	b.mode=OFF;
	ReleaseFile();
	trap->Key_SetCatcher(trap->Key_GetCatcher() & ~KEYCATCH_CGAME);
}

void CG_BrushBrowser_f(void) {
	int i;
	char arg[MAX_QPATH];
	if (b.mode) { CG_BrushBrowserClose(); return; }
	if (!cg.snap || cg.demoPlayback || cgs.serverMod!=SVMOD_LMD ||
		(trap->Key_GetCatcher()&KEYCATCH_CGAME)) {
		Com_Printf("Open funcs in a Lugormod game with other menus closed.\n");
		return;
	}
	b.allMaps=qfalse;
	ListMaps();
	b.mode=LISTING;
	b.pressed=qfalse;
	cgs.cursorX=320;
	cgs.cursorY=240;
	trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
	Q_strncpyz(arg,CG_Argv(1),sizeof(arg));
	for (i=0;i<b.count;i++) if (!Q_stricmp(arg,b.names[i])) {
		int num=atoi(CG_Argv(2));
		if (i>=b.loaded) { b.allMaps=qtrue; Filter(); }
		OpenMap(b.names[i],num>0 ? num : 1);
		break;
	}
}

static void Transform(vec3_t pos,vec3_t axis[3]) {
	vec3_t angles={0,b.yaw,0};
	refdef_t *r=&cg.refdef;
	AnglesToAxis(angles,axis);
	VectorMA(r->vieworg,b.distance,r->viewaxis[0],pos);
	if (b.mode==HOLDING) {
		VectorMA(pos,(320-cgs.cursorX)/320.f*b.distance*tanf(DEG2RAD(r->fov_x*.5f)),r->viewaxis[1],pos);
		VectorMA(pos,(240-cgs.cursorY)/240.f*b.distance*tanf(DEG2RAD(r->fov_y*.5f)),r->viewaxis[2],pos);
	}
}

void CG_BrushBrowserScene(void) {
	vec3_t pos,axis[3];
	float scale;
	int i,j;
	if (b.mode<PREVIEW || !b.valid) return;
	Transform(pos,axis);
	scale=b.mode==PREVIEW ? 0.30f*b.distance/b.radius : 1;
	for (i=0;i<b.triangles*3;i++) {
		b.world[i]=b.mesh[i];
		VectorCopy(pos,b.world[i].xyz);
		for (j=0;j<3;j++)
			VectorMA(b.world[i].xyz,b.mesh[i].xyz[j]*scale,axis[j],b.world[i].xyz);
	}
	for (i=0;i<b.triangles;i=j) {
		for (j=i+1;j<b.triangles && b.shaders[j]==b.shaders[i];j++) {}
		trap->R_AddPolysToScene(b.shaders[i],3,b.world+i*3,j-i);
	}
}

static void Confirm(void) {
	vec3_t pivot,axis[3];
	int placement;
	int i;
	if (b.mode==LISTING) {
		if (b.total) OpenMap(b.names[b.matches[b.row]],1);
		return;
	}
	placement=PlacementModel();
	if (!b.valid || !b.triangles || !placement) return;
	if (b.mode==PREVIEW) {
		b.mode=HOLDING;
		cgs.cursorX=320;
		cgs.cursorY=240;
		return;
	}
	Transform(pivot,axis);
	for (i=0;i<3;i++) VectorMA(pivot,-b.center[i],axis[i],pivot);
	trap->SendClientCommand(va("place func_static * origin,%.1f %.1f %.1f,model,*%d,angles,0 %.1f 0",
		pivot[0],pivot[1],pivot[2],placement,b.yaw));
	CG_BrushBrowserClose();
}

static void Step(int delta) {
	if (b.mode==LISTING) {
		b.message[0]=0;
		if (!b.total) return;
		b.row=(b.row+delta+b.total*ROWS)%b.total;
		if (b.row<b.top) b.top=b.row;
		if (b.row>=b.top+ROWS) b.top=b.row-ROWS+1;
	} else {
		int n=b.visibleCount;
		b.selected=(b.selected+delta+n*ROWS)%n;
		BuildBrush(b.visible[b.selected]);
	}
}

static qboolean Over(int x,int y,int w,int h) {
	return cgs.cursorX>=x && cgs.cursorX<x+w && cgs.cursorY>=y && cgs.cursorY<y+h;
}

static float BrowserClamp(float lo,float hi,float v) { return v<lo ? lo : v>hi ? hi : v; }

qboolean CG_BrushBrowserMouse(int x,int y) {
	if (!b.mode) return qfalse;
	cgs.cursorX=BrowserClamp(0,639,cgs.cursorX+x);
	cgs.cursorY=BrowserClamp(0,479,cgs.cursorY+y);
	return qtrue;
}

qboolean CG_BrushBrowserKey(int key,qboolean down) {
	int len=(int)strlen(b.filter);
	if (!b.mode) return qfalse;
	if (key==A_ENTER || key==A_MOUSE1) {
		if (!down) { b.pressed=qfalse; return qtrue; }
		if (b.pressed) return qtrue;
		b.pressed=qtrue;
	}
	if (!down) return qtrue;
	if (key&K_CHAR_FLAG) {
		int ch=key&255;
		if (b.mode==LISTING && ch && strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-/",ch) && len<MAX_QPATH-1) {
			b.filter[len]=ch;
			b.filter[len+1]=0;
			Q_strlwr(b.filter);
			Filter();
		}
		return qtrue;
	}
	switch (key) {
	case A_ESCAPE: CG_BrushBrowserClose(); break;
	case A_TAB:
		if (b.mode==LISTING) { b.allMaps=!b.allMaps; Filter(); }
		break;
	case A_MOUSE2:
		if (b.mode==HOLDING) b.mode=PREVIEW;
		else if (b.mode==PREVIEW) { ReleaseFile(); b.mode=LISTING; }
		else CG_BrushBrowserClose();
		break;
	case A_BACKSPACE:
		if (b.mode==LISTING && len) { b.filter[len-1]=0; Filter(); }
		break;
	case A_MWHEELUP: Step(-1); break;
	case A_MWHEELDOWN: Step(1); break;
	case A_PAGE_UP: Step(-ROWS); break;
	case A_PAGE_DOWN: Step(ROWS); break;
	case A_CURSOR_UP: case A_CURSOR_DOWN:
		if (b.mode==HOLDING) b.distance=BrowserClamp(32,8192,b.distance+(key==A_CURSOR_UP ? 32 : -32));
		else Step(key==A_CURSOR_UP ? -1 : 1);
		break;
	case A_CURSOR_LEFT: case A_CURSOR_RIGHT:
		if (b.mode!=LISTING) b.yaw=fmodf(b.yaw+(key==A_CURSOR_LEFT ? 345 : 15),360);
		break;
	case A_ENTER: Confirm(); break;
	case A_MOUSE1:
		if (b.mode==HOLDING) Confirm();
		else if (b.mode==LISTING && Over(148,68,344,20)) {
			b.allMaps=cgs.cursorX>=320;
			Filter();
		}
		else if (Over(148,381,99,26)) Step(-1);
		else if (Over(393,381,99,26)) Step(1);
		else if (Over(251,381,138,26)) Confirm();
		else if (b.mode==LISTING && Over(148,110,344,264)) {
			int row=b.top+(int)(cgs.cursorY-110)/22;
			if (row<b.total) { b.row=row; Confirm(); }
		}
		break;
	}
	return qtrue;
}

static vec4_t panel={.025f,.055f,.08f,.94f}, accent={.39f,.95f,.87f,1}, focus={.08f,.33f,.36f,.98f};
static void Label(int x,int y,const char *s,const float *color) {
	CG_DrawStringExt(x,y,s,color,qtrue,qtrue,6,12,56);
}

static void Button(int x,int width,const char *title) {
	CG_FillRect(x,381,width,26,Over(x,381,width,26)?focus:panel);
	CG_DrawRect(x,381,width,26,1,accent);
	Label(x+width/2-3*(int)strlen(title),388,title,colorWhite);
}

void CG_BrushBrowserDraw(void) {
	int i;
	if (!b.mode) return;
	if (!(trap->Key_GetCatcher()&KEYCATCH_CGAME)) { CG_BrushBrowserClose(); return; }
	if (b.mode==LISTING) {
		if (b.loaded!=cgs.brushSourceCount) ListMaps();
		CG_FillRect(140,40,360,374,panel);
		Label(150,48,"LUGORMOD   /   BRUSH BROWSER",accent);
		Label(385,48,va("%d / %d MAPS",b.total?b.row+1:0,b.total),colorWhite);
		for (i=0;i<2;i++) {
			int x=148+172*i;
			qboolean active=(qboolean)(i==b.allMaps);
			if (active || Over(x,68,172,20)) CG_FillRect(x,68,172,20,focus);
			if (active) CG_FillRect(x,86,172,2,accent);
			Label(x+54,71,i?"ALL MAPS":"LOADED",active?accent:colorWhite);
		}
		Label(150,93,b.message[0]?b.message:b.filter[0]?va("> %s_",b.filter):"Type to filter maps...",colorWhite);
		for (i=0;i<ROWS && i+b.top<b.total;i++) {
			int y=110+i*22, id=b.matches[b.top+i];
			const char *range="Preview only";
			if (id<b.loaded) {
				int base=cgs.brushSources[id].first, count=cgs.brushSources[id].count;
				range=count>1 ? va("*%d - *%d",base+1,base+count-1) : "No brushes";
			}
			if (Over(148,y,344,22) || b.row==i+b.top) CG_FillRect(148,y,344,22,focus);
			Label(152,y+5,va("%.34s",b.names[id]),b.row==i+b.top?accent:colorWhite);
			Label(380,y+5,range,id<b.loaded?accent:colorWhite);
		}
		if (!b.total) Label(207,200,"No maps match. Backspace to edit.",colorWhite);
		Button(251,138,"OPEN MAP");
	} else {
		brushInfo_t *info=&b.info[b.number];
		dmodel_t *model=&b.file.models[b.number];
		vec3_t size;
		int placement=PlacementModel();
		VectorSubtract(model->maxs,model->mins,size);
		CG_FillRect(140,30,360,94,panel);
		CG_FillRect(140,30,3,94,accent);
		Label(150,37,va("%.28s",b.map),accent);
		Label(343,37,va("%d/%d visible    %.0f deg",b.selected+1,b.visibleCount,b.yaw),colorWhite);
		Label(150,54,va("Original model  *%d",b.number),colorWhite);
		Label(321,54,placement?va("Placement model  *%d",placement):"PREVIEW ONLY",accent);
		Label(150,71,va("%.23s   %.27s",info->classname[0]?info->classname:"Inline model",info->target),colorWhite);
		Label(150,88,va("Size  %.0f x %.0f x %.0f%s",size[0],size[1],size[2],b.clipped?"   Partial preview":""),colorWhite);
		Label(150,105,va("Shader  %.47s",b.material),colorWhite);
		if (!placement) {
			CG_FillRect(140,349,360,24,panel);
			Label(150,355,SourceSlot(b.map)<0?"Load this map with misc_bsp to enable placement.":
				"Model range mismatch. Reconnect before placing.",accent);
		}
		if (b.mode==PREVIEW) {
			if (placement) Button(251,138,"GRAB");
			else Label(282,388,"PREVIEW ONLY",colorWhite);
		}
	}
	if (b.mode!=HOLDING) {
		Button(148,99,"< PREV");
		Button(393,99,"NEXT >");
	}
	CG_FillRect(115,418,410,26,panel);
	Label(123,425,b.mode==HOLDING?"Click place  Up/down depth  Left/right rotate  RMB back":
		b.mode==LISTING?"Tab maps   Wheel scroll   Click open   Esc close":
		"Wheel cycle   Left/right rotate   RMB maps   Esc close",colorWhite);
	trap->R_SetColor(NULL);
	CG_DrawPic(cgs.cursorX-8,cgs.cursorY-8,16,16,cgs.media.selectCursor);
}
