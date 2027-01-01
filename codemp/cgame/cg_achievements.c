// Account state is owned by jampgame. This overlay only displays server rows.
#include "cg_local.h"
#include "ui/keycodes.h"
#include <time.h>

#define ACH_MAX 192
#define VISIBLE 6
#define CATEGORIES 14
typedef struct {
    char id[32], title[48], text[96], category[20], icon[32];
    int goal, progress, date, flags, rarity, ap, credits;
    qhandle_t shader;
    qboolean known;
} achievement_t;
static struct {
    achievement_t items[ACH_MAX];
    char cats[CATEGORIES][20], query[32];
    int version, total, received, catCount, category, filter, top, count;
    int order[ACH_MAX], done, ap, selected;
    qboolean active, hello, focus, ready;
    struct { achievement_t row; int credits; } notices[16];
    int head, queued, start;
} book;
static vec4_t bg={.02f,.04f,.16f,.9f}, card={.02f,.04f,.32f,.55f};
static vec4_t focus={.23f,.32f,.76f,.72f}, muted={.74f,.74f,1,1};
static vec4_t gold={1,.682f,0,1}, mint={.549f,.854f,1,1}, shade={0,0,.13f,.67f};
static vec4_t rarity[6]={{.85f,.88f,.93f,1},{.45f,.94f,.52f,1},{.32f,.68f,1,1},
    {.80f,.53f,1,1},{1,.74f,.25f,1},{1,.37f,.37f,1}};
static const char *names[]={"Common","Uncommon","Rare","Epic","Legendary","Mythic"};
static const char *filters[]={"All","Open","Earned","Tracked"};
static int ClampInt(int n,int lo,int hi) {return n<lo?lo:n>hi?hi:n;}
static qboolean Inside(int x,int y,int w,int h) {
    return cgs.cursorX>=x && cgs.cursorX<x+w && cgs.cursorY>=y && cgs.cursorY<y+h;
}
static void Text(float x,float y,float scale,vec4_t color,const char *s) {
    CG_Text_Paint(x,y,scale,color,s,0,0,0,FONT_MEDIUM);
}
static void Label(int x,int y,int width,vec4_t color,const char *s) {
    char buf[128];
    Q_strncpyz(buf,s,sizeof(buf));
    int len=strlen(buf);
    while (len>3 && CG_Text_Width(buf,.60f,FONT_MEDIUM)>width) buf[--len]=0;
    if (len>=3 && len<(int)strlen(s)) memcpy(buf+len-3,"...",3);
    Text(x,y,.60f,color,buf);
}
static void Bar(float x,float y,float w,int n,int total,vec4_t color) {
    CG_FillRect(x,y,w,3,shade);
    if (total>0 && n>0) CG_FillRect(x,y,w*((float)n/total),3,color);
}
static qboolean Contains(const char *s,const char *q) {
    int len=strlen(q);
    if (!len) return qtrue;
    while (*s) if (!Q_stricmpn(s++,q,len)) return qtrue;
    return qfalse;
}
static qboolean Token(const char *s) {
    if (!*s) return qfalse;
    for (;*s;s++) if ((*s<'a'||*s>'z') && (*s<'0'||*s>'9') && *s!='_') return qfalse;
    return qtrue;
}
static void Filter(void) {
    book.count=book.done=book.ap=0;
    for (int i=0;i<book.total;i++) {
        achievement_t *r=&book.items[i];
        if (!r->known) continue;
        if (r->date) { book.done++; book.ap+=r->ap; }
        if (book.category && strcmp(book.cats[book.category],r->category)) continue;
        if ((book.filter==1 && r->date) || (book.filter==2 && !r->date) ||
            (book.filter==3 && !(r->flags&2))) continue;
        if (!Contains(r->title,book.query) && !Contains(r->text,book.query)) continue;
        book.order[book.count++]=i;
    }
    book.top=ClampInt(book.top,0,book.count>VISIBLE?book.count-VISIBLE:0);
}
void CG_AchClose(void) {
    if (book.active) trap->Key_SetCatcher(trap->Key_GetCatcher()&~KEYCATCH_CGAME);
    book.active=qfalse;
    book.focus=qfalse;
}
qboolean CG_AchBack(void) {
    if (!book.active) return qfalse;
    CG_AchClose();
    CG_LmdReturn();
    return qtrue;
}
void CG_AchReset(void) {
    CG_AchClose();
    memset(&book,0,sizeof(book));
    book.selected=-1;
    book.catCount=1;
    Q_strncpyz(book.cats[0],"All categories",sizeof(book.cats[0]));
}
void CG_AchCommand(void) {
    char op[16];
    Q_strncpyz(op,CG_Argv(1),sizeof(op));
    if (!strcmp(op,"reset")) {
        CG_PanelReset();
        CG_AchReset();
        book.hello=qtrue;
    } else if (!strcmp(op,"begin")) {
        int count=atoi(CG_Argv(3));
        if (count<=0 || count>ACH_MAX) return;
        book.version=atoi(CG_Argv(2));
        book.total=count;
        book.ready=qfalse;
        book.catCount=1;
        book.top=book.category=book.filter=0;
        book.received=0;
        book.selected=-1;
        book.query[0]=0;
        memset(book.items,0,sizeof(book.items));
        Filter();
    } else if (!strcmp(op,"open")) {
        if (book.active) { CG_AchBack(); return; }
        if (cg.demoPlayback || !book.total || (trap->Key_GetCatcher()&KEYCATCH_UI)) return;
        CG_LmdSuspend();
        if (trap->Key_GetCatcher()&KEYCATCH_CGAME) return;
        book.active=qtrue;
        cgs.cursorX=320;
        cgs.cursorY=240;
        trap->Key_SetCatcher(trap->Key_GetCatcher()|KEYCATCH_CGAME);
    } else if (!strcmp(op,"end")) {
        if (book.version!=atoi(CG_Argv(2))) return;
        book.ready=(book.received==book.total);
        if (!book.ready) {
            CG_AchBack();
            trap->SendClientCommand("ach hello 1 panel1 dlg1 res1 res2 res3 res4");
            Com_Printf("Achievement sync incomplete. Reopen /ach to retry.\n");
        }
    } else if (!strcmp(op,"row") && trap->Cmd_Argc()==18) {
        int i=atoi(CG_Argv(3));
        if (i<0 || i>=ACH_MAX || (book.total && (i>=book.total || book.version!=atoi(CG_Argv(2))))) return;
        achievement_t r={0};
        Q_strncpyz(r.id,CG_Argv(4),sizeof(r.id));
        r.goal=ClampInt(atoi(CG_Argv(6)),0,100000000);
        r.progress=ClampInt(atoi(CG_Argv(5)),0,r.goal);
        r.date=atoi(CG_Argv(7));
        r.flags=atoi(CG_Argv(8));
        r.rarity=ClampInt(atoi(CG_Argv(9)),0,5);
        r.ap=ClampInt(atoi(CG_Argv(10)),0,10000);
        r.credits=ClampInt(atoi(CG_Argv(11)),0,100000000);
        int notice=atoi(CG_Argv(12));
        Q_strncpyz(r.icon,CG_Argv(14),sizeof(r.icon));
        Q_strncpyz(r.category,CG_Argv(15),sizeof(r.category));
        Q_strncpyz(r.title,CG_Argv(16),sizeof(r.title));
        Q_strncpyz(r.text,CG_Argv(17),sizeof(r.text));
        if (!Token(r.id) || !Token(r.icon)) return;
        r.known=qtrue;
        if (!book.items[i].known) book.received++;
        if (!strcmp(book.items[i].icon,r.icon)) r.shader=book.items[i].shader;
        book.items[i]=r;
        int k;
        for (k=1;k<book.catCount;k++) if (!strcmp(book.cats[k],r.category)) break;
        if (k==book.catCount && k<CATEGORIES) {
            Q_strncpyz(book.cats[k],r.category,sizeof(book.cats[k]));
            book.catCount++;
        }
        if (notice && r.date && cg_achievementNotifications.integer && book.queued<16) {
            int n=(book.head+book.queued++)%16;
            book.notices[n].row=r;
            book.notices[n].credits=notice==2?r.credits:0;
        }
        Filter();
    }
}

qboolean CG_AchMouse(int x,int y) {
    if (!book.active) return qfalse;
    cgs.cursorX=ClampInt(cgs.cursorX+x,0,639);
    cgs.cursorY=ClampInt(cgs.cursorY+y,0,479);
    return qtrue;
}
static void Track(achievement_t *r) {
    if (!r->known || r->date || !r->goal || !Token(r->id)) return;
    trap->SendClientCommand(va("ach %s %s",(r->flags&2)?"untrack":"track",r->id));
}
qboolean CG_AchKey(int key,qboolean down) {
    if (!book.active) return qfalse;
    if (!down) return qtrue;
    int len=strlen(book.query);
    if (key&K_CHAR_FLAG) {
        int ch=key&255;
        if (book.focus && ch>=32 && ch<127 && ch!='^' && len<27) {
            book.query[len]=ch; book.query[len+1]=0;
            book.top=0; Filter();
        }
        return qtrue;
    }
    if (key==A_ESCAPE || key==A_MOUSE2) CG_AchBack();
    else if (key==A_BACKSPACE && book.focus && len) {
        book.query[len-1]=0; book.top=0; Filter();
    } else if (key==A_MWHEELDOWN || key==A_CURSOR_DOWN || key==A_MWHEELUP || key==A_CURSOR_UP) {
        book.top+=(key==A_MWHEELDOWN || key==A_CURSOR_DOWN)?1:-1;
        Filter();
    } else if (key==A_MOUSE1) {
        book.focus=Inside(184,85,204,22);
        lmdFooterAction_t action=CG_LmdFooter(LMD_PAGE,qfalse);
        if (action==LMD_BACK) CG_AchBack();
        else if (action==LMD_RESUME) { CG_AchClose(); CG_PanelClose(); }
        else if (Inside(480,386,108,26) && book.selected>=0) Track(&book.items[book.selected]);
        else if (Inside(45,115,126,20*book.catCount)) {
            book.category=((int)cgs.cursorY-115)/20; book.top=0; Filter();
        } else if (Inside(394,85,200,22)) {
            book.filter=((int)cgs.cursorX-394)/50; book.top=0; Filter();
        } else if (Inside(184,115,410,44*VISIBLE)) {
            int k=book.top+((int)cgs.cursorY-115)/44;
            if (k<book.count) {
                book.selected=book.order[k];
                if (cgs.cursorX>=541) Track(&book.items[book.selected]);
            }
        }
    }
    return qtrue;
}

static void Medal(achievement_t *r,float x,float y,float size) {
    vec4_t *col=r->date?&rarity[r->rarity]:&muted;
    if (!r->shader) r->shader=trap->R_RegisterShaderNoMip(va("gfx/achievements/%s",r->icon));
    if (r->shader) {
        trap->R_SetColor(*col);
        CG_DrawPic(x,y,size,size,r->shader);
        trap->R_SetColor(NULL);
    } else {
        CG_DrawRect(x,y,size,size,1,*col);
        Text(x+size*.3f,y+size*.18f,.65f,*col,r->goal?va("%d",r->rarity+1):"?");
    }
}
static void Menu(void) {
    CG_LmdPageFrame("ACHIEVEMENTS");
    Text(185,59,.63f,gold,va("%d AP",book.ap));
    Text(278,59,.63f,colorWhite,va("%d / %d earned",book.done,book.total));
    Bar(409,66,180,book.done,book.total,mint);
    CG_LmdHeading(48,87,"CATEGORY");
    CG_FillRect(184,85,204,22,book.focus?focus:card);
    Label(190,89,196,book.focus?colorWhite:muted,book.query[0]?book.query:book.focus?"Type to search...":"Search achievements");
    for (int i=0;i<4;i++) {
        int x=394+i*50;
        CG_FillRect(x,85,49,22,book.filter==i || Inside(x,85,49,22)?focus:card);
        Text(x+5,89,.56f,book.filter==i?mint:colorWhite,filters[i]);
    }
    for (int i=0;i<book.catCount;i++) {
        int y=115+i*20;
        if (book.category==i || Inside(45,y,126,20)) CG_FillRect(45,y,126,19,focus);
        if (book.category==i) CG_FillRect(45,y,2,19,mint);
        CG_LmdLabel(52,y,111,book.cats[i],book.category==i?gold:muted);
    }
    if (!book.count) Text(196,138,.59f,muted,book.ready?"No matching achievements.":"Loading achievements...");
    for (int k=0;k<VISIBLE && k+book.top<book.count;k++) {
        int index=book.order[book.top+k], y=115+k*44;
        achievement_t *r=&book.items[index];
        CG_FillRect(184,y,410,41,Inside(184,y,410,41)||book.selected==index?focus:card);
        CG_FillRect(184,y,2,41,rarity[r->rarity]);
        Medal(r,194,y+7,27);
        Label(231,y+2,208,colorWhite,r->title);
        Label(231,y+17,215,muted,r->text);
        if (r->goal) {
            Bar(231,y+34,209,r->progress,r->goal,mint);
            Label(450,y+17,84,muted,va("%d / %d",r->progress,r->goal));
        }
        Label(450,y+2,84,rarity[r->rarity],va("%d AP",r->ap));
        Label(544,y+11,48,r->date?mint:gold,r->date?"Done":!r->goal?"?":r->flags&2?"Unpin":"Track");
    }
    if (book.count>VISIBLE) {
        float step=261.f/book.count;
        CG_FillRect(597,115+book.top*step,2,VISIBLE*step,mint);
    }
    CG_FillRect(46,385,548,30,card);
    if (book.selected>=0 && book.items[book.selected].known) {
        achievement_t *r=&book.items[book.selected];
        char date[32]="";
        if (r->date) {
            time_t stamp=r->date;
            struct tm *tm=localtime(&stamp);
            if (tm) strftime(date,sizeof(date),"%d %b %Y",tm);
        }
        Label(54,393,415,colorWhite,va("%s   /   %s   /   %d credits   %s %s",r->title,names[r->rarity],
            r->credits,r->date?((r->flags&4)?"Imported":"Earned"):"",date));
        if (r->goal && !r->date) CG_LmdButton(480,386,108,(r->flags&2)?"UNPIN":"PIN TO HUD");
    } else {
        Label(54,393,520,muted,book.ready?"Select a row for details. Pin up to three goals.  ESC to go back.":va("Synchronizing   %d / %d",book.received,book.total));
    }
    CG_LmdCursor();
}
static float trackerTop;
void CG_AchHudStart(float y) {
    trackerTop=y+10;
}
void CG_AchDraw(void) {
    if (!cg.snap) return;
    if (!book.hello && !cg.demoPlayback && !strcmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO),"lmdAch"),"1")) {
        CG_AchReset();
        book.hello=qtrue;
        trap->SendClientCommand("ach hello 1 panel1 dlg1 res1 res2 res3 res4");
    }
    if (book.active && !(trap->Key_GetCatcher()&KEYCATCH_CGAME)) { CG_AchClose(); CG_PanelClose(); }
    if (book.active) Menu();
    if (trap->Key_GetCatcher() || cg.showScores || cg.scoreBoardShowing) {
        return;
    }
    float scale=Com_Clamp(.65f,1.3f,cg_achievementScale.value);
    if (cg_achievementTracker.integer>0 && cg_draw2D.integer) {
        int remaining=cg_achievementTracker.integer==1?1:3;
        float y=cg_lmdGoalPosition.integer?116:trackerTop, w=166*scale, x=cg_lmdGoalPosition.integer?12:629-w;
        for (int i=0;i<ACH_MAX && remaining && y+28*scale<=345;i++) {
            achievement_t *r=&book.items[i];
            if (!r->known || !(r->flags&2) || r->date || !r->goal) continue;
            const char *score=va("%d/%d",r->progress,r->goal);
            float scoreWidth=CG_Text_Width(score,.65f*scale,FONT_MEDIUM);
            char title[48];
            Q_strncpyz(title,r->title,sizeof(title));
            int len=(int)strlen(title);
            while (len && CG_Text_Width(title,.65f*scale,FONT_MEDIUM)>w-scoreWidth-18*scale)
                title[--len]=0;
            CG_FillRect(x,y,w,28*scale,shade);
            Text(x+5*scale,y+2*scale,.65f*scale,colorWhite,title);
            Text(x+w-scoreWidth-5*scale,y+2*scale,.65f*scale,mint,score);
            Bar(x+5*scale,y+21*scale,w-10*scale,r->progress,r->goal,mint);
            y+=32*scale;
            remaining--;
        }
    }
    if (book.queued && cg_achievementNotifications.integer) {
        int duration=ClampInt(cg_achievementDuration.integer,1500,15000);
        if (!book.start) {
            book.start=cg.time;
            if (cg_achievementSound.integer) trap->S_StartLocalSound(trap->S_RegisterSound("sound/interface/secret_area.wav"),CHAN_LOCAL_SOUND);
        }
        int elapsed=cg.time-book.start;
        if (elapsed<0 || elapsed>=duration) {
            book.head=(book.head+1)%16; book.queued--; book.start=0;
            return;
        }
        float slide=Com_Clamp(0,1,(float)Q_min(elapsed,duration-elapsed)/220.f);
        float x=640-215*scale*slide,y=366;
        achievement_t *r=&book.notices[book.head].row;
        CG_FillRect(x,y,215*scale,61*scale,bg);
        CG_FillRect(x,y,2,61*scale,rarity[r->rarity]);
        Medal(r,x+8*scale,y+14*scale,31*scale);
        Text(x+46*scale,y+5*scale,.45f*scale,gold,"ACHIEVEMENT UNLOCKED");
        Text(x+46*scale,y+20*scale,.57f*scale,colorWhite,va("%.23s",r->title));
        int cr=book.notices[book.head].credits;
        Text(x+46*scale,y+40*scale,.48f*scale,mint,va("+%d AP    +%d credits",r->ap,cr));
    }
    trap->R_SetColor(NULL);
}
