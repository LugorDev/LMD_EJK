// Lugormod dashboard. Only local action definitions can issue commands.
#include "cg_local.h"
#include "ui/keycodes.h"
#include "ui/ui_public.h"

typedef struct { const char *title, *cmd; int permission; } action_t;
static const action_t actions[]={
    {"Characters","",0},{"Achievements","ach",0},{"Statistics","",0},{"Profiles","",0},
    {"Login","!login",0},{"Messages","!mail",0},{"Trading","!trade",0},{"Journal","!journal",0},
    {"Skills","skills",0},{"Special skills","sskills",0},{"Inventory","inventory list General",0},{"Quest items","inventory list Quest",0},
    {"Bounties","bounty list",0},{"Stash","stash",0},{"Friends","friends list",0},
    {"Factions","factions",0},{"Manage faction","!faction",0},{"Editor","!editor",32},{"Favorites","!favorites",0},{"HiRuns","hiruns list",0},{"AP leaderboard","ach top",0},
    {"Brush browser","funcs",0},{"Models","@md3",0},{"Shaders","@shader",0},{"Inspect entity","spawnstring view",32},
    {"Map entities","mapents count",1},{"Players","playerlist",4},{"Admins","listadmins",8},
    {"My permissions","myauths",0},{"Builder mode","!builder",32},{"Settings","",0}
};
#define ROWS 15
#define NAV 13
// Leave room for OpenJK's default one-second command flood window.
#define PANEL_COMMAND_GAP 1250
#define ACTIONS ((int)ARRAY_LEN(actions))
static const char *settings[]={"cg_achievementTracker","cg_achievementNotifications","cg_achievementSound","cg_lmdTimer","cg_shaderTrace","cg_lmdAlerts","cg_lmdGoalPosition","cg_lmdClockPosition","cg_lmdQuestHud","cg_lmdForceEffects"};
static const char *labels[]={"Pinned goals","Unlock notices","Unlock sounds","Race timer","Shader trace","Level, score and duel alerts","Pinned goal position","Race timer position","Tracked quest HUD","Force power effects"};
static struct {
    qboolean open, capturing, waiting, running;
    qboolean fromEscape, suspended, runDetail, fromFavorite;
    int section;
    int returnX, returnY, achDeadline, pageReady, lastRequest;
    qboolean requestOpen, retried;
    int replyDeadline, requestAt;
    int mask, count, selected, top, lines, pending, timeout;
    int start, best, finish, until;
    int level, notify, desired, score, stats[9];
    int duelStart, duelEnd, duration, health, lost;
    qboolean inDuel, supported, gizmoRequested, walking, builderAssets;
    char change[80],query[MAX_QPATH];
    int brushNumber;
    char output[160][128], skill[160][48], path[256];
    qboolean adjustable;
    enum { SKILL_IDLE, SKILL_READ_PENDING, SKILL_UP_PENDING, SKILL_DOWN_PENDING,
           SKILL_CHANGE, SKILL_DELAY, SKILL_REFRESH } skillState;
    char skillResult[128];
    struct {int level,limit,branches,locked;} branch[160];
    char readLater[384];
    qboolean noReply;
    qboolean skillText;
    struct { char name[64],prof[48],path[256],pin[24]; int first,filter,top; } resume[4];
    int character;
    char profileName[64];
    int points,nextCost,refund,skillLevel,skillLimit,profileSlot,inspectTarget;
    struct { char name[64], prof[48]; int active,level,credits; } chars[3];
} hub;
static vec4_t bg={.02f,.04f,.16f,.86f},card={.02f,.04f,.32f,.55f};
static vec4_t focus={.23f,.32f,.76f,.72f},muted={.74f,.74f,1,1};
static vec4_t gold={1,.682f,0,1},mint={.549f,.854f,1,1};

static void Paint(int x,int y,float scale,vec4_t color,const char *s) {
    CG_Text_Paint(x,y,scale,color,s,0,0,0,FONT_MEDIUM);
}
#include "cg_rescue.inc"
static qboolean Hit(int x,int y,int w,int h) {
    return cgs.cursorX>=x && cgs.cursorX<x+w && cgs.cursorY>=y && cgs.cursorY<y+h;
}
static void BuilderStart(qboolean fresh);
static void BuilderExit(void);
static void BuilderReset(void);
static qboolean BuilderPending(void);
static void SelectAction(int index);
static qboolean CatalogBack(void);
#include "cg_dashboard.inc"
static qboolean StudioBack(void);
static void Request(const char *cmd);
static qboolean InspectBack(void);
#include "cg_lmd_menu.inc"
#include "cg_inspect.inc"
static qboolean InspectBack(void) {
    if(!inspection.open)return qfalse;
    InspectClose();
    SelectAction(3);
    return qtrue;
}
#include "cg_lmd_inventory.inc"
#include "cg_lmd_special.inc"
#include "cg_builder.inc"
void CG_PanelSaveBrush(const char *map,int id) {
    if (BuilderPath(map) && id>0 && id<MAX_BSP_INLINE_MODELS) FavoriteSave(va("brush|%s|%d",map,id));
}
// Keep navigation only. Never restore an item ID, pending action, or input.
static void RememberPlayerPage(void) {
    int c=hub.character;
    if(!hub.open || !c) return;
    if(Page("skills")) Q_strncpyz(hub.resume[c].path,hub.path,sizeof(hub.path));
    if(InventoryPage() && !page.itemPick) hub.resume[c].first=bag.first;
    hub.resume[c].filter=page.questFilter;
    hub.resume[c].top=page.questTop;
    Q_strncpyz(hub.resume[c].pin,page.trackedId,sizeof(page.trackedId));
}
static void PlayerChanged(void) {
    RememberPlayerPage();
    hub.character=0;
    page.trackedId[0]=page.questTarget[0]=0;
    page.questCount=page.tracked=page.questIndex=0;
    memset(page.quests,0,sizeof(page.quests));
    if(hub.open && (InventoryPage() || Page("skills") || Page("!journal") || Page("!trade"))) CG_PanelClose();
}
void CG_PanelClose(void) {
    InspectClose();
    hub.inspectTarget=0;
    RememberPlayerPage();
    if (cgs.builderInputAPI) trap->SetBuilderInput(qfalse);
    if (hub.open && Page("funcs")) CG_BrushBrowserClose();
    ClearInputs();
    memset(&marks,0,sizeof(marks));marks.mode=2;
    memset(&studio,0,sizeof(studio));
    memset(&flow,0,sizeof(flow));
    memset(&build,0,sizeof(build));
    GuideClear();
    actors.open=qfalse;
    memset(&palette,0,sizeof(palette));
    hub.walking=hub.builderAssets=hub.gizmoRequested=qfalse;
    if (hub.open) trap->Key_SetCatcher(trap->Key_GetCatcher()&~KEYCATCH_CGAME);
    hub.skillState=SKILL_IDLE;
    hub.readLater[0]=0;
    hub.open=hub.capturing=hub.waiting=qfalse;
    hub.suspended=hub.requestOpen=hub.fromEscape=qfalse;
    hub.achDeadline=hub.pageReady=0;
}
void CG_PanelReset(void) {
    memset(&rescue,0,sizeof(rescue));
    CG_PanelClose();
    memset(&flowHistory,0,sizeof(flowHistory));
    memset(&page,0,sizeof(page));
    memset(&hub,0,sizeof(hub));
}
static int Available(int *ids) {
    int n=0;
    for (int i=0;i<ACTIONS;i++)
        if (!actions[i].permission || (actions[i].permission&hub.mask)) ids[n++]=i;
    return n;
}
static void SelectAction(int index);
void CG_Panel_f(void) {
    qboolean builder=!Q_stricmp(CG_Argv(0),"builder");
    qboolean funcs=!Q_stricmp(CG_Argv(0),"funcs");
    if (builder && InBuilder()) {
        const char *id=CG_Argv(1);
        if (!hub.walking && *id && Decimal(id) && strlen(id)<=5) {
            if (!BuilderPending() && !BuilderBusy()) BuilderSelect(atoi(id));
            else BuilderMessage("Finish the current operation before selecting another entity.");
        } else if (!hub.walking) BuilderWalk();
        else {
            hub.walking=qfalse;
            trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
        }
        return;
    }
    if (hub.open) {
        CG_AchClose();
        CG_BrushBrowserClose();
        CG_PanelClose();
        return;
    }
    if (!cg.snap || cg.demoPlayback || strcmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO),"lmdAch"),"1")) {
        trap->Print("This server does not advertise Lugormod achievements.\n");
        return;
    }
    if (hub.requestOpen) return;
    hub.desired=-1;
    char page[40];
    Q_strncpyz(page,funcs?"Brush browser":CG_Argv(1),sizeof(page));
    qboolean inspect=!Q_stricmp(CG_Argv(0),"inspect");
    int inspectSlot=-1;
    if(inspect) {
        if(*page && (!Decimal(page) || strlen(page)>3)) {trap->Print("Usage: /inspect [player number]\n");return;}
        inspectSlot=*page?atoi(page):CG_CrosshairPlayer();
        if(inspectSlot<0 || inspectSlot>=MAX_CLIENTS || !cgs.clientinfo[inspectSlot].infoValid) {
            trap->Print("Aim at a player or use /inspect <player number>.\n");return;
        }
        Q_strncpyz(page,"Profiles",sizeof(page));
    }
    if (!Q_stricmp(page,"sskills")) Q_strncpyz(page,"Special skills",sizeof(page));
    if (!Q_stricmp(page,"funcs")) Q_strncpyz(page,"Brush browser",sizeof(page));
    hub.fromEscape=!Q_stricmp(page,"__escape");
    hub.gizmoRequested=!Q_stricmp(page,"Gizmo");
    if (builder || hub.gizmoRequested || !Q_stricmp(page,"Builder")) Q_strncpyz(page,"Builder mode",sizeof(page));
    if (!Q_stricmp(page,"Faction")) Q_strncpyz(page,"Manage faction",sizeof(page));
    Q_strncpyz(hub.query,CG_Argv(builder || funcs?1:2),sizeof(hub.query));
    hub.brushNumber=atoi(CG_Argv(funcs?2:3));
    hub.inspectTarget=inspectSlot+1;
    if(inspect)Q_strncpyz(hub.profileName,cgs.clientinfo[inspectSlot].name,sizeof(hub.profileName));
    for (int i=0;i<ACTIONS;i++)
        if (!Q_stricmp(page,actions[i].title)) hub.desired=i;
    hub.requestOpen=qtrue;
    hub.retried=qfalse;
    hub.replyDeadline=0;
    hub.requestAt=cg.time;
    // The automatic hello can be dropped alongside connection traffic.
    // Reannounce only on demand so we don't block team selection at join.
    if (!hub.supported) {
        trap->SendClientCommand("ach hello 1 panel1 dlg1 res1 res2 res3 res4");
        hub.requestAt=cg.time+PANEL_COMMAND_GAP;
    }
}
void CG_PanelCommand(void) {
    char op[20];
    Q_strncpyz(op,CG_Argv(1),sizeof(op));
    if (cg.demoPlayback || strcmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO),"lmdAch"),"1")) return;
    hub.supported=qtrue;
    if(!strcmp(op,"inspect") || !strcmp(op,"medals")){InspectReceive(op);return;}
    if(!strcmp(op,"rescue")){RescueReceive();return;}
    if(!strcmp(op,"markers")){MarkerReceive();return;}
    PageCommand(op);
    if (hub.capturing && InventoryPage() && !strcmp(op,"slots")) InventorySlots();
    FlowEvents(op,trap->Cmd_Argc());
    StudioReceive(op);
    if (!strcmp(op,"show")) {
        int n=atoi(CG_Argv(3));
        if (n<0 || n>3) return;
        int offset=4+n*5;
        if (trap->Cmd_Argc()!=offset && trap->Cmd_Argc()!=offset+9) return;
        hub.requestOpen=qfalse;
        hub.replyDeadline=0;
        for (int i=0;i<9;i++) hub.stats[i]=atoi(CG_Argv(offset+i));
        if (hub.open) { CG_PanelClose(); return; }
        CG_AchClose();
        CG_BrushBrowserClose();
        if (trap->Key_GetCatcher()&(KEYCATCH_CGAME|KEYCATCH_UI)) return;
        hub.mask=atoi(CG_Argv(2));
        hub.count=n;
        for (int i=0;i<n;i++) {
            int k=4+i*5;
            hub.chars[i].active=atoi(CG_Argv(k));
            hub.chars[i].level=atoi(CG_Argv(k+1));
            hub.chars[i].credits=atoi(CG_Argv(k+2));
            Q_strncpyz(hub.chars[i].name,CG_Argv(k+3),sizeof(hub.chars[i].name));
            Q_strncpyz(hub.chars[i].prof,CG_Argv(k+4),sizeof(hub.chars[i].prof));
        }
        int c=0;
        for(int i=0;i<n;i++) if(hub.chars[i].active) c=i+1;
        if(!c) memset(hub.resume,0,sizeof(hub.resume));
        if(c && (strcmp(hub.chars[c-1].name,hub.resume[c].name) || strcmp(hub.chars[c-1].prof,hub.resume[c].prof))) {
            memset(&hub.resume[c],0,sizeof(hub.resume[c]));
            Q_strncpyz(hub.resume[c].name,hub.chars[c-1].name,sizeof(hub.resume[c].name));
            Q_strncpyz(hub.resume[c].prof,hub.chars[c-1].prof,sizeof(hub.resume[c].prof));
        }
        if(hub.character!=c){
            page.questFilter=hub.resume[c].filter;
            page.questTop=hub.resume[c].top;
            Q_strncpyz(page.trackedId,hub.resume[c].pin,sizeof(page.trackedId));
        }
        hub.character=c;
        hub.open=qtrue;
        hub.suspended=qfalse;
        hub.achDeadline=hub.pageReady=0;
        hub.selected=hub.lines=hub.top=hub.pending=0;
        cgs.cursorX=320;
        cgs.cursorY=240;
        trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
        // Characters is the initial sidebar page and the return point for overlays.
        SelectAction(0);
        if (hub.desired>0) {
            int required=actions[hub.desired].permission;
            if (!required || (required&hub.mask)) SelectAction(hub.desired);
            else if (required==32) trap->Print("Builder mode requires SpawnString permission.\n");
        }
        if(hub.desired==3 && hub.inspectTarget>0 && hub.inspectTarget<=MAX_CLIENTS &&
           !strcmp(hub.profileName,cgs.clientinfo[hub.inspectTarget-1].name))InspectOpen(hub.inspectTarget-1);
        hub.inspectTarget=0;
        hub.desired=0;
        hub.query[0]=0;
    } else if (!strcmp(op,"hud") && trap->Cmd_Argc()==7) {
        int credits=atoi(CG_Argv(3)),level=atoi(CG_Argv(4));
        // Argument 5 is reserved for the server stash status.
        int score=atoi(CG_Argv(6));
        if (atoi(CG_Argv(2))) {hub.notify=0;PlayerChanged();}
        else if (level>hub.level || score>hub.score) {
            if (level>hub.level) Com_sprintf(hub.change,sizeof(hub.change),"Level %d",level);
            else Com_sprintf(hub.change,sizeof(hub.change),"+%.0f score",(double)score-hub.score);
            hub.notify=cg.time+3000;
        }
        hub.level=level;
        hub.score=score;
        for (int i=0;i<hub.count;i++) if (hub.chars[i].active) {
            hub.chars[i].credits=credits;
            hub.chars[i].level=level;
        }
    } else if (!strcmp(op,"begin") && hub.open && hub.waiting) {
        char cmd[32];
        Q_strncpyz(cmd,actions[hub.selected].cmd,sizeof(cmd));
        if (hub.selected==3) Q_strncpyz(cmd,"ach",sizeof(cmd));
        if (Page("!faction")) Q_strncpyz(cmd,"factions",sizeof(cmd));
        if (Page("!editor")) Q_strncpyz(cmd,"spawnstring",sizeof(cmd));
        if (Page("!trade")) Q_strncpyz(cmd,page.itemPick?"inventory":"trade",sizeof(cmd));
        if (Page("!journal")) Q_strncpyz(cmd,"journal",sizeof(cmd));
        char *space=strchr(cmd,' ');
        if (space) *space=0;
        hub.capturing=!Q_stricmp(cmd,CG_Argv(2));
        if (hub.capturing && hub.skillState==SKILL_REFRESH) {
            // Keep the previous detail visible until its replacement arrives.
            hub.lines=0;
            memset(hub.branch,0,sizeof(hub.branch));
    hub.skillLimit=0;
    memset(hub.skill,0,sizeof(hub.skill));
        }
    } else if (hub.capturing && !strcmp(actions[hub.selected].cmd,"skills") && !strcmp(op,"skill")) {
        const char *name=CG_Argv(2);
        if (hub.lines>=160 || !*name || strlen(name)>=48 || !Q_stricmp(name,"up") || !Q_stricmp(name,"down")) return;
        for (const char *c=name;*c;c++)
            if (!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')||strchr(" -_",*c))) return;
        Q_strncpyz(hub.skill[hub.lines],name,48);
        if(trap->Cmd_Argc()==7) {
            hub.branch[hub.lines].level=atoi(CG_Argv(3));
            hub.branch[hub.lines].limit=atoi(CG_Argv(4));
            hub.branch[hub.lines].branches=atoi(CG_Argv(5));
            hub.branch[hub.lines].locked=atoi(CG_Argv(6));
        }
    } else if (hub.capturing && !strcmp(op,"adjustable") && !strcmp(actions[hub.selected].cmd,"skills")) {
        hub.adjustable=qtrue;
        if(trap->Cmd_Argc()==7){
            hub.skillLevel=atoi(CG_Argv(2));
            hub.skillLimit=atoi(CG_Argv(3));
            hub.points=atoi(CG_Argv(4));
            hub.nextCost=atoi(CG_Argv(5));
            hub.refund=atoi(CG_Argv(6));
        }
    } else if (!strcmp(op,"end") && hub.capturing) {
        if (hub.skillState==SKILL_CHANGE) hub.skillState=SKILL_DELAY;
        else if (hub.skillState==SKILL_REFRESH) {
            hub.skillState=SKILL_IDLE;
            hub.top=Q_min(hub.top,Q_max(0,hub.lines-ROWS));
        }
        if (InventoryPage()) InventoryEnd();
        if (Page("!editor")) BuilderEnd();
        hub.capturing=hub.waiting=qfalse;
    } else if (!strcmp(op,"start")) {
        hub.start=atoi(CG_Argv(2));
        hub.best=atoi(CG_Argv(3));
        hub.running=qtrue;
        hub.until=0;
    } else if (!strcmp(op,"finish") && hub.running) {
        hub.running=qfalse;
        hub.finish=atoi(CG_Argv(2));
        hub.until=cg.time+6500;
    } else if (!strcmp(op,"cancel")) hub.running=qfalse;
}
void CG_PanelPrint(const char *s) {
    CatalogReply(s);
    BuilderPlaceReply(s);
    if (!hub.open || !hub.capturing) return;
    if (hub.skillState==SKILL_CHANGE) {
        // Up/down returns feedback, not a new list of skill links.
        if (!hub.skillResult[0] && !strstr(s,"====")) {
            Q_strncpyz(hub.skillResult,s,sizeof(hub.skillResult));
            hub.skillResult[strcspn(hub.skillResult,"\r\n")]=0;
        }
        return;
    }
    if (Page("!faction")) { FactionMembership(s); FactionRoster(s); }
    if (Page("sskills")) SpecialPrint(s);
    if (Page("!trade") && !page.itemPick && Q_stristr(s,"Item changed.")) {
        page.itemLabel[0]=page.input[2][0]=page.itemSerial=0;
        page.confirm=0;
        Feedback("Inventory changed. Choose the item again.");
    }
    if (InventoryPage() && !bag.usingItem) { InventoryPrint(s); return; }
    while (*s && hub.lines<(int)ARRAY_LEN(hub.output)) {
        char *line=hub.output[hub.lines++];
        int len=0;
        while (*s && *s!='\n' && len<126) {
            line[len++]=*s++;
            line[len]=0;
            if (len>40 && CG_Text_Width(line,.52f,FONT_MEDIUM)>354) {
                char *space=strrchr(line,' ');
                if (space && space-line>20) {
                    s-=len-(space-line)-1;
                    len=(int)(space-line);
                }
                break;
            }
        }
        line[len]=0;
        if (*s=='\n') s++;
    }
}
static void SendPanelRequest(const char *cmd) {
    hub.noReply=qfalse;
    hub.lastRequest=cg.time;
    hub.waiting=qtrue;
    hub.capturing=qfalse;
    hub.timeout=cg.time+3000;
    trap->SendClientCommand(cmd);
}
static void Request(const char *cmd) {
    hub.readLater[0]=0;
    hub.noReply=qfalse;
    hub.skillState=SKILL_IDLE;
    hub.skillResult[0]=0;
    hub.skillText=qfalse;
    hub.top=hub.lines=0;
    memset(hub.branch,0,sizeof(hub.branch));
    hub.skillLimit=0;
    memset(hub.skill,0,sizeof(hub.skill));
    hub.adjustable=qfalse;
    if (Page("skills") && cg.time<hub.lastRequest+PANEL_COMMAND_GAP) {
        hub.skillState=SKILL_READ_PENDING;
        hub.waiting=hub.capturing=qfalse;
    } else if (((*actions[hub.selected].cmd && !strcmp(cmd,actions[hub.selected].cmd)) ||
                !strcmp(cmd,"factions") || !strcmp(cmd,"journal") || !strcmp(cmd,"trade") || !strncmp(cmd,"ach player ",11)) &&
               cg.time<hub.lastRequest+PANEL_COMMAND_GAP) {
        // Only defer reads. Switching pages cancels the unsent request.
        hub.waiting=hub.capturing=qfalse;
        Q_strncpyz(hub.readLater,cmd,sizeof(hub.readLater));
    } else SendPanelRequest(cmd);
}
qboolean CG_PanelMouse(int x,int y) {
    if(inspection.open && inspection.drag){InspectRotate(x);return qtrue;}
    if (!hub.open || hub.suspended || hub.walking) return qfalse;
    cgs.cursorX=Com_Clamp(0,639,cgs.cursorX+x);
    cgs.cursorY=Com_Clamp(0,479,cgs.cursorY+y);
    return qtrue;
}
static int ProfileAt(int row) {
    for (int i=0;i<cgs.maxclients && i<MAX_CLIENTS;i++)
        if (cgs.clientinfo[i].infoValid && row--==0) return i;
    return -1;
}
// File indices stay stable while folders open and close. A visible row
// holds a match index or -(folder index + 1) for a folder heading.
#define ASSET_LIMIT 16384
#define ASSET_ROWS 13
typedef struct {
    int first,count;
    qboolean open;
} assetFolder_t;
static struct {
    char files[ASSET_LIMIT][MAX_QPATH],source[MAX_QPATH],query[40];
    int matches[ASSET_LIMIT],total;
    assetFolder_t folders[ASSET_LIMIT];
    int rows[ASSET_LIMIT*2],folderCount,visible,cursor;
    int count,top,current;
    qhandle_t handle;
    qboolean limited;
    qboolean models,expanded,grid,recent,tried[ASSET_LIMIT];
    int start;
    qhandle_t thumb[ASSET_LIMIT];
} assets;

static int CompareFolders(const char *a,const char *b) {
    int na=(int)(strrchr(a,'/')-a),nb=(int)(strrchr(b,'/')-b);
    int order=Q_stricmpn(a,b,Q_min(na,nb));
    return order?order:na-nb;
}
static int ComparePaths(const void *a,const void *b) {
    const char *x=(const char *)a,*y=(const char *)b;
    int order=CompareFolders(x,y);
    return order?order:Q_stricmp(x,y);
}
// Index declared texture shaders as well as loose images. Avoid registering
// anything with the renderer until the user actually previews it.
static void AssetShaders(char *list,int size) {
    static char data[524288];
    int files=trap->FS_GetFileList("shaders",".shader",list,size);
    int budget=32*1024*1024;
    for (int i=0;i<files;i++,list+=strlen(list)+1) {
        if (!BuilderPath(list)) continue;
        fileHandle_t file=0;
        int n=trap->FS_Open(va("shaders/%s",list),&file,FS_READ);
        if (!file) continue;
        if (n<=0 || n>=sizeof(data) || n>budget) {
            trap->FS_Close(file);
            assets.limited=qtrue;
            continue;
        }
        budget-=n;
        trap->FS_Read(data,n,file);
        trap->FS_Close(file);
        data[n]=0;
        const char *p=data;
        while (p) {
            const char *token=COM_ParseExt(&p,qtrue);
            if (!*token) break;
            char name[MAX_QPATH]={0};
            if (!Q_stricmpn(token,"textures/",9) && token[9] && BuilderPath(token))
                Q_strncpyz(name,token,sizeof(name));
            if (strcmp(COM_ParseExt(&p,qtrue),"{") || !SkipBracedSection(&p,1)) { assets.limited=qtrue; break; }
            if (!*name) continue;
            if (assets.count>=ASSET_LIMIT) { assets.limited=qtrue;return; }
            Q_strncpyz(assets.files[assets.count++],name,MAX_QPATH);
        }
    }
}
static void AssetList(qboolean models) {
    static char list[262144];
    const char *extensions[]={".jpg",".tga",".png"};
    const char *root=models?"models/map_objects":"textures";
    memset(&assets,0,sizeof(assets));
    assets.models=models;
    for (int j=0;j<(models?1:3);j++) {
        int n=trap->FS_GetFileList(root,models?".md3":extensions[j],list,sizeof(list));
        if (n>=4095 || n>=ASSET_LIMIT-assets.count) assets.limited=qtrue;
        char *name=list;
        for (int i=0;i<n && assets.count<ASSET_LIMIT;i++,name+=strlen(name)+1) {
            int length=(int)strlen(name);
            if (length<5 || length+strlen(root)+2>MAX_QPATH || strstr(name,"..")) continue;
            if (strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-/." )!=length) continue;
            Com_sprintf(assets.files[assets.count++],MAX_QPATH,"%s/%.*s",root,length-4,name);
        }
    }
    if (!models) AssetShaders(list,sizeof(list));
    qsort(assets.files,assets.count,MAX_QPATH,ComparePaths);
    int unique=0;
    for (int i=0;i<assets.count;i++) {
        if (unique && !Q_stricmp(assets.files[i],assets.files[unique-1])) continue;
        if (i!=unique) Q_strncpyz(assets.files[unique],assets.files[i],MAX_QPATH);
        unique++;
    }
    assets.total=unique;
    assets.current=-1;
}
static const char *AssetPath(int index) { return assets.files[assets.matches[index]]; }
static void AssetRows(int focus) {
    assets.visible=assets.cursor=0;
    assets.expanded=assets.folderCount>0;
    for (int i=0;i<assets.folderCount;i++) {
        const assetFolder_t *f=&assets.folders[i];
        if (focus==-1-i) assets.cursor=assets.visible;
        assets.rows[assets.visible++]=-1-i;
        if (!f->open) { assets.expanded=qfalse; continue; }
        for (int j=f->first;j<f->first+f->count;j++) {
            if (focus==j) assets.cursor=assets.visible;
            assets.rows[assets.visible++]=j;
        }
    }
    assets.top=Q_min(assets.top,Q_max(0,assets.visible-ASSET_ROWS));
}

static void FilterAssets(void) {
    memset(assets.tried,0,sizeof(assets.tried));
    assets.start=0;
    assets.count=assets.folderCount=assets.top=hub.pending=0;
    assets.current=-1;
    assets.handle=0;
    page.status[0]=0;
    // Ignore the shared prefix for short searches ("c" is in map_objects).
    // Queries containing a slash may also be full paths copied from the HUD.
    int prefix=assets.models?19:9;
    qboolean pathQuery=strchr(assets.query,'/')!=NULL;
    for (int i=0;i<assets.total;i++) {
        if (*assets.query && !Q_stristr(assets.files[i]+prefix,assets.query) &&
            !(pathQuery && Q_stristr(assets.files[i],assets.query))) continue;
        if (!assets.count || CompareFolders(AssetPath(assets.count-1),assets.files[i])) {
            assetFolder_t *f=&assets.folders[assets.folderCount++];
            f->first=assets.count;
            f->count=0;
            f->open=assets.query[0]!=0;
        }
        assets.folders[assets.folderCount-1].count++;
        assets.matches[assets.count++]=i;
    }
    AssetRows(assets.query[0]?0:-1);
}

static void AssetScrollTo(int row) {
    if (!assets.visible) return;
    assets.cursor=Com_Clamp(0,assets.visible-1,row);
    if (assets.cursor<assets.top) assets.top=assets.cursor;
    if (assets.cursor>=assets.top+ASSET_ROWS) assets.top=assets.cursor-ASSET_ROWS+1;
}

static void RememberAsset(const char *name);
static void PickAsset(int index) {
    if (index<0 || index>=assets.count) return;
    hub.pending=0;
    page.status[0]=0;
    assets.current=index;
    assets.grid=assets.recent=qfalse;
    RememberAsset(AssetPath(index));
    const char *name=AssetPath(index);
    assets.handle=assets.models?trap->R_RegisterModel(va("%s.md3",name)):trap->R_RegisterShaderNoMip(name);
}
// Jumping to a favorite or cycling the preview reveals its parent folder.
static void RevealAsset(int index) {
    if (index<0 || index>=assets.count) return;
    for (int i=0;i<assets.folderCount;i++) {
        assetFolder_t *f=&assets.folders[i];
        if (index<f->first || index>=f->first+f->count) continue;
        f->open=qtrue;
        AssetRows(index);
        assets.top=Com_Clamp(0,Q_max(0,assets.visible-ASSET_ROWS),assets.cursor-6);
        PickAsset(index);
        break;
    }
}

static void ActivateAssetRow(int row) {
    if (row<0 || row>=assets.visible) return;
    int id=assets.rows[row];
    assets.cursor=row;
    if (id>=0) { PickAsset(id); return; }
    assetFolder_t *f=&assets.folders[-1-id];
    int offset=row-assets.top;
    f->open=!f->open;
    if(f->open && assets.grid) assets.start=f->first;
    AssetRows(id);
    assets.top=Com_Clamp(0,Q_max(0,assets.visible-ASSET_ROWS),assets.cursor-offset);
    if (f->open) AssetScrollTo(assets.cursor+1);
    hub.pending=0;
}

static void ToggleAssetFolders(void) {
    for (int i=0;i<assets.folderCount;i++) assets.folders[i].open=!assets.expanded;
    assets.top=hub.pending=0;
    AssetRows(-1);
}

static void BuilderUseAsset(void) {
    if (!hub.builderAssets || !(hub.mask&64) || !assets.models || !assets.handle || assets.current<0) return;
    hub.builderAssets=qfalse;
    hub.selected=17;
    RevealAction(hub.selected);
    page.fields=3;
    page.mode=1;
    if (!CatalogUseModel(AssetPath(assets.current)+7)) BuilderNewModel(assets.handle,AssetPath(assets.current)+7);
}
#include "cg_gallery.inc"
static void AssetClick(void) {
    if (Hit(491,87,95,26)) { ToggleAssetFolders(); return; }
    if (Hit(215,122,185,260)) {
        ActivateAssetRow(assets.top+((int)cgs.cursorY-122)/20);
        return;
    }
    if (!assets.handle || !Hit(411,350,175,40)) return;
    const char *name=AssetPath(assets.current);
    if (assets.models && (hub.mask&64)) {
        if (hub.builderAssets) { BuilderUseAsset(); return; }
        if (!hub.pending) { hub.pending=1; return; }
        trap->SendClientCommand(va("place misc_model_breakable 0 model,%s,spawnflags,1",name+7));
        CG_PanelClose();
    } else if (!assets.models && (hub.mask&128)) {
        if (!assets.source[0]) { Q_strncpyz(assets.source,name,sizeof(assets.source)); return; }
        if (!Q_stricmp(assets.source,name)) return;
        if (!hub.pending) { hub.pending=1; return; }
        trap->SendClientCommand(va("remap replace %s %s",assets.source,name));
        CG_PanelClose();
    }
}
static void DrawAssets(void) {
    CG_FillRect(215,122,185,260,card);
    for (int i=0;i<ASSET_ROWS && assets.top+i<assets.visible;i++) {
        int row=assets.top+i,k=assets.rows[row],y=122+i*20;
        qboolean hover=Hit(215,y,185,20);
        if (hover || (k>=0 && k==assets.current)) CG_FillRect(215,y,185,20,focus);
        if (row==assets.cursor) CG_FillRect(215,y,2,19,gold);
        if (k<0) {
            const assetFolder_t *f=&assets.folders[-1-k];
            const char *path=AssetPath(f->first)+(assets.models?19:9);
            const char *slash=strrchr(path,'/');
            const char *folder=slash?va("%.*s",(int)(slash-path),path):"Root";
            CG_FillRect(221,y+10,9,1,gold);
            if (!f->open) CG_FillRect(225,y+6,1,9,gold);
            CG_LmdLabel(235,y,126,folder,hover?colorWhite:gold);
            CG_LmdLabel(365,y,31,va("%d",f->count),muted);
        } else {
            CG_LmdLabel(240,y,155,strrchr(AssetPath(k),'/')+1,k==assets.current?gold:hover?colorWhite:muted);
        }
    }
    if (!assets.visible) CG_LmdLabel(223,131,166,"No matching files",muted);
    if (assets.visible>ASSET_ROWS)
        CG_FillRect(399,122+260*assets.top/assets.visible,2,Q_max(2,260*ASSET_ROWS/assets.visible),mint);
    CG_FillRect(321,87,165,25,card);
    const char *q=assets.query;
    while (*q && trap->R_Font_StrLenPixels(q,lmdStyle.body,1)>151) q++;
    CG_LmdLabel(327,90,151,*q?q:"Type to search...",*q?mint:muted);
    CG_LmdButton(491,87,95,assets.expanded?"Collapse all":"Expand all");
    if (Gallery(qtrue)) return;
    if (assets.source[0]) CG_LmdLabel(374,426,102,"Source set",gold);
    if (assets.current<0) {
        CG_LmdLabel(413,126,172,va("%d folders   /   %d files%s",assets.folderCount,assets.count,assets.limited?" (partial)":""),mint);
        CG_LmdLabel(413,160,171,"Click a folder to open it.",muted);
        CG_LmdLabel(413,182,171,"Select a file to preview.",muted);
        CG_LmdLabel(215,395,371,assets.limited?"Partial file list. Some assets may be missing.":assets.models?"Type to search all model folders.":"Search texture paths and shaders declared under textures/.",muted);
        return;
    }
    CG_FillRect(411,122,175,175,card);
    CG_LmdLabel(215,395,371,AssetPath(assets.current),muted);
    if (!assets.handle) { Paint(416,147,.50f,muted,"Preview unavailable"); return; }
    if (assets.models) {
        vec3_t mins,maxs,center,extent,rotated,origin,axis[3],angles={10,cg.time*.04f,0};
        trap->R_ModelBounds(assets.handle,mins,maxs);
        VectorAdd(mins,maxs,center);
        VectorScale(center,.5f,center);
        VectorSubtract(maxs,mins,extent);
        AnglesToAxis(angles,axis);
        for (int i=0;i<3;i++) rotated[i]=center[0]*axis[0][i]+center[1]*axis[1][i]+center[2]*axis[2][i];
        VectorNegate(rotated,origin);
        origin[0]+=Q_max(8.f,VectorLength(extent)*2.1f);
        if (cg_drawIcons.integer && cg_draw3DIcons.integer)
            CG_Draw3DModel(411*cgs.screenXScale,122*cgs.screenYScale,175*cgs.screenXScale,175*cgs.screenYScale,
                assets.handle,NULL,0,0,origin,angles);
        else Paint(416,147,.50f,muted,"Enable 3D icons");
    } else {
        trap->R_SetColor(NULL);
        CG_DrawPic(411,122,175,175,assets.handle);
    }
    if (LMD_SHOW_FAVORITES) Button(414,309,172,*page.status?"Saved to Favorites":"Save favorite",qfalse);
    if (hub.mask&(assets.models?64:128)) {
        CG_FillRect(411,350,175,40,Hit(411,350,175,40)?focus:card);
        CG_LmdLabel(421,360,158,assets.models?
            (hub.builderAssets?(palette.mode==CAT_EDIT?"Use model":"Preview in builder"):hub.pending?"Confirm placement":"Place solid model"):
            (!assets.source[0]?"Set as source":hub.pending?"Confirm remap":"Remap to this shader"),hub.pending?gold:mint);
    } else CG_LmdLabel(420,360,158,"Preview only",muted);
}
static void SelectAction(int index) {
    if(index==11)index=10; // Legacy Quest items shortcuts open the combined inventory.
    if (!strcmp(actions[index].cmd,"!builder")) {
        hub.gizmoRequested=qtrue;
        index=17; // The workspace shares the editor's server session and history.
    }
    const char *target=actions[index].cmd;
    if (palette.mode && index!=21 && index!=22 && strcmp(target,"ach")) palette.mode=CAT_OFF;
    if (index!=22 && index!=21 && strcmp(target,"ach")) hub.builderAssets=qfalse;
    if (!strcmp(target,"ach")) {
        if (!hub.count) {
            SelectAction(4);
            Feedback("Log in to view your achievements.");
            return;
        }
        if (!hub.achDeadline) {
            hub.achDeadline=Q_max(cg.time,hub.lastRequest+PANEL_COMMAND_GAP)+3500;
            hub.pageReady=Q_max(cg.time,hub.lastRequest+PANEL_COMMAND_GAP);
        }
        return;
    }
    hub.achDeadline=hub.pageReady=0;
    if (Page("funcs")) CG_BrushBrowserClose();
    RememberPlayerPage();
    hub.readLater[0]=0;
    hub.runDetail=hub.fromFavorite=qfalse;
    ClearInputs();
    hub.selected=index;
    RevealAction(index);
    hub.path[0]=0;
    hub.skillLimit=0;
    hub.adjustable=qfalse;
    memset(hub.skill,0,sizeof(hub.skill));
    memset(hub.branch,0,sizeof(hub.branch));
    hub.skillState=SKILL_IDLE;
    hub.skillResult[0]=0;
    hub.pending=hub.lines=hub.top=0;
    specialCount=0;
    hub.noReply=qfalse;
    hub.waiting=hub.capturing=qfalse;
    const char *cmd=actions[hub.selected].cmd;
    if (Page("funcs")) CG_BrushOpenPage(hub.desired==index?hub.query:"",hub.brushNumber);
    else if (InventoryPage()) InventoryLoad(hub.resume[hub.character].first);
    else if (Page("skills")) {
        Q_strncpyz(hub.path,hub.resume[hub.character].path,sizeof(hub.path));
        Request(va("skills%s",hub.path));
    }
    else if (*cmd=='!') PageInit();
    else if (*cmd=='@') {
        AssetList(!strcmp(cmd,"@md3"));
        if (hub.desired) Q_strncpyz(assets.query,hub.query,sizeof(assets.query));
        FilterAssets();
        if (*assets.query) RevealAsset(0);
    }
    else if (index==3) {
        for (int i=0;i<MAX_CLIENTS;i++) {
            int slot=ProfileAt(i);
            if (slot<0) break;
            Com_sprintf(hub.output[hub.lines++],128,"%2d    %s",slot,cgs.clientinfo[slot].name);
        }
    }
    else if (*cmd) Request(cmd);
}
static int Enabled(const char *name) {
    char value[24];
    trap->Cvar_VariableStringBuffer(name,value,sizeof(value));
    return atoi(value);
}
// Keep the full server output available. Only replace known leaf descriptions.
static qboolean SkillCard(qboolean draw) {
    if(!Page("skills") || !hub.adjustable || hub.skillLimit<=0 || !*hub.path) return qfalse;
    int start=-1,end=hub.lines;
    for(int i=0;i<hub.lines;i++){
        if(*hub.skill[i] || Q_stristr(hub.output[i],"cannot level")) return qfalse;
        if(!strncmp(hub.output[i],"^5",2) && !strstr(hub.output[i],"====") && start<0) start=i;
        if(start>=0 && (!strncmp(hub.output[i],"^3Use ",6) || !strncmp(hub.output[i],"^3You ",6) ||
            !strncmp(hub.output[i],"^3The ",6) || strstr(hub.output[i],"===="))){end=i;break;}
    }
    if(start<0 || end-start>8) return qfalse;
    if(!draw) return qtrue;
    if(hub.skillText) Button(399,86,92,"Summary",qfalse);
    else Button(464,329,113,"Full text",qfalse);
    if(hub.skillText) return qfalse;
    char title[256];
    Q_strncpyz(title,hub.path,sizeof(title));
    for(char *c=title;*c;c++) if(*c=='"') *c=' ';
    CG_LmdLabel(222,133,343,title,gold);
    CG_LmdLabel(228,162,165,va("Level %d of %d",hub.skillLevel,hub.skillLimit),mint);
    CG_LmdLabel(405,162,164,va("%d free points",hub.points),colorWhite);
    for(int i=start;i<end;i++) {
        char line[128];
        Q_strncpyz(line,hub.output[i],sizeof(line));
        Q_CleanStr(line);
        CG_LmdLabel(228,186+(i-start)*17,345,line,Q_stristr(line,"Next level")?gold:colorWhite);
    }
    CG_LmdLabel(228,334,230,hub.skillLevel==hub.skillLimit?"Maximum level reached":
        hub.nextCost>hub.points?"Not enough points":va("Next level costs %d point%s",hub.nextCost,hub.nextCost==1?"":"s"),muted);
    return qtrue;
}
qboolean CG_PanelKey(int key,qboolean down) {
    if (!hub.open || hub.suspended || hub.walking) return qfalse;
    if (down && (key==A_ESCAPE || key==A_MOUSE2)) return CG_PanelBack();
    if(inspection.open)return InspectKey(key,down);
    if (InBuilder()) return BuilderKey(key,down);
    if (Page("funcs") && (CG_BrushFullscreen() || key!=A_MOUSE1 || !down)) {
        if (!CG_BrushFullscreen() && cgs.cursorX<206 && (key==A_MWHEELUP || key==A_MWHEELDOWN)) return qtrue;
        return CG_BrushBrowserKey(key,down);
    }
    if (down && key==A_MOUSE1) {
        lmdFooterAction_t action=CG_LmdFooter(LMD_PAGE,qfalse);
        if (action==LMD_BACK) return CG_PanelBack();
        if (action==LMD_RESUME) { CG_PanelClose(); return qtrue; }
    }
    if (!down) return qtrue;
    if (actions[hub.selected].cmd[0]=='!' && FormKey(key)) return qtrue;
    if (actions[hub.selected].cmd[0]=='@') {
        int len=(int)strlen(assets.query);
        if (key&K_CHAR_FLAG) {
            int c=key&255;
            if (c>=32 && c<127 && c!='^' && len<sizeof(assets.query)-1) {
                assets.query[len]=c;
                assets.query[len+1]=0;
                FilterAssets();
            }
            return qtrue;
        }
        if (key==A_BACKSPACE && len) {
            assets.query[len-1]=0;
            FilterAssets();
            return qtrue;
        }
        if (key==A_CURSOR_DOWN || key==A_CURSOR_UP || key==A_PAGE_DOWN || key==A_PAGE_UP) {
            int d=(key==A_CURSOR_DOWN || key==A_PAGE_DOWN)?1:-1;
            AssetScrollTo(assets.cursor+d*((key==A_PAGE_DOWN || key==A_PAGE_UP)?ASSET_ROWS:1));
            return qtrue;
        }
        if (key==A_ENTER && assets.visible) {
            if (hub.builderAssets && assets.current>=0 && assets.rows[assets.cursor]==assets.current) BuilderUseAsset();
            else ActivateAssetRow(assets.cursor);
            return qtrue;
        }
    }
    if (Page("sskills") && specialCount && (key==A_PAGE_UP || key==A_PAGE_DOWN)) {
        SpecialTurn(key==A_PAGE_DOWN?1:-1);
        return qtrue;
    }
    if (InventoryPage() && (key==A_PAGE_UP || key==A_PAGE_DOWN)) {
        InventoryTurn(key==A_PAGE_DOWN?1:-1);
        return qtrue;
    }
    if (key==A_MWHEELDOWN || key==A_MWHEELUP) {
        int d=key==A_MWHEELDOWN?1:-1;
        if (cgs.cursorX<206) return qtrue;
        else if(page.playerPick) page.playerTop=Q_max(0,page.playerTop+d);
        else if (Page("sskills") && specialCount) SpecialTurn(d);
        else if (InventoryPage()) {if(!hub.pending) InventoryTurn(d);}
        else if (Page("!editor")) page.first=Com_Clamp(0,Q_max(0,page.pairs-6),page.first+d);
        else if (Page("!faction")) page.scroll=Com_Clamp(0,Q_max(0,page.mode==1 && page.rosterCount?page.rosterCount-7:(page.membershipView?page.membershipCount:hub.lines)-8),page.scroll+d);
        else if (Page("!mail")) page.scroll=Com_Clamp(0,Q_max(0,page.messageCount-6),page.scroll-d);
        else if (Page("!journal") && page.questList) page.questTop=Q_max(0,page.questTop+d);
        else if (Page("!journal") && page.questCount) page.questIndex=(page.questIndex+page.questCount+d)%page.questCount;
        else if (actions[hub.selected].cmd[0]=='@') {
            if (cgs.cursorX<406) {
                assets.top=Com_Clamp(0,Q_max(0,assets.visible-ASSET_ROWS),assets.top+d*3);
                assets.cursor=assets.top;
            } else if(assets.grid) assets.start=(int)Com_Clamp(0,Q_max(0,(assets.count-1)/4*4),assets.start+4*d);
            else RevealAsset(assets.current<0?0:assets.current+d);
        }
        else hub.top=Com_Clamp(0,Q_max(0,hub.lines-ROWS),hub.top+d);
    } else if (key==A_MOUSE1) {
        if (Hit(44,76,150,26*NAV)) {
            int ids[ACTIONS+GROUPS],n=Sidebar(ids);
            int k=((int)cgs.cursorY-76)/26;
            if (k>=n) return qtrue;
            if (ids[k]<0) {
                int g=-ids[k]-1;
                hub.section=hub.section==g?-1:g;
            } else SelectAction(ids[k]);
        } else if (Page("funcs")) {
            CG_BrushBrowserKey(key,down);
        } else if (Page("sskills") && specialCount) {
            SpecialClick();
        } else if (InventoryPage()) {
            if(page.itemPick && Hit(453,86,133,26)) return CG_PanelBack();
            InventoryClick();
        } else if (actions[hub.selected].cmd[0]=='@') {
            if (Gallery(qfalse)) return qtrue;
            if (LMD_SHOW_FAVORITES && Hit(414,309,172,26) && assets.current>=0) {
                FavoriteSave(va("%s|%s",assets.models?"model":"shader",AssetPath(assets.current)));
            } else AssetClick();
        } else if (Page("!favorites") && Hit(215,122,371,280)) {
            int k=1+((int)cgs.cursorY-122)/35;
            char saved[256];
            trap->Cvar_VariableStringBuffer(va("cg_lmdFavorite%d",k),saved,sizeof(saved));
            if (cgs.cursorX>=552) { page.confirm=0; trap->Cvar_Set(va("cg_lmdFavorite%d",k),""); }
            else if (*saved) {
                char *value=strchr(saved,'|');
                if (!value) return qtrue;
                *value++=0;
                if (!strcmp(saved,"brush")) {
                    char *num=strchr(value,'|');
                    if (!num) return qtrue;
                    *num++=0;
                    if(!BuilderPath(value) || !Decimal(num) || strlen(num)>5) return qtrue;
                    SelectAction(21);
                    hub.fromFavorite=qtrue;
                    CG_BrushOpenPage(value,atoi(num));
                    return qtrue;
                }
                if (!strcmp(saved,"prop")) {
                    if (!(hub.mask&64)) { Feedback("Placement requires builder permission."); return qtrue; }
                    char *fields=strchr(value,'|');
                    if (!fields || strpbrk(value,";\"\\%\r\n")) return qtrue;
                    *fields++=0;
                    if (Q_stricmp(value,"misc_model_breakable") && Q_stricmp(value,"misc_model") && Q_stricmp(value,"func_static")) return qtrue;
                    if (page.confirm!=k) { page.confirm=k; return qtrue; }
                    trap->SendClientCommand(va("place %s 0 %s",value,fields));
                    CG_PanelClose();
                    return qtrue;
                }
                const char *target=!strcmp(saved,"model")?"@md3":!strcmp(saved,"shader")?"@shader":"!editor";
                int ids[ACTIONS],n=Available(ids);
                for (int j=0;j<n;j++) if (!strcmp(actions[ids[j]].cmd,target)) {
                    SelectAction(ids[j]);
                    hub.fromFavorite=qtrue;
                    if (*target=='@') {
                        for (int i=0;i<assets.count;i++) if (!Q_stricmp(AssetPath(i),value)) {
                            RevealAsset(i); break;
                        }
                    } else {
                        char *sep=strchr(value,'|');
                        if (!sep) break;
                        *sep++=0;
                        Q_strncpyz(page.input[1],value,160);
                        Q_strncpyz(page.input[2],sep,160);
                    }
                    break;
                }
            }
        } else if (actions[hub.selected].cmd[0]=='!') {
            FormClick();
        } else if (!hub.selected && page.tracked>0 && page.tracked<=page.questCount && Hit(444,86,142,26)) {
            int id=page.tracked-1;
            SelectAction(7);
            page.questIndex=id;
            page.questList=qfalse;
        } else if (!hub.selected && (hub.mask&16) && cgs.cursorY<380) {
            for (int i=0;i<hub.count;i++) if (!hub.chars[i].active && Hit(215,130+83*i,371,74)) {
                if (hub.pending==i+1) {
                    CG_PanelClose();
                    trap->SendClientCommand(va("charselect %d",i+1));
                } else hub.pending=i+1;
            }
        } else if(SkillCard(qfalse) && (hub.skillText?Hit(399,86,92,26):Hit(464,329,113,26))){
            hub.skillText=!hub.skillText;
        } else if(Page("skills") && *hub.path && Hit(495,86,91,26)){
            hub.path[0]=0;
            hub.pending=0;
            Request("skills");
        } else if (hub.adjustable && hub.path[0] && Hit(165,420,310,30)) {
            if (hub.waiting || hub.skillState!=SKILL_IDLE) return qtrue;
            int direction=cgs.cursorX<320 ? 1:2;
            if (hub.skillLimit && ((direction==1 && hub.refund<0) || (direction==2 && (hub.nextCost<0 || hub.nextCost>hub.points)))) {
                Q_strncpyz(hub.skillResult,direction==1?"Cannot lower this skill.":hub.nextCost<0?"At maximum level.":"Not enough skill points.",sizeof(hub.skillResult));
                hub.pending=0;return qtrue;
            }
            if (hub.pending==direction) {
                hub.skillState=direction==1?SKILL_DOWN_PENDING:SKILL_UP_PENDING;
                hub.skillResult[0]=0;
                hub.pending=0;
            } else hub.pending=direction;
        } else if (Page("skills")
                   && Hit(215,124,371,ROWS*19)) {
            int row=hub.top+((int)cgs.cursorY-124)/19;
            if (row>=hub.lines) return qtrue;
            if (hub.skill[row][0] && strlen(hub.path)+strlen(hub.skill[row])+4<sizeof(hub.path)) {
                Q_strcat(hub.path,sizeof(hub.path),va(" \"%s\"",hub.skill[row]));
                hub.pending=0;
                Request(va("skills%s",hub.path));
            }
        } else if (hub.selected==3 && hub.pending && Hit(166,423,308,26)) {
            int id=hub.profileSlot;
            if(id<0 || id>=MAX_CLIENTS || !cgs.clientinfo[id].infoValid || strcmp(hub.profileName,cgs.clientinfo[id].name)) {
                SelectAction(3);
                return qtrue;
            }
            if(cgs.cursorX<269) { SelectAction(5); ChoosePlayer(id); }
            else if(cgs.cursorX<372) {SelectAction(6); if(!page.revision) ChoosePlayer(id);}
            else {SelectAction(16); page.mode=3;}
        } else if (hub.selected==3 && !hub.pending && Hit(215,124,371,ROWS*19)) {
            int row=hub.top+((int)cgs.cursorY-124)/19;
            if (row<hub.lines) {
                int slot=atoi(hub.output[row]);
                if (slot<0 || slot>=MAX_CLIENTS || !cgs.clientinfo[slot].infoValid) { SelectAction(3);return qtrue; }
                hub.pending=0;
                InspectOpen(slot);
            }
        } else if (hub.selected==ACTIONS-1) {
            for (int i=0;i<(int)ARRAY_LEN(settings);i++) if (Hit(215,120+i*29,371,27))
                trap->Cvar_Set(settings[i],i==0 ? va("%d",((int)Com_Clamp(0,2,Enabled(settings[i]))+1)%3) :
                    Enabled(settings[i])?"0":"1");
        } else if (!strcmp(actions[hub.selected].cmd,"hiruns list") && Hit(215,124,371,ROWS*19)) {
            int row=hub.top+((int)cgs.cursorY-124)/19;
            if (row<hub.lines) {
                char buf[128]; int index;
                Q_strncpyz(buf,hub.output[row],sizeof(buf));
                Q_CleanStr(buf);
                if (sscanf(buf,"%d:",&index)==1 && index>0 && strchr(buf,':') && !strchr(buf,')')) {
                    hub.runDetail=qtrue;
                    Request(va("hiruns %d",index));
                }
            }
        }
    }
    return qtrue;
}

static const char *ClockText(int ms) {
    ms=Q_max(0,ms);
    return va("%02d:%02d.%03d",ms/60000,ms/1000%60,ms%1000);
}
static void PanelRequestFrame(void) {
    if (!hub.requestOpen || cg.demoPlayback) return;
    if (hub.replyDeadline) {
        if (cg.time<hub.replyDeadline) return;
        // A dropped hello produces the legacy text response. Retry once,
        // only for an explicit /lmdmenu request, never continuously.
        if (hub.retried) {
            hub.requestOpen=qfalse;
            trap->Print("No player menu response. Try /lmdmenu again.\n");
            return;
        }
        hub.retried=qtrue;
        hub.replyDeadline=0;
        trap->SendClientCommand("ach hello 1 panel1 dlg1 res1 res2 res3 res4");
        hub.requestAt=cg.time+PANEL_COMMAND_GAP;
    } else if (cg.time>=hub.requestAt) {
        hub.lastRequest=cg.time;
        trap->SendClientCommand("lugormod");
        hub.replyDeadline=cg.time+2000;
    }
}
void CG_PanelDraw(void) {
    if (cgs.builderInputAPI)
        trap->SetBuilderInput(cg.snap && !flow.open && !studio.searching && palette.mode!=CAT_EDIT && InBuilder() && !hub.walking && !cg.demoPlayback);
    if (!cg.snap) return;
    RescueHandshake();
    PanelRequestFrame();
    if (hub.suspended) {
        if (!(trap->Key_GetCatcher()&KEYCATCH_CGAME)) CG_PanelClose();
        return;
    }
    if (hub.pageReady && cg.time>=hub.pageReady) {
        hub.pageReady=0;
        hub.lastRequest=cg.time;
        trap->SendClientCommand("ach");
    }
    if (hub.achDeadline && cg.time>=hub.achDeadline) {
        hub.achDeadline=0;
        trap->Print("Achievements unavailable. Check your login and try again.\n");
    }
    if (hub.walking && InBuilder()) {
        if (!trap->Key_GetCatcher()) {
            CG_FillRect(156,18,328,25,bg);
            CG_LmdLabel(165,21,312,"Builder paused    /builder to resume editing",gold);
        }
        if (hub.waiting && cg.time>=hub.timeout) hub.waiting=hub.capturing=qfalse;
        return;
    }
    if (hub.open && !(trap->Key_GetCatcher()&KEYCATCH_CGAME)) CG_PanelClose();
    if (hub.supported) {
        playerState_t *ps=&cg.snap->ps;
        if (ps->duelInProgress) {
            if (!hub.inDuel || ps->duelTime>cg.time) {
                hub.duelStart=Q_max(cg.time,ps->duelTime);
                hub.health=ps->stats[STAT_HEALTH]+ps->stats[STAT_ARMOR];
                hub.inDuel=qtrue;
            }
            hub.lost=Q_max(0,hub.health-ps->stats[STAT_HEALTH]-ps->stats[STAT_ARMOR]);
        } else if (hub.inDuel) {
            hub.inDuel=qfalse;
            hub.duration=Q_max(0,cg.time-hub.duelStart);
            hub.duelEnd=cg.time+5000;
        }
    }
    if (!hub.open) {
        if (trap->Key_GetCatcher() & (KEYCATCH_UI|KEYCATCH_CGAME|KEYCATCH_CONSOLE)) return;
        if (cg.snap->ps.pm_type==PM_DEAD) RescueDraw();
        if (trap->Key_GetCatcher() || cg.showScores || cg.scoreBoardShowing) return;
        if (cg.snap->ps.pm_type!=PM_DEAD) RescueDraw();
        if (cg_lmdQuestHud.integer && page.tracked>0 && page.tracked<=page.questCount && cg_draw2D.integer) {
            mission_t *q=&page.quests[page.tracked-1];
            if (q->state==1 && q->stage<q->steps) {
                CG_FillRect(24,245,206,45,bg);
                ClipText(29,250,195,q->name,gold);
                ClipText(29,269,195,va("%d/%d   %s",q->progress,q->goal[q->stage],q->objective[q->stage]),mint);
                ProgressBar(24,286,206,q->progress,q->goal[q->stage]);
            } else if (q->state==2) ClipText(26,270,220,"Quest complete. Claim in Journal.",gold);
        }
        if (page.revision && cg_draw2D.integer) Paint(26,303,.50f,gold,"Trade pending    /lmdmenu Trading");
        if (cg_draw2D.integer && cg_lmdAlerts.integer) {
            if (hub.inDuel && cg.time<hub.duelStart)
                Paint(282,110,.75f,gold,va("Duel in %d",1+(hub.duelStart-cg.time-1)/1000));
            else if (!hub.inDuel && cg.time<hub.duelEnd)
                Paint(210,110,.55f,mint,va("Duel   %.1fs    Health + armor lost   %d",hub.duration*.001f,hub.lost));
            if (hub.notify>cg.time) Paint(26,354,.55f,mint,hub.change);
        }
        if (cg_lmdTimer.integer && cg_draw2D.integer && (hub.running || cg.time<hub.until)) {
            int ms=hub.running?Q_max(0,cg.time-hub.start):hub.finish;
            int dy=cg_lmdClockPosition.integer?323:0;
            CG_FillRect(234,38+dy,172,46,bg);
            Paint(242,42+dy,.49f,hub.running?gold:mint,hub.running?"HIRUNS":"FINISH");
            Paint(302,41+dy,.63f,colorWhite,ClockText(ms));
            if (hub.best>0) {
                if (hub.running) Paint(242,63+dy,.48f,muted,va("Record    %s",ClockText(hub.best)));
                else Paint(242,63+dy,.48f,ms<=hub.best?mint:gold,va("vs record    %+.3f s",(ms-hub.best)*.001f));
            } else Paint(242,63+dy,.48f,muted,"First recorded attempt");
        }
        return;
    }
    if(inspection.open){InspectDraw();return;}
    JournalFrame();
    if (*hub.readLater && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP) {
        SendPanelRequest(hub.readLater);
        hub.readLater[0]=0;
    }
    if (hub.waiting && cg.time>=hub.timeout) {
        hub.noReply=qtrue;
        hub.waiting=hub.capturing=qfalse;
        if (hub.skillState!=SKILL_IDLE) {
            Q_strncpyz(hub.skillResult,"No response. Check the skill level before retrying.",sizeof(hub.skillResult));
            hub.skillState=hub.skillState==SKILL_CHANGE?SKILL_DELAY:SKILL_IDLE;
        }
    }
    // Navigation resets skillState, cancelling any unsent operation.
    // Send a confirmed change once. Only the read can follow a timeout.
    if (Page("skills") && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP) {
        if (hub.skillState==SKILL_DOWN_PENDING || hub.skillState==SKILL_UP_PENDING) {
            const char *direction=hub.skillState==SKILL_DOWN_PENDING?"down":"up";
            hub.skillState=SKILL_CHANGE;
            SendPanelRequest(va("skills%s %s",hub.path,direction));
        } else if (hub.skillState==SKILL_READ_PENDING || hub.skillState==SKILL_DELAY) {
            hub.skillState=hub.skillState==SKILL_DELAY?SKILL_REFRESH:SKILL_IDLE;
            SendPanelRequest(va("skills%s",hub.path));
        }
    }
    if (Page("funcs") && CG_BrushFullscreen()) return;
    if (Page("!editor") && page.mode) {
        DrawBuilder();
        trap->R_SetColor(NULL);
        CG_LmdCursor();
        return;
    }
    CG_LmdPageFrame(hub.achDeadline?"LOADING ACHIEVEMENTS":"LUGORMOD");
    int ids[ACTIONS+GROUPS],n=Sidebar(ids);
    for (int i=0;i<n;i++) {
        int y=76+26*i,k=ids[i];
        if (k<0) {
            GroupTitle(-k-1,44,y,150,26,hub.section==-k-1);
            continue;
        }
        qboolean selected=k==hub.selected,over=Hit(44,y,150,26);
        if (selected || over) CG_FillRect(44,y,150,24,focus);
        if (selected) CG_FillRect(44,y,2,24,gold);
        CG_LmdLabel(k==ACTIONS-1?49:58,y+3,132,actions[k].title,selected?gold:over?colorWhite:muted);
    }
    CG_LmdHeading(215,89,actions[hub.selected].title);
    if (!hub.selected) {
        if(page.tracked>0 && page.tracked<=page.questCount)
            Button(444,86,142,page.quests[page.tracked-1].state==2?"Reward ready":"Tracked quest",qfalse);
        if (!hub.count) Paint(215,134,.52f,muted,"Log in or create a character to get started.");
        for (int i=0;i<hub.count;i++) {
            int y=130+83*i;
            CG_FillRect(215,y,371,74,Hit(215,y,371,74)?focus:card);
            Paint(227,y+8,.61f,colorWhite,hub.chars[i].name);
            Paint(227,y+32,.50f,muted,va("%s   /   Level %d",hub.chars[i].prof,hub.chars[i].level));
            Paint(227,y+51,.48f,gold,va("%d credits",hub.chars[i].credits));
            Paint(492,y+32,.50f,mint,hub.chars[i].active?"ACTIVE":!(hub.mask&16)?"":hub.pending==i+1?"CONFIRM":"SWITCH");
        }
    } else if (actions[hub.selected].cmd[0]=='@') {
        DrawAssets();
    } else if (Page("funcs")) {
        CG_BrushPageDraw();
    } else if (Page("sskills") && specialCount) {
        DrawSpecialSkills();
    } else if (Page("sskills") && !hub.waiting && hub.lines && Q_stristr(hub.output[0],"visit a skill shop")) {
        CG_LmdLabel(224,142,350,"No special skills for this profession",gold);
        CG_LmdLabel(224,182,350,"Choose a profession with /profession.",colorWhite);
        CG_LmdLabel(224,210,350,"Force users and mercenaries unlock different skills.",muted);
        CG_LmdLabel(224,238,350,"Visit a skill shop at level 40 to buy them.",muted);
    } else if (InventoryPage()) {
        if (page.itemPick) Button(453,86,133,"Back to draft",qfalse);
        DrawInventory();
    } else if (actions[hub.selected].cmd[0]=='!') {
        DrawForm();
    } else if (hub.selected==2) {
        const char *names[]={"Score","Time played","Kills","Deaths","Duel wins","Duels","Hits","Shots","Stashes"};
        for (int i=0;i<9;i++) {
            int x=215+(i%3)*124,y=130+(i/3)*86;
            CG_FillRect(x,y,118,80,card);
            CG_LmdLabel(x+10,y+11,102,names[i],muted);
            Paint(x+10,y+34,.75f,mint,i==1?va("%dh %dm",hub.stats[i]/3600,hub.stats[i]/60%60):va("%d",hub.stats[i]));
        }
        CG_LmdLabel(215,390,117,hub.stats[3]?va("K/D  %.2f",(double)hub.stats[2]/hub.stats[3]):"K/D  -",gold);
        for(int i=0;i<2;i++){
            int k=4+2*i;
            CG_LmdLabel(339+124*i,390,118,hub.stats[k+1]?va("%s %.1f%%",i?"Accuracy":"Duel wins",100.0*hub.stats[k]/hub.stats[k+1]):i?"Accuracy  -":"Duel wins  -",gold);
        }
    } else if (hub.selected==ACTIONS-1) {
        static const char *tips[]={
            "Show pinned achievements during play.",
            "Show a notification when you earn an achievement.",
            "Play a sound when you earn an achievement.",
            "Show your race time and personal best.",
            "Show the shader under your crosshair in the upper right.",
            "Show stat changes, duel countdowns and duel results.",
            "Choose which side displays pinned achievements.",
            "Move the race clock above or below the crosshair.",
            "Show progress for the quest tracked in your journal.",
            "Show visual effects for supported Force powers."
        };
        for (int i=0;i<(int)ARRAY_LEN(settings);i++) {
            int y=120+i*29;
            if (Hit(215,y,371,27) && i<ARRAY_LEN(tips)) CG_LmdLabel(166,426,308,tips[i],muted);
            CG_FillRect(215,y,371,27,Hit(215,y,371,27)?focus:card);
            CG_LmdLabel(226,y+4,250,labels[i],colorWhite);
            static const char *modes[]={"Hidden","Compact","Expanded"};
            CG_LmdLabel(490,y+4,94,i==6?(Enabled(settings[i])?"Left":"Right"):i==7?(Enabled(settings[i])?"Bottom":"Top"):i==0 ? modes[(int)Com_Clamp(0,2,Enabled(settings[i]))] :
                Enabled(settings[i])?"ON":"OFF",gold);
        }
    } else {
        CG_FillRect(215,122,371,289,card);
        if (!hub.lines) Paint(225,136,.52f,muted,(hub.waiting || hub.readLater[0] || hub.skillState==SKILL_READ_PENDING)?"Loading...":hub.noReply?"No server reply. Select this tab to retry.":"No results.");
        qboolean summary=SkillCard(qtrue);
        for (int i=0;!summary && i<ROWS && i+hub.top<hub.lines;i++) {
            int row=hub.top+i;
            if (hub.skill[row][0]) {
                if (Hit(215,124+19*i,371,19)) CG_FillRect(215,124+19*i,371,19,focus);
                CG_FillRect(215,124+19*i,2,18,mint);
            }
            if (Page("skills") && hub.skill[row][0] && (hub.branch[row].limit>0 || hub.branch[row].branches>0)) {
                int y=124+19*i,level=hub.branch[row].level,limit=hub.branch[row].limit;
                CG_LmdLabel(227,y,206,va("%s %s",hub.branch[row].branches?">":"-",hub.skill[row]),hub.branch[row].locked?gold:colorWhite);
                if(limit>0) {
                    CG_FillRect(438,y+7,83,5,bg);
                    CG_FillRect(438,y+7,83*Com_Clamp(0,1,(float)level/limit),5,mint);
                    CG_LmdLabel(528,y,52,va("%d/%d",level,limit),gold);
                } else CG_LmdLabel(438,y,140,va("%d subskills",hub.branch[row].branches),mint);
            } else if (hub.selected==3 && !hub.pending) {
                int id=atoi(hub.output[row]);
                if(id>=0 && id<MAX_CLIENTS && cgs.clientinfo[id].modelIcon)
                    CG_DrawPic(223,125+19*i,17,17,cgs.clientinfo[id].modelIcon);
                CG_LmdLabel(247,124+19*i,331,hub.output[row],colorWhite);
            } else {
                if (i%2==0) CG_FillRect(215,124+19*i,368,19,card);
                CG_LmdLabel(224,124+19*i,357,hub.output[row],colorWhite);
            }
        }
        if (!summary && hub.lines>ROWS) CG_FillRect(585,122+289*hub.top/hub.lines,2,289*ROWS/hub.lines,mint);
        if(Page("skills") && *hub.path) {
            Button(495,86,91,"All skills",qfalse);
            if(!hub.adjustable) CG_LmdLabel(294,89,194,hub.path,gold);
        }
        if (hub.adjustable && hub.path[0]) {
            const char *status=hub.skillState==SKILL_IDLE?hub.skillResult:"Updating skill...";
            if(hub.skillLimit && hub.skillState==SKILL_IDLE && (!*status || hub.pending))
                status=hub.pending==1?va("Level %d -> %d    +%d points",hub.skillLevel,hub.skillLevel-1,hub.refund):
                    hub.pending==2?va("Level %d -> %d    -%d points",hub.skillLevel,hub.skillLevel+1,hub.nextCost):
                    va("Level %d/%d     %d points available",hub.skillLevel,hub.skillLimit,hub.points);
            CG_LmdLabel(288,89,hub.skillText?108:202,status,muted);
            for(int side=0;side<2;side++) {
                int cost=side?hub.nextCost:hub.refund;
                const char *label=side?"Raise":"Lower";
                const char *title=hub.pending==side+1?"Confirm":!hub.skillLimit?label:
                    cost<0?(side?"At maximum":"At minimum"):
                    va("%s   %s%d pt%s",label,side?"-":"+",cost,cost==1?"":"s");
                Button(166+side*156,423,152,title,hub.pending==side+1);
            }
            if(hub.skillLimit && (summary || hub.lines<=12)) {
                ProgressBar(225,376,348,hub.skillLevel,hub.skillLimit);
                int remain=hub.points+(hub.pending==1?hub.refund:hub.pending==2?-hub.nextCost:0);
                CG_LmdLabel(225,385,348,hub.pending?va("After confirmation    %d points left",remain):"Choose a change to preview the cost.",hub.pending?gold:muted);
            }
        } else if(hub.selected==3 && hub.pending) {
            Button(166,423,100,"Message",qfalse);
            Button(269,423,100,"Trade",qfalse);
            Button(372,423,100,"Recruit",qfalse);
        } else if (!strcmp(actions[hub.selected].cmd,"skills"))
            Paint(165,426,.47f,muted,"Click a marked skill. Select Skills to return to the root.");
        else Paint(165,426,.47f,muted,!strcmp(actions[hub.selected].cmd,"hiruns list")?
            "Click a run to see times. Select HiRuns to return.":hub.selected==3?
            "Click a player to inspect their medals and gear.":va("/%s   |   Scroll to read",actions[hub.selected].cmd));
    }
    trap->R_SetColor(NULL);
    CG_LmdCursor();
}
