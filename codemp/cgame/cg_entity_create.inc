// Client-side creation palette. Only the server can authorize /place.
typedef struct { const char *key,*help; } catalogField_t;
typedef struct { const char *name,*description; int start,fields,flags; } catalogClass_t;
#include "cg_entity_catalog.inc"

#define CAT_CLASSES ((int)ARRAY_LEN(catalogClasses))
#define CAT_ROWS 12
#define CAT_FIELDS 7
#define CAT_FLAG_ROWS 5

static const char *catGroups[]={"All","Lugormod","Targets","Triggers","Brushes","Misc","NPCs","Items","Other"};
static struct {
    enum { CAT_OFF, CAT_EDIT, CAT_AIM } mode;
    int lastEntity,replyUntil;
    int group,ids[CAT_CLASSES],count,top,selected,scroll,field,fields,offset;
    qboolean flags,pinned,draft;
    int travel;
    char search[48],custom[32],notice[112];
    struct { char key[32],value[128]; const char *help; } pair[64];
    buildObject_t preview;
    vec3_t point,normal;
} palette;
#define CAT_ENTRY (catalogClasses[palette.selected])
static int CatalogGroup(const char *s) {
    static const char *prefix[]={"","lmd_","target_","trigger_","func_","misc_","NPC_"};
    for (int i=1;i<ARRAY_LEN(prefix);i++) if (!Q_stricmpn(s,prefix[i],(int)strlen(prefix[i]))) return i;
    if (!Q_stricmpn(s,"t2_",3)) return 1;
    if (!Q_stricmpn(s,"item_",5) || !Q_stricmpn(s,"ammo_",5) || !Q_stricmpn(s,"weapon_",7)) return 7;
    return 8;
}
static void CatalogNotice(const char *s) { Q_strncpyz(palette.notice,s,sizeof(palette.notice)); }
static int CatalogAdd(const char *key,const char *help) {
    for (int i=0;i<palette.fields;i++) if (!Q_stricmp(key,palette.pair[i].key)) return i;
    if (palette.fields>=ARRAY_LEN(palette.pair)) return -1;
    int k=palette.fields++;
    Q_strncpyz(palette.pair[k].key,key,sizeof(palette.pair[k].key));
    palette.pair[k].help=help;
    return k;
}
static void GuideClear(void);
static void GuideInit(void);
static void CatalogSelect(int id) {
    GuideClear();
    palette.replyUntil=palette.lastEntity=0;
    palette.selected=id;
    palette.field=-1;
    palette.scroll=palette.fields=palette.offset=0;
    palette.flags=palette.pinned=qfalse;
    palette.custom[0]=palette.notice[0]=0;
    memset(palette.pair,0,sizeof(palette.pair));
    if (id<0) return;
    const catalogClass_t *e=&CAT_ENTRY;
    // Keep spawnflags at index zero for both the numeric editor and checkboxes.
    CatalogAdd("spawnflags","Enter a combined number or click Spawnflags to see options.");
    for (int i=0;i<e->fields;i++) {
        const catalogField_t *f=&catalogFields[e->start+i];
        CatalogAdd(f->key,f->help);
    }
    CatalogAdd("targetname","Name other entities use to activate this one.");
    CatalogAdd("target","Destination targetname. Use Set destination first to reuse its name here.");
    CatalogAdd("angles","Pitch yaw roll in degrees, e.g. 0 90 0.");
    if (CatalogGroup(e->name)==5 || CatalogGroup(e->name)==4) CatalogAdd("model","Model path or a loaded inline brush such as *12.");
    if (CatalogGroup(e->name)==4 || CatalogGroup(e->name)==3) {
        CatalogAdd("mins","Lower corner, e.g. -32 -32 -8. Requires support for custom bounds.");
        CatalogAdd("maxs","Upper corner, e.g. 32 32 64.");
    }
    GuideInit();
}
static void CatalogFilter(void) {
    palette.top=palette.count=0;
    for (int i=0;i<CAT_CLASSES;i++) {
        const catalogClass_t *e=&catalogClasses[i];
        if (palette.group && CatalogGroup(e->name)!=palette.group) continue;
        if (*palette.search && !Q_stristr(e->name,palette.search)) continue;
        palette.ids[palette.count++]=i;
    }
    // The configurable spawner covers custom NPCs as well as stock classes.
    if (palette.group==6 && !*palette.search) {
        for (int i=1;i<palette.count;i++) if (!Q_stricmp(catalogClasses[palette.ids[i]].name,"NPC_spawner")) {
            int id=palette.ids[i];
            memmove(&palette.ids[1],palette.ids,i*sizeof(palette.ids[0]));
            palette.ids[0]=id;
            break;
        }
    }
    CatalogSelect(palette.count?palette.ids[0]:-1);
}
static void CatalogOpen(void) {
    if (!(hub.mask&64)) { BuilderMessage("Place permission required."); return; }
    if (build.selectAt || build.queued) { BuilderMessage("Waiting for the current selection."); return; }
    if (BuilderPending() || build.drag) { BuilderMessage("Apply or cancel the current preview first."); return; }
    if (!palette.count && !*palette.search) {
        palette.group=1;
        CatalogFilter();
    }
    palette.mode=CAT_EDIT;
    palette.field=-1;
    palette.notice[0]=0;
    if (cgs.builderInputAPI) trap->SetBuilderInput(qfalse);
}
static void GuideCancel(void);
static void FlowReturnFromCreate(int id);
static qboolean CatalogBack(void) {
    if (palette.mode==CAT_OFF || !InBuilder()) return qfalse;
    if (palette.mode==CAT_AIM) {
        GuideCancel();
        palette.mode=CAT_EDIT;
        palette.field=-1;
        palette.pinned=qfalse;
    } else {palette.mode=CAT_OFF;FlowReturnFromCreate(0);}
    return qtrue;
}
static int CatalogRows(void) {
    return palette.selected<0?0:palette.flags?CAT_ENTRY.flags:palette.fields;
}
static void CatalogFocus(int i) {
    palette.field=i;
    if (i>=0) palette.scroll=Q_max(0,Q_min(i,Q_max(palette.scroll,i-CAT_FIELDS+1)));
    palette.notice[0]=0;
}
static void CatalogCustom(void) {
    if (!*palette.custom || !Q_stricmp(palette.custom,"classname") || !Q_stricmp(palette.custom,"origin")) {
        CatalogNotice("Enter a key. Class and origin are set by placement."); return;
    }
    int k=CatalogAdd(palette.custom,"Custom field. Check the key and value before placing.");
    if (k<0) { CatalogNotice("Too many keys."); return; }
    palette.custom[0]=0;
    palette.flags=qfalse;
    CatalogFocus(k);
}
static qboolean CatalogFlags(unsigned *value) {
    const char *s=palette.pair[0].value;
    if (strspn(s,"0123456789")!=strlen(s) || strlen(s)>10 ||
        (strlen(s)==10 && strcmp(s,"2147483647")>0)) {
        CatalogNotice("Spawnflags must be a non-negative integer up to 2147483647."); return qfalse;
    }
    *value=(unsigned)atoi(s);
    return qtrue;
}
static void CatalogOrigin(vec3_t origin);
static qboolean CatalogSurface(void);
static qboolean CatalogCommand(char *out,int size);
static const char *CatalogValue(const char *key) {
    for (int i=0;i<palette.fields;i++)
        if (!Q_stricmp(key,palette.pair[i].key)) return palette.pair[i].value;
    return "";
}
#include "cg_entity_guides.inc"
#include "cg_actor_browser.inc"
static void GuideCancel(void) {
    if (guide.awaitExit) GuideSet("target","");
    guide.awaitExit=guide.pickEnd=guide.exitPinned=qfalse;
    guide.entranceAt=0;
    palette.replyUntil=0;
}
static qboolean CatalogModelField(void) {
    return palette.field>=0 && (!Q_stricmp(palette.pair[palette.field].key,"model") ||
        !Q_stricmp(palette.pair[palette.field].key,"model2"));
}
static qboolean CatalogUseModel(const char *path) {
    if (palette.mode!=CAT_EDIT || !CatalogModelField()) return qfalse;
    Q_strncpyz(palette.pair[palette.field].value,path,128);
    CatalogNotice("Model selected. Choose Position to preview it in the map.");
    return qtrue;
}
static qboolean CatalogPrepare(void) {
    const char *s=CatalogValue("model");
    if(!Q_stricmpn(s,"models/map_objects/",19))s+=7;
    buildObject_t *o=&palette.preview;
    memset(o,0,sizeof(*o));
    if (!*s) {
        if (!Q_stricmp(CAT_ENTRY.name,"misc_model_breakable") || !Q_stricmp(CAT_ENTRY.name,"func_static")) {
            CatalogNotice("Select the model key and choose a model or brush.");
            return qfalse;
        }
        if (!Q_stricmp(CAT_ENTRY.name,"misc_bsp") && !*CatalogValue("bspmodel")) {
            CatalogNotice("Set bspmodel to the source map name."); return qfalse;
        }
        return qtrue;
    }
    if (*s=='*') {
        int id=strlen(s)<=6 && Decimal(s+1)?atoi(s+1):0;
        if (id<=0 || id>=cgs.numInlineModels || !cgs.inlineDrawModel[id]) {
            CatalogNotice("Choose a brush from a loaded map."); return qfalse;
        }
        o->model=cgs.inlineDrawModel[id];
        o->brush=qtrue;
    } else if (BuilderPath(s) && !Q_stricmpn(s,"map_objects/",12) && strlen(s)+12<MAX_QPATH) {
        o->model=trap->R_RegisterModel(va("models/%s%s",s,Q_stristr(s,".md3")?"":".md3"));
    }
    if (!o->model) return qtrue;
    o->scale=1;
    const char *scale=CatalogValue("modelscale");
    if (*scale && !o->brush) {
        float v=atof(scale);
        if (v>0 && v<=100) o->scale=v;
    }
    const char *angles=CatalogValue("angles");
    if (*angles) {
        if (sscanf(angles,"%f %f %f",&o->angles[0],&o->angles[1],&o->angles[2])!=3) {
            CatalogNotice("Use three angles, e.g. 0 90 0."); return qfalse;
        }
        for (int i=0;i<3;i++) if (!(fabsf(o->angles[i])<100000)) {
            CatalogNotice("Check the angles."); return qfalse;
        }
    } else {
        float yaw=atof(CatalogValue("angle"));
        if (fabsf(yaw)<100000) o->angles[YAW]=yaw;
    }
    trap->R_ModelBounds(o->model,o->mins,o->maxs);
    return qtrue;
}
// Place the lowest corner of the rotated bounds against the chosen surface.
static void CatalogOrigin(vec3_t origin) {
    buildObject_t *o=&palette.preview;
    float depth=palette.offset;
    VectorCopy(palette.point,origin);
    // Server NPCs copy the origin directly. Offset by the support point of
    // the standing box along the hit normal, including on sloped floors.
    if (GuideBox()) {
        for (int i=0;i<3;i++) {
            float n=palette.normal[i];
            depth-=n*(n<0?guide.maxs[i]:guide.mins[i]);
        }
        if (GuideActor()) depth+=1;
        VectorMA(origin,depth,palette.normal,origin);
        return;
    }
    if (o->model) {
        vec3_t axis[3];
        AnglesToAxis(o->angles,axis);
        for (int i=0;i<3;i++) {
            float dot=DotProduct(palette.normal,axis[i]);
            float center=.5f*(o->maxs[i]+o->mins[i]);
            VectorMA(origin,-center*o->scale,axis[i],origin);
            depth+=o->scale*fabsf(dot)*.5f*(o->maxs[i]-o->mins[i]);
        }
    }
    VectorMA(origin,depth,palette.normal,origin);
}

static qboolean CatalogCommand(char *out,int size) {
    unsigned bits;
    if (!CatalogFlags(&bits)) return qfalse;
    vec3_t pos;
    CatalogOrigin(pos);
    Com_sprintf(out,size,"place %s * origin,%.3f %.3f %.3f",CAT_ENTRY.name,pos[0],pos[1],pos[2]);
    for (int i=0;i<palette.fields;i++) {
        const char *v=palette.pair[i].value,*key=palette.pair[i].key;
        if (!*v) continue;
        if (strpbrk(v,",;\"\\\r\n|") || strlen(out)+strlen(key)+strlen(v)+3>=size) {
            CatalogNotice("Check values for separators or shorten the placement."); return qfalse;
        }
        Q_strcat(out,size,va(",%s,%s",key,v));
    }
    return qtrue;
}
static qboolean CatalogSurface(void) {
    trace_t tr;
    vec3_t ray;
    BuilderTrace(&tr,ray,ENTITYNUM_NONE);
    if (tr.startsolid || tr.allsolid || tr.fraction>=1 || (tr.surfaceFlags&SURF_SKY)) return qfalse;
    VectorCopy(tr.endpos,palette.point);
    VectorCopy(tr.plane.normal,palette.normal);
    return qtrue;
}
static qboolean DraftReplaces(void) {
    return palette.mode==CAT_EDIT && palette.draft && palette.preview.model;
}
static qboolean CatalogScene(void) {
    if(palette.draft && palette.mode==CAT_EDIT){
        buildObject_t obj=palette.preview;
        vec3_t travel;
        qboolean door=GuideVector("movement",travel);
        if(palette.travel && (door || GuideVector("ondelta",travel))){
            if(!door)VectorScale(travel,Com_Clamp(0,60,atof(CatalogValue("onduration"))*.001f),travel);
            float t=fmodf((cg.time-palette.travel)/2600.f,1.f);
            VectorMA(obj.origin,1-fabsf(t*2-1),travel,obj.origin);
        }
        float light=atof(CatalogValue("light"));
        if(light>0 && light<=4096){
            vec3_t rgb;
            if(!GuideVector("_color",rgb) && !GuideVector("color",rgb))VectorSet(rgb,1,1,1);
            trap->R_AddLightToScene(obj.origin,light,Com_Clamp(0,1,rgb[0]),Com_Clamp(0,1,rgb[1]),Com_Clamp(0,1,rgb[2]));
        }
        if(obj.model)BuilderGhost(&obj);
        return qtrue;
    }
    if (palette.mode==CAT_OFF) return qfalse;
    if (palette.mode==CAT_AIM && palette.preview.model && (palette.pinned ||
        (cgs.cursorY>=55 && cgs.cursorY<405 && CatalogSurface()))) {
        CatalogOrigin(palette.preview.origin);
        BuilderGhost(&palette.preview);
    }
    return qtrue;
}
// Older servers report placement through a normal print. Only offer a
// selection shortcut for a matching recent response, never auto-edit.
static void CatalogReply(const char *s) {
    if (!palette.replyUntil || cg.time>palette.replyUntil || palette.mode!=CAT_AIM) return;
    char line[160];
    Q_strncpyz(line,s,sizeof(line));
    Q_CleanStr(line);
    int id;
    if (sscanf(line,"Entity spawned as number %5d",&id)==1 && id>=MAX_CLIENTS) {
        if (guide.awaitExit) {
            guide.awaitExit=guide.linkExit=guide.pickEnd=guide.exitPinned=qfalse;
            guide.entranceAt=Q_max(1,hub.lastRequest+PANEL_COMMAND_GAP);
            palette.replyUntil=0;
            CatalogNotice(va("Exit #%d confirmed. Placing entrance...",id));
            return;
        }
        palette.lastEntity=id;
        FlowReturnFromCreate(id);
        CatalogNotice(va("Created #%d. Click another surface to repeat or choose Edit last.",id));
    } else if (strstr(line,"Failed to spawn entity") || strstr(line,"no entity by that classname")) {
        if (guide.awaitExit) { GuideSet("target",""); guide.awaitExit=qfalse; }
        CatalogNotice("Spawn failed. Check the class, model and required keys.");
    } else return;
    palette.replyUntil=0;
}
static void CatalogPlace(void) {
    char cmd[960];
    if (!palette.pinned || !(hub.mask&64) || guide.awaitExit || guide.entranceAt) return;
    if (guide.pickEnd && !guide.linkExit) { GuideFinishPoint(); return; }
    if (GuideActor()) {
        vec3_t pos;
        CatalogOrigin(pos);
        if (!GuideClearance(pos)) { CatalogNotice("Aim at clear floor space. Red means blocked or too steep."); return; }
    }
    if (BuilderBusy() || cg.time<hub.lastRequest+PANEL_COMMAND_GAP) {
        CatalogNotice("Waiting for the server. Click Place again shortly."); return;
    }
    if (guide.linkExit) {
        if (!guide.pickEnd || !guide.exitPinned) { CatalogNotice("Pin the exit before placing the pair."); return; }
        GuideLinkStart();
        return;
    }
    if (!CatalogCommand(cmd,sizeof(cmd))) return;
    palette.lastEntity=0;
    palette.replyUntil=cg.time+3000;
    trap->SendClientCommand(cmd);
    hub.lastRequest=cg.time;
    palette.pinned=qfalse;
    CatalogNotice("Placement requested. Click another surface to repeat.");
}
static void CatalogShowFlags(qboolean show) {
    guide.open=qfalse;
    palette.flags=show;
    palette.scroll=0;
    CatalogFocus(-3);
}
#include "cg_workspace.inc"
// Inline draft editor. World rendering and the final review share palette.pair.
static void CatalogWrap(int x,int y,int width,int lines,const char *s);
static struct {
    int order[64],top,selected,axis;
    qboolean replace,transform;
} inspector;
static void InspectorSync(void){
    buildObject_t *o=&palette.preview;
    palette.notice[0]=0;
    if(!CatalogPrepare())o->model=0;
    if(*CatalogValue("model") && !o->model && strcmp(BuilderValue("model"),CatalogValue("model")))
        CatalogNotice("No local model preview for this path.");
    if(!o->model && !strcmp(BuilderValue("model"),CatalogValue("model")) && build.obj.model)
        *o=build.obj;
    if(!GuideVector("origin",o->origin)){
        VectorCopy(page.origin,o->origin);
        if(*CatalogValue("origin"))CatalogNotice("Origin needs three coordinates.");
    }
    if(!o->model){
        if(!GuideVector("angles",o->angles))VectorClear(o->angles);
        if(*CatalogValue("angle") && !*CatalogValue("angles")){
            float yaw=atof(CatalogValue("angle"));
            if(isfinite(yaw))o->angles[YAW]=yaw;
        }
    }
}
static qboolean DraftPrepare(void) {
    CatalogAdd("origin","World position in X Y Z units.");
    if(*CatalogValue("angle"))CatalogAdd("angle","Yaw in degrees.");
    if(GuideIs("misc_model_breakable"))CatalogAdd("modelscale","Uniform scale of the model.");
    memset(&inspector,0,sizeof(inspector));
    int n=0;
    for(int pass=0;pass<2;pass++)for(int i=0;i<palette.fields;i++){
        if((!*palette.pair[i].value)==pass)inspector.order[n++]=i;
    }
    inspector.selected=inspector.order[0];
    inspector.replace=qtrue;
    palette.draft=qtrue;
    palette.travel=0;
    InspectorSync();
    return qtrue;
}
static void InspectorAdjust(int delta){
    int i=inspector.selected;
    const char *key=palette.pair[i].key;
    char *value=palette.pair[i].value;
    vec3_t v;
    float step=trap->Key_IsDown(A_SHIFT)?10.f:1.f;
    if(GuideVector(key,v) || (!*value && (!Q_stricmp(key,"angles") || !Q_stricmp(key,"origin")))){
        if(!*value){
            if(!Q_stricmp(key,"origin"))VectorCopy(page.origin,v);
            else VectorClear(v);
        }
        v[inspector.axis]+=delta*step*(!Q_stricmp(key,"angles")?build.angleStep:page.step);
        GuideVectorSet(key,v);
    }else{
        float a=0;
        char tail;
        if(*value && (sscanf(value,"%f %c",&a,&tail)!=1 || !isfinite(a))){
            CatalogNotice("Type a replacement for this field.");return;
        }
        if(!Q_stricmp(key,"modelscale"))a=Com_Clamp(.1f,100,(*value?a:1)+delta*step*.1f);
        else a+=delta*step;
        if(fabsf(a)>1000000)return;
        Com_sprintf(value,128,"%.7g",a);
    }
    inspector.replace=qtrue;
    InspectorSync();
}
static void InspectorKey(int key){
    if(key==A_MWHEELUP || key==A_MWHEELDOWN){
        int dir=key==A_MWHEELUP?-1:1;
        if(cgs.cursorY>=264 && cgs.cursorX>404)InspectorAdjust(-dir);
        else inspector.top=(int)Com_Clamp(0,Q_max(0,palette.fields-7),inspector.top+dir);
        return;
    }
    char *v=palette.pair[inspector.selected].value;
    int len=(int)strlen(v);
    if(key==A_BACKSPACE && len)v[len-1]=0;
    else if(key==A_DELETE)v[0]=0;
    else if(key&K_CHAR_FLAG){
        int ch=key&255;
        if(ch<32 || ch>=127 || strchr(",;\"\\|%",ch))return;
        if(inspector.replace)len=0;
        if(len>=127)return;
        v[len]=ch;v[len+1]=0;
    }else return;
    inspector.replace=qfalse;
    InspectorSync();
}
static void InspectorTransform(qboolean draw){
    static const char *names[]={"Move X","Move Y","Move Z","Pitch","Yaw","Roll","Scale"};
    qboolean yawOnly=*CatalogValue("angle") && !*CatalogValue("angles");
    for(int j=0;j<7;j++){
        if(j==6 && !GuideIs("misc_model_breakable"))continue;
        if(yawOnly && (j==3 || j==5))continue;
        const char *key=j<3?"origin":j==6?"modelscale":yawOnly?"angle":"angles";
        int y=114+j*30;
        float value=j<3?palette.preview.origin[j]:j==6?palette.preview.scale:palette.preview.angles[j-3];
        if(draw)CG_LmdLabel(456,y+4,127,va("%s   %.2f",names[j],value),colorWhite);
        int delta=GuideButton(411,y,39,"-",qfalse,draw)?-1:GuideButton(587,y,39,"+",qfalse,draw)?1:0;
        if(delta){
            int k=CatalogAdd(key,"Transform");
            if(k<0){CatalogNotice("Property list full.");return;}
            inspector.selected=k;inspector.axis=j%3;
            InspectorAdjust(delta);
            return;
        }
    }
}
static void DraftView(qboolean draw){
    buildObject_t *o=&palette.preview;
    int i=inspector.selected;
    char *key=palette.pair[i].key,*value=palette.pair[i].value;
    vec3_t a,b;
    qboolean motion=GuideVector("movement",a) || GuideVector("ondelta",a);
    if(draw){
        if(GuideVector("mins",a) && GuideVector("maxs",b))
            GuideBoxDraw(o->origin,a,b,a[0]>b[0] || a[1]>b[1] || a[2]>b[2]?colorRed:gold);
        else if(!o->model){
            VectorSet(a,-6,-6,-6);VectorSet(b,6,6,6);
            GuideBoxDraw(o->origin,a,b,mint);
        }
        float x,y,u,v;
        if(CG_WorldCoordToScreenCoord(o->origin,&x,&y)){
            AngleVectors(o->angles,a,NULL,NULL);
            VectorMA(o->origin,48,a,b);
            if(CG_WorldCoordToScreenCoord(b,&u,&v))Segment(x,y,u,v,mint);
            if(motion){
                if(GuideVector("movement",a))VectorAdd(o->origin,a,b);
                else {GuideVector("ondelta",a);VectorMA(o->origin,Com_Clamp(0,60,atof(CatalogValue("onduration"))*.001f),a,b);}
                if(CG_WorldCoordToScreenCoord(b,&u,&v))Segment(x,y,u,v,gold);
            }
        }
        if(*CatalogValue("message")){
            CG_FillRect(10,55,383,80,bg);
            CatalogWrap(19,63,365,3,CatalogValue("message"));
        }
        CG_FillRect(404,49,230,346,bg);
        CG_LmdLabel(413,56,211,va("#%d   %s",page.entity,build.type),gold);
        float radius=atof(CatalogValue("radius"));
        if(radius<=0)radius=atof(CatalogValue("splashradius"));
        if(radius>0 && radius<=8192){
            float lastX=0,lastY=0;
            qboolean prev=qfalse;
            for(int j=0;j<=48;j++){
                float angle=j*2*M_PI/48;
                VectorSet(a,o->origin[0]+radius*cosf(angle),o->origin[1]+radius*sinf(angle),o->origin[2]);
                qboolean now=CG_WorldCoordToScreenCoord(a,&x,&y);
                if(now && prev)Segment(x,y,lastX,lastY,gold);
                if(now){lastX=x;lastY=y;}
                prev=now;
            }
        }
    }
    if(GuideButton(410,76,106,"Fields",!inspector.transform,draw)){inspector.transform=qfalse;return;}
    if(GuideButton(518,76,110,"Transform",inspector.transform,draw)){inspector.transform=qtrue;return;}
    if(inspector.transform)InspectorTransform(draw);
    else for(int j=0;j<7 && j+inspector.top<palette.fields;j++){
        int k=inspector.order[j+inspector.top],y=103+j*22;
        if(draw){
            CG_FillRect(410,y,218,21,Hit(410,y,218,21)||i==k?focus:card);
            CG_LmdLabel(414,y+1,95,palette.pair[k].key,i==k?gold:mint);
            ClipText(511,y+1,113,*palette.pair[k].value?palette.pair[k].value:"-",strcmp(studio.original[k],palette.pair[k].value)?gold:colorWhite);
        } else if(Hit(410,y,218,21)){
            inspector.selected=k;inspector.replace=qtrue;palette.notice[0]=0;return;
        }
    }
    if(draw){
        if(!inspector.transform){
            CG_FillRect(410,257,218,27,focus);
            ClipText(415,261,209,va("%s_",strlen(value)>23?value+strlen(value)-23:value),colorWhite);
        }
        CG_FillRect(10,401,620,72,bg);
        ClipText(18,407,600,va("%s   Original   %s",key,*studio.original[i]?studio.original[i]:"(empty)"),gold);
        ClipText(18,428,600,*palette.notice?palette.notice:palette.pair[i].help,muted);
        CG_LmdLabel(18,449,600,inspector.transform?"Shift steps by 10. Preview is local. Review before applying.":"Type to replace. Wheel scrolls. Shift steps by 10. Review before applying.",mint);
    }
    if(!inspector.transform){
        if(GuideButton(410,290,39,"-",qfalse,draw))InspectorAdjust(-1);
        for(int j=0;j<3;j++)if(GuideButton(452+44*j,290,42,j==0?"X":j==1?"Y":"Z",j==inspector.axis,draw))inspector.axis=j;
        if(GuideButton(586,290,42,"+",qfalse,draw))InspectorAdjust(1);
    }
    if(GuideButton(410,323,104,"Reset field",qfalse,draw)){
        Q_strncpyz(value,studio.original[i],128);inspector.replace=qtrue;InspectorSync();
    }
    if(motion && GuideButton(518,323,110,palette.travel?"Stop":"Motion",palette.travel!=0,draw))palette.travel=palette.travel?0:cg.time;
    if(GuideButton(410,357,218,"Review in Configure",qfalse,draw))palette.draft=qfalse;
}

static void CatalogClick(void) {
    if (guide.awaitExit || guide.entranceAt) return;
    if (palette.mode==CAT_AIM) {
        if (Hit(18,432,115,26)) CatalogBack();
        else if (Hit(505,432,115,26)) CatalogPlace();
        else if (palette.pinned && GuideCanPoint() && !guide.linkExit && Hit(381,432,116,26)) GuidePointMode();
        else if (Hit(143,432,115,26) && palette.lastEntity) {
            palette.mode=CAT_OFF;
            BuilderSelect(palette.lastEntity);
        }
        else if (Hit(268,432,104,26)) { palette.mode=CAT_OFF; palette.pinned=qfalse; }
        else if (Hit(0,55,640,351)) {
            if (guide.pickEnd) {
                if (guide.linkExit) {
                    GuideEndpoint(guide.end);
                    guide.exitPinned=guide.hasEnd;
                    CatalogNotice(guide.hasEnd?"Entrance and exit pinned. Place creates both.":"Aim at a clear exit surface.");
                } else {
                    GuideEndpoint(guide.end);
                    GuideFinishPoint();
                }
                return;
            }
            palette.pinned=CatalogSurface();
            if (palette.pinned && guide.linkExit) GuidePointMode();
            CatalogNotice(palette.pinned?"":"Aim at a solid surface.");
        }
        return;
    }
    if(studio.editing && Hit(452,54,151,27)){DraftPrepare();return;}
    if (Hit(34,422,104,26)) { if(!StudioBack()) CatalogBack(); return; }
    if (studio.editing && Hit(148,422,90,26)) {StudioEdit(-1); return;}
    if (studio.editing && (cgs.cursorX<248 || cgs.cursorY<90)) return;
    if (Hit(148,422,90,26)) {
        if (palette.selected>=0) CatalogSelect(palette.selected);
        return;
    }
    for (int i=0;i<ARRAY_LEN(catGroups);i++) if (Hit(34+i*64,56,62,26)) {
        if (palette.group!=i) {
            palette.group=i;
            palette.search[0]=0;
            CatalogFilter();
        }
        return;
    }
    if (Hit(34,90,174,25)) { CatalogFocus(-1); return; }
    if (Hit(209,90,28,25)) { palette.search[0]=0; CatalogFilter(); return; }
    if (Hit(34,120,204,CAT_ROWS*22)) {
        int row=palette.top+((int)cgs.cursorY-120)/22;
        if (row<palette.count && palette.ids[row]!=palette.selected) CatalogSelect(palette.ids[row]);
        return;
    }
    if (palette.selected<0) return;
    if(ActorField(palette.field) && Hit(248,422,229,26)){ActorBrowse(cgs.cursorX>=362);return;}
    if (CatalogModelField() && Hit(248,422,229,26)) {
        hub.builderAssets=qtrue;
        SelectAction(cgs.cursorX<362?22:21);
        return;
    }
    if (guide.kind && Hit(454,163,69,26)) {
        guide.open=qtrue;
        palette.flags=qfalse;
        CatalogFocus(-3);
    } else if (guide.open && Hit(248,193,358,198)) {
        GuideOptions(qfalse);
    } else if (Hit(248,163,204,26)) {
        CatalogShowFlags(cgs.cursorX>=317);
    } else if (palette.flags && Hit(248,422,105,26)) {
        CatalogShowFlags(qfalse);
        CatalogFocus(0);
    } else if (palette.flags && Hit(356,422,120,26)) {
        int step=cgs.cursorX<416?-CAT_FLAG_ROWS:CAT_FLAG_ROWS;
        palette.scroll=Com_Clamp(0,Q_max(0,CatalogRows()-CAT_FLAG_ROWS),palette.scroll+step);
    } else if (palette.flags && Hit(248,193,358,201)) {
        int k=palette.scroll+((int)cgs.cursorY-194)/23;
        if (cgs.cursorY<194 || k>=CatalogRows() || k>=palette.scroll+CAT_FLAG_ROWS) return;
        unsigned bits;
        if (!CatalogFlags(&bits)) return;
        bits^=(unsigned)atoi(catalogFields[CAT_ENTRY.start+CAT_ENTRY.fields+k].key);
        Com_sprintf(palette.pair[0].value,128,"%u",bits);
        palette.notice[0]=0;
    } else if (Hit(248,194,358,CAT_FIELDS*23)) {
        int k=palette.scroll+((int)cgs.cursorY-194)/23;
        if (k>=CatalogRows()) return;
        if (!k && cgs.cursorX<367) CatalogShowFlags(qtrue);
        else {
            CatalogFocus(k);
            if(ActorField(k) && cgs.cursorX>=509 && cgs.cursorX<581)ActorBrowse(!Q_stricmp(palette.pair[k].key,"skin"));
            else if (cgs.cursorX>=581) palette.pair[k].value[0]=0;
        }
    } else if (Hit(248,364,151,26)) CatalogFocus(-2);
    else if (Hit(401,364,56,26)) CatalogCustom();
    else if (Hit(463,364,143,26) && build.marked) {
        int k=CatalogAdd("target","Destination targetname.");
        palette.flags=qfalse;
        CatalogFocus(k);
        Q_strncpyz(palette.pair[k].value,build.target,sizeof(palette.pair[k].value));
    } else if (Hit(488,422,118,26)) {
        char cmd[960];
        if (studio.editing) { StudioDiff(qtrue); return; }
        if (*palette.custom) { CatalogNotice("Add or clear the pending key first."); return; }
        if (!GuideReady() || !CatalogPrepare() || !CatalogCommand(cmd,sizeof(cmd))) return;
        palette.mode=CAT_AIM;
        palette.pinned=qfalse;
        palette.notice[0]=0;
        cgs.cursorX=320;
        cgs.cursorY=240;
    }
}
static qboolean CatalogKey(int key,qboolean down) {
    if (!down || (studio.editing && (hub.waiting || studio.queued))) return qtrue;
    if(actors.open){ActorKey(key);return qtrue;}
    if(palette.draft){
        if(key==A_MOUSE1) DraftView(qfalse);
        else if(key==A_ENTER)palette.draft=qfalse;
        else if(!inspector.transform)InspectorKey(key);
        return qtrue;
    }
    if (guide.awaitExit || guide.entranceAt) return qtrue;
    if (guide.preview) {
        if (key==A_MOUSE1) GuidePreview(qfalse);
        else if (guide.kind==GUIDE_NPC) {
            int n=(int)strlen(guide.filter);
            if (key==A_MWHEELDOWN || key==A_MWHEELUP) guide.listStart+=key==A_MWHEELDOWN?3:-3;
            else if (key==A_BACKSPACE && n) { guide.filter[n-1]=0;guide.listStart=0; }
            else if ((key&K_CHAR_FLAG) && (key&255)>=32 && (key&255)<127 && n<sizeof(guide.filter)-1) {
                guide.filter[n]=(char)(key&255);guide.filter[n+1]=0;guide.listStart=0;
            }
        }
        return qtrue;
    }
    if (key==A_MOUSE1) { CatalogClick(); return qtrue; }
    if (key==A_MWHEELUP || key==A_MWHEELDOWN) {
        int d=key==A_MWHEELUP?-1:1;
        if (palette.mode==CAT_AIM) {
            if (palette.preview.model && trap->Key_IsDown(A_SHIFT)) {
                float *a=palette.preview.angles;
                a[YAW]=fmodf(a[YAW]-d*build.angleStep,360);
                int i=CatalogAdd("angles","Pitch yaw roll in degrees.");
                if (i>=0) Com_sprintf(palette.pair[i].value,128,"%.2f %.2f %.2f",a[0],a[1],a[2]);
            } else palette.offset=Com_Clamp(-4096,4096,palette.offset-d*page.step);
            palette.notice[0]=0;
        } else if (cgs.cursorX<242) palette.top=Com_Clamp(0,Q_max(0,palette.count-CAT_ROWS),palette.top+3*d);
        else palette.scroll=Com_Clamp(0,Q_max(0,CatalogRows()-(palette.flags?CAT_FLAG_ROWS:CAT_FIELDS)),palette.scroll+d);
        return qtrue;
    }
    if (palette.mode==CAT_AIM) {
        if (key==A_ENTER) CatalogPlace();
        return qtrue;
    }
    if (key==A_ENTER && palette.field==-2) { CatalogCustom(); return qtrue; }
    if ((key==A_TAB || key==A_ENTER) && palette.fields) {
        guide.open=qfalse;
        palette.flags=qfalse;
        int d=trap->Key_IsDown(A_SHIFT)?-1:1;
        CatalogFocus(palette.field<0?0:(palette.field+palette.fields+d)%palette.fields);
        return qtrue;
    }
    if (palette.field==-3) return qtrue;
    char *text=palette.field==-1?palette.search:palette.field==-2?palette.custom:palette.pair[palette.field].value;
    int len=(int)strlen(text),cap=palette.field==-1?sizeof(palette.search):palette.field==-2?sizeof(palette.custom):128;
    if (key==A_BACKSPACE && len) text[len-1]=0;
    else if ((key&K_CHAR_FLAG) && (key&255)>=32 && (key&255)<127) {
        int c=key&255;
        if (strchr(",;\"\\|",c) || (palette.field==-2 && !strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.",c))) {
            CatalogNotice("This character cannot be used in a placement field."); return qtrue;
        }
        if (len>=cap-1) { CatalogNotice("Field is full."); return qtrue; }
        text[len]=c;
        text[len+1]=0;
    } else return qtrue;
    palette.notice[0]=0;
    if (palette.field==-1) CatalogFilter();
    return qtrue;
}

static void CatalogWrap(int x,int y,int width,int lines,const char *s) {
    for (int i=0;i<lines && *s;i++) {
        char line[112]={0};
        int n=0,space=0;
        while (s[n] && n<sizeof(line)-5) {
            line[n]=s[n];
            if (s[n]==' ') space=n;
            if (trap->R_Font_StrLenPixels(line,lmdStyle.body,1)>width-12) break;
            n++;
        }
        if (s[n] && space) n=space;
        line[n]=0;
        s+=n;
        while (*s==' ') s++;
        if (i==lines-1 && *s) Q_strcat(line,sizeof(line),"...");
        CG_LmdLabel(x,y+i*17,width,line,muted);
    }
}
static void CatalogAim(void) {
    if (guide.awaitExit && cg.time>palette.replyUntil) {
        guide.awaitExit=qfalse;
        GuideSet("target","");
        CatalogNotice("No exit confirmation. Check the map before retrying.");
    }
    if (guide.entranceAt && cg.time>=guide.entranceAt) {
        guide.entranceAt=0;
        CatalogPlace();
    }
    qboolean hit=palette.pinned || (Hit(0,55,640,350) && CatalogSurface());
    CG_FillRect(10,9,620,43,bg);
    CG_LmdHeading(22,18,CAT_ENTRY.name);
    CG_LmdLabel(340,19,275,palette.preview.model?va("Offset %d u   /   Shift + wheel   %.1f deg",palette.offset,palette.preview.angles[YAW]):va("Surface offset   %d u    /    Wheel",palette.offset),gold);
    CG_FillRect(10,405,620,61,bg);
    if (hit) {
        float x,y;
        vec3_t pos;
        CatalogOrigin(pos);
        GuideWorld(pos);
        if (CG_WorldCoordToScreenCoord(pos,&x,&y) && x>10 && x<630 && y>55 && y<397) {
            const float *col=palette.pinned?gold:mint;
            CG_DrawRect(x-9,y-9,18,18,1,col);
            CG_FillRect(x-14,y,29,1,col);
            CG_FillRect(x,y-14,1,29,col);
            CG_LmdLabel(Com_Clamp(12,420,x+16),Com_Clamp(58,375,y-24),200,
                va("%.1f   %.1f   %.1f",pos[0],pos[1],pos[2]),col);
        }
    }
    CG_LmdLabel(22,408,592,*palette.notice?palette.notice:
        guide.pickEnd?(guide.linkExit?"Click the exit floor. Place will create both ends.":guide.kind==GUIDE_ZONE?"Click the opposite corner.":"Click the desired end position."):palette.pinned?
        "Origin pinned. Click to reposition or press Enter to place.":"Click a surface to pin the entity origin. Scroll to adjust height.",muted);
    Button(18,432,115,"Edit fields",qfalse);
    if (palette.lastEntity) Button(143,432,115,"Edit last",qfalse);
    Button(268,432,104,"Done",qfalse);
    if (palette.pinned && GuideCanPoint() && !guide.linkExit)
        Button(381,432,116,guide.pickEnd?"Cancel point":guide.kind==GUIDE_ZONE?"Resize":"Path",guide.pickEnd);
    Button(505,432,115,guide.linkExit?"Place pair":"Place",palette.pinned);
}
static void CatalogDraw(void) {
    if(actors.open){ActorDraw();return;}
    if(palette.draft){DraftView(qtrue);return;}
    if (palette.mode==CAT_AIM) { CatalogAim(); return; }
    CG_LmdFrame(18,12,604,452,studio.editing?"EDIT ENTITY":flow.creating?"NEW LOGIC NODE":"CREATE ENTITY");
    if (studio.editing) {
        Button(452,54,151,"Live inspector",qfalse);
        CG_LmdLabel(38,61,406,va("Editing #%d    %s",studio.editing,build.type),gold);
        int changes=StudioDiff(qfalse);
        CG_LmdLabel(38,99,192,va("Pending changes (%d)",changes),mint);
        if(changes>8) CG_LmdLabel(38,388,192,va("+ %d more",changes-8),muted);
    } else {
    for (int i=0;i<ARRAY_LEN(catGroups);i++) Button(34+i*64,56,62,catGroups[i],palette.group==i);
    CG_FillRect(34,90,174,25,palette.field==-1?focus:card);
    CG_LmdLabel(39,93,163,*palette.search?palette.search:"Search class...",colorWhite);
    Button(209,90,28,"X",qfalse);
    CG_FillRect(34,120,204,CAT_ROWS*22,card);
    for (int i=0;i<CAT_ROWS && i+palette.top<palette.count;i++) {
        int y=120+i*22,id=palette.ids[i+palette.top];
        if (id==palette.selected || Hit(34,y,204,22)) CG_FillRect(34,y,202,21,focus);
        CG_LmdLabel(40,y+1,189,catalogClasses[id].name,id==palette.selected?gold:colorWhite);
    }
    if (palette.count>CAT_ROWS) CG_FillRect(235,120+264*palette.top/palette.count,2,264*CAT_ROWS/palette.count,mint);
    CG_LmdLabel(37,390,198,va("%d classes    /    Scroll to browse",palette.count),muted);
    }
    Button(34,422,104,studio.editing?"Discard":"Back",qfalse);
    Button(148,422,90,"Reset",qfalse);
    if (palette.selected<0) { CG_LmdLabel(253,120,344,"No match. Try All or clear the search.",gold); return; }
    const catalogClass_t *e=&CAT_ENTRY;
    CG_LmdLabel(250,90,350,e->name,gold);
    const char *help=*e->description?e->description:"No class description. Add custom fields below if needed.";
    int hover=Hit(248,194,358,CAT_FIELDS*23)?palette.scroll+((int)cgs.cursorY-194)/23:-1;
    if (palette.flags) help="Click a flag to toggle it. Hover to read its meaning below. Some options depend on other keys or conflict.";
    else if (hover>=0 && hover<CatalogRows()) help=palette.pair[hover].help;
    else if (palette.field>=0) help=palette.pair[palette.field].help;
    if (guide.open) help=GuideHelp();
    CatalogWrap(250,109,guide.open && guide.kind==GUIDE_NPC?254:354,3,help);
    if (guide.preview) {
        CG_LmdLabel(250,165,350,guide.kind==GUIDE_NPC?"Choose NPC":"Terminal preview",mint);
        GuidePreview(qtrue);
        CG_LmdLabel(249,396,356,"Esc returns to setup without changing the map.",muted);
        return;
    }
    Button(248,163,67,guide.kind?"Advanced":"Keys",!palette.flags && !guide.open);
    Button(317,163,135,va("Spawnflags (%d)",e->flags),palette.flags);
    if (guide.kind) Button(454,163,69,"Setup",guide.open);
    CG_LmdLabel(guide.kind?526:456,166,guide.kind?80:150,va("Total %s",*palette.pair[0].value?palette.pair[0].value:"0"),gold);
    if (guide.open) GuideOptions(qtrue);
    else if (palette.flags) {
        const catalogField_t *flags=catalogFields+e->start+e->fields;
        unsigned mask=(unsigned)strtoul(palette.pair[0].value,NULL,10);
        int start=palette.scroll,end=Q_min(e->flags,start+CAT_FLAG_ROWS);
        if (!e->flags) {
            CG_LmdLabel(252,203,348,"No known spawnflags for this class.",gold);
            CatalogWrap(252,235,348,6,"Leave the value at 0 for normal behavior. Check Keys for other options. Use Edit value if your server adds a custom flag.");
        }
        for (int k=start;k<end;k++) {
            int y=194+(k-start)*23;
            qboolean enabled=(mask&(unsigned)atoi(flags[k].key))!=0;
            CG_FillRect(248,y,358,22,hover==k?focus:card);
            CG_LmdLabel(252,y+2,74,va("[%s] %s",enabled?"X":" ",flags[k].key),enabled?gold:muted);
            CG_LmdLabel(330,y+2,270,strlen(flags[k].help)>40?va("%.37s...",flags[k].help):flags[k].help,enabled?gold:colorWhite);
        }
        if (e->flags>CAT_FLAG_ROWS) {
            CG_FillRect(604,194+115*start/e->flags,2,115*CAT_FLAG_ROWS/e->flags,mint);
            Button(356,422,58,"Prev",qfalse);
            Button(417,422,58,"Next",qfalse);
        }
        if (e->flags) {
            int detail=hover>=start && hover<end?hover:start;
            CatalogWrap(251,311,354,5,va("%s  -  %s",flags[detail].key,flags[detail].help));
        }
        Button(248,422,105,"Edit value",qfalse);
    } else {
        int rows=CatalogRows();
        for (int i=0;i<CAT_FIELDS && i+palette.scroll<rows;i++) {
            int y=194+i*23,k=i+palette.scroll;
            qboolean active=k==palette.field;
            CG_FillRect(248,y,358,22,hover==k || active?focus:card);
            const char *value=palette.pair[k].value;
            CG_LmdLabel(252,y+2,112,k?palette.pair[k].key:"Spawnflags >",active || !k?gold:mint);
            if (strlen(value)>32) value+=strlen(value)-32;
            if(ActorField(k))CG_LmdLabel(514,y+2,61,"Browse",Hit(509,y,72,22)?colorWhite:gold);
            CG_LmdLabel(370,y+2,ActorField(k)?136:207,active?va("%s_",value):*value?value:"-",colorWhite);
            if (*value) CG_LmdLabel(586,y+2,15,"X",muted);
        }
        if (rows>CAT_FIELDS) CG_FillRect(604,194+161*palette.scroll/rows,2,161*CAT_FIELDS/rows,mint);
        CG_FillRect(248,364,151,26,palette.field==-2?focus:card);
        CG_LmdLabel(253,367,141,*palette.custom?palette.custom:"Custom key...",colorWhite);
        Button(401,364,56,"Add",qfalse);
        if (build.marked) Button(463,364,143,va("Target #%d",build.marked),qfalse);
    }
    CG_LmdLabel(249,396,356,*palette.notice?palette.notice:palette.flags?(e->flags?va("Showing %d-%d of %d     /     Total %s",palette.scroll+1,Q_min(e->flags,palette.scroll+CAT_FLAG_ROWS),e->flags,*palette.pair[0].value?palette.pair[0].value:"0"):"Use Edit value for custom server flags."):guide.open?"Advanced shows all properties.":"Hover for help. Tab moves between keys.",*palette.notice?gold:muted);
    if(ActorField(palette.field)){
        Button(248,422,111,"Models",qfalse);Button(362,422,115,"Skins",qfalse);
    }else if (CatalogModelField()) {
        Button(248,422,111,"Models",qfalse);
        Button(362,422,115,"Brushes",qfalse);
    }
    Button(488,422,118,studio.editing?(hub.waiting || studio.queued?"Waiting":"Apply"):"Position",qfalse);
}
