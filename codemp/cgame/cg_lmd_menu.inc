// Shared by the dashboard, achievement book and brush browser.
static struct {
    qhandle_t panel, banner, heading, body, button, cursor, buttonBack;
    sfxHandle_t backSound;
} lmdStyle;

void CG_LmdMenuInit(void) {
    lmdStyle.buttonBack=trap->R_RegisterShaderNoMip("gfx/menus/menu_buttonback");
    lmdStyle.backSound=trap->S_RegisterSound("sound/interface/esc.wav");
    lmdStyle.cursor=trap->R_RegisterShaderNoMip("cursor");
    lmdStyle.panel=trap->R_RegisterShaderNoMip("gfx/menus/menu_box_ingame");
    lmdStyle.banner=trap->R_RegisterShaderNoMip("gfx/menus/menu_blendbox");
    lmdStyle.heading=trap->R_RegisterFont("anewhope");
    lmdStyle.body=trap->R_RegisterFont("arialnb");
    lmdStyle.button=trap->R_RegisterFont("ergoec");
}

void CG_LmdCursor(void) {
    trap->R_SetColor(NULL);
    CG_DrawPic(cgs.cursorX,cgs.cursorY,42*cgs.widthRatioCoef,42,lmdStyle.cursor);
}

static void CenterText(int x,int y,const char *label,int font,float scale,const float *color) {
    int w=trap->R_Font_StrLenPixels(label,font,scale);
    trap->R_Font_DrawString(x-w/2,y,label,color,font,-1,scale);
}

static void CG_LmdFrame(int x,int y,int w,int h,const char *title) {
    trap->R_SetColor(NULL);
    CG_DrawPic(x,y,w,h,lmdStyle.panel);
    CG_DrawPic(x+18,y+6,w-36,28,lmdStyle.banner);
    CenterText(x+w/2,y+8,title,lmdStyle.heading,.9f,colorWhite);
}

void CG_LmdHeading(int x,int y,const char *text) {
    trap->R_Font_DrawString(x,y,text,mint,lmdStyle.heading,-1,.74f);
}

void CG_LmdLabel(int x,int y,int width,const char *text,const float *color) {
    float scale=1;
    int w=trap->R_Font_StrLenPixels(text,lmdStyle.body,scale);
    if (w>width) scale=(float)width/w;
    trap->R_Font_DrawString(x,y,text,color,lmdStyle.body,-1,scale);
}

void CG_LmdButton(int x,int y,int w,const char *label) {
    qboolean over=Hit(x,y,w,26);
    CG_FillRect(x,y,w,26,over?focus:card);
    CG_DrawRect(x,y,w,26,1,over?colorWhite:gold);
    int width=trap->R_Font_StrLenPixels(label,lmdStyle.button,.8f);
    float scale=width>w-10?.8f*(w-10)/width:.8f;
    CenterText(x+w/2,y+3+(int)(10*(.8f-scale)),label,lmdStyle.button,scale,over?colorWhite:gold);
}

// Match ingame_player2.menu: the stock 110x32 frame only shows on focus.
static qboolean FooterButton(int x,int y,const char *label,qboolean draw) {
    qboolean over=Hit(x,y,110,32);
    if (draw) {
        trap->R_SetColor(NULL);
        if (over) CG_DrawPic(x,y,110,32,lmdStyle.buttonBack);
        int width=trap->R_Font_StrLenPixels(label,lmdStyle.button,.9f);
        trap->R_Font_DrawString(x+55-width/2,y+2,label,over?colorWhite:gold,
            lmdStyle.button|STYLE_DROPSHADOW,-1,.9f);
    }
    return over;
}

lmdFooterAction_t CG_LmdFooter(lmdFooterLayout_t layout,qboolean draw) {
    int x=layout==LMD_PAGE?45:100;
    int y=layout==LMD_PREVIEW?417:420;
    lmdFooterAction_t action=LMD_NONE;
    if (FooterButton(x,y,"BACK",draw)) action=LMD_BACK;
    if (FooterButton(530-x,y,"RESUME",draw)) action=LMD_RESUME;
    if (!draw && (action==LMD_BACK || action==LMD_RESUME))
        trap->S_StartLocalSound(lmdStyle.backSound,CHAN_LOCAL_SOUND);
    return action;
}

void CG_LmdPageFrame(const char *title) {
    CG_LmdFrame(28,16,584,448,title);
    CG_LmdFooter(LMD_PAGE,qtrue);
}

// The sidebar opens one group at a time.
static const struct { const char *name; const char *links[9]; } groups[]={
    {"Character",{"Login","Characters","Statistics","Skills","Special skills","Inventory","Stash"}},
    {"Progress",{"Achievements","Journal","HiRuns","AP leaderboard","Profiles","Bounties","My permissions"}},
    {"Social",{"Messages","Trading","Friends","Factions","Manage faction","Players","Admins"}},
    {"Entity Modding",{"Builder mode","Brush browser","Editor","Inspect entity","Map entities","Models","Shaders"}}
};
#define GROUPS ((int)ARRAY_LEN(groups))
static int GroupLink(int group,int slot) {
    const char *name=groups[group].links[slot];
    for (int i=0;i<ACTIONS;i++)
        if (!strcmp(name,actions[i].title) && (!actions[i].permission || (hub.mask&actions[i].permission))) return i;
    return -1;
}

static void RevealAction(int index) {
    hub.section=-1;
    for (int g=0;g<GROUPS;g++)
        for (int j=0;groups[g].links[j];j++)
            if (index==GroupLink(g,j)) { hub.section=g; return; }
}

// Headers use negative indices. Four headings, up to eight links and
// Settings fit without scrolling even with all builder permissions.
static int Sidebar(int *ids) {
    int n=0;
    for (int g=0;g<GROUPS;g++) {
        ids[n++]=-g-1;
        if (hub.section!=g) continue;
        for (int j=0;groups[g].links[j];j++) {
            int k=GroupLink(g,j);
            if (k>=0) ids[n++]=k;
        }
    }
    ids[n++]=ACTIONS-1;
    return n;
}

static void GroupTitle(int g,int x,int y,int w,int h,qboolean open) {
    qboolean over=Hit(x,y,w,h);
    CG_FillRect(x,y,w,h-1,over?focus:card);
    CG_LmdLabel(x+5,y+(h-18)/2,w-28,groups[g].name,over?colorWhite:gold);
    CG_FillRect(x+w-18,y+h/2,9,1,over?colorWhite:gold);
    if (!open) CG_FillRect(x+w-14,y+h/2-4,1,9,over?colorWhite:gold);
}

// A child owns mouse input temporarily. No new server request is needed
// to restore the previous selection, scroll position and cursor.
qboolean CG_LmdSuspend(void) {
    if (!hub.open || hub.suspended) return qfalse;
    if (Page("!login")) memset(page.input,0,sizeof(page.input));
    hub.returnX=cgs.cursorX;
    hub.returnY=cgs.cursorY;
    hub.suspended=qtrue;
    hub.achDeadline=hub.pageReady=0;
    trap->Key_SetCatcher(trap->Key_GetCatcher()&~KEYCATCH_CGAME);
    return qtrue;
}
void CG_LmdReturn(void) {
    if (!hub.suspended) return;
    hub.suspended=qfalse;
    cgs.cursorX=hub.returnX;
    cgs.cursorY=hub.returnY;
    trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
}

static void SelectAction(int index);
qboolean CG_PanelBack(void) {
    if (!hub.open || hub.suspended) return qfalse;
    trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
    if (InspectBack() || StudioBack() || CatalogBack()) return qtrue;
    if((hub.selected==10 || Page("sskills")) && hub.pending){hub.pending=0;return qtrue;}
    if(page.itemPick){page.itemPick=qfalse;hub.waiting=hub.capturing=qfalse;hub.lines=0;return qtrue;}
    if(page.playerPick){page.playerPick=0;return qtrue;}
    if(Page("!journal") && !page.questList){page.questList=qtrue;page.status[0]=0;return qtrue;}
    if (Page("funcs")) {
        if (CG_BrushBack()) return qtrue;
        CG_BrushBrowserClose();
    }
    if (hub.builderAssets) {
        hub.builderAssets=qfalse;
        hub.selected=17;
        RevealAction(hub.selected);
        page.fields=3;
        BuilderStart(qfalse);
    } else if (Page("!editor") && page.mode) {
        if (BuilderPending()) BuilderReset();
        else BuilderExit();
    } else if (hub.fromFavorite) {
        SelectAction(18);
    } else if (Page("skills") && hub.path[0]) {
        char *last=hub.path;
        for (char *p=hub.path;*p;p++) if (*p==' ' && p[1]=='"') last=p;
        *last=0;
        hub.pending=0;
        Request(va("skills%s",hub.path));
    } else if (hub.runDetail || (hub.selected==3 && hub.pending)) {
        SelectAction(hub.selected);
    } else {
        qboolean escape=hub.fromEscape;
        CG_PanelClose();
        if (escape) trap->OpenUIMenu(UIMENU_INGAME);
    }
    return qtrue;
}
