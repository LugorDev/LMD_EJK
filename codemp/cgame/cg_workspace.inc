// Workspace UI is local. The server alone validates selections and commits.
typedef struct { int id; vec3_t pos,angles; float scale; qhandle_t model; char label[48],detail[88]; } workspaceRow_t;
static struct {
    int tab,revision,first,total,off,mode,slot,history,n,slots[3],copies,mirror,pivot,point,anchor,ruler;
    int range,category,owner,ownerDraft;
    qboolean searching;
    char filter[33],query[33];
    int previewTime,editing,editVersion,confirm,manip,inspectTop;
    qboolean capable,bounds,preview,reported;
    vec3_t lo,hi,offset,custom,measure[2];
    float yaw;
    workspaceRow_t rows[8],group[12];
    char reply[144],original[64][128],pending[880];
    int until,queued,autoName,wireVersion,marks;
    float lx[32],ly[32];
} studio;
static const char *workModes[]={"near","wires","team","check"};
static void StudioNote(const char *msg) {
    Q_strncpyz(studio.reply,msg,sizeof(studio.reply));
    studio.until=cg.time+4200;
}
static void StudioStop(void) {
    studio.searching=qfalse;
    studio.point=studio.previewTime=studio.ruler=studio.confirm=studio.queued=0;
    studio.preview=qfalse;
    studio.pending[0]=0;
}
static void StudioZero(void) {
    studio.yaw=0;
    studio.mirror=studio.pivot=0;
    studio.copies=1;
    VectorClear(studio.offset);
    studio.preview=qfalse;
    studio.confirm=0;
}
#include "cg_flow_state.inc"
static void StudioReceive(const char *op) {
    if (!hub.open || !Page("!editor")) return;
    FlowReceive(op,trap->Cmd_Argc());
    if(!hub.waiting)return;
    int argc=trap->Cmd_Argc();
    if (!strcmp(op,"entity")) {
        if(studio.wireVersion && page.version!=studio.wireVersion) {
            studio.wireVersion=studio.autoName=0;
            build.marked=0;
        }
        studio.capable=qfalse;
        studio.inspectTop=studio.total=studio.first=studio.confirm=0;
        studio.previewTime=0;
        if(studio.editing && studio.editVersion!=page.version) {
            studio.editing=0;
            palette.mode=CAT_OFF;
            palette.count=palette.group=0;
            palette.search[0]=0;
            GuideClear();
        }
    } else if (!strcmp(op,"bounds") && argc==10 && atoi(CG_Argv(2))==page.entity) {
        studio.capable=qtrue;
        for(int i=0;i<3;i++){ studio.lo[i]=atof(CG_Argv(3+i)); studio.hi[i]=atof(CG_Argv(6+i)); }
    } else if (!strcmp(op,"work") && argc==7) {
        int n=(int)Com_Clamp(0,12,atoi(CG_Argv(2)));
        if(n!=studio.n) StudioZero();
        studio.n=n;
        studio.history=atoi(CG_Argv(3));
        for (int i=0;i<3;i++) studio.slots[i]=atoi(CG_Argv(4+i));
    } else if(!strcmp(op,"receiver") && argc==4 && atoi(CG_Argv(2))==page.entity) {
        const char *name=CG_Argv(3);
        if (!BuilderPath(name)) return;
        studio.autoName=build.marked=page.entity;
        Q_strncpyz(build.target,name,sizeof(build.target));
        Q_strncpyz(build.destinationType,build.type,sizeof(build.destinationType));
        VectorCopy(page.center,build.destination);
        StudioNote("New target name reserved. Click the entity that should activate it.");
    } else if (!strcmp(op,"member") && argc==12) {
        int i=atoi(CG_Argv(2));
        if (i<0 || i>=studio.n) return;
        studio.group[i].id=atoi(CG_Argv(3));
        workspaceRow_t *row=&studio.group[i];
        for(int j=0;j<3;j++) {
            row->pos[j]=atof(CG_Argv(4+j));
            row->angles[j]=atof(CG_Argv(7+j));
        }
        row->model=0;
        row->scale=Com_Clamp(.01f,100,atof(CG_Argv(10)));
        const char *path=CG_Argv(11);
        if(path[0]=='*' && Decimal(path+1) && strlen(path)<8){
            int index=atoi(path+1);
            if(index>0 && index<cgs.numInlineModels) row->model=cgs.inlineDrawModel[index];
        } else if(BuilderPath(path) && strcmp(path,"-") && !Q_stristr(path,".glm")) {
            char full[MAX_QPATH];
            if(strlen(path)+(!Q_stricmpn(path,"models/",7)?0:7)+(Q_stristr(path,".md3")?0:4)<sizeof(full)){
                Com_sprintf(full,sizeof(full),"%s%s%s",!Q_stricmpn(path,"models/",7)?"":"models/",path,Q_stristr(path,".md3")?"":".md3");
                row->model=trap->R_RegisterModel(full);
            }
        }
    } else if (!strcmp(op,"workmsg") && argc==3) {
        studio.wireVersion=0;
        StudioNote(CG_Argv(2));
        if(studio.editing) CatalogNotice(studio.reply);
        studio.preview=qfalse;
        studio.confirm=0;
    } else if (!strcmp(op,"result") && argc==9) {
        int i=atoi(CG_Argv(2));
        if(i<0 || i>=8) return;
        workspaceRow_t *r=&studio.rows[i];
        r->id=atoi(CG_Argv(3));
        for(int j=0;j<3;j++) r->pos[j]=atof(CG_Argv(j+4));
        Q_strncpyz(r->label,CG_Argv(7),sizeof(r->label));
        Q_strncpyz(r->detail,CG_Argv(8),sizeof(r->detail));
    } else if (!strcmp(op,"results") && argc==4) {
        studio.reported=qtrue;
        studio.first=(int)Com_Clamp(0,99999,atoi(CG_Argv(2)));
        studio.total=(int)Com_Clamp(0,100000,atoi(CG_Argv(3)));
    }
}
static void StudioSend(const char *suffix) {
    qboolean nearby=!page.version && (hub.mask&256) && (!strncmp(suffix,"near ",5) || !strncmp(suffix,"check ",6));
    if(!nearby && (!studio.capable || !page.version)) { StudioNote("Select an entity on an updated server first."); return; }
    if(BuilderBusy() || studio.queued || BuilderPending()) { StudioNote("Finish the current operation first."); return; }
    char cmd[960];
    if(nearby) Com_sprintf(cmd,sizeof(cmd),"spawnstring panel %s",suffix);
    else Com_sprintf(cmd,sizeof(cmd),"spawnstring panel work %d %s",page.version,suffix);
    if(cg.time<hub.lastRequest+PANEL_COMMAND_GAP){
        Q_strncpyz(studio.pending,cmd,sizeof(studio.pending));
        studio.queued=hub.lastRequest+PANEL_COMMAND_GAP;
        studio.revision=page.version;
    } else Request(cmd);
}
static void StudioEdit(int focusIndex) {
    if (!page.version || BuilderBusy() || BuilderPending()) { StudioNote("Select an entity and finish any preview first."); return; }
    int id=-1;
    for(int i=0;i<CAT_CLASSES;i++) if(!Q_stricmp(catalogClasses[i].name,build.type)){id=i;break;}
    if(id<0){ BuilderExit(); return; }
    CatalogSelect(id);
    CatalogAdd("origin","World position in X Y Z units.");
    for(int j=0;j<page.pairs;j++){
        pairUI_t *kv=&page.pair[j];
        if(!Q_stricmp(kv->key,"classname") || !Q_stricmp(kv->key,"origin")) continue;
        CatalogAdd(kv->key,"Property from the selected entity.");
    }
    memset(studio.original,0,sizeof(studio.original));
    for(int j=0;j<palette.fields;j++){
        const char *value=BuilderValue(palette.pair[j].key);
        Q_strncpyz(palette.pair[j].value,value,128);
        Q_strncpyz(studio.original[j],value,128);
    }
    studio.editVersion=page.version;
    studio.editing=page.entity;
    palette.mode=CAT_EDIT;
    CatalogFocus(-3);
    if(focusIndex>=0 && focusIndex<page.pairs){
        guide.open=qfalse;
        int k=GuideKey(page.pair[focusIndex].key);
        if(k>=0) CatalogFocus(k);
    }
    if (focusIndex==-2) CatalogShowFlags(qtrue);
    if(cgs.builderInputAPI) trap->SetBuilderInput(qfalse);
}
static int StudioDiff(qboolean apply) {
    int count=0,first=-1;
    char cmd[808]="patch";
    for(int i=0;i<palette.fields;i++) {
        const char *v=palette.pair[i].value,*key=palette.pair[i].key;
        if(!strcmp(studio.original[i],v)) continue;
        if (apply && (!*v || strpbrk(v,",;\"\\\r\n%") || strlen(cmd)+strlen(key)+strlen(v)+6>=sizeof(cmd) ||
            strlen(BuilderValue(key))>=128 || strspn(key,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")!=strlen(key))) {
            CatalogNotice("Check empty, oversized or reserved values. Use Keys for long fields."); return -1;
        }
        if(!apply && count<8) {
            CG_LmdLabel(38,128+count*32,191,key,gold);
            CG_LmdLabel(38,143+count*32,191,va("%.13s -> %.13s",studio.original[i],v),muted);
        }
        if(apply) Q_strcat(cmd,sizeof(cmd),va(" %s \"%s\"",key,v));
        if(!count) first=i;
        count++;
    }
    if(apply) {
        unsigned mask;
        if(!CatalogFlags(&mask)) return -1;
        if(studio.editVersion!=page.version || studio.editing!=page.entity) {CatalogNotice("Selection changed. Reopen the inspector.");return -1;}
        if(!count){CatalogNotice("No changes to save.");return 0;}
        if(count==1) {
            if(!BuilderSend(va("spawnstring panel set %d %s \"%s\"",page.version,palette.pair[first].key,palette.pair[first].value)))
                CatalogNotice("Waiting for the server. Try again shortly.");
        } else if(!studio.capable) CatalogNotice("This server accepts one changed key at a time.");
        else StudioSend(cmd);
    }
    return count;
}
static qboolean StudioBack(void) {
    if(!InBuilder()) return qfalse;
    if(actors.open){actors.open=qfalse;return qtrue;}
    if(FlowBack()) return qtrue;
    if(palette.mode && guide.preview){guide.preview=qfalse;return qtrue;}
    if(palette.draft){palette.draft=qfalse;return qtrue;}
    if(studio.searching){studio.searching=qfalse;return qtrue;}
    if(studio.queued) { studio.queued=0; StudioNote("Pending command canceled."); return qtrue; }
    if(studio.editing) {
        if(hub.waiting) return qtrue;
        studio.editing=0;
        palette.mode=CAT_OFF;
        palette.count=palette.group=0;
        palette.search[0]=0;
        GuideClear();
        return qtrue;
    }
    if(!palette.mode && (studio.point || studio.preview || studio.previewTime || studio.ruler)) {
        StudioStop(); return qtrue;
    }
    if(!palette.mode && studio.tab && !BuilderPending()) {studio.tab=0;return qtrue;}
    return qfalse;
}
