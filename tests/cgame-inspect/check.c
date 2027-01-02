#include "cg_local.h"
#include "ui/keycodes.h"
#include "ui/ui_public.h"
#define CHECK(c) do{if(!(c)){fprintf(stderr,"failed at %d: %s\n",__LINE__,#c);exit(1);}}while(0)
static cgameImport_t imports;
cgameImport_t *trap=&imports;
cgs_t cgs;
cg_t cg;
bgLoadedAnim_t bgAllAnims[MAX_ANIM_FILES];
static struct {int lastRequest,profileSlot,pending; char profileName[64];} hub;
static const char *args[30];
static int argc,models,clean,attachments,animations,renders;
static int source,copy,left,right;
static char sent[80];
static int Count(void){return argc;}
const char *CG_Argv(int n){return n<argc?args[n]:"";}
static void Send(const char *s){snprintf(sent,sizeof(sent),"%s",s);}
static void Duplicate(void *a,void **b){CHECK(a==&source && !*b);*b=&copy;models++;}
static void Clean(void **a){CHECK(*a==&copy);*a=NULL;clean++;}
static qboolean Have(void *a){return a?qtrue:qfalse;}
static qboolean Has(void *a,int i){return qfalse;}
static void Attach(void *src,int from,void *dst,int to){
    CHECK(dst==&copy && from==0 && ((src==&left && to==1)||(src==&right && to==2)));attachments++;
}
static qboolean Animate(void *g,int i,const char *b,int first,int end,int flags,float speed,int t,float frame,int blend){
    CHECK(g==&copy && first==10 && end==40 && speed==1);animations++;return qtrue;
}
static void Scene(const refdef_t *r){CHECK(r->width==468 && r->height==604 && r->rdflags==RDF_NOWORLDMODEL);renders++;}
static void Entity(const refEntity_t *r){CHECK(r->ghoul2==&copy);}
static void Light(const vec3_t org,float a,float b,float c,float d){}
static void Clear(void){}
static void Color(const float *c){}
static qhandle_t Shader(const char *s){return 1;}
static char *Fmt(const char *fmt,...){
    static char buf[1024];va_list ap;va_start(ap,fmt);vsnprintf(buf,sizeof(buf),fmt,ap);va_end(ap);return buf;
}
static int Hit(int x,int y,int w,int h){return cgs.cursorX>=x&&cgs.cursorX<x+w&&cgs.cursorY>=y&&cgs.cursorY<y+h;}
#define PANEL_COMMAND_GAP 1250
#define Info_ValueForKey(a,b) "1"
#define Q_strncpyz(a,b,n) snprintf(a,n,"%s",b)
#define Com_sprintf snprintf
#define va Fmt
#define CG_LmdLabel(...)
#define CG_LmdPageFrame(...)
#define CG_LmdButton(...)
#define CG_FillRect(...)
#define CG_DrawRect(...)
#define CG_DrawPic(...)
#define CenterText(...)
#define CG_LmdCursor()
#define SelectAction(...)
#define CG_LmdFooter(...) LMD_NONE
#define CG_PanelBack() qtrue
#define CG_PanelClose() InspectClose()
#define Request Send
#define VectorCopy(a,b) memcpy(b,a,sizeof(vec3_t))
#define VectorSet(v,x,y,z) do{(v)[0]=x;(v)[1]=y;(v)[2]=z;}while(0)
#define AxisClear(a) ((void)0)
#define AnglesToAxis(a,b) ((void)0)
#include "cg_inspect.inc"
int main(void){
    imports.Cmd_Argc=Count;imports.SendClientCommand=Send;imports.G2API_DuplicateGhoul2Instance=Duplicate;
    imports.G2API_CleanGhoul2Models=Clean;imports.G2_HaveWeGhoul2Models=Have;imports.G2API_HasGhoul2ModelOnIndex=Has;
    imports.G2API_CopySpecificGhoul2Model=Attach;imports.G2API_SetBoneAnim=Animate;
    imports.R_ClearScene=Clear;imports.R_AddRefEntityToScene=Entity;imports.R_AddLightToScene=Light;
    imports.R_RenderScene=Scene;imports.R_SetColor=Color;imports.R_RegisterShaderNoMip=Shader;
    static animation_t anim[BOTH_STAND2+1];bgAllAnims[0].anims=anim;
    anim[BOTH_STAND2].firstFrame=10;anim[BOTH_STAND2].numFrames=30;anim[BOTH_STAND2].frameLerp=50;
    cgs.screenXScale=cgs.screenYScale=2;
    clientInfo_t *ci=&cgs.clientinfo[2];ci->infoValid=qtrue;ci->ghoul2Model=&source;
    ci->ghoul2Weapons[0]=&left;ci->ghoul2Weapons[1]=&right;strcpy(ci->name,"Test");
    InspectOpen(2);cg.time=1500;InspectDraw();
    CHECK(!strcmp(sent,"ach inspect 2 0 1")&&models==1&&attachments==2&&animations==3);
    const char *header[]={"lmdpanel","inspect","1","2","10","0","90","30","20","12","4"};
    for(int i=0;i<11;i++)args[i]=header[i];argc=11;InspectReceive("inspect");
    CHECK(inspection.count==10&&inspection.stats[3]==12);
    const char *medal[]={"2","10","5","win","Dueling","Master","Win duels"};
    for(int k=0;k<3;k++)memcpy(&args[5+7*k],medal,sizeof(medal));
    argc=26;args[4]="3";InspectReceive("medals");CHECK(!inspection.rows);
    args[4]="0";args[8]="../bad";InspectReceive("medals");CHECK(!inspection.rows);
    args[8]="win";InspectReceive("medals");args[4]="3";InspectReceive("medals");args[4]="6";InspectReceive("medals");
    CHECK(inspection.rows==9&&!inspection.status[0]);InspectDraw();
    cgs.cursorX=440;cgs.cursorY=150;InspectKey(A_MOUSE1,qtrue);CHECK(inspection.drag);InspectRotate(425);CHECK(inspection.yaw==245);
    InspectKey(A_MOUSE1,qfalse);CHECK(!inspection.drag);
    InspectKey(A_MWHEELDOWN,qtrue);CHECK(inspection.page==1);
    cg.time=3000;InspectDraw();CHECK(!strcmp(sent,"ach inspect 2 1 2"));
    for(int i=0;i<11;i++)args[i]=header[i];argc=11;InspectReceive("inspect");CHECK(!inspection.received);
    args[2]="2";args[5]="1";InspectReceive("inspect");
    args[4]="0";argc=12;memcpy(&args[5],medal,sizeof(medal));InspectReceive("medals");
    CHECK(inspection.rows==1&&!inspection.deadline);
    ci->deferred=qtrue;InspectDraw();CHECK(renders==3);ci->deferred=qfalse;
    strcpy(ci->skinName,"new");InspectDraw();CHECK(models==2&&clean==1&&renders==4);
    strcpy(ci->name,"replacement");InspectDraw();CHECK(!inspection.open&&clean==2);
    return 0;
}
