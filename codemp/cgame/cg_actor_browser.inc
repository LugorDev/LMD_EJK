// Actor_Create takes a player directory and the suffix from model_<skin>.skin.
#define ACTOR_PAGE 12
static struct {
    qboolean open,skins;
    char names[2048][MAX_QPATH],filter[40];
    int count,visible,ids[2048],first;
    qhandle_t icon[2048];
} actors;
static qboolean ActorField(int k) {
    return palette.selected>=0 && !Q_stricmp(CAT_ENTRY.name,"lmd_actor") &&
        k>=0 && k<palette.fields && (!Q_stricmp(palette.pair[k].key,"model") || !Q_stricmp(palette.pair[k].key,"skin"));
}
static int ActorCompare(const void *a,const void *b) {
    return Q_stricmp((const char *)a,(const char *)b);
}
static void ActorFilter(void) {
    actors.visible=actors.first=0;
    for(int i=0;i<actors.count;i++)
        if(!*actors.filter || Q_stristr(actors.names[i],actors.filter))actors.ids[actors.visible++]=i;
}
static void ActorBrowse(qboolean skins) {
    static char list[131072];
    const char *model=CatalogValue("model");
    if(skins && (!BuilderPath(model) || strchr(model,'/') || strlen(model)>36)){
        CatalogNotice("Choose a player model first, then browse its skins.");return;
    }
    memset(&actors,0,sizeof(actors));
    actors.open=qtrue;actors.skins=skins;
    char path[MAX_QPATH];
    Com_sprintf(path,sizeof(path),skins?"models/players/%s":"models/players",model);
    int n=trap->FS_GetFileList(path,skins?".skin":"/",list,sizeof(list));
    char *next=list;
    for(int i=0;i<n && actors.count<ARRAY_LEN(actors.names);i++){
        char *name=next;
        int len=(int)strlen(name);
        next+=len+1;
        if(!len)continue;
        if(skins){
            if(len<=11 || Q_stricmpn(name,"model_",6) || Q_stricmp(name+len-5,".skin"))continue;
            name[len-5]=0;name+=6;
        }else if(name[len-1]=='/')name[--len]=0;
        if(!BuilderPath(name) || strchr(name,'/') || *name=='.' ||
           strlen(name)+(skins?strlen(model):7)+28>=MAX_QPATH)continue;
        if(!skins && trap->FS_Open(va("models/players/%s/model.glm",name),NULL,FS_READ)<=0)continue;
        Q_strncpyz(actors.names[actors.count++],name,MAX_QPATH);
    }
    qsort(actors.names,actors.count,sizeof(actors.names[0]),ActorCompare);
    int unique=0;
    for(int i=0;i<actors.count;i++){
        if(unique && !Q_stricmp(actors.names[i],actors.names[unique-1]))continue;
        if(i!=unique)Q_strncpyz(actors.names[unique],actors.names[i],MAX_QPATH);
        unique++;
    }
    actors.count=unique;
    ActorFilter();
}
static void ActorPage(int d) {
    actors.first=(int)Com_Clamp(0,ACTOR_PAGE*(Q_max(0,actors.visible-1)/ACTOR_PAGE),actors.first+d*ACTOR_PAGE);
}
static void ActorChoose(int row) {
    if(row<0 || row>=actors.visible)return;
    const char *name=actors.names[actors.ids[row]];
    if(!actors.skins && Q_stricmp(name,CatalogValue("model")))GuideSet("skin","");
    GuideSet(actors.skins?"skin":"model",name);
    actors.open=qfalse;
    CatalogNotice(actors.skins?"Skin selected.":"Model selected. Browse Skin or leave it blank for default.");
}
static void ActorKey(int key) {
    int len=(int)strlen(actors.filter);
    if(key==A_MWHEELDOWN || key==A_MWHEELUP)ActorPage(key==A_MWHEELDOWN?1:-1);
    else if(key==A_ENTER)ActorChoose(actors.first);
    else if(key==A_MOUSE1){
        if(Hit(38,420,104,26))actors.open=qfalse;
        else if(Hit(381,420,106,26))ActorPage(-1);
        else if(Hit(494,420,106,26))ActorPage(1);
        else if(Hit(492,57,108,26)){actors.filter[0]=0;ActorFilter();}
        else for(int i=0;i<ACTOR_PAGE;i++)if(Hit(38+142*(i%4),94+105*(i/4),136,99)){
            ActorChoose(actors.first+i);break;
        }
    }else if(key==A_BACKSPACE && len){actors.filter[len-1]=0;ActorFilter();}
    else if((key&K_CHAR_FLAG) && (key&255)>=32 && (key&255)<127 && len<sizeof(actors.filter)-1){
        actors.filter[len]=key&255;actors.filter[len+1]=0;ActorFilter();
    }
}
static void ActorDraw(void) {
    CG_LmdFrame(18,12,604,452,actors.skins?va("SKINS   /   %s",CatalogValue("model")):"ACTOR MODELS");
    CG_FillRect(38,57,448,26,focus);
    CG_LmdLabel(45,60,430,*actors.filter?va("%s_",actors.filter):"Type to search...",colorWhite);
    Button(492,57,108,"Clear",qfalse);
    for(int i=0;i<ACTOR_PAGE && actors.first+i<actors.visible;i++){
        int id=actors.ids[actors.first+i],x=38+142*(i%4),y=94+105*(i/4);
        const char *name=actors.names[id];
        const char *model=actors.skins?CatalogValue("model"):name;
        const char *skin=actors.skins?name:"default";
        if(!actors.icon[id]){
            qhandle_t icon=trap->R_RegisterShaderNoMip(va("models/players/%s/icon_%s",model,skin));
            actors.icon[id]=icon?icon:-1;
        }
        CG_FillRect(x,y,136,99,Hit(x,y,136,99)?focus:card);
        if(actors.icon[id]>0){
            trap->R_SetColor(NULL);
            CG_DrawPic(x+32,y+3,72,72,actors.icon[id]);
        }else CG_LmdLabel(x+30,y+30,80,"No portrait",muted);
        CG_LmdLabel(x+6,y+76,124,name,!Q_stricmp(name,CatalogValue(actors.skins?"skin":"model"))?gold:colorWhite);
    }
    if(!actors.visible)CG_LmdLabel(45,152,533,"No matches. Back returns to manual entry.",mint);
    Button(38,420,104,"Back",qfalse);
    CG_LmdLabel(155,423,216,va("%d found    Page %d / %d",actors.visible,1+actors.first/ACTOR_PAGE,Q_max(1,(actors.visible+11)/12)),mint);
    Button(381,420,106,"Prev",qfalse);Button(494,420,106,"Next",qfalse);
}
