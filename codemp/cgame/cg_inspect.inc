#include "ghoul2/G2.h"
// Read-only player inspection. Model ownership is independent of the world entity.
typedef struct {
    int rarity,points,goal;
    char icon[32],category[20],title[48],text[96];
    qhandle_t shader;
} inspectMedal_t;
static struct {
    qboolean open,drag,received;
    int slot,serial,tab,page,count,rows,selected,stats[5],sendAt,deadline;
    char name[MAX_QPATH],appearance[MAX_QPATH*4+8],status[96];
    void *model;
    float yaw;
    inspectMedal_t medals[9];
} inspection;
static int inspectSerial;
static void InspectClose(void) {
    if(inspection.model)trap->G2API_CleanGhoul2Models(&inspection.model);
    memset(&inspection,0,sizeof(inspection));
}
static qboolean InspectValid(void) {
    int slot=inspection.slot;
    return slot>=0 && slot<MAX_CLIENTS && cgs.clientinfo[slot].infoValid &&
        !strcmp(inspection.name,cgs.clientinfo[slot].name);
}
static void InspectPage(int number) {
    if(number<0 || (number && number*9>=inspection.count))return;
    if(++inspectSerial>999999999)inspectSerial=1;
    inspection.serial=inspectSerial;
    inspection.rows=inspection.selected=0;
    inspection.received=qfalse;
    inspection.page=number;
    memset(inspection.medals,0,sizeof(inspection.medals));
    if(strcmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO),"lmdInspect"),"1")) {
        Q_strncpyz(inspection.status,"This server only supports the classic profile.",sizeof(inspection.status));
        return;
    }
    inspection.sendAt=Q_max(cg.time+1,hub.lastRequest+PANEL_COMMAND_GAP);
    inspection.deadline=inspection.sendAt+4000;
    Q_strncpyz(inspection.status,"Loading medals...",sizeof(inspection.status));
}
static void InspectOpen(int slot) {
    InspectClose();
    if(slot<0 || slot>=MAX_CLIENTS || !cgs.clientinfo[slot].infoValid)return;
    inspection.open=qtrue;
    inspection.slot=slot;
    inspection.yaw=180;
    Q_strncpyz(inspection.name,cgs.clientinfo[slot].name,sizeof(inspection.name));
    InspectPage(0);
}
static void InspectReceive(const char *op) {
    int argc=trap->Cmd_Argc(),start=atoi(CG_Argv(4));
    if(!inspection.open || !inspection.deadline || inspection.sendAt || !InspectValid() ||
       atoi(CG_Argv(2))!=inspection.serial || atoi(CG_Argv(3))!=inspection.slot)return;
    if(!strcmp(op,"inspect")) {
        if(inspection.received)return;
        if(argc==5 && start==-1) {
            inspection.deadline=inspection.count=0;
            Q_strncpyz(inspection.status,"Both players need active characters.",sizeof(inspection.status));
            return;
        }
        int number=atoi(CG_Argv(5));
        if(argc!=11 || start<0 || start>192 || number<0 || number>21 ||
           (number && number*9>=start))return;
        inspection.received=qtrue;
        inspection.count=start;
        inspection.page=number;
        for(int i=0;i<5;i++)inspection.stats[i]=atoi(CG_Argv(6+i));
        if(!start) {
            inspection.deadline=0;
            Q_strncpyz(inspection.status,"No public medals earned yet.",sizeof(inspection.status));
        }
        return;
    }
    int n=(argc-5)/7;
    if(!inspection.received || start!=inspection.rows || n<1 || n>3 || argc!=5+n*7 ||
       start+n>9 || inspection.page*9+start+n>inspection.count)return;
    for(int i=0;i<n;i++) {
        int base=5+i*7;
        inspectMedal_t *m=&inspection.medals[start+i];
        m->rarity=atoi(CG_Argv(base));
        m->points=atoi(CG_Argv(base+1));
        m->goal=atoi(CG_Argv(base+2));
        Q_strncpyz(m->icon,CG_Argv(base+3),sizeof(m->icon));
        if(m->rarity<0 || m->rarity>5 || !*m->icon ||
           strspn(m->icon,"abcdefghijklmnopqrstuvwxyz0123456789_")!=strlen(m->icon))return;
        Q_strncpyz(m->category,CG_Argv(base+4),sizeof(m->category));
        Q_strncpyz(m->title,CG_Argv(base+5),sizeof(m->title));
        Q_strncpyz(m->text,CG_Argv(base+6),sizeof(m->text));
    }
    inspection.rows+=n;
    if(inspection.rows==Q_min(9,inspection.count-inspection.page*9)) {
        inspection.deadline=0;
        inspection.status[0]=0;
    }
}
static void InspectRotate(int delta) {
    inspection.yaw=fmodf(inspection.yaw+delta,360.f);
}
static void InspectModel(clientInfo_t *ci) {
    if(ci->deferred) {
        inspection.appearance[0]=0;
        CG_LmdLabel(385,209,196,"Waiting for player model",muted);
        return;
    }
    char key[sizeof(inspection.appearance)];
    Com_sprintf(key,sizeof(key),"%s/%s|%s|%s",ci->modelName,ci->skinName,ci->saberName,ci->saber2Name);
    if(strcmp(key,inspection.appearance)) {
        if(inspection.model)trap->G2API_CleanGhoul2Models(&inspection.model);
        if(!ci->ghoul2Model || !trap->G2_HaveWeGhoul2Models(ci->ghoul2Model)) {
            CG_LmdLabel(385,209,196,"Model unavailable",muted);
            return;
        }
        Q_strncpyz(inspection.appearance,key,sizeof(inspection.appearance));
        trap->G2API_DuplicateGhoul2Instance(ci->ghoul2Model,&inspection.model);
        if(inspection.model) {
            for(int i=0;i<2;i++) {
                if(trap->G2API_HasGhoul2ModelOnIndex(&inspection.model,i+1))
                    trap->G2API_RemoveGhoul2Model(&inspection.model,i+1);
                if(ci->ghoul2Weapons[i] && trap->G2_HaveWeGhoul2Models(ci->ghoul2Weapons[i]))
                    trap->G2API_CopySpecificGhoul2Model(ci->ghoul2Weapons[i],0,inspection.model,i+1);
            }
            const animation_t *anim=bgAllAnims[0].anims?&bgAllAnims[0].anims[BOTH_STAND2]:NULL;
            if(anim && anim->numFrames>0 && anim->frameLerp>0) {
                const char *bones[]={"model_root","lower_lumbar","Motion"};
                for(int i=0;i<3;i++)trap->G2API_SetBoneAnim(inspection.model,0,bones[i],
                    anim->firstFrame,anim->firstFrame+anim->numFrames,BONE_ANIM_OVERRIDE_LOOP,
                    50.f/anim->frameLerp,cg.time,-1,-1);
            }
        }
    }
    if(!inspection.model){CG_LmdLabel(385,209,196,"Model unavailable",muted);return;}
    refdef_t view={0};
    refEntity_t ent={0};
    view.x=(int)(360*cgs.screenXScale);view.y=(int)(72*cgs.screenYScale);
    view.width=(int)(234*cgs.screenXScale);view.height=(int)(302*cgs.screenYScale);
    if(view.width<1 || view.height<1)return;
    view.rdflags=RDF_NOWORLDMODEL;
    view.time=cg.time;
    view.fov_y=33;
    view.fov_x=atanf(.296214f*view.width/view.height)*114.59156f;
    AxisClear(view.viewaxis);
    vec3_t angles={0,inspection.yaw,0},light={65,-50,60};
    AnglesToAxis(angles,ent.axis);
    VectorSet(ent.origin,135,0,-5);
    VectorCopy(ent.origin,ent.oldorigin);
    ent.ghoul2=inspection.model;
    ent.radius=80;
    ent.renderfx=RF_NOSHADOW;
    trap->R_ClearScene();
    trap->R_AddRefEntityToScene(&ent);
    trap->R_AddLightToScene(light,260,1,.95f,.84f);
    trap->R_RenderScene(&view);
}
static void InspectDraw(void) {
    if(!InspectValid()) {InspectClose();SelectAction(3);return;}
    if(inspection.sendAt && cg.time>=inspection.sendAt) {
        hub.lastRequest=cg.time;
        trap->SendClientCommand(va("ach inspect %d %d %d",inspection.slot,inspection.page,inspection.serial));
        inspection.sendAt=0;
    }
    if(inspection.deadline && cg.time>=inspection.deadline) {
        inspection.deadline=inspection.sendAt=0;
        Q_strncpyz(inspection.status,"No response. Click Medals to retry.",sizeof(inspection.status));
    }
    clientInfo_t *ci=&cgs.clientinfo[inspection.slot];
    CG_LmdPageFrame("INSPECT PLAYER");
    CG_LmdLabel(52,59,296,inspection.name,gold);
    CG_LmdLabel(365,59,222,ci->modelName,mint);
    const char *tabs[]={"Medals","Records","Gear"};
    for(int i=0;i<3;i++) {
        CG_LmdButton(52+i*101,87,98,tabs[i]);
        if(inspection.tab==i)CG_FillRect(52+i*101,113,98,2,gold);
    }
    if(inspection.tab==2) {
        const char *labels[]={"Model","Skin","Primary hilt","Secondary hilt"};
        const char *values[]={ci->modelName,ci->skinName,ci->saberName,ci->saber2Name};
        for(int i=0;i<4;i++) {
            CG_LmdLabel(55,135+i*56,290,labels[i],mint);
            CG_LmdLabel(55,156+i*56,290,*values[i]?values[i]:"Default",colorWhite);
        }
    } else if(inspection.tab==1 && inspection.received) {
        const char *labels[]={"Public medals","Public achievement points","Kills","Duels","Duel wins","Stashes delivered"};
        for(int i=0;i<6;i++) {
            CG_FillRect(52,129+i*39,300,32,card);
            CG_LmdLabel(60,135+i*39,210,labels[i],mint);
            CG_LmdLabel(275,135+i*39,73,va("%d",i?inspection.stats[i-1]:inspection.count),gold);
        }
        CG_LmdLabel(55,373,290,"Career totals across characters",muted);
    } else if(*inspection.status)CG_LmdLabel(55,155,292,inspection.status,muted);
    else {
        static vec4_t colors[6]={{.85f,.85f,.85f,1},{.45f,1,.62f,1},{.39f,.79f,1,1},
            {.85f,.55f,1,1},{1,.75f,.2f,1},{1,.4f,.3f,1}};
        CG_LmdLabel(52,119,296,va("%d medals   /   %d AP   /   %d duel wins   /   %d stashes",
            inspection.count,inspection.stats[0],inspection.stats[3],inspection.stats[4]),mint);
        for(int i=0;i<inspection.rows;i++) {
            int x=52+(i%3)*101,y=143+(i/3)*58;
            inspectMedal_t *m=&inspection.medals[i];
            qboolean hover=Hit(x,y,98,55);
            CG_FillRect(x,y,98,55,hover?focus:card);
            if(i==inspection.selected)CG_DrawRect(x,y,98,55,1,gold);
            if(!m->shader)m->shader=trap->R_RegisterShaderNoMip(va("gfx/achievements/%s",m->icon));
            if(m->shader) {
                trap->R_SetColor(colors[m->rarity]);
                CG_DrawPic(x+49-15*cgs.widthRatioCoef,y+3,30*cgs.widthRatioCoef,30,m->shader);
                trap->R_SetColor(NULL);
            } else CenterText(x+49,y+7,va("%d AP",m->points),lmdStyle.body,.85f,colors[m->rarity]);
            CG_LmdLabel(x+4,y+33,90,m->title,colors[m->rarity]);
        }
        inspectMedal_t *m=&inspection.medals[inspection.selected];
        CG_LmdLabel(52,320,301,va("%s   /   %s   /   %d AP",m->title,m->category,m->points),gold);
        CG_LmdLabel(52,342,301,va("%s  (%d)",m->text,m->goal),colorWhite);
        if(inspection.page>0)CG_LmdButton(52,378,84,"Previous");
        CenterText(199,382,va("%d / %d",inspection.page+1,(inspection.count+8)/9),lmdStyle.body,1,mint);
        if((inspection.page+1)*9<inspection.count)CG_LmdButton(267,378,84,"Next");
    }
    InspectModel(ci);
    CenterText(477,381,"Drag to rotate",lmdStyle.body,.9f,muted);
    CG_LmdButton(264,421,112,"Profile");
    CG_LmdCursor();
}
static qboolean InspectKey(int key,qboolean down) {
    if(!down){if(key==A_MOUSE1)inspection.drag=qfalse;return qtrue;}
    if(!InspectValid()) {InspectClose();SelectAction(3);return qtrue;}
    if((key==A_MWHEELUP || key==A_MWHEELDOWN) && !inspection.tab && !*inspection.status) {
        InspectPage(inspection.page+(key==A_MWHEELUP?-1:1));
    }
    if(key!=A_MOUSE1)return qtrue;
    lmdFooterAction_t action=CG_LmdFooter(LMD_PAGE,qfalse);
    if(action==LMD_BACK)return CG_PanelBack();
    if(action==LMD_RESUME){CG_PanelClose();return qtrue;}
    if(Hit(360,72,234,302))inspection.drag=qtrue;
    if(Hit(264,421,112,26)) {
        hub.profileSlot=inspection.slot;
        Q_strncpyz(hub.profileName,inspection.name,sizeof(hub.profileName));
        InspectClose();
        hub.pending=1;
        Request(va("ach player %d",hub.profileSlot));
        return qtrue;
    }
    for(int i=0;i<3;i++)if(Hit(52+i*101,87,98,26)){
        inspection.tab=i;
        if(!i && *inspection.status && !inspection.deadline)InspectPage(0);
    }
    if(!inspection.tab && !*inspection.status) {
        for(int i=0;i<inspection.rows;i++)
            if(Hit(52+(i%3)*101,143+(i/3)*58,98,55))inspection.selected=i;
        if(Hit(52,378,84,26))InspectPage(inspection.page-1);
        if(Hit(267,378,84,26))InspectPage(inspection.page+1);
    }
    return qtrue;
}
