// Optional setup views write to exactly the same fields as the raw Keys tab.
enum { GUIDE_NONE, GUIDE_NPC, GUIDE_DOOR, GUIDE_MOVER, GUIDE_ZONE, GUIDE_CHECK, GUIDE_TERMINAL };
static struct {
    int kind,slot,entranceAt;
    qboolean preview;
    int listStart;
    char filter[40];
    qboolean open,pickEnd,hasEnd,linkExit,awaitExit,exitPinned;
    vec3_t end,mins,maxs;
    char link[48];
} guide;
typedef struct { char type[48],model[48],weapon[32]; int width,height; } npcChoice_t;
static npcChoice_t choices[1024];
static int choiceCount;
static void *guideModel;
static char guideModelName[48];
static void GuideClearModel(void) {
    if (guideModel) trap->G2API_CleanGhoul2Models(&guideModel);
    guideModelName[0]=0;
}
static void GuideClear(void) {
    GuideClearModel();
    memset(&guide,0,sizeof(guide));
}
static qboolean GuideIs(const char *name) {
    return palette.selected>=0 && !Q_stricmp(CAT_ENTRY.name,name);
}
static int GuideKey(const char *name) {
    for (int i=0;i<palette.fields;i++) if (!Q_stricmp(palette.pair[i].key,name)) return i;
    return -1;
}
static void GuideSet(const char *name,const char *value) {
    int i=CatalogAdd(name,"Optional server property.");
    if (i>=0) Q_strncpyz(palette.pair[i].value,value,128);
}
static void GuideTypes(void) {
    static char files[65536],buf[131072];
    if (choiceCount) return;
    int count=trap->FS_GetFileList("ext_data/npcs",".npc",files,sizeof(files));
    char *file=files;
    for (int i=0;i<count && choiceCount<ARRAY_LEN(choices);i++,file+=strlen(file)+1) {
        if (!BuilderPath(file)) continue;
        fileHandle_t f=0;
        int n=trap->FS_Open(va("ext_data/npcs/%s",file),&f,FS_READ);
        if (!f) continue;
        if (n<=0 || n>=sizeof(buf)) { trap->FS_Close(f); continue; }
        trap->FS_Read(buf,n,f);
        trap->FS_Close(f);
        buf[n]=0;
        const char *p=buf;
        while (p && choiceCount<ARRAY_LEN(choices)) {
            const char *token=COM_ParseExt(&p,qtrue);
            if (!*token) break;
            npcChoice_t item={0};
            if (strlen(token)<sizeof(item.type) && BuilderPath(token)) Q_strncpyz(item.type,token,sizeof(item.type));
            if (strcmp(COM_ParseExt(&p,qtrue),"{")) break;
            while (p) {
                token=COM_ParseExt(&p,qtrue);
                if (!*token || !strcmp(token,"}")) break;
                char key[64];
                Q_strncpyz(key,token,sizeof(key));
                const char *value=COM_ParseExt(&p,qfalse);
                if (!strcmp(value,"}")) break;
                if (!Q_stricmp(key,"playerModel") && BuilderPath(value) && strlen(value)<sizeof(item.model))
                    Q_strncpyz(item.model,value,sizeof(item.model));
                else if (!Q_stricmp(key,"weapon")) Q_strncpyz(item.weapon,value,sizeof(item.weapon));
                else if (!Q_stricmp(key,"height")) item.height=atoi(value);
                else if (!Q_stricmp(key,"width")) item.width=atoi(value);
            }
            if (*item.type && *item.model) choices[choiceCount++]=item;
        }
    }
}
static const npcChoice_t *GuideNPC(void) {
    GuideTypes();
    const char *type=GuideIs("NPC_spawner")?CatalogValue("npc_type"):CAT_ENTRY.name+4;
    for (int i=0;i<choiceCount;i++) if (!Q_stricmp(type,choices[i].type)) return &choices[i];
    return NULL;
}
static void GuideInit(void) {
    if (CatalogGroup(CAT_ENTRY.name)==6 && !GuideIs("NPC_Vehicle")) guide.kind=GUIDE_NPC;
    else if (GuideIs("lmd_door") || GuideIs("t2_door")) guide.kind=GUIDE_DOOR;
    else if (GuideIs("lmd_mover")) guide.kind=GUIDE_MOVER;
    else if (GuideIs("lmd_terminal")) guide.kind=GUIDE_TERMINAL;
    else if (GuideIs("lmd_playercheck")) guide.kind=GUIDE_CHECK;
    else if (GuideIs("trigger_multiple") || GuideIs("trigger_once") || GuideIs("trigger_hurt") ||
             GuideIs("trigger_teleport") || GuideIs("trigger_push")) guide.kind=GUIDE_ZONE;
    if (!guide.kind) return;
    guide.open=qtrue;
    if (guide.kind==GUIDE_NPC) {
        CatalogAdd("health","Starting health.");
        CatalogAdd("count","How many times a targeted spawner can fire.");
        CatalogAdd("delay","Seconds before spawning.");
        CatalogAdd("weaponToss","Allow the NPC to drop a weapon.");
        if (GuideIs("NPC_spawner")) GuideSet("npc_type","StormTrooper");
    } else if (guide.kind==GUIDE_ZONE) {
        if (GuideIs("trigger_hurt")) CatalogAdd("dmg","Damage on contact.");
        GuideSet("mins","-32 -32 0");
        GuideSet("maxs","32 32 72");
    }
}
static qboolean GuideVector(const char *key,vec3_t v) {
    if (sscanf(CatalogValue(key),"%f %f %f",&v[0],&v[1],&v[2])!=3) return qfalse;
    for (int i=0;i<3;i++) if (!isfinite(v[i]) || fabsf(v[i])>65536) return qfalse;
    return qtrue;
}
static void GuideVectorSet(const char *key,vec3_t v) {
    GuideSet(key,va("%.3f %.3f %.3f",v[0],v[1],v[2]));
}
static void GuideBounds(void) {
    if (guide.kind==GUIDE_NPC) {
        const npcChoice_t *choice=GuideNPC();
        int w=choice && choice->width>0 && choice->width<=512?choice->width:16;
        int h=choice && choice->height>0 && choice->height<=1024?choice->height:DEFAULT_MAXS_2-DEFAULT_MINS_2;
        VectorSet(guide.mins,-w,-w,DEFAULT_MINS_2);
        VectorSet(guide.maxs,w,w,h+DEFAULT_MINS_2);
    } else if (guide.kind==GUIDE_ZONE) {
        GuideVector("mins",guide.mins);
        GuideVector("maxs",guide.maxs);
    }
}
static qboolean GuideActor(void) { return guide.kind==GUIDE_NPC; }
static qboolean GuideBox(void) { return GuideActor() || (guide.kind==GUIDE_ZONE && !*CatalogValue("model")); }
static qboolean GuideReady(void) {
    guide.pickEnd=guide.hasEnd=guide.awaitExit=guide.exitPinned=qfalse;
    guide.entranceAt=0;
    if (!guide.kind) return qtrue;
    if (GuideIs("NPC_spawner") && !*CatalogValue("npc_type")) {
        CatalogNotice("Choose an NPC type or enter a server NPC name."); return qfalse;
    }
    if (guide.linkExit && (*CatalogValue("target") || *CatalogValue("model"))) {
        CatalogNotice("Clear the target and model first or turn off the paired exit."); return qfalse;
    }
    if (guide.kind==GUIDE_ZONE && !*CatalogValue("model")) {
        if (!GuideVector("mins",guide.mins) || !GuideVector("maxs",guide.maxs) ||
            guide.mins[0]>=guide.maxs[0] || guide.mins[1]>=guide.maxs[1] || guide.mins[2]>=guide.maxs[2]) {
            CatalogNotice("Set positive trigger dimensions."); return qfalse;
        }
        if (GuideIs("trigger_teleport") && !guide.linkExit && !*CatalogValue("target")) {
            CatalogNotice("Choose a paired exit or enter an existing target."); return qfalse;
        }
    }
    if (guide.kind==GUIDE_TERMINAL) {
        qboolean gap=qfalse;
        for (int i=0;i<6;i++) {
            qboolean label=*CatalogValue(i?va("cmd%d",i+1):"cmd")!=0;
            qboolean target=*CatalogValue(i?va("target%d",i+1):"target")!=0;
            if (label!=target || (label && gap) || (!label && !i)) {
                CatalogNotice(va("Fill label and target for option %d. Do not skip rows.",i+1)); return qfalse;
            }
            if (!label) gap=qtrue;
        }
    }
    if (guide.kind==GUIDE_MOVER && guide.open) {
        if (*CatalogValue("ondelta") && !*CatalogValue("ontype")) {
            GuideSet("ontype",va("%d",TR_LINEAR_STOP));
            if (!*CatalogValue("onduration")) GuideSet("onduration","1000");
        }
        if (*CatalogValue("offdelta") && !*CatalogValue("offtype")) {
            GuideSet("offtype",va("%d",TR_LINEAR_STOP));
            if (!*CatalogValue("offduration")) GuideSet("offduration","1000");
        }
    }
    GuideBounds();
    return qtrue;
}
static qboolean GuideClearance(const vec3_t pos) {
    trace_t tr;
    if (palette.normal[2]<0.7f && palette.offset<=0) return qfalse;
    CG_Trace(&tr,pos,guide.mins,guide.maxs,pos,ENTITYNUM_NONE,MASK_NPCSOLID);
    return !tr.startsolid && !tr.allsolid;
}
// Lay out controls and dispatch clicks from the same rectangles.
static qboolean GuideButton(int x,int y,int w,const char *label,qboolean on,qboolean draw) {
    if (draw) Button(x,y,w,label,on);
    return !draw && Hit(x,y,w,26);
}
static void GuideField(int y,const char *label,const char *key,qboolean draw) {
    int i=GuideKey(key);
    if (i<0) return;
    if (!draw) {
        if (Hit(248,y,358,23)) {
            CatalogFocus(i);
            if (cgs.cursorX>=582) palette.pair[i].value[0]=0;
        }
        return;
    }
    const char *v=palette.pair[i].value;
    CG_LmdLabel(252,y+2,112,label,mint);
    CG_FillRect(367,y,238,22,palette.field==i?focus:card);
    if (strlen(v)>32) v+=strlen(v)-32;
    CG_LmdLabel(372,y+2,202,palette.field==i?va("%s_",v):*v?v:"Default",colorWhite);
    if (*v) CG_LmdLabel(586,y+2,14,"X",gold);
}
static void GuideScale(int y,const char *label,const char *key,int def,int low,int high,int step,qboolean draw) {
    int value=*CatalogValue(key)?atoi(CatalogValue(key)):def;
    if (draw) {
        CG_LmdLabel(252,y+2,113,label,mint);
        CG_LmdLabel(540,y+2,38,va("%d",value),colorWhite);
        CG_FillRect(400,y+11,131,3,muted);
        CG_FillRect(400+126*Com_Clamp(0,1,(value-(float)low)/(high-low)),y+5,5,15,gold);
    }
    int next=Com_Clamp(low,high,value);
    if (GuideButton(368,y,28,"-",qfalse,draw)) next-=step;
    else if (GuideButton(578,y,28,"+",qfalse,draw)) next+=step;
    else if (!draw && Hit(400,y,132,25))
        next=low+step*(int)roundf((cgs.cursorX-400)*(high-low)/(131.f*step));
    else return;
    GuideSet(key,va("%d",(int)Com_Clamp(low,high,next)));
}
// Shared by create and edit. The preview only edits the local draft.
static void GuidePreview(qboolean draw) {
    if (draw) CG_FillRect(248,191,360,201,bg);
    if (guide.kind==GUIDE_TERMINAL) {
        const char *message=CatalogValue("message");
        if (draw) CG_LmdLabel(254,196,344,*message?message:"Welcome message",gold);
        for (int i=0;i<6;i++) {
            const char *label=CatalogValue(i?va("cmd%d",i+1):"cmd");
            const char *target=CatalogValue(i?va("target%d",i+1):"target");
            int y=220+i*23;
            if (draw) {
                CG_FillRect(250,y,354,22,Hit(250,y,354,22)?focus:card);
                CG_LmdLabel(255,y+1,158,va("%d   %s",i+1,*label?label:"Add choice"),*label?colorWhite:muted);
                CG_LmdLabel(421,y+1,178,*target?va("> %s",target):*label?"Target required":"",*target?mint:gold);
            } else if (Hit(250,y,354,22)) {
                guide.slot=i;
                guide.preview=qfalse;
                CatalogFocus(GuideKey(i?va("cmd%d",i+1):"cmd"));
                return;
            }
        }
        if (GuideButton(249,362,355,"Back to setup",qfalse,draw)) guide.preview=qfalse;
        return;
    }
    int ids[ARRAY_LEN(choices)],n=0;
    for(int i=0;i<choiceCount;i++)
        if (!*guide.filter || Q_stristr(choices[i].type,guide.filter) ||
            Q_stristr(choices[i].weapon,guide.filter)) ids[n++]=i;
    guide.listStart=(int)Com_Clamp(0,Q_max(0,n-6),guide.listStart);
    if(draw) {
        CG_LmdLabel(253,195,345,*guide.filter?va("Search   %s_",guide.filter):"Type an NPC name or weapon",gold);
        if (!n) CG_LmdLabel(254,230,340,"No match. Backspace clears your search.",muted);
    }
    for(int j=0;j<6 && j+guide.listStart<n;j++){
        npcChoice_t *npc=&choices[ids[guide.listStart+j]];
        int y=220+j*23;
        if(draw){
            CG_FillRect(250,y,354,22,Hit(250,y,354,22)?focus:card);
            CG_LmdLabel(255,y+1,183,npc->type,colorWhite);
            CG_LmdLabel(444,y+1,156,npc->weapon,muted);
        } else if(Hit(250,y,354,22)){
            GuideSet("npc_type",npc->type);
            guide.preview=qfalse;
            CatalogFocus(-3);
            return;
        }
    }
    if(GuideButton(249,362,75,"Prev",qfalse,draw)) guide.listStart-=6;
    if(GuideButton(327,362,75,"Next",qfalse,draw)) guide.listStart+=6;
    if(draw) CG_LmdLabel(410,364,91,va("%d / %d",Q_min(guide.listStart+6,n),n),mint);
    if(GuideButton(508,362,96,"Back",qfalse,draw)) guide.preview=qfalse;
}
static void GuideOptions(qboolean draw) {
    if (guide.preview) {GuidePreview(draw);return;}
    if (guide.kind==GUIDE_NPC) {
        const npcChoice_t *npc=GuideNPC();
        if (GuideIs("NPC_spawner")) GuideField(194,"NPC type","npc_type",draw);
        else if (draw) CG_LmdLabel(252,196,350,"Fixed NPC class",mint);
        if (GuideIs("NPC_spawner") && choiceCount) {
            if(GuideButton(512,221,94,"Browse",qfalse,draw)) {
                guide.preview=qtrue;
                CatalogFocus(-3);
                return;
            }
            int dir=0;
            if (GuideButton(248,221,56,"Prev",qfalse,draw)) dir=-1;
            if (GuideButton(309,221,56,"Next",qfalse,draw)) dir=1;
            if (dir) {
                int k=npc?(int)(npc-choices):0;
                GuideSet("npc_type",choices[(k+dir+choiceCount)%choiceCount].type);
                CatalogFocus(-3);
            }
        }
        if (draw) {
            CG_LmdLabel(372,224,GuideIs("NPC_spawner")?135:230,npc && *npc->weapon?npc->weapon:"Server equipment",muted);
            if (npc && Q_stricmp(guideModelName,npc->model)) {
                GuideClearModel();
                Q_strncpyz(guideModelName,npc->model,sizeof(guideModelName));
                trap->G2API_InitGhoul2Model(&guideModel,va("models/players/%s/model.glm",npc->model),0,0,0,0,0);
                if (guideModel) {
                    const char *path=va("models/players/%s/model_default.skin",npc->model);
                    if (trap->FS_Open(path,NULL,FS_READ)>0) {
                        qhandle_t skin=trap->R_RegisterSkin(path);
                        if (skin) trap->G2API_SetSkin(guideModel,0,skin,skin);
                    }
                }
            }
            if (npc && guideModel) {
                vec3_t pos={162,0,-8},angles={0,180+30*sinf(cg.time*.001f),0};
                CG_Draw3DModel(512*cgs.screenXScale,85*cgs.screenYScale,83*cgs.screenXScale,76*cgs.screenYScale,
                    0,guideModel,100,0,pos,angles);
            }
        }
        GuideField(251,"Trigger name","targetname",draw);
        GuideField(276,"Spawn count","count",draw);
        GuideField(301,"Health","health",draw);
        GuideField(326,"Delay (sec)","delay",draw);
        unsigned flags=(unsigned)strtoul(palette.pair[0].value,NULL,10);
        if (GuideButton(248,355,114,"No AI",!!(flags&32),draw)) GuideSet("spawnflags",va("%u",flags^32));
        if (GuideButton(367,355,114,"Shy",!!(flags&2048),draw)) GuideSet("spawnflags",va("%u",flags^2048));
        if (GuideButton(486,355,120,"Weapon drop",atoi(CatalogValue("weaponToss"))!=0,draw))
            GuideSet("weaponToss",atoi(CatalogValue("weaponToss"))?"0":"1");
    } else if (guide.kind==GUIDE_CHECK) {
        static const char *role[]={"Any","Jedi","Sith","Merc"};
        int prof=atoi(CatalogValue("profession")),side=atoi(CatalogValue("sideprof"));
        for (int i=0;i<4;i++) {
            if (GuideButton(248+90*i,194,88,role[i],i==0?!prof:i==3?prof==2:prof==1 && side==i,draw)) {
                GuideSet("profession",i==0?"":i==3?"2":"1");
                GuideSet("sideprof",i==1?"1":i==2?"2":"");
            }
        }
        GuideScale(224,"Min level","level",0,0,40,1,draw);
        GuideScale(254,"Max level","maxlevel",0,0,40,1,draw);
        GuideField(284,"Credits","requirecredits",draw);
        GuideField(310,"Check name","targetname",draw);
        GuideField(336,"On pass","target",draw);
        GuideField(362,"On fail","target2",draw);
    } else if (guide.kind==GUIDE_TERMINAL) {
        GuideField(194,"Model","model",draw);
        GuideField(219,"Prompt","message",draw);
        for (int i=0;i<6;i++) {
            if (GuideButton(248+i*60,248,57,va("%d",i+1),guide.slot==i,draw)) {
                guide.slot=i;
                CatalogFocus(-3);
            }
        }
        GuideField(280,"Option label",guide.slot?va("cmd%d",guide.slot+1):"cmd",draw);
        GuideField(306,"Fire target",guide.slot?va("target%d",guide.slot+1):"target",draw);
        GuideField(332,"On any choice","globaltarget",draw);
        if (GuideButton(248,360,138,"Preview",qfalse,draw)) {
            guide.preview=qtrue;
            CatalogFocus(-3);
            return;
        }
        if (build.marked && GuideButton(390,360,216,va("Use destination   #%d",build.marked),qfalse,draw))
            GuideSet(guide.slot?va("target%d",guide.slot+1):"target",build.target);
    } else if (guide.kind==GUIDE_ZONE) {
        GuideField(194,"Fire target","target",draw);
        GuideField(219,"Trigger name","targetname",draw);
        GuideField(244,"Min corner","mins",draw);
        GuideField(269,"Max corner","maxs",draw);
        for (int i=0;i<3;i++) {
            int w=16<<i;
            if (GuideButton(248+120*i,298,117,va("%d x %d",w*2,w*2),qfalse,draw)) {
                GuideSet("mins",va("-%d -%d 0",w,w));
                GuideSet("maxs",va("%d %d 72",w,w));
            }
        }
        if (GuideIs("trigger_teleport")) {
            if (GuideButton(248,330,358,guide.linkExit?"Paired exit on":"Pick a new destination in 3D",guide.linkExit,draw)) {
                guide.linkExit=!guide.linkExit;
                CatalogFocus(-3);
            }
        } else if (GuideIs("trigger_hurt")) GuideField(331,"Damage","dmg",draw);
        else GuideField(331,"Wait (sec)","wait",draw);
        if (draw) CG_LmdLabel(250,364,354,"Pin a corner, then choose Resize to draw a box.",muted);
    } else {
        qboolean door=guide.kind==GUIDE_DOOR;
        GuideField(194,"Model","model",draw);
        GuideField(220,"Trigger name","targetname",draw);
        GuideField(246,door?"Travel X Y Z":"Velocity X Y Z",door?"movement":"ondelta",draw);
        if (door) {
            GuideScale(274,"Speed","speed",100,10,500,10,draw);
            GuideScale(304,"Wait (sec)","wait",2,-1,30,1,draw);
            GuideField(334,"Delay (sec)","delay",draw);
            GuideField(360,"When open","opentarget",draw);
        } else {
            GuideScale(274,"Time (ms)","onduration",1000,100,10000,100,draw);
            GuideField(305,"Return velocity","offdelta",draw);
            GuideField(331,"Return time","offduration",draw);
            if (draw) CG_LmdLabel(252,360,350,"Set the travel endpoint with Path after pinning.",muted);
        }
    }
}
static const char *GuideHelp(void) {
    if (guide.preview) return guide.kind==GUIDE_TERMINAL?
        "Select a choice to edit its label and target. Previewing never fires a target.":
        "Scroll the list or search by name or weapon. Select a row to preview the NPC.";
    switch (guide.kind) {
    case GUIDE_NPC: return "Leave trigger name empty for an immediate spawn. Type a custom NPC or cycle presets. Standard foot clearance is automatic.";
    case GUIDE_CHECK: return "Choose who passes the check. Zero removes the corresponding level limit. Give the check a name to activate it.";
    case GUIDE_ZONE: return "Choose a volume or draw one in the map. A paired teleport creates a destination and an entrance.";
    case GUIDE_DOOR: return "Choose a model. Pin the closed position, then use Path to set the open position. Set wait to -1 to stay open.";
    case GUIDE_MOVER: return "Pin a start and use Path to pick an endpoint. Travel and return velocities are calculated from the duration.";
    case GUIDE_TERMINAL: return "Fill the numbered options in order. Each label activates the target beside it. Leave unused options empty.";
    }
    return "";
}
// Pin the first point, then set the opposite corner or endpoint.
static qboolean GuideCanPoint(void) {
    return guide.kind==GUIDE_DOOR || guide.kind==GUIDE_MOVER ||
        (guide.kind==GUIDE_ZONE && !*CatalogValue("model"));
}
static void GuideEndpoint(vec3_t end) {
    vec3_t normal,point;
    VectorCopy(palette.normal,normal);
    VectorCopy(palette.point,point);
    if (!CatalogSurface()) {
        guide.hasEnd=qfalse;
    } else {
        guide.hasEnd=qtrue;
        if (guide.linkExit) {
            float z=palette.normal[2];
            if (z<0.7f) guide.hasEnd=qfalse;
            else {
                VectorCopy(palette.point,end);
                end[2]+=(1+16*(fabsf(palette.normal[0])+fabsf(palette.normal[1])))/z-DEFAULT_MINS_2;
            }
        } else CatalogOrigin(end);
    }
    VectorCopy(normal,palette.normal);
    VectorCopy(point,palette.point);
}
static void GuideFinishPoint(void) {
    if (!guide.hasEnd) { CatalogNotice("Aim at an open surface."); return; }
    vec3_t start,delta;
    CatalogOrigin(start);
    VectorSubtract(guide.end,start,delta);
    if (guide.kind==GUIDE_ZONE) {
        for (int i=0;i<2;i++) {
            guide.mins[i]=Q_min(0,delta[i]);
            guide.maxs[i]=Q_max(0,delta[i]);
            if (fabsf(delta[i])<2) { guide.mins[i]=-1; guide.maxs[i]=1; }
        }
        if (fabsf(delta[2])>4) {
            guide.mins[2]=Q_min(0,delta[2]);
            guide.maxs[2]=Q_max(0,delta[2]);
        }
        GuideVectorSet("mins",guide.mins);
        GuideVectorSet("maxs",guide.maxs);
    } else if (guide.kind==GUIDE_DOOR) GuideVectorSet("movement",delta);
    else {
        int duration=atoi(CatalogValue("onduration"));
        if (duration<=0) duration=1000;
        // TR_LINEAR_STOP uses units per second, not a displacement.
        VectorScale(delta,1000.f/duration,delta);
        GuideVectorSet("ondelta",delta);
        VectorNegate(delta,delta);
        GuideVectorSet("offdelta",delta);
        GuideSet("onduration",va("%d",duration));
        GuideSet("offduration",va("%d",duration));
        GuideSet("ontype",va("%d",TR_LINEAR_STOP));
        GuideSet("offtype",va("%d",TR_LINEAR_STOP));
    }
    guide.pickEnd=qfalse;
    guide.hasEnd=qfalse;
    CatalogNotice("Updated. Click Place to confirm.");
}
static void GuideBoxDraw(vec3_t origin,vec3_t lo,vec3_t hi,vec4_t color) {
    float x[8],y[8];
    qboolean visible[8];
    for (int i=0;i<8;i++) {
        vec3_t corner;
        for (int j=0;j<3;j++) corner[j]=origin[j]+((i&(1<<j))?hi[j]:lo[j]);
        visible[i]=CG_WorldCoordToScreenCoord(corner,x+i,y+i);
        if (!visible[i]) continue;
        for (int k=1;k<8;k*=2)
            if ((i&k) && visible[i-k]) Segment(x[i],y[i],x[i-k],y[i-k],color);
    }
}
static void GuideWorld(vec3_t origin) {
    if (guide.pickEnd && !guide.exitPinned && Hit(0,55,640,350)) GuideEndpoint(guide.end);
    if (GuideBox()) {
        if (guide.pickEnd && guide.hasEnd && !guide.linkExit) {
            vec3_t lo,hi;
            for (int j=0;j<3;j++) {
                float d=guide.end[j]-origin[j];
                lo[j]=Q_min(d,0);
                hi[j]=Q_max(d,0);
                if (j==2 && fabsf(d)<=4) { lo[j]=guide.mins[j]; hi[j]=guide.maxs[j]; }
            }
            GuideBoxDraw(origin,lo,hi,gold);
        } else GuideBoxDraw(origin,guide.mins,guide.maxs,GuideActor() && !GuideClearance(origin)?colorRed:mint);
    }
    if (guide.pickEnd && guide.hasEnd && guide.linkExit) {
        vec3_t lo={-16,-16,DEFAULT_MINS_2},hi={16,16,DEFAULT_MAXS_2};
        GuideBoxDraw(guide.end,lo,hi,gold);
    }
    if (!palette.pinned) return;
    vec3_t to,delta;
    if (guide.pickEnd && guide.hasEnd) VectorCopy(guide.end,to);
    else if (guide.kind==GUIDE_DOOR || guide.kind==GUIDE_MOVER) {
        if (!GuideVector(guide.kind==GUIDE_DOOR?"movement":"ondelta",delta)) return;
        float scale=guide.kind==GUIDE_DOOR?1:atof(CatalogValue("onduration"))*.001f;
        VectorMA(origin,scale,delta,to);
    } else return;
    float x,y,a,b;
    if (CG_WorldCoordToScreenCoord(origin,&x,&y) && CG_WorldCoordToScreenCoord(to,&a,&b)) {
        Segment(x,y,a,b,gold);
        CG_DrawRect(a-5,b-5,10,10,1,gold);
        CG_LmdLabel(Com_Clamp(10,490,a+8),Com_Clamp(56,375,b),136,va("%.1f units",Distance(origin,to)),gold);
    }
}
static void GuidePointMode(void) {
    guide.pickEnd=!guide.pickEnd;
    guide.hasEnd=qfalse;
    palette.notice[0]=0;
}
static qboolean GuideLinkStart(void) {
    vec3_t lo={-16,-16,DEFAULT_MINS_2},hi={16,16,DEFAULT_MAXS_2};
    trace_t tr;
    CG_Trace(&tr,guide.end,lo,hi,guide.end,ENTITYNUM_NONE,MASK_NPCSOLID);
    if (!guide.hasEnd || tr.startsolid || tr.allsolid) {
        CatalogNotice("Choose a clear destination before placing."); return qfalse;
    }
    vec3_t origin;
    CatalogOrigin(origin);
    qboolean overlap=qtrue;
    for (int i=0;i<3;i++)
        if (guide.end[i]+hi[i]<origin[i]+guide.mins[i] || guide.end[i]+lo[i]>origin[i]+guide.maxs[i])
            overlap=qfalse;
    if (overlap) { CatalogNotice("Move the exit outside the entrance box."); return qfalse; }
    Com_sprintf(guide.link,sizeof(guide.link),"tp_%d_%d_%d",cg.clientNum,cg.time,rand()&65535);
    GuideSet("target",guide.link);
    char check[960];
    if (!CatalogCommand(check,sizeof(check))) { GuideSet("target",""); return qfalse; }
    trap->SendClientCommand(va("place target_position * origin,%.3f %.3f %.3f,targetname,%s",
        guide.end[0],guide.end[1],guide.end[2],guide.link));
    guide.awaitExit=qtrue;
    hub.lastRequest=cg.time;
    palette.replyUntil=cg.time+3000;
    CatalogNotice("Waiting for the server to confirm the destination.");
    return qtrue;
}
