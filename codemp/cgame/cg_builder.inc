// 3D workspace. All transforms remain local until Apply. The server owns
// selection, revision validation, permissions, history, and actual spawning.
enum { BUILD_MOVE, BUILD_ROTATE, BUILD_SCALE };
typedef struct {
    qhandle_t model;
    vec3_t origin,angles,mins,maxs;
    float scale;
    qboolean brush;
} buildObject_t;
static struct {
    buildObject_t obj;
    int tool,axis,drag,changed,revision,selectAt,selectId,shortcut;
    float x[3],y[3],dx[3],dy[3],startX,startY,base,distance;
    float previewYaw;
    qboolean placing,grab,positioned,solid,linking;
    int marked,angleStep,queued;
    vec3_t destination;
    char type[48],destinationType[48],model[MAX_QPATH],target[96],message[144];
    int messageUntil, stampUntil, lastStamp;
} build;

static qboolean InBuilder(void) {
    return hub.open && !hub.suspended && Page("!editor") && page.mode;
}

static void BuilderMessage(const char *text) {
    Q_strncpyz(build.message,text,sizeof(build.message));
    build.messageUntil=cg.time+3000;
}

static const char *BuilderValue(const char *key) {
    for (int i=0;i<page.pairs;i++)
        if (!Q_stricmp(page.pair[i].key,key)) return page.pair[i].value;
    return "";
}

static qboolean BuilderPath(const char *s) {
    return *s && strlen(s)<MAX_QPATH && !strstr(s,"..") &&
        strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-/." )==strlen(s);
}

static qhandle_t BuilderModel(const entityState_t *s) {
    if (s->modelindex<=0 || s->modelGhoul2) return 0;
    if (s->solid==SOLID_BMODEL)
        return s->modelindex<cgs.numInlineModels?cgs.inlineDrawModel[s->modelindex]:0;
    if (s->modelindex>=MAX_MODELS || (s->eType!=ET_GENERAL && s->eType!=ET_MOVER)) return 0;
    return cgs.gameModels[s->modelindex];
}

static void BuilderReset(void) {
    // Preserve the destination across selections, never across sessions.
    buildObject_t *o=&build.obj;
    memset(o,0,sizeof(*o));
    build.drag=build.changed=build.grab=build.placing=build.linking=build.shortcut=0;
    build.queued=build.stampUntil=build.lastStamp=0;
    build.distance=0;
    build.positioned=qtrue;
    build.revision=page.version;
    build.tool=BUILD_MOVE;
    build.axis=0;
    build.messageUntil=0;
    if (!build.angleStep) build.angleStep=1;
    if (!page.step) page.step=1;
    if (!page.version) return;
    Q_strncpyz(build.type,BuilderValue("classname"),sizeof(build.type));
    Q_strncpyz(build.model,BuilderValue("model"),sizeof(build.model));
    build.solid=(atoi(BuilderValue("spawnflags"))&1)!=0;
    VectorCopy(page.origin,o->origin);
    o->scale=atof(BuilderValue("modelscale"));
    if (!(o->scale>0 && o->scale<=100)) o->scale=1;
    if (sscanf(BuilderValue("angles"),"%f %f %f",&o->angles[0],&o->angles[1],&o->angles[2])!=3)
        VectorSet(o->angles,0,atof(BuilderValue("angle")),0);
    for (int i=0;i<3;i++) if (!isfinite(o->angles[i])) o->angles[i]=0;
    if (page.entity>=MAX_CLIENTS && page.entity<ENTITYNUM_WORLD && cg_entities[page.entity].currentValid) {
        entityState_t *s=&cg_entities[page.entity].currentState;
        o->model=BuilderModel(s);
        o->brush=s->solid==SOLID_BMODEL;
    }
    if (o->model) trap->R_ModelBounds(o->model,o->mins,o->maxs);
    else {
        VectorSet(o->mins,-6,-6,-6);
        VectorSet(o->maxs,6,6,6);
    }
    if (o->brush) o->scale=1;
}

static void BuilderSelect(int id) {
    build.selectId=id;
    build.selectAt=Q_max(1,Q_max(cg.time,hub.lastRequest+PANEL_COMMAND_GAP));
    page.version=page.pairs=page.links=0;
    page.input[0][0]=page.input[1][0]=page.input[2][0]=0;
    page.confirm=0;
    BuilderReset();
}

static void BuilderStart(qboolean fresh) {
    page.mode=1;
    if (fresh) {
        int id=Decimal(hub.query) && strlen(hub.query)<=5?atoi(hub.query):-1;
        BuilderSelect(id);
    } else BuilderReset();
}

static void BuilderExit(void) {
    build.selectAt=0;
    hub.walking=hub.builderAssets=qfalse;
    page.mode=0;
    BuilderReset();
}

static void BuilderEnd(void) {
    if (!InBuilder()) return;
    if (page.version && page.version!=build.revision) BuilderReset();
    else if (hub.lines) BuilderMessage(hub.output[0]);
}

static qboolean BuilderBusy(void) {
    return hub.waiting || build.selectAt || build.queued;
}

static qboolean BuilderSend(const char *cmd) {
    if (BuilderBusy() || cg.time<hub.lastRequest+PANEL_COMMAND_GAP) {
        BuilderMessage("Please wait a moment, then try again.");
        return qfalse;
    }
    build.messageUntil=0;
    Request(cmd);
    return qtrue;
}

// Invert the normal 640x480 projection so the pick ray follows the cursor.
static void BuilderRay(vec3_t dir) {
    refdef_t *r=&cg.refdef;
    VectorMA(r->viewaxis[0],(320-cgs.cursorX)/320.f*tanf(DEG2RAD(r->fov_x*.5f)),r->viewaxis[1],dir);
    VectorMA(dir,(240-cgs.cursorY)/240.f*tanf(DEG2RAD(r->fov_y*.5f)),r->viewaxis[2],dir);
    VectorNormalize(dir);
}

// Retain the normal nearest hit for placement. Space alone requests every
// pickable model up to the world surface, sorted from front to back.
typedef struct { int id; float fraction; } builderHit_t;
static void BuilderCollect(builderHit_t *hits,int *count,int id,float fraction) {
    if(!hits || *count>=MAX_GENTITIES)return;
    int i=(*count)++;
    while(i>0 && hits[i-1].fraction>fraction){hits[i]=hits[i-1];i--;}
    hits[i].id=id;hits[i].fraction=fraction;
}
static void BuilderTraceAll(trace_t *tr,vec3_t dir,int skip,builderHit_t *hits,int *count) {
    vec3_t end;
    BuilderRay(dir);
    VectorMA(cg.refdef.vieworg,8192,dir,end);
    // A movement trace can return an invisible lmd_prediction_box instead
    // of its owner. Pick rendered props and real BSP geometry independently.
    trap->CM_Trace(tr,cg.refdef.vieworg,end,NULL,NULL,0,MASK_SHOT,0);
    tr->entityNum=tr->fraction<1?ENTITYNUM_WORLD:ENTITYNUM_NONE;
    float world=tr->fraction;
    for (int i=0;i<cg.snap->numEntities;i++) {
        const entityState_t *s=&cg.snap->entities[i];
        if (s->number<MAX_CLIENTS || s->number>=ENTITYNUM_WORLD || s->number==skip ||
            (s->eFlags&EF_NODRAW)) continue;
        qhandle_t model=BuilderModel(s);
        if (!model) continue;
        centity_t *cent=&cg_entities[s->number];
        if (s->solid==SOLID_BMODEL) {
            trace_t hit;
            clipHandle_t clip=trap->CM_InlineModel(s->modelindex);
            if (!clip) continue;
            trap->CM_TransformedTrace(&hit,cg.refdef.vieworg,end,NULL,NULL,clip,MASK_SHOT,
                cent->lerpOrigin,cent->lerpAngles,0);
            if(hits && hit.fraction<world) BuilderCollect(hits,count,s->number,hit.fraction);
            if (hit.fraction<tr->fraction) { *tr=hit; tr->entityNum=s->number; }
            continue;
        }
        vec3_t mins,maxs,axis[3],rel;
        float scale=s->iModelScale>0?s->iModelScale*.01f:1;
        trap->R_ModelBounds(model,mins,maxs);
        AnglesToAxis(cent->lerpAngles,axis);
        VectorSubtract(cg.refdef.vieworg,cent->lerpOrigin,rel);
        float start=0,limit=8192*(hits?world:tr->fraction);
        int side=-1;
        for (int j=0;j<3;j++) {
            float p=DotProduct(rel,axis[j]),d=DotProduct(dir,axis[j]);
            float a=mins[j]*scale-p,b=maxs[j]*scale-p;
            if (fabsf(d)<.00001f) {
                if (a>0 || b<0) { limit=-1; break; }
            } else {
                a/=d; b/=d;
                if (Q_min(a,b)>start) { start=Q_min(a,b); side=j; }
                limit=Q_min(limit,Q_max(a,b));
            }
        }
        if (side<0 || start>limit || start>=8192*world) continue;
        if(hits) BuilderCollect(hits,count,s->number,start/8192);
        if(start>=8192*tr->fraction)continue;
        tr->fraction=start/8192;
        tr->entityNum=s->number;
        tr->surfaceFlags=0;
        VectorMA(cg.refdef.vieworg,start,dir,tr->endpos);
        VectorScale(axis[side],DotProduct(dir,axis[side])>0?-1:1,tr->plane.normal);
    }
}

static void BuilderTrace(trace_t *tr,vec3_t dir,int skip) {
    BuilderTraceAll(tr,dir,skip,NULL,NULL);
}
static int BuilderPick(void) {
    vec3_t dir;
    trace_t tr;
    BuilderTrace(&tr,dir,ENTITYNUM_NONE);
    return tr.entityNum>=MAX_CLIENTS && tr.entityNum<ENTITYNUM_WORLD?tr.entityNum:-1;
}

static void BuilderPoint(int index,vec3_t out) {
    buildObject_t *o=&build.obj;
    vec3_t axis[3];
    AnglesToAxis(o->angles,axis);
    VectorCopy(o->origin,out);
    for (int j=0;j<3;j++) {
        float v=index<0?(o->mins[j]+o->maxs[j])*.5f:
            (index&(1<<j))?o->maxs[j]:o->mins[j];
        VectorMA(out,v*o->scale,axis[j],out);
    }
}

// Rest the lowest corner along the hit normal on the surface. Keep model
// offsets (especially *brushes) separate from the center being dragged.
static void BuilderGrab(void) {
    trace_t tr;
    vec3_t dir,center,delta,point;
    BuilderPoint(-1,center);
    if (build.distance>0) {
        BuilderRay(dir);
        VectorMA(cg.refdef.vieworg,build.distance,dir,point);
        VectorSubtract(point,center,delta);
        VectorAdd(build.obj.origin,delta,build.obj.origin);
        build.positioned=qtrue;
        build.changed=1;
        return;
    }
    BuilderTrace(&tr,dir,build.placing?ENTITYNUM_NONE:page.entity);
    build.positioned=!tr.startsolid && !tr.allsolid && tr.fraction<1 && !(tr.surfaceFlags&SURF_SKY);
    if (!build.positioned) return;
    float depth=0;
    for (int i=0;i<8;i++) {
        BuilderPoint(i,point);
        VectorSubtract(center,point,delta);
        float d=DotProduct(delta,tr.plane.normal);
        depth=Q_max(depth,d);
    }
    VectorSubtract(tr.endpos,center,delta);
    VectorMA(delta,depth,tr.plane.normal,delta);
    VectorAdd(center,delta,point);
    VectorSubtract(point,cg.refdef.vieworg,point);
    if (DotProduct(point,cg.refdef.viewaxis[0])<12) {
        build.positioned=qfalse;
        return;
    }
    VectorAdd(build.obj.origin,delta,build.obj.origin);
    build.changed=1;
}

// Hide just the original render model during a local transform. Collision
// and networking still use the server state. Copies keep the source visible.
static qboolean DraftReplaces(void);
qboolean CG_BuilderReplaces(const entityState_t *s) {
    return (build.changed || DraftReplaces()) && !build.placing && !hub.walking && build.positioned &&
        InBuilder() && s->number==page.entity && build.obj.model && build.obj.model==BuilderModel(s);
}

static void BuilderGhost(buildObject_t *o) {
    refEntity_t ghost={0};
    ghost.reType=RT_MODEL;
    ghost.hModel=o->model;
    ghost.renderfx=RF_NOSHADOW|RF_FORCE_ENT_ALPHA;
    ghost.shaderRGBA[0]=ghost.shaderRGBA[1]=ghost.shaderRGBA[2]=255;
    ghost.shaderRGBA[3]=165;
    VectorCopy(o->origin,ghost.origin);
    VectorCopy(o->origin,ghost.oldorigin);
    AnglesToAxis(o->angles,ghost.axis);
    if (o->scale!=1) {
        ghost.nonNormalizedAxes=qtrue;
        for (int j=0;j<3;j++) VectorScale(ghost.axis[j],o->scale,ghost.axis[j]);
    }
    trap->R_AddRefEntityToScene(&ghost);
}

static void StudioGhosts(void);
static qboolean StudioOnPanel(void);
static qboolean CatalogScene(void);
void CG_BuilderScene(void) {
    if (hub.walking || !InBuilder() || CatalogScene() || (!page.version && !build.placing)) return;
    StudioGhosts();
    if (build.grab && !StudioOnPanel() && cgs.cursorY>66 && cgs.cursorY<398) BuilderGrab();
    buildObject_t *o=&build.obj;
    if (!o->model || !build.changed || !build.positioned) return;
    if (build.grab) build.previewYaw=o->angles[YAW];
    BuilderGhost(o);
}

// A mouse event can cross a silhouette between drawing and clicking.
// Freeze the last visible pose. A second trace here can hit the far wall.
// Wheel events may also have changed yaw since the last rendered frame.
static void BuilderPin(void) {
    if (!build.positioned || !build.changed) {
        BuilderMessage("Aim at a surface or press F for free placement.");
        return;
    }
    build.obj.angles[YAW]=build.previewYaw;
    build.grab=qfalse;
    build.messageUntil=0;
}

static qboolean BuilderProp(void) {
    return !Q_stricmp(build.type,"misc_model_breakable") || !Q_stricmp(build.type,"misc_model");
}

static void BuilderNewModel(qhandle_t handle,const char *path) {
    BuilderReset();
    memset(&build.obj,0,sizeof(build.obj));
    build.obj.scale=1;
    build.obj.model=handle;
    trap->R_ModelBounds(handle,build.obj.mins,build.obj.maxs);
    Q_strncpyz(build.type,"misc_model_breakable",sizeof(build.type));
    Q_strncpyz(build.model,path,sizeof(build.model));
    build.solid=build.placing=build.grab=qtrue;
    build.positioned=qfalse;
    cgs.cursorX=320;
    cgs.cursorY=280;
}

static qboolean CatalogUseModel(const char *path);
qboolean CG_BuilderBrush(int index,float yaw) {
    if (!hub.open || !Page("funcs")) return qfalse;
    if (!(hub.mask&64)) {
        trap->Print("Placing brushes requires Place permission.\n");
        return qtrue;
    }
    if (index<=0 || index>=cgs.numInlineModels || !cgs.inlineDrawModel[index]) return qfalse;
    // Place-only builders keep the browser's original hold/confirm controls.
    if (!(hub.mask&32)) return qfalse;
    CG_BrushBrowserClose();
    hub.builderAssets=qfalse;
    hub.selected=17;
    RevealAction(hub.selected);
    page.fields=3;
    page.mode=1;
    if (CatalogUseModel(va("*%d",index))) return qtrue;
    BuilderNewModel(cgs.inlineDrawModel[index],va("*%d",index));
    Q_strncpyz(build.type,"func_static",sizeof(build.type));
    build.obj.brush=qtrue;
    build.obj.angles[YAW]=yaw;
    return qtrue;
}

static qboolean BuilderCanCopy(void) {
    if (!(hub.mask&64) || !build.obj.model) return qfalse;
    if (build.obj.brush)
        return !Q_stricmp(build.type,"func_static") && build.model[0]=='*' &&
            Decimal(build.model+1) && (build.placing || !BuilderValue("bspmodel")[0]);
    return BuilderProp() && BuilderPath(build.model);
}

static void BuilderPlaceReply(const char *text) {
    if (!InBuilder() || !build.placing || !build.stampUntil || cg.time>build.stampUntil) return;
    char line[160];
    Q_strncpyz(line,text,sizeof(line));
    Q_CleanStr(line);
    int id;
    if (sscanf(line,"Entity spawned as number %5d",&id)==1 && id>=MAX_CLIENTS && id<ENTITYNUM_WORLD) {
        build.lastStamp=id;
        BuilderMessage(va("Created #%d. Choose Edit last or pin another copy.",id));
    } else if (Q_stristr(line,"failed to spawn entity") || Q_stristr(line,"spawn error")) {
        BuilderMessage("Placement failed. Check the console for the server reason.");
    } else return;
    build.stampUntil=0;
}

static void BuilderPlace(void) {
    buildObject_t *o=&build.obj;
    if (!(hub.mask&64) || !o->model || !build.positioned || !build.changed) return;
    if (cg.time<hub.lastRequest+PANEL_COMMAND_GAP) { BuilderMessage("Wait a moment before placing another copy."); return; }
    // Only copy geometry. Never inherit actions, targets or access rules.
    const char *fields;
    if (o->brush && BuilderCanCopy()) fields=va("func_static * model,%s",build.model);
    else if (!o->brush && BuilderProp() && BuilderPath(build.model))
        fields=va("misc_model_breakable * model,%s,spawnflags,%d,modelscale,%.2f",build.model,build.solid?1:0,o->scale);
    else { BuilderMessage("This model cannot be copied."); return; }
    trap->SendClientCommand(va("place %s,origin,%.6f %.6f %.6f,angles,%.6f %.6f %.6f",
        fields,o->origin[0],o->origin[1],o->origin[2],o->angles[0],o->angles[1],o->angles[2]));
    hub.lastRequest=cg.time;
    build.stampUntil=cg.time+3000;
    build.lastStamp=0;
    // Leave the stamp active, but require a new position before another placement.
    build.grab=qtrue;
    build.positioned=qfalse;
    build.changed=0;
    BuilderMessage("Placement requested. Click another surface or press Esc to finish.");
}

static qboolean StudioWire(void);
static qboolean StudioReserve(void);
static void BuilderApply(void) {
    buildObject_t *o=&build.obj;
    if (build.stampUntil) { BuilderMessage("Waiting for placement confirmation."); return; }
    if (build.grab) { BuilderMessage("Click a surface to pin the preview first."); return; }
    if (build.placing) { BuilderPlace(); return; }
    if (!page.version) return;
    if (build.linking) {
        if (StudioWire()) return;
        if (BuilderSend(va("spawnstring panel set %d target \"%s\"",page.version,build.target))) build.linking=qfalse;
    } else if (build.changed) {
        if (build.tool==BUILD_SCALE)
            BuilderSend(va("spawnstring panel set %d modelscale %.2f",page.version,o->scale));
        else {
            const float *v=build.tool==BUILD_MOVE?o->origin:o->angles;
            BuilderSend(va("spawnstring panel set %d %s \"%.3f %.3f %.3f\"",page.version,
                build.tool==BUILD_MOVE?"origin":"angles",v[0],v[1],v[2]));
        }
    }
}

static qboolean BuilderPending(void) {
    return build.placing || build.changed || build.grab || build.linking || build.queued;
}

static void BuilderMark(void) {
    const char *name=BuilderValue("targetname");
    if (!*name) {
        if (StudioReserve()) return;
        Com_sprintf(page.input[1],160,"targetname");
        Com_sprintf(page.input[2],160,"lmd_%d_%d",page.entity,cg.time);
        page.field=2;
        BuilderExit();
        Feedback("Save a unique targetname, then return and click Set destination.");
        return;
    }
    if (strlen(name)>=sizeof(build.target) || strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./ ")!=strlen(name)) {
        BuilderMessage("Use Properties to edit this target name."); return;
    }
    Q_strncpyz(build.target,name,sizeof(build.target));
    build.marked=page.entity;
    Q_strncpyz(build.destinationType,build.type,sizeof(build.destinationType));
    VectorCopy(page.center,build.destination);
    BuilderMessage("Now click the entity that should activate this destination.");
}

static float *BuilderComponent(int axis) {
    if (build.tool==BUILD_SCALE) return &build.obj.scale;
    // Quake angles are pitch about Y, yaw about Z and roll about X.
    static const int rotation[3]={ROLL,PITCH,YAW};
    if (build.tool==BUILD_ROTATE) return &build.obj.angles[rotation[axis]];
    return &build.obj.origin[axis];
}

static void BuilderAdjust(float base,int steps) {
    float *component=BuilderComponent(build.axis);
    float amount=build.tool==BUILD_SCALE?.1f:build.tool==BUILD_ROTATE?build.angleStep:page.step;
    float value=base+steps*amount;
    if (build.tool==BUILD_SCALE) value=Com_Clamp(.1f,10.f,value);
    if (build.tool==BUILD_ROTATE) value=fmodf(value,360.f);
    if (*component!=value) {
        vec3_t before,after;
        qboolean pivot=build.placing && build.tool!=BUILD_MOVE;
        if (pivot) BuilderPoint(-1,before);
        *component=value;
        if (pivot) {
            BuilderPoint(-1,after);
            VectorSubtract(before,after,before);
            VectorAdd(build.obj.origin,before,build.obj.origin);
        }
        build.changed=1;
    }
}

static void BuilderDrag(void) {
    if (!build.drag) return;
    int i=build.axis;
    float pixels=(cgs.cursorX-build.startX)*build.dx[i]+(cgs.cursorY-build.startY)*build.dy[i];
    BuilderAdjust(build.base,(int)roundf(pixels/12));
}

static qboolean StudioOverlay(void);
static void BuilderHandles(void) {
    vec3_t center,point;
    float x,y;
    for (int i=0;i<3;i++) build.x[i]=build.y[i]=-100;
    if ((!page.version && !build.placing) || !build.positioned) return;
    BuilderPoint(-1,center);
    if (!CG_WorldCoordToScreenCoord(center,&x,&y)) return;
    if (build.obj.model) {
        float px[8],py[8];
        qboolean visible[8];
        for (int i=0;i<8;i++) {
            BuilderPoint(i,point);
            visible[i]=CG_WorldCoordToScreenCoord(point,&px[i],&py[i]);
            if (!visible[i]) continue;
            for (int bit=1;bit<8;bit*=2) if ((i&bit) && visible[i-bit])
                Segment(px[i],py[i],px[i-bit],py[i-bit],build.changed?gold:mint);
        }
    }
    if (!build.placing) {
        for (int i=0;!StudioOverlay() && page.linksVisible && i<page.links;i++) {
            float a,b;
            if (!CG_WorldCoordToScreenCoord(page.targets[i],&a,&b)) continue;
            vec4_t *col=page.incomingLink[i]?&gold:&mint;
            Segment(x,y,a,b,*col);
            if (a>0 && a<584 && b>70 && b<380)
                Paint(a,b,.51f,*col,va("%s #%d",page.incomingLink[i]?"FROM":"TO",page.targetId[i]));
        }
        float a,b;
        if (build.marked && build.marked!=page.entity && CG_WorldCoordToScreenCoord(build.destination,&a,&b)) {
            if (build.linking) Segment(x,y,a,b,gold);
            if (a>0 && a<576 && b>90 && b<395) Paint(a,b-24,.5f,gold,va("DEST #%d",build.marked));
        }
    }
    if (build.grab || build.linking || x<0 || x>640 || y<54 || y>417) return;
    for (int i=0;i<3;i++) {
        float a,b;
        VectorCopy(center,point);
        point[i]+=Q_max(16.f,Distance(center,cg.refdef.vieworg)*.23f);
        if (!CG_WorldCoordToScreenCoord(point,&a,&b)) continue;
        float len=sqrtf((a-x)*(a-x)+(b-y)*(b-y));
        float dx=len<3?.7071f:(a-x)/len,dy=len<3?-.7071f:(b-y)/len;
        if (!build.drag) { build.dx[i]=dx; build.dy[i]=dy; }
        float radius=76;
        for (int j=0;j<i;j++) {
            float u=x+dx*radius-build.x[j],v=y+dy*radius-build.y[j];
            if (u*u+v*v<780) { radius-=28; j=-1; }
        }
        a=build.x[i]=x+dx*radius;
        b=build.y[i]=y+dy*radius;
        Segment(x,y,a,b,axisColors[i]);
        CG_FillRect(a-5,b-5,10,10,axisColors[i]);
        if (i==build.axis) CG_DrawRect(a-7,b-7,14,14,1,colorWhite);
        Paint(a+8,b-10,.6f,axisColors[i],va("%c",'X'+i));
    }
}

#include "cg_entity_create.inc"
static qboolean StudioOverlay(void) {return studio.tab==2 || studio.tab==3;}
static qboolean StudioReserve(void) {
    if(!studio.capable) return qfalse;
    StudioSend("receiver");
    return qtrue;
}
static qboolean StudioWire(void) {
    if(!studio.autoName || studio.autoName!=build.marked) return qfalse;
    if(BuilderSend(va("spawnstring panel work %d wire %d %s",page.version,build.marked,build.target))) {
        studio.wireVersion=page.version;
        build.linking=qfalse;
    }
    return qtrue;
}

enum {
    BT_MOVE, BT_TURN, BT_SIZE, BT_GRAB, BT_COPY, BT_UNDO, BT_REDO, BT_WALK, BT_DONE,
    BT_PROPS, BT_BRUSH, BT_KEYS, BT_LINKS, BT_MARK, BT_LINK, BT_STEP, BT_CANCEL, BT_APPLY,
    BT_COUNT
};
static int BuilderButton(int i,qboolean draw) {
    static const char *names[]={"Move","Rotate","Scale","Grab","Copy","Undo","Redo","Walk","Done",
        "MD3","Brushes","Keys","Show lines","Set destination","Connect","Step","Cancel","Apply"};
    int x=i<9?87+60*i:13+68*(i%9),y=i<9?12:436,w=i<9?58:66;
    // One connection button follows the workflow. T and L still work independently.
    qboolean source=build.marked && page.version && build.marked!=page.entity;
    if (i==BT_LINKS) w=84;
    if (i==BT_MARK || i==BT_LINK) {
        if ((i==BT_LINK)!=source) return 0;
        x=303;
        w=116;
    }
    // Drawing, tooltips and hit testing must agree. Keep the remaining
    // controls in their usual locations when an action becomes unavailable.
    qboolean pending=BuilderPending();
    if (i<=BT_GRAB && ((!page.version && !build.placing) || build.linking ||
        (pending && !build.placing && !(i==BT_GRAB && build.tool==BUILD_MOVE && !build.grab)))) return 0;
    if (i==BT_SIZE && (!BuilderProp() || build.obj.brush)) return 0;
    if (i==BT_COPY && (build.placing?build.obj.brush:pending || !BuilderCanCopy())) return 0;
    if (i==BT_UNDO && (pending || !page.version || !page.undo)) return 0;
    if (i==BT_REDO && (pending || !page.version || page.undo>=page.count)) return 0;
    if ((i==BT_DONE || i==BT_KEYS || i==BT_PROPS || i==BT_BRUSH) && pending) return 0;
    if ((i==BT_MARK || i==BT_LINK || i==BT_LINKS) && (!page.version || pending)) return 0;
    if (i==BT_STEP && ((!page.version && !build.placing) || build.grab || build.linking || build.tool==BUILD_SCALE)) return 0;
    if (i==BT_CANCEL && !pending && !build.marked) return 0;
    if (i==BT_APPLY && (!pending || build.grab || build.stampUntil)) return 0;
    if (!draw) return Hit(x,y,w,26);
    qboolean active=(i<=BT_SIZE && build.tool==i) || (i==BT_GRAB && build.grab) ||
        (i==BT_LINKS && page.linksVisible) || (i==BT_LINK && build.linking);
    const char *label=names[i];
    if (i==BT_LINKS && page.linksVisible) label="Hide lines";
    if (i==BT_MARK && build.marked) label="Clear destination";
    if (i==BT_LINK) label=build.linking?"Stop preview":
        !Q_stricmp(BuilderValue("target"),build.target)?va("Targets #%d",build.marked):va("Connect to #%d",build.marked);
    if (i==BT_STEP) label=build.tool==BUILD_ROTATE?va("%d deg",build.angleStep):
        build.tool==BUILD_SCALE?"0.10x":va("%d u",page.step);
    if (build.placing) {
        if (i==BT_APPLY) label="Place";
        if (i==BT_COPY && !build.obj.brush) label=build.solid?"Solid":"Decor";
    }
    if (i==BT_KEYS) label="Properties";
    if (i==BT_UNDO) label="Undo key";
    if (i==BT_REDO) label="Redo key";
    if (i==BT_APPLY && !build.placing) label=build.linking?"Connect":build.tool==BUILD_MOVE?"Apply move":build.tool==BUILD_ROTATE?"Rotate":"Resize";
    Button(x,y,w,label,active);
    if (active) CG_DrawRect(x,y,w,26,2,mint);
    return 0;
}

static void BuilderWalk(void) {
    if (build.queued || build.drag) { BuilderMessage("Finish this operation before moving."); return; }
    hub.walking=qtrue;
    trap->Key_SetCatcher(trap->Key_GetCatcher()&~KEYCATCH_CGAME);
}

static void BuilderAction(int action) {
    if (action==BT_WALK && !build.queued) { BuilderWalk(); return; }
    if (action==BT_CANCEL) { BuilderReset(); studio.autoName=0;build.marked=0; return; }
    if (BuilderBusy()) return;
    // Hold one explicit action until the command flood window is clear.
    // The preview is locked while waiting, and Esc or Cancel drops the action.
    if (cg.time<hub.lastRequest+PANEL_COMMAND_GAP &&
        ((action==BT_APPLY && !build.grab && BuilderPending()) ||
        ((action==BT_UNDO || action==BT_REDO) && !BuilderPending()))) {
        build.queued=action;
        return;
    }
    if (action==BT_APPLY) { BuilderApply(); return; }
    if (action==BT_STEP) {
        if (build.tool==BUILD_ROTATE) build.angleStep=build.angleStep==1?5:build.angleStep==5?15:build.angleStep==15?45:build.angleStep==45?90:1;
        else if (build.tool==BUILD_MOVE) page.step=page.step>=64?1:page.step*2;
        return;
    }
    if (action==BT_LINK && build.linking) {
        build.linking=qfalse;
        BuilderMessage("Preview closed. The original target is unchanged.");
        return;
    }
    if (action==BT_LINKS) {
        page.linksVisible=!page.linksVisible;
        BuilderMessage(!page.linksVisible?"Connection lines hidden. Existing connections are unchanged.":
            !page.version?"Select an entity to see its connections.":
            !page.links?"No connections reported for this entity.":
            "FROM activates this entity. TO is what this entity activates.");
        return;
    }
    if (build.placing && action==BT_COPY && !build.obj.brush) { build.solid=!build.solid; return; }
    if (BuilderPending() && !(build.placing && action<=BT_GRAB) &&
        !(build.changed && build.tool==BUILD_MOVE && action==BT_GRAB)) {
        BuilderMessage("Apply or cancel the current preview first."); return;
    }
    if (action==BT_DONE) { CG_PanelClose(); return; }
    if (action==BT_KEYS) { BuilderExit(); return; }
    if (action==BT_BRUSH) { hub.builderAssets=qtrue; SelectAction(21); return; }
    if (action==BT_PROPS) {
        hub.builderAssets=qtrue;
        SelectAction(22);
        return;
    }
    if (!page.version && !build.placing) { BuilderMessage("Click an entity in the map first."); return; }
    if (action<=BT_SIZE) {
        if (action==BT_SIZE && (!BuilderProp() || build.obj.brush)) {
            BuilderMessage("Uniform scale is available for model props."); return;
        }
        build.tool=action;
        build.axis=action==BUILD_ROTATE?2:0;
        if (build.positioned) build.grab=qfalse;
        else BuilderMessage("Press F for free placement or choose a more distant surface.");
    } else if (action==BT_GRAB) {
        build.tool=BUILD_MOVE;
        build.grab=qtrue;
        build.positioned=qfalse;
    } else if (action==BT_COPY) {
        if (!BuilderCanCopy()) { BuilderMessage("Copy needs a model prop or loaded func_static and Place permission."); return; }
        build.placing=build.grab=qtrue;
        build.positioned=qfalse;
    } else if (action==BT_MARK) {
        studio.autoName=0;
        if (build.marked==page.entity) {
            build.marked=0;
            BuilderMessage("Destination cleared. Existing connections are unchanged.");
        } else BuilderMark();
    }
    else if (action==BT_LINK) {
        if (!build.marked || build.marked==page.entity) BuilderMessage("Select the receiver first and click Set destination.");
        else if (!Q_stricmp(BuilderValue("target"),build.target))
            BuilderMessage("This entity already targets that name. Show lines to inspect it.");
        else { build.messageUntil=0; build.linking=qtrue; }
    } else if (action==BT_UNDO || action==BT_REDO) {
        if (action==BT_UNDO?!page.undo:page.undo>=page.count) BuilderMessage("No more history for this entity.");
        else BuilderSend(va("spawnstring panel %s %d",action==BT_UNDO?"undo":"redo",page.version));
    }
}

#include "cg_builder_markers.inc"
#include "cg_flow.inc"
#include "cg_workspace_ui.inc"
static qboolean StudioOnPanel(void) {return studio.tab && Hit(406,69,226,326);}
static qboolean BuilderKey(int key,qboolean down) {
    if(flow.open)return FlowKey(key,down);
    if(studio.searching)return down?StudioKey(key):qtrue;
    if (palette.mode) return CatalogKey(key,down);
    if (key&K_CHAR_FLAG) return qtrue;
    if (!down) {
        if (key==A_MOUSE1 && build.drag) { BuilderDrag(); build.drag=0; }
        return qtrue;
    }
    if((hub.mask&1024) && (key=='v' || key=='V' || (key==A_MOUSE1 && Hit(13,38,86,26)))) {
        marks.mode=(marks.mode+1)%3;
        marks.next=marks.expires=0;
        StudioNote(!marks.mode?"Markers hidden.":marks.mode==1?"Triggers only. Click a T to inspect.":"Triggers and hidden entities. Click a marker to inspect.");
        return qtrue;
    }
    if (!build.drag && StudioKey(key)) return qtrue;
    if (build.drag || (build.queued && key!=A_MOUSE1)) return qtrue;
    if (key==A_MOUSE1) {
        if (Hit(13,12,72,26)) {
            if (build.placing && build.lastStamp && build.grab) {
                int id=build.lastStamp;
                BuilderReset();
                BuilderSelect(id);
            } else if (!BuilderPending() && (hub.mask&64)) CatalogOpen();
            return qtrue;
        }
        for (int i=0;i<BT_COUNT;i++) if (BuilderButton(i,qfalse)) { BuilderAction(i); return qtrue; }
        if (BuilderBusy() || cgs.cursorY<66 || cgs.cursorY>=398) return qtrue;
        if (build.grab) {
            BuilderPin();
            return qtrue;
        }
        if (build.linking) return qtrue;
        if (page.version || build.placing) {
            for (int i=0;i<3;i++) if (Hit((int)build.x[i]-10,(int)build.y[i]-10,20,20)) {
                build.drag=1;
                build.axis=i;
                build.startX=cgs.cursorX;
                build.startY=cgs.cursorY;
                build.base=*BuilderComponent(i);
                return qtrue;
            }
        }
        if (BuilderPending()) { BuilderMessage("Apply or cancel the preview before selecting another entity."); return qtrue; }
        int pick=MarkerAtCursor();
        int id=pick>=0?marks.items[pick].id:BuilderPick();
        if(id<0)id=MarkerVolumes(NULL,NULL);
        if (id>=0) BuilderSelect(id);
        else BuilderMessage("No entity under the cursor. Use Properties to enter an entity ID.");
        return qtrue;
    }
    if (key==A_SPACE && !BuilderBusy()) {
        if (build.grab) {
            BuilderPin();
        } else if (!BuilderPending()) {
            builderHit_t hits[MAX_GENTITIES];
            trace_t tr;
            vec3_t ray;
            int n=0,next=0;
            BuilderTraceAll(&tr,ray,ENTITYNUM_NONE,hits,&n);
            for(int i=0;i<marks.count && marks.mode && cg.time<marks.expires;i++){
                builderMarker_t *m=&marks.items[i];
                if(m->visible && Hit(m->x-11,m->y-11,22,22))BuilderCollect(hits,&n,m->id,0);
            }
            MarkerVolumes(hits,&n);
            if(!n) BuilderMessage("No entity here. Use Tools > Map for hidden entities.");
            else {
                for(int i=0;i<n;i++) if(page.version && hits[i].id==page.entity) {
                    next=(i+n+(trap->Key_IsDown(A_SHIFT)?-1:1))%n;
                    break;
                }
                BuilderSelect(hits[next].id);
                StudioNote(va("Under cursor   %d of %d   #%d    Space cycles. Shift + Space reverses.",next+1,n,hits[next].id));
            }
        }
    }
    else if (key==A_ENTER) BuilderAction(BT_APPLY);
    else if (key==A_BACKSPACE) BuilderAction(trap->Key_IsDown(A_SHIFT)?BT_REDO:BT_UNDO);
    else if (key=='t' || key=='T') build.shortcut=key;
    else if ((key=='f' || key=='F') && build.grab) {
        build.distance=build.distance>0?0:Com_Clamp(128,4096,Distance(build.obj.mins,build.obj.maxs)*build.obj.scale*1.25f);
        build.messageUntil=0;
    }
    else if (key=='l' || key=='L') BuilderAction(BT_LINK);
    else if ((key=='n' || key=='N') && !BuilderBusy() && !build.grab && !build.linking &&
             (page.version || build.placing) && build.tool==BUILD_MOVE && build.positioned) {
        for (int i=0;i<3;i++) build.obj.origin[i]=roundf(build.obj.origin[i]/page.step)*page.step;
        build.changed=1;
    }
    else if (key==A_TAB || key==trap->Key_GetKey("builder")) BuilderAction(BT_WALK);
    else if (key=='m' || key=='M') BuilderAction(BT_MOVE);
    else if (key=='r' || key=='R') BuilderAction(BT_TURN);
    else if (key=='v' || key=='V') BuilderAction(BT_SIZE);
    else if (key=='c' || key=='C') BuilderAction(BT_COPY);
    else if (key=='g' || key=='G') BuilderAction(BT_GRAB);
    else if (key=='z' || key=='Z') BuilderAction(BT_UNDO);
    else if (key=='y' || key=='Y') BuilderAction(BT_REDO);
    else if (key=='e' || key=='E' || key=='p' || key=='P' || key=='b' || key=='B' || key=='k' || key=='K') build.shortcut=key;
    else if (!BuilderBusy() && !build.linking && (page.version || build.placing)) {
        if (key==A_CURSOR_LEFT || key==A_CURSOR_RIGHT) build.axis=(build.axis+(key==A_CURSOR_LEFT?2:1))%3;
        else if (key==A_MWHEELUP || key==A_MWHEELDOWN || key==A_CURSOR_UP || key==A_CURSOR_DOWN) {
            if (build.grab) {
                int direction=key==A_MWHEELUP || key==A_CURSOR_UP?1:-1;
                if (build.distance) build.distance=Com_Clamp(16,8192,build.distance+direction*Q_max(page.step,build.distance*.08f));
                else if (build.placing) build.obj.angles[YAW]+=direction*build.angleStep;
            } else if (build.positioned) BuilderAdjust(*BuilderComponent(build.axis),key==A_MWHEELUP || key==A_CURSOR_UP?1:-1);
        }
    }
    return qtrue;
}

static void DrawBuilder(void) {
    if(studio.queued && cg.time>=studio.queued && !hub.waiting) {
        studio.queued=0;
        if(page.version==studio.revision) Request(studio.pending);
        else StudioNote("Selection changed. Request canceled.");
    }
    if(studio.off && page.version && !BuilderBusy() && !studio.queued){
        int mode=studio.off-1;studio.off=0;
        if(studio.tab==3) StudioBrowse(mode,0);
    }
    // Drain both key and character events before opening a search field.
    if (build.shortcut) {
        int key=build.shortcut;
        build.shortcut=0;
        if (key=='e' || key=='E') CatalogOpen();
        else if (key=='p' || key=='P') BuilderAction(BT_PROPS);
        else if (key=='b' || key=='B') BuilderAction(BT_BRUSH);
        else if (key=='t' || key=='T') BuilderAction(BT_MARK);
        else BuilderAction(BT_KEYS);
        if (!InBuilder()) return;
    }
    if (palette.mode) { CatalogDraw(); return; }
    if (build.queued && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP) {
        int action=build.queued;
        build.queued=0;
        if (trap->Key_GetCatcher()==KEYCATCH_CGAME) BuilderAction(action);
    }
    if (build.selectAt && cg.time>=build.selectAt && !hub.waiting) {
        build.selectAt=0;
        Request(build.selectId<0?"spawnstring panel select":va("spawnstring panel select %d",build.selectId));
    }
    if(flow.open){FlowDraw();return;}
    BuilderDrag();
    MarkerDraw();
    BuilderHandles();
    CG_FillRect(8,7,624,58,bg);
    CG_FillRect(8,399,624,68,bg);
    for (int i=0;i<BT_COUNT;i++) BuilderButton(i,qtrue);
    if (build.stampUntil && cg.time>build.stampUntil) {
        build.stampUntil=0;
        BuilderMessage("No placement reply. Check the map before placing again.");
    }
    if (build.placing && build.lastStamp && build.grab) Button(13,12,72,"Edit last",qfalse);
    else if (!BuilderPending() && (hub.mask&64)) Button(13,12,72,"Create",qfalse);
    if (build.grab && !StudioOnPanel() && Hit(0,66,640,332)) {
        int x=Q_min(508,(int)cgs.cursorX+15),y=Q_min(372,(int)cgs.cursorY+19);
        CG_FillRect(x,y,126,22,bg);
        CG_LmdLabel(x+5,y+1,116,build.positioned && build.changed?"Click to pin":"Find a surface",build.positioned && build.changed?mint:gold);
    }
    buildObject_t *o=&build.obj;
    const char *title=build.placing?va("New   %s",build.model):page.version?
        va("#%d   %s",page.entity,build.type):"Builder   /   Select an entity";
    if (build.marked && !build.placing && !build.changed && !build.grab &&
        (!page.version || page.entity==build.marked)) title="Select what activates it";
    if(hub.mask&1024){
        Button(13,38,86,!marks.mode?"Hidden off":marks.mode==1?"Triggers":"Markers",marks.mode!=0);
        CG_LmdLabel(104,41,191,title,colorWhite);
    }else CG_LmdLabel(17,41,278,title,colorWhite);
    if (build.marked && !build.placing && !build.changed && !build.grab) {
        CG_LmdLabel(300,41,(hub.mask&512)?145:235,va("->  #%d  %s  (%s)",build.marked,build.destinationType,build.target),gold);
    } else if (page.version || build.placing) {
        const float *v=build.tool==BUILD_ROTATE?o->angles:o->origin;
        CG_LmdLabel(303,41,(hub.mask&512)?143:230,build.tool==BUILD_SCALE?va("Scale   %.2fx",o->scale):
            va("%s   %.1f    %.1f    %.1f",build.tool==BUILD_ROTATE?"Angles":"Origin",v[0],v[1],v[2]),gold);
    }
    StudioPanel(qtrue);
    static const char *help[BT_COUNT]={
        "M   Move. Drag a handle or use the wheel. N snaps the origin to the grid.",
        "R   Rotate around X, Y or Z. Left and right change the axis.",
        "V   Change model scale in steps of 0.1. Brushes cannot be scaled.",
        "G   Move the selection onto a surface. Click to pin it.",
        "C   Copy the shape without scripts, triggers or access rules.",
        "Backspace   Undo the last property change on this entity.",
        "Shift + Backspace   Redo the last undone property change.",
        "Tab   Return to player movement. Use /builder to resume.",
        "Leave builder mode and resume the game.",
        "P   Browse MD3 models and preview one in the map.",
        "B   Browse loaded maps and grab a brush for placement.",
        "K   Inspect properties or enter an entity number.",
        "View existing connections only. FROM activates this entity. TO receives.",
        "T   Select the receiver first, for example the door a button opens.",
        "L   Preview this connection. Apply saves it. Cancel discards it.",
        "Cycle the movement or rotation step.",
        "Discard a preview and clear the destination.",
        "Enter   Send the previewed change to the server."
    };
    const char *hint=NULL;
    for (int i=0;i<BT_COUNT;i++) if (BuilderButton(i,qfalse)) {
        hint=help[i];
        if (i==BT_MARK && build.marked) hint="Forget this destination without changing any saved connections.";
        if (build.placing && i==BT_COPY && !o->brush) hint="Toggle solid or decorative placement.";
        if (build.placing && i==BT_APPLY) hint="Place one copy. Press Esc to finish placing.";
    }
    if (build.queued) hint="Waiting for command cooldown. Esc cancels.";
    else if (BuilderBusy()) hint="Waiting for server...";
    else if (cg.time<build.messageUntil) hint=build.message;
    else if (build.linking) {
        const char *old=BuilderValue("target");
        hint=studio.autoName==build.marked?va("Apply names #%d and sets #%d target to %s (was %.12s).",build.marked,page.entity,build.target,*old?old:"empty") : *old?va("Apply replaces #%d target '%s' with '%s'. Cancel keeps the old target.",page.entity,old,build.target):
            va("Apply sets #%d target to '%s'. All matching names can fire.",page.entity,build.target);
    }
    else if (build.marked && page.version && page.entity!=build.marked &&
             !Q_stricmp(BuilderValue("target"),build.target) &&
             (BuilderButton(BT_LINK,qfalse) || BuilderButton(BT_APPLY,qfalse)) && !BuilderPending())
        hint=va("#%d already targets '%s'. Select another source or Cancel to finish.",page.entity,build.target);
    else if (hint) { /* toolbar help */ }
    else if (build.grab && build.distance) hint=va("Free   %.0f units. Wheel sets distance. F snaps to surfaces. Click to pin.",build.distance);
    else if (build.grab && !build.positioned) hint="Aim at a surface farther away or press F for free placement.";
    else if (build.grab) hint=build.placing?"Wheel rotates. F adjusts distance. Click to pin, then Place.":"F adjusts distance. Click to pin, then Apply.";
    else if (build.placing) hint="Adjust with the handles or wheel. Place stamps a copy. Esc stops.";
    else if (build.changed) hint="Local preview. Enter applies the change. Esc cancels.";
    else if (build.marked && (!page.version || page.entity==build.marked))
        hint=va("Click the entity that should activate #%d, for example a button.",build.marked);
    else if (build.marked && !Q_stricmp(BuilderValue("target"),build.target))
        hint=va("#%d already targets '%s'. Select another source or Cancel to finish.",page.entity,build.target);
    else if (build.marked) hint=va("Click Connect to #%d to preview what #%d will activate.",build.marked,page.entity);
    else if (page.version) hint=va("%s    Drag XYZ or use the wheel on %c. Left / right changes axis.",
        cgs.builderInputAPI?"Space cycles entities.":"Tab to walk.",'X'+build.axis);
    else hint="Click an object, choose MD3 or Brushes, or use Properties to select by ID.";
    if (build.placing && build.lastStamp && build.grab && Hit(13,12,72,26)) hint=va("Stop placing and select #%d.",build.lastStamp);
    else if (!BuilderPending() && (hub.mask&64) && Hit(13,12,72,26)) hint="E   Search entities and configure keys and flags before placement.";
    if((page.version || (hub.mask&64)) && (hub.mask&512) && Hit(452,38,81,26)) hint="O   Connect outputs, inspect loops and watch live target calls.";
    else if (Hit(538,38,86,26)) hint="I   Inspector, group selection, map connections and precise placement.";
    else if (studio.queued) hint="Waiting for command cooldown. Esc cancels.";
    else if (studio.point) hint=studio.point==1?"Click two surfaces to measure distance. Esc cancels.":"Click a point or object in the world. Esc cancels.";
    else if (!build.linking && !BuilderBusy() && cg.time<studio.until) hint=studio.reply;
    else if (studio.tab==2 && Hit(526,104,100,26)) hint="Set history covers grouped edits and wiring. Top Undo covers single keys.";
    else if (studio.tab==2 && !BuilderBusy() && !studio.preview) hint="Add selected objects. Pick spot sets the offset. Save stores portable sets on your account.";
    if((hub.mask&1024) && Hit(13,38,86,26))hint="V   Cycle all markers, triggers only and off. Click a marker or use Space to cycle.";
    CG_LmdLabel(17,407,603,hint,muted);
}
