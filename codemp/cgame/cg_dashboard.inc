// Input never goes through the console command buffer or archived cvars.
typedef struct {
    char id[24],name[48],story[144],objective[6][96];
    int state,stage,steps,progress,credits,goal[6];
} mission_t;
typedef struct { char key[40],value[192]; } pairUI_t;
static struct {
    int field,fields,mode,confirm,scroll;
    char input[4][160],status[128];
    qboolean itemPick, pickAfterTrade;
    char itemLabel[96];
    int itemSerial;
    int peer,revision,give,take,accepted,otherAccepted;
    char outgoing[128],incoming[128];
    char messages[32][256];
    int messageCount;
    mission_t quests[24];
    char memberships[64][21];
    struct { char name[37],user[37],rank[21]; } roster[160];
    int rosterCount;
    int membershipCount;
    qboolean membershipView;
    int questCount,questIndex,tracked,factionList;
    int questTop,questFilter,playerTop,playerPick,questAction;
    char questTarget[24];
    qboolean questList;
    char trackedId[24],chosenPlayer[64],playerSearch[36];
    int chosenSlot;
    int entity,version,undo,count,links,step,first,pairs;
    vec3_t center,origin,targets[12];
    int targetId[12],incomingLink[12];
    char raw[4096];
    pairUI_t pair[96];
    qboolean linksVisible;
} page;
static void Request(const char *cmd);
static qboolean Page(const char *name) { return !strcmp(actions[hub.selected].cmd,name); }
static void ClearInputs(void) {
    memset(page.input,0,sizeof(page.input));
    page.rosterCount=0;
    page.membershipCount=0;
    page.membershipView=qfalse;
    page.itemPick=page.pickAfterTrade=qfalse;
    page.itemSerial=0;
    page.itemLabel[0]=0;
    page.questTarget[0]=0;
    page.playerPick=page.playerTop=0;
    page.chosenPlayer[0]=0;
    page.field=page.fields=page.mode=page.confirm=page.scroll=0;
    page.status[0]=0;
}
static void PageInit(void) {
    ClearInputs();
    if ((Page("!login") && !hub.count) || Page("!editor")) page.fields=3;
    if (Page("!mail") || Page("!trade")) page.fields=2;
    if (hub.desired && (Page("!mail") || Page("!trade") || Page("!faction")))
        Q_strncpyz(page.input[0],hub.query,160);
    if (Page("!faction")) {
        page.fields=1;
        page.factionList=0;
        if (!*page.input[0]) {
            page.membershipView=qtrue;
            Request("factions");
        }
    }
    if (Page("!journal")) { page.questList=qtrue; Request("journal"); }
    if (Page("!trade")) {
        if (page.revision) Com_sprintf(page.input[0],160,"%d",page.peer);
        Q_strncpyz(page.input[1],"0",160);
        Request("trade");
    }
    if (Page("!editor")) {
        if (hub.gizmoRequested) {
            hub.gizmoRequested=qfalse;
            BuilderStart(qtrue);
            return;
        }
        if (!page.step) page.step=1;
        if (hub.desired && *hub.query && strspn(hub.query,"0123456789")==strlen(hub.query))
            Request(va("spawnstring panel select %s",hub.query));
        else if (!page.version) Request("spawnstring panel select");
        else Com_sprintf(page.input[0],160,"%d",page.entity);
    }
}
void CG_PanelTell(const char *message) {
    if (page.messageCount==32) {
        memmove(page.messages,page.messages+1,31*sizeof(page.messages[0]));
        page.messageCount--;
    }
    Q_strncpyz(page.messages[page.messageCount++],message,256);
}
static void ReadPairs(void) {
    const char *s=page.raw;
    page.pairs=0;
    while (*s && page.pairs<96) {
        const char *a=strchr(s,',');
        if (!a) break;
        const char *b=strchr(a+1,',');
        if (!b) break;
        if (a-s<40 && b-a<=192) {
            pairUI_t *kv=&page.pair[page.pairs++];
            Q_strncpyz(kv->key,s,(int)(a-s)+1);
            Q_strncpyz(kv->value,a+1,(int)(b-a));
            for(char *p=kv->value;*p;p++)if(*p==127)*p=',';
        }
        s=b+1;
    }
}
static void PageCommand(const char *op) {
    int argc=trap->Cmd_Argc();
    if (!strcmp(op,"trade") && (argc==10 || argc==11)) {
        page.peer=atoi(CG_Argv(2));
        if(Page("!trade")) {page.chosenPlayer[0]=0;page.itemLabel[0]=0;page.itemSerial=0;}
        page.revision=atoi(CG_Argv(3));
        page.give=atoi(CG_Argv(4));
        page.take=atoi(CG_Argv(5));
        page.accepted=atoi(CG_Argv(6));
        page.otherAccepted=atoi(CG_Argv(7));
        Q_strncpyz(page.outgoing,CG_Argv(8),128);
        Q_strncpyz(page.incoming,CG_Argv(9),128);
        if (Page("!trade")) {
            page.status[0]=0;
            Com_sprintf(page.input[0],160,"%d",page.peer);
            Com_sprintf(page.input[1],160,"%d",page.give);
            int index=argc==11?atoi(CG_Argv(10)):-1;
            if (index>=0) Com_sprintf(page.input[2],160,"%d",index);
            else page.input[2][0]=0;
            page.confirm=0;
        }
    } else if (!strcmp(op,"tradeend")) {
        page.revision=0;
        if (Page("!trade")) {
            Q_strncpyz(page.status,CG_Argv(2),128);
            page.confirm=0;
            page.input[2][0]=page.itemLabel[0]=page.itemSerial=0;
            Q_strncpyz(page.input[1],"0",160);
        }
    } else if (!strcmp(op,"quests")) {
        page.questCount=Com_Clamp(0,24,atoi(CG_Argv(2)));
        page.questIndex=(int)Com_Clamp(0,Q_max(0,page.questCount-1),page.questIndex);
        page.tracked=0;
        memset(page.quests,0,sizeof(page.quests));
    } else if (!strcmp(op,"quest") && argc==11) {
        int i=atoi(CG_Argv(2));
        if (i<0 || i>=24) return;
        mission_t *q=&page.quests[i];
        Q_strncpyz(q->id,CG_Argv(3),sizeof(q->id));
        if (strspn(q->id,"abcdefghijklmnopqrstuvwxyz0123456789_")!=strlen(q->id)) q->id[0]=0;
        q->state=Com_Clamp(0,3,atoi(CG_Argv(4)));
        q->stage=Com_Clamp(0,6,atoi(CG_Argv(5)));
        q->steps=Com_Clamp(0,6,atoi(CG_Argv(6)));
        q->progress=atoi(CG_Argv(7));
        q->credits=atoi(CG_Argv(8));
        if (*page.trackedId && !strcmp(q->id,page.trackedId)) {
            page.tracked=(q->state==1 || q->state==2)?i+1:0;
            if (!page.tracked) page.trackedId[0]=0;
        }
        Q_strncpyz(q->name,CG_Argv(9),48);
        Q_strncpyz(q->story,CG_Argv(10),144);
    } else if (!strcmp(op,"objectives")) {
        int i=atoi(CG_Argv(2));
        if (i<0 || i>=24) return;
        mission_t *q=&page.quests[i];
        for (int j=0;j<q->steps && 4+j*2<argc;j++) {
            q->goal[j]=atoi(CG_Argv(3+j*2));
            Q_strncpyz(q->objective[j],CG_Argv(4+j*2),96);
        }
    } else if (!strcmp(op,"entity") && argc==12 && Page("!editor")) {
        page.entity=atoi(CG_Argv(2));
        page.version=atoi(CG_Argv(3));
        page.undo=atoi(CG_Argv(4));
        page.count=atoi(CG_Argv(5));
        for (int k=0;k<3;k++) {
            page.center[k]=atof(CG_Argv(k+6));
            page.origin[k]=atof(CG_Argv(k+9));
        }
        page.links=page.pairs=page.first=0;
        page.raw[0]=0;
        page.linksVisible=qtrue;
        Com_sprintf(page.input[0],160,"%d",page.entity);
    } else if (!strcmp(op,"fields") && Page("!editor")) {
        Q_strcat(page.raw,sizeof(page.raw),CG_Argv(2));
        ReadPairs();
    } else if (!strcmp(op,"link") && argc==7 && Page("!editor") && page.links<12) {
        int i=page.links++;
        page.incomingLink[i]=atoi(CG_Argv(2));
        page.targetId[i]=atoi(CG_Argv(3));
        for (int j=0;j<3;j++) page.targets[i][j]=atof(CG_Argv(j+4));
    }
}
static void ClipText(int x,int y,int w,const char *s,vec4_t color) {
    char buf[256];
    Q_strncpyz(buf,s,sizeof(buf));
    int n=(int)strlen(buf);
    while (n && CG_Text_Width(buf,.49f,FONT_MEDIUM)>w) buf[--n]=0;
    Paint(x,y,.49f,color,buf);
}
static void Paragraph(int x,int y,int width,int lines,const char *s,vec4_t color) {
    while (*s && lines-->0) {
        char buf[192]={0};
        int n=0;
        while (*s && n<190) {
            buf[n++]=*s++;
            if (CG_Text_Width(buf,.47f,FONT_MEDIUM)>width) {
                char *space=strrchr(buf,' ');
                if (space && space>buf+10) { s-=n-(space-buf)-1; n=(int)(space-buf); }
                else { n--; s--; }
                break;
            }
        }
        buf[n]=0;
        Paint(x,y,.47f,color,buf);
        y+=15;
    }
}
static void Button(int x,int y,int w,const char *title,qboolean active) {
    CG_LmdButton(x,y,w,title);
    if (active) CG_FillRect(x+2,y+22,w-4,3,gold);
}
static void Field(int i,int y,const char *title,qboolean secret) {
    CG_LmdLabel(215,y+2,110,title,muted);
    CG_FillRect(329,y,257,23,page.field==i?focus:card);
    char masked[161];
    const char *s=page.input[i];
    if (secret) {
        memset(masked,'*',strlen(s)); masked[strlen(s)]=0;
        s=masked;
    }
    while (*s && CG_Text_Width(s,.49f,FONT_MEDIUM)>238) s++;
    Paint(335,y+3,.49f,colorWhite,va("%s%s",s,page.field==i?"_":""));
}
static void SendTell(void);
static qboolean FormKey(int key) {
    if (page.itemPick) return qfalse;
    if(page.playerPick){
        int n=(int)strlen(page.playerSearch);
        if(key==A_BACKSPACE && n) page.playerSearch[n-1]=0;
        else if(key&K_CHAR_FLAG){
            int c=key&255;
            if(c>=32 && c<127 && n<sizeof(page.playerSearch)-1) {
                page.playerSearch[n]=c;page.playerSearch[n+1]=0;
            }
        } else return key==A_ENTER || key==A_TAB;
        page.playerTop=0;
        return qtrue;
    }
    if (key==A_ENTER && Page("!mail") && page.field==1) { SendTell(); return qtrue; }
    if (key==A_TAB && page.fields) {
        page.field=(page.field+1)%page.fields;
        return qtrue;
    }
    if (!page.fields || page.field>=page.fields) return qfalse;
    char *s=page.input[page.field];
    int n=(int)strlen(s);
    if (key==A_BACKSPACE) {
        if (n) s[n-1]=0;
        if(!page.field) page.chosenPlayer[0]=0;
        page.confirm=0;
        return qtrue;
    }
    if (!(key&K_CHAR_FLAG)) return qfalse;
    int c=key&255;
    if (Page("!login") && c>=32 && (c>=127 || strchr("\";\\",c) || n>=159)) {
        Q_strncpyz(page.status,"Unsupported character or length. Re-enter the field.",128);
        s[0]=0;
        return qtrue;
    }
    if (c>=32 && c<127 && !strchr("\";\\",c) && n<159) {
        s[n]=c; s[n+1]=0;
        if(!page.field) page.chosenPlayer[0]=0;
        page.confirm=0;
    }
    return qtrue;
}
static void Feedback(const char *s) { Q_strncpyz(page.status,s,sizeof(page.status)); }
static qboolean Decimal(const char *s) {
    return *s && strlen(s)<=9 && strspn(s,"0123456789")==strlen(s);
}
static const char *PlayerLabel(const char *s) {
    if (!Decimal(s)) return "Enter player slot";
    int slot=atoi(s);
    if (slot>=MAX_CLIENTS || slot>=cgs.maxclients || !cgs.clientinfo[slot].infoValid) return "Unavailable";
    return cgs.clientinfo[slot].name;
}
static const struct { const char *title,*cmd,*one,*two,*three; } factions[]={
    {"Overview","info","","",""},{"Members","members list","","",""},{"Ranks","ranks list","","",""},
    {"Recruit","members recruit","Username","Message",""},{"Promote","members promote","Username","Rank",""},
    {"Kick","members kick","Username","",""},{"New rank","ranks new","Rank","Level",""},
    {"Permissions","ranks setauth","Rank","Permission",""},{"Rank tag","ranks settag","Rank","Tag",""},
    {"Assign rank","ranks setmember","Username","Rank",""},{"Delete rank","ranks delete","Rank","",""},
    {"News","announcements list","","",""},{"Read","announcements read","Title","",""},
    {"Publish","announcements new","Title","Days","Message"},{"Remove news","announcements delete","Title","",""},
    {"Join invitation","accept","","",""},{"Decline invite","decline","","",""}
};
// Legacy servers already send membership names as a padded 20-byte column.
// Never use the rest of a report line as part of a command.
static void FactionMembership(const char *s) {
    if (!page.membershipView || page.membershipCount>=ARRAY_LEN(page.memberships)) return;
    if (strncmp(s,"^7",2) || strlen(s)<25 || strncmp(s+22," ^3",3)) return;
    char name[21];
    Q_strncpyz(name,s+2,sizeof(name));
    int n=(int)strlen(name);
    while (n && name[n-1]==' ') name[--n]=0;
    if (!n || strpbrk(name,"\";\\\r\n")) return;
    Q_strncpyz(page.memberships[page.membershipCount++],name,sizeof(name));
}
static void FactionColumn(char *dest,int size,const char *src) {
    Q_strncpyz(dest,src,size);
    Q_CleanStr(dest);
    int len=(int)strlen(dest);
    while (len && dest[len-1]==' ') dest[--len]=0;
}
static void FactionRoster(const char *s) {
    if (page.mode!=1 || page.membershipView || page.rosterCount>=ARRAY_LEN(page.roster)) return;
    if (strlen(s)<103 || strncmp(s,"^3",2) || strncmp(s+38," ^2",3) ||
        strncmp(s+77," ^7",3) || strncmp(s+100," ^7",3)) return;
    int i=page.rosterCount++;
    FactionColumn(page.roster[i].name,37,s+2);
    FactionColumn(page.roster[i].user,37,s+41);
    FactionColumn(page.roster[i].rank,21,s+80);
}
static void FactionRun(void) {
    int i=page.mode;
    const char *fields[]={factions[i].one,factions[i].two,factions[i].three};
    char cmd[768];
    if (!page.input[0][0]) { Feedback("Select a faction or type its name."); return; }
    qboolean report=i==0 || i==1 || i==2 || i==11 || i==12;
    if (!report && (hub.waiting || *hub.readLater || cg.time<hub.lastRequest+PANEL_COMMAND_GAP)) {
        Feedback("Wait for the server before sending another action.");return;
    }
    Com_sprintf(cmd,sizeof(cmd),"factions \"%s\" %s",page.input[0],factions[i].cmd);
    for (int k=0;k<3 && *fields[k];k++) {
        if (!*page.input[k+1]) { Feedback("Complete all fields."); return; }
        Q_strcat(cmd,sizeof(cmd),va(" \"%s\"",page.input[k+1]));
    }
    if ((i>=3 && i<=10) || i>=13) {
        if (!page.confirm) { page.confirm=1; return; }
    }
    page.confirm=0;
    page.membershipView=qfalse;
    page.rosterCount=0;
    page.scroll=hub.lines=0;
    if (report && cg.time<hub.lastRequest+PANEL_COMMAND_GAP) {
        hub.noReply=hub.waiting=hub.capturing=qfalse;
        Q_strncpyz(hub.readLater,cmd,sizeof(hub.readLater));
    } else Request(cmd);
}
#define JOURNAL_ROWS 6
static void ProgressBar(int x,int y,int width,int done,int total) {
    CG_FillRect(x,y,width,4,bg);
    if(total>0 && done>0) CG_FillRect(x,y,width*Com_Clamp(0,1,(float)done/total),4,mint);
}
static int JournalRows(int *rows) {
    int n=0;
    for(int i=0;i<page.questCount;i++){
        mission_t *q=&page.quests[i];
        if(!*q->id || (page.questFilter && q->state!=page.questFilter-1)) continue;
        rows[n++]=i;
    }
    page.questTop=(int)Com_Clamp(0,Q_max(0,n-JOURNAL_ROWS),page.questTop);
    return n;
}
static void JournalOverview(qboolean draw) {
    static const char *filters[]={"All","Available","Active","Claim","Done"};
    int rows[24],n=JournalRows(rows);
    for(int i=0;i<5;i++){
        int x=215+i*74;
        if(draw) Button(x,122,72,filters[i],page.questFilter==i);
        else if(Hit(x,122,72,25)){page.questFilter=i;page.questTop=0;return;}
    }
    if(!n && draw) CG_LmdLabel(222,175,350,"No quests in this category.",muted);
    for(int i=0;i<JOURNAL_ROWS && i+page.questTop<n;i++){
        int id=rows[i+page.questTop],y=152+43*i;
        mission_t *q=&page.quests[id];
        if(!draw) {
            if(Hit(215,y,369,41)){page.questIndex=id;page.questList=qfalse;return;}
            continue;
        }
        CG_FillRect(215,y,369,41,Hit(215,y,369,41)?focus:card);
        CG_LmdLabel(222,y+1,231,q->name,colorWhite);
        const char *state=q->state==3?"Completed":q->state==2?"Claim reward":q->state==1?
            (page.tracked==id+1?"Tracked":"Active"):q->stage || q->progress?"Paused":"Available";
        CG_LmdLabel(458,y+1,120,state,q->state==1?mint:gold);
        CG_LmdLabel(222,y+18,226,q->stage<q->steps?q->objective[q->stage]:"All objectives complete",muted);
        CG_LmdLabel(458,y+18,119,va("%d credits",q->credits),gold);
        int part=q->stage<q->steps && q->goal[q->stage]>0?(int)(100.f*Com_Clamp(0,1,(float)q->progress/q->goal[q->stage])):0;
        ProgressBar(216,y+37,367,q->stage*100+part,q->steps*100);
    }
    if(draw && n>JOURNAL_ROWS) CG_FillRect(585,152+258*page.questTop/n,2,258*JOURNAL_ROWS/n,mint);
}
static void JournalFrame(void) {
    if(!*page.questTarget) return;
    mission_t *q=&page.quests[page.questIndex];
    if(!Page("!journal") || page.questList || page.questIndex>=page.questCount ||
       strcmp(q->id,page.questTarget) || q->state!=page.questAction || q->state>=3) {
        page.questTarget[0]=0;
        return;
    }
    if(!hub.waiting && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP){
        static const char *ops[]={"start","pause","claim"};
        page.questTarget[0]=0;
        Request(va("journal %s %s",ops[q->state],q->id));
    }
}
static void JournalDraw(void) {
    static const char *state[]={"Start / resume","Pause","Claim reward","Completed"};
    if (!page.questCount) { CG_LmdLabel(216,135,365,!hub.count?"Log in to see quests.":hub.waiting || *hub.readLater?"Loading quests...":"No quests received. Reopen Journal to retry.",muted); return; }
    if(page.questList){JournalOverview(qtrue);return;}
    Button(491,86,95,"Quest list",qfalse);
    mission_t *q=&page.quests[page.questIndex];
    if(!*q->id){CG_LmdLabel(216,141,365,"Loading quest...",muted);return;}
    Button(215,122,52,"Prev",qfalse);
    Button(535,122,52,"Next",qfalse);
    CG_LmdLabel(275,127,255,va("%d/%d   %s",page.questIndex+1,page.questCount,q->name),gold);
    Paragraph(215,157,369,3,q->story,muted);
    for (int k=0;k<q->steps;k++) {
        int y=208+30*k;
        int progress=k<q->stage?q->goal[k]:k==q->stage?q->progress:0;
        CG_FillRect(215,y,371,27,k==q->stage?focus:card);
        CG_LmdLabel(220,y+3,275,q->objective[k],k<q->stage?mint:colorWhite);
        CG_LmdLabel(505,y+5,76,va("%d/%d",progress,q->goal[k]),gold);
        ProgressBar(215,y+23,371,progress,q->goal[k]);
    }
    CG_LmdLabel(216,394,130,va("%d credits",q->credits),gold);
    if (q->state==1) Button(350,390,80,page.tracked==page.questIndex+1?"Unpin":"Track",qfalse);
    Button(438,390,148,*page.questTarget?"Cancel pending":hub.waiting?"Updating...":state[q->state],q->state==2);
}
static vec4_t axisColors[3]={{1,.25f,.24f,1},{.29f,1,.46f,1},{.35f,.7f,1,1}};
static void Segment(float x,float y,float a,float b,vec4_t color) {
    float dx=a-x,dy=b-y;
    int dots=(int)Com_Clamp(1,180,(fabs(dx)+fabs(dy))/3);
    for (int i=0;i<dots;i++) {
        float u=x+dx*i/dots,v=y+dy*i/dots;
        if (u>=0 && u<639 && v>=0 && v<479) CG_FillRect(u,v,2,2,color);
    }
}
static void MoveAxis(int axis,int delta) {
    if (!delta || !page.version || axis<0 || axis>2) return;
    vec3_t v;
    VectorCopy(page.origin,v);
    v[axis]+=delta;
    Request(va("spawnstring panel set %d origin \"%.3f %.3f %.3f\"",page.version,v[0],v[1],v[2]));
}
static void EditorDraw(void) {
    Button(470,88,116,"Select aimed",qfalse);
    Button(216,207,80,"Select ID",qfalse);
    Button(300,207,82,page.confirm?"Confirm":"Set key",page.confirm);
    Button(386,207,94,va("Undo %d",page.undo),qfalse);
    Button(484,207,102,va("Redo %d",page.count-page.undo),qfalse);
    for (int i=0;i<3;i++) for (int k=0;k<2;k++)
        Button(216+45*(2*i+k),238,41,va("%c %c",'X'+i,k?'+':'-'),qfalse);
    Button(486,238,100,va("Step %d",page.step),qfalse);
    Button(216,269,112,"Builder",qfalse);
    Button(332,269,126,page.linksVisible?"Hide lines":"Show lines",page.linksVisible);
    if (LMD_SHOW_FAVORITES) Button(462,269,124,"Save key",qfalse);
    if (LMD_SHOW_FAVORITES && page.version && (hub.mask&64)) Button(329,88,133,"Save template",qfalse);
    for (int i=0;i<6 && page.first+i<page.pairs;i++) {
        pairUI_t *kv=&page.pair[page.first+i];
        int y=300+i*19;
        if (Hit(215,y,371,19)) CG_FillRect(215,y,371,19,focus);
        ClipText(218,y,125,kv->key,mint);
        ClipText(345,y,240,kv->value,colorWhite);
    }
}
static void FavoriteSave(const char *text) {
    char old[256];
    trap->Cvar_VariableStringBuffer("cg_lmdFavorite1",old,sizeof(old));
    if (!*text || !strcmp(old,text)) return;
    char saved[256];
    Q_strncpyz(saved,text,sizeof(saved));
    for (int i=8;i>1;i--) {
        trap->Cvar_VariableStringBuffer(va("cg_lmdFavorite%d",i-1),old,sizeof(old));
        trap->Cvar_Set(va("cg_lmdFavorite%d",i),old);
    }
    trap->Cvar_Set("cg_lmdFavorite1",saved);
    Feedback("Added to Favorites.");
}
static void SaveTemplate(void) {
    // Reuse only visual properties. Never copy a target, access flag or script.
    static const char *allowed[]={"model","modelscale","angles","mins","maxs","health","spawnflags","color","saber"};
    char fields[232]={0},type[40]={0};
    for (int i=0;i<page.pairs;i++) {
        pairUI_t *kv=&page.pair[i];
        if (!Q_stricmp(kv->key,"classname")) Q_strncpyz(type,kv->value,sizeof(type));
        for (int k=0;k<(int)ARRAY_LEN(allowed);k++) if (!Q_stricmp(kv->key,allowed[k])) {
            if (strpbrk(kv->value,"|;\"\\%") || strlen(fields)+strlen(kv->key)+strlen(kv->value)+3>=sizeof(fields)) {
                Feedback("Template too long or contains unsupported characters."); return;
            }
            Q_strcat(fields,sizeof(fields),va("%s%s,%s",*fields?",":"",kv->key,kv->value));
        }
    }
    if (!*fields || (Q_stricmp(type,"misc_model_breakable") && Q_stricmp(type,"func_static") && Q_stricmp(type,"misc_model"))) {
        Feedback("Templates support model props and func_static."); return;
    }
    if (strlen(type)+strlen(fields)>242) { Feedback("Template too long."); return; }
    FavoriteSave(va("prop|%s|%s",type,fields));
}
static void EditorClick(void) {
    char (*f)[160]=page.input;
    if (LMD_SHOW_FAVORITES && Hit(329,88,133,25) && page.version && (hub.mask&64)) SaveTemplate();
    else if (Hit(470,88,116,25)) Request("spawnstring panel select");
    else if (Hit(216,207,80,25) && Decimal(f[0])) Request(va("spawnstring panel select %s",f[0]));
    else if (LMD_SHOW_FAVORITES && Hit(462,269,124,25) && *f[1] && *f[2] && !strchr(f[1],'|') && strlen(f[1])+strlen(f[2])<240)
        FavoriteSave(va("key|%s|%s",f[1],f[2]));
    else if (Hit(216,269,112,25)) BuilderStart(qfalse);
    else if (!page.version) Feedback("Select an entity first.");
    else if (Hit(300,207,82,25) && *f[1] && *f[2]) {
        if (!page.confirm) { page.confirm=1; return; }
        if (!strpbrk(f[1],"\";\\") && !strpbrk(f[2],"\";\\"))
            Request(va("spawnstring panel set %d \"%s\" \"%s\"",page.version,f[1],f[2]));
        page.confirm=0;
    } else if (Hit(386,207,94,25)) Request(va("spawnstring panel undo %d",page.version));
    else if (Hit(484,207,102,25)) Request(va("spawnstring panel redo %d",page.version));
    else if (Hit(216,238,270,25)) {
        int n=((int)cgs.cursorX-216)/45;
        MoveAxis(n/2,n%2?page.step:-page.step);
    } else if (Hit(486,238,100,25)) page.step=page.step>=64?1:page.step*2;
    else if (Hit(332,269,126,25)) page.linksVisible=!page.linksVisible;
    else if (Hit(215,300,371,114)) {
        int i=page.first+((int)cgs.cursorY-300)/19;
        if (i<page.pairs) {
            Q_strncpyz(f[1],page.pair[i].key,160);
            Q_strncpyz(f[2],page.pair[i].value,160);
            page.field=2;
            page.confirm=0;
        }
    }
}
static void ChoosePlayer(int id) {
    Com_sprintf(page.input[0],160,"%d",id);
    page.chosenSlot=id;
    Q_strncpyz(page.chosenPlayer,cgs.clientinfo[id].name,sizeof(page.chosenPlayer));
    page.field=1;
    page.confirm=page.playerPick=0;
}
static qboolean CurrentPlayer(void) {
    if(!Decimal(page.input[0])) return qfalse;
    int id=atoi(page.input[0]);
    return id<MAX_CLIENTS && cgs.clientinfo[id].infoValid && (!*page.chosenPlayer ||
        (id==page.chosenSlot && !strcmp(page.chosenPlayer,cgs.clientinfo[id].name)));
}
static void PlayerPicker(qboolean draw) {
    int ids[MAX_CLIENTS],n=0;
    for(int id=0;id<MAX_CLIENTS && id<cgs.maxclients;id++){
        if(id==cg.clientNum || !cgs.clientinfo[id].infoValid) continue;
        char clean[64];
        Q_strncpyz(clean,cgs.clientinfo[id].name,sizeof(clean));
        Q_CleanStr(clean);
        if(!*page.playerSearch || Q_stristr(clean,page.playerSearch) ||
            !strcmp(va("%d",id),page.playerSearch)) ids[n++]=id;
    }
    page.playerTop=(int)Com_Clamp(0,Q_max(0,n-9),page.playerTop);
    if(draw){
        CG_FillRect(215,122,371,26,card);
        CG_LmdLabel(222,126,356,va("Find player    %s_",page.playerSearch),gold);
        if(!n) CG_LmdLabel(221,168,360,*page.playerSearch?"No matching players.":"No other players online.",muted);
        if(n>9) CG_FillRect(585,153+252*page.playerTop/n,2,252*9/n,mint);
    }
    for(int i=0;i<9 && i+page.playerTop<n;i++){
        int id=ids[i+page.playerTop],y=153+i*28;
        if(!draw){ if(Hit(215,y,368,27)){ChoosePlayer(id);return;} continue; }
        CG_FillRect(215,y,368,27,Hit(215,y,368,27)?focus:card);
        if(cgs.clientinfo[id].modelIcon) CG_DrawPic(219,y+2,23,23,cgs.clientinfo[id].modelIcon);
        CG_LmdLabel(248,y+4,280,cgs.clientinfo[id].name,colorWhite);
        CG_LmdLabel(535,y+4,45,va("#%d",id),gold);
    }
}
static void SendTell(void) {
    char (*f)[160]=page.input;
    if (!CurrentPlayer()) {
        Feedback("Player unavailable."); return;
    }
    if (!*f[1]) return;
    trap->SendClientCommand(va("tell %d \"%s\"",atoi(f[0]),f[1]));
    f[1][0]=0;
    page.scroll=0;
}
static void InventoryLoad(int first);
static void FormClick(void) {
    char (*f)[160]=page.input;
    page.status[0]=0;
    if ((Page("!mail") || Page("!trade")) && Hit(453,86,133,26)){
        page.playerPick=!page.playerPick;
        page.playerTop=0;
        page.playerSearch[0]=0;
        return;
    }
    if(page.playerPick){PlayerPicker(qfalse);return;}
    if (Page("!faction") && *f[0] && !*factions[page.mode].one && Hit(215,157,371,26)) {
        const int tabs[]={0,1,2,11};
        int tab=((int)cgs.cursorX-215)/93;
        page.mode=tabs[tab];
        page.factionList=page.confirm=0;
        FactionRun();
        return;
    }
    if (Page("!faction") && Hit(480,86,106,26)) { SelectAction(16);return; }
    if (Page("!faction") && page.membershipView && !page.factionList && Hit(215,269,371,144)) {
        int row=page.scroll+((int)cgs.cursorY-269)/18;
        if (row<page.membershipCount) {
            Q_strncpyz(f[0],page.memberships[row],160);
            page.confirm=page.field=0;
            if (!*factions[page.mode].one) { page.mode=0;FactionRun(); }
        }
        return;
    }
    if (Page("!faction") && page.mode==1 && !page.factionList && page.rosterCount && Hit(215,288,371,126)) {
        int row=page.scroll+((int)cgs.cursorY-288)/18;
        if (row<page.rosterCount && !strpbrk(page.roster[row].user,"\";\\\r\n")) {
            Q_strncpyz(f[1],page.roster[row].user,160);
            f[2][0]=f[3][0]=0;
            page.mode=4;
            page.field=2;
            page.confirm=hub.lines=page.scroll=0;
            Feedback("Enter a rank and review before confirming.");
        }
        return;
    }
    if (Page("!faction") && Hit(215,269,371,145) && page.factionList) {
        int col=((int)cgs.cursorX-215)/124,row=((int)cgs.cursorY-269)/24;
        int idx=row*3+col;
        if(idx<ARRAY_LEN(factions)){
            page.rosterCount=0;
            hub.readLater[0]=0;
            hub.noReply=qfalse;
            page.mode=idx;
            page.confirm=page.factionList=page.scroll=page.field=hub.lines=0;
            memset(f[1],0,160);memset(f[2],0,160);memset(f[3],0,160);
        }
        return;
    }
    if (Page("!login") && hub.count) {
        if (Hit(216,191,172,25)) {
            if (page.confirm) { CG_PanelClose(); trap->SendClientCommand("logout"); }
            else page.confirm=1;
        }
        return;
    }
    for (int i=0;i<page.fields;i++) if (Hit(329,121+i*28,257,23)) { page.field=i; return; }
    if (Page("!login")) {
        if (Hit(216,228,175,25) || Hit(406,228,180,25)) {
            if (hub.count) { Feedback("Log out before signing into a different account."); return; }
            if (!*f[0] || !*f[1]) { Feedback("Enter your username and password."); return; }
            qboolean reg=cgs.cursorX>=406;
            if (reg && !page.confirm) { page.confirm=1; return; }
            char cmd[560];
            if (reg) Com_sprintf(cmd,sizeof(cmd),"register \"%s\" \"%s\"",f[0],f[1]);
            else Com_sprintf(cmd,sizeof(cmd),"login \"%s\" \"%s\" \"%s\"",f[0],f[1],f[2]);
            trap->SendClientCommand(cmd);
            memset(cmd,0,sizeof(cmd));
            CG_PanelClose();
        }
    } else if (Page("!mail")) {
        if (Hit(470,180,116,25)) SendTell();
    } else if (Page("!trade")) {
        if (Hit(329,177,200,26)) {
            if (hub.waiting || *hub.readLater) {
                page.pickAfterTrade=!page.pickAfterTrade;
                Feedback(page.pickAfterTrade?"Loading inventory after the trade refresh.":"");
                return;
            }
            page.itemPick=qtrue;
            page.confirm=0;
            InventoryLoad(0);
            return;
        }
        page.pickAfterTrade=qfalse;
        if (Hit(532,177,54,26)) { page.itemLabel[0]=f[2][0]=page.itemSerial=0;page.confirm=0;return; }
        if (!page.revision && hub.lines && Q_stristr(hub.output[0],"Trading is unavailable") && Hit(215,210,370,25)){
            Feedback("Trading unavailable. Reopen Trading to retry.");return;
        }
        if(Hit(215,210,370,25) && (hub.waiting || *hub.readLater || cg.time<hub.lastRequest+PANEL_COMMAND_GAP)){
            Feedback("Please wait for the trade to refresh.");return;
        }
        if (Hit(215,210,120,25)) {
            if(!CurrentPlayer()){Feedback("Choose an online player.");return;}
            if (!Decimal(f[0]) || !Decimal(f[1]) || (*f[2] && !Decimal(f[2]))) { Feedback("Use numbers. Leave the item blank for credits only."); return; }
            if (page.confirm!=-1) { page.confirm=-1;Feedback("Check the player and offer, then confirm.");return; }
            page.confirm=0;
            if (page.itemSerial && *f[2]) Request(va("trade offer %s %s %s %d",f[0],f[1],f[2],page.itemSerial));
            else Request(va("trade offer %s %s %s",f[0],f[1],f[2]));
        } else if (Hit(340,210,120,25) && page.revision) {
            if (page.confirm!=page.revision) { page.confirm=page.revision; return; }
            Request(va("trade accept %d",page.revision));
            page.confirm=0;
        } else if (page.revision && Hit(465,210,120,25)) Request("trade cancel");
    } else if (Page("!journal") && page.questCount) {
        if(page.questList){JournalOverview(qfalse);return;}
        if(Hit(491,86,95,25)){page.questList=qtrue;return;}
        if (Hit(215,122,52,25)) page.questIndex=(page.questIndex+page.questCount-1)%page.questCount;
        else if (Hit(535,122,52,25)) page.questIndex=(page.questIndex+1)%page.questCount;
        else if (Hit(350,390,80,25) && page.quests[page.questIndex].state==1)
        {
            page.tracked=page.tracked==page.questIndex+1?0:page.questIndex+1;
            Q_strncpyz(page.trackedId,page.tracked?page.quests[page.questIndex].id:"",sizeof(page.trackedId));
        }
        else if (Hit(438,390,148,25)) {
            mission_t *q=&page.quests[page.questIndex];
            if(*page.questTarget) page.questTarget[0]=0;
            else if(*q->id && q->state<3 && !hub.waiting){
                page.questAction=q->state;
                Q_strncpyz(page.questTarget,q->id,sizeof(page.questTarget));
                JournalFrame();
            }
        }
    } else if (Page("!faction")) {
        if(Hit(215,239,253,26)){page.factionList=!page.factionList;page.confirm=0;return;}
        page.factionList=0;
        if (Hit(477,239,109,26)) FactionRun();
    } else if (Page("!editor")) EditorClick();
}
static void DrawForm(void) {
    if (Page("!trade") && page.pickAfterTrade && !hub.waiting && !*hub.readLater) {
        page.pickAfterTrade=qfalse;
        page.itemPick=qtrue;
        page.status[0]=0;
        page.playerPick=page.confirm=0;
        InventoryLoad(0);
        return;
    }
    if(Page("!mail") || Page("!trade")) Button(453,86,133,page.playerPick?"Back to draft":"Choose player",qfalse);
    if(page.playerPick){PlayerPicker(qtrue);return;}
    if (Page("!login") && hub.count) {
        Paint(216,145,.54f,mint,"You are signed in.");
        Button(216,191,172,page.confirm?"Confirm logout":"Log out",page.confirm);
    } else if (Page("!login")) {
        Field(0,121,"Username",qfalse);
        Field(1,149,"Password",qtrue);
        Field(2,177,"Security code",qtrue);
        Button(216,228,175,"Log in",qfalse);
        Button(406,228,180,page.confirm?"Confirm registration":"Register",page.confirm);
        Paragraph(216,273,360,5,"Use a unique game password. Login uses the normal game connection. Server operators can log commands. Leave the security code empty if it is not required.",muted);
    } else if (Page("!mail")) {
        Field(0,121,"Player slot",qfalse);
        Field(1,149,"Message",qfalse);
        CG_LmdLabel(215,182,242,PlayerLabel(page.input[0]),mint);
        Button(470,180,116,"Send tell",qfalse);
        for (int i=0;i<6 && page.messageCount>page.scroll+i;i++)
            Paragraph(215,382-i*34,364,2,page.messages[page.messageCount-1-page.scroll-i],colorWhite);
        if (!page.messageCount) Paragraph(216,222,364,3,"Use Choose player or enter a slot. Server operators can see tells.",muted);
    } else if (Page("!trade")) {
        Field(0,121,"Player slot",qfalse);
        Field(1,149,"Credits offered",qfalse);
        CG_LmdLabel(215,179,112,"Item offered",colorWhite);
        Button(329,177,200,page.pickAfterTrade?"Cancel loading":*page.itemLabel?page.itemLabel:*page.input[2]?va("Item #%s",page.input[2]):"Choose item",qfalse);
        if (*page.input[2]) Button(532,177,54,"Clear",qfalse);
        if(!page.revision && hub.lines && Q_stristr(hub.output[0],"Trading is unavailable"))
            CG_LmdLabel(216,211,367,"Trading unavailable. Check your status and permissions.",gold);
        else Button(215,210,120,page.confirm==-1?"Confirm send":"Send offer",page.confirm==-1);
        if(page.revision){
            Button(340,210,120,page.confirm>0?"Confirm offer":page.accepted?"Accepted":"Accept",qtrue);
            Button(465,210,120,"Cancel",qfalse);
        }
        if (page.revision) {
            ClipText(216,247,367,va("Offer %d    Slot %d    %s",page.revision,page.peer,PlayerLabel(va("%d",page.peer))),gold);
            for(int side=0;side<2;side++){
                int x=215+side*188;
                CG_FillRect(x,269,183,120,card);
                CG_LmdLabel(x+7,274,169,side?"Receive":"Give",gold);
                CG_LmdLabel(x+7,294,169,va("%d credits",side?page.take:page.give),colorWhite);
                const char *item=side?page.incoming:page.outgoing;
                Paragraph(x+7,314,169,3,*item?item:"No item",muted);
                int approved=side?page.otherAccepted:page.accepted;
                CG_LmdLabel(x+7,369,169,approved?"Accepted":"Awaiting approval",approved?mint:gold);
            }
        } else {
            CG_LmdLabel(216,250,365,PlayerLabel(page.input[0]),mint);
            CG_LmdLabel(216,282,365,"Offer credits, one transferable item stack, or both.",colorWhite);
            CG_LmdLabel(216,308,365,"Both players review and accept the same offer.",muted);
            CG_LmdLabel(216,331,365,"Any change resets both approvals.",muted);
            if (hub.noReply) CG_LmdLabel(216,367,365,"No server reply. Reopen Trading to check your offer.",gold);
        }
    } else if (Page("!journal")) JournalDraw();
    else if (Page("!faction")) {
        int i=page.mode;
        Button(480,86,106,"My factions",qfalse);
        Field(0,121,"Faction",qfalse);
        if (!*factions[i].one && *page.input[0]) {
            const int tabs[]={0,1,2,11};
            for (int k=0;k<4;k++) Button(215+k*93,157,91,factions[tabs[k]].title,i==tabs[k]);
            CG_LmdLabel(218,191,360,i==1?"Select a member to prepare a rank change.":"Use the dropdown for member, rank and news actions.",muted);
        } else if (!*factions[i].one) {
            CG_LmdLabel(218,160,358,"Select a membership below or enter a faction name.",muted);
            CG_LmdLabel(218,184,358,"Choose an action from the dropdown.",muted);
        }
        const char *names[]={factions[i].one,factions[i].two,factions[i].three};
        page.fields=1;
        for (int k=0;k<3 && *names[k];k++) { Field(k+1,149+k*28,names[k],qfalse); page.fields++; }
        if (page.field>=page.fields) page.field=0;
        Button(215,239,253,va("Actions    /    %s    v",factions[i].title),page.factionList);
        Button(477,239,109,page.confirm?"Confirm":i==0?"View info":i==1?"List members":i==2?"List ranks":i==11?"List news":i==12?"Read news":factions[i].title,page.confirm);
        if(page.factionList){
            for(int j=0;j<ARRAY_LEN(factions);j++){
                int x=215+j%3*124,y=269+j/3*24;
                CG_FillRect(x,y,122,23,Hit(x,y,122,23)?focus:card);
                CG_LmdLabel(x+4,y+2,114,factions[j].title,page.mode==j?gold:colorWhite);
            }
        } else if (page.membershipView) {
            if (!page.membershipCount) CG_LmdLabel(218,275,359,hub.waiting || *hub.readLater?"Loading memberships...":
                hub.noReply?"No reply. Click My factions to retry.":!hub.count?"Log in to see memberships.":"No memberships found. Use Join invitation to accept an invite.",muted);
            for (int j=0;j<8 && j+page.scroll<page.membershipCount;j++) {
                int y=269+j*18;
                CG_FillRect(215,y,371,18,Hit(215,y,371,18)?focus:card);
                CG_LmdLabel(222,y,320,page.memberships[j+page.scroll],gold);
                CG_LmdLabel(560,y,16,">",mint);
            }
        } else if (i==1 && page.rosterCount) {
            CG_LmdLabel(221,269,120,"Player",gold);
            CG_LmdLabel(346,269,123,"Account",gold);
            CG_LmdLabel(474,269,109,"Rank",gold);
            for (int j=0;j<7 && j+page.scroll<page.rosterCount;j++) {
                int k=j+page.scroll,y=288+18*j;
                CG_FillRect(215,y,371,18,Hit(215,y,371,18)?focus:card);
                CG_LmdLabel(221,y,120,page.roster[k].name,colorWhite);
                CG_LmdLabel(346,y,123,page.roster[k].user,muted);
                CG_LmdLabel(474,y,109,page.roster[k].rank,mint);
            }
        } else if (hub.waiting || *hub.readLater || hub.noReply)
            CG_LmdLabel(216,274,365,hub.noReply?"No server reply. Check before repeating a change.":"Waiting for server...",muted);
        else for (int j=0;j<8 && j+page.scroll<hub.lines;j++)
            CG_LmdLabel(216,269+j*18,365,hub.output[j+page.scroll],colorWhite);
    } else if (Page("!editor")) {
        Field(0,121,"Entity ID",qfalse);
        Field(1,149,"Key",qfalse);
        Field(2,177,"Value",qfalse);
        EditorDraw();
    } else if (Page("!favorites")) {
        char value[256];
        for (int i=0;i<8;i++) {
            trap->Cvar_VariableStringBuffer(va("cg_lmdFavorite%d",i+1),value,sizeof(value));
            Button(215,122+i*35,331,page.confirm==i+1?"Click again to place at crosshair":*value?value:"Empty",page.confirm==i+1);
            Button(552,122+i*35,34,"X",qfalse);
        }
    }
    if (*page.status) ClipText(165,426,310,page.status,gold);
    else if (hub.lines && !Page("!faction")) ClipText(165,426,310,hub.output[hub.lines-1],muted);
}
