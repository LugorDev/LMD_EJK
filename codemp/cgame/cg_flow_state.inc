// The server owns the target keys, supported classes and before-images.
#define FLOW_LIMIT 12
#define FLOW_OUTPUTS 8
typedef struct {
    char key[24],value[40],caption[32];
    int mask,matches,away;
} flowPort_t;
typedef struct {
    int id,edit,noUse,n,x,y;
    char type[40],name[40];
    flowPort_t out[FLOW_OUTPUTS];
} flowNode_t;
static struct {
    qboolean open,refresh,typing,connecting;
    int version,n,linked,loaded,pin,select,source,port,dest,drag,dx,dy;
    int pulse[FLOW_LIMIT][FLOW_LIMIT],watch,from,to,until,ready,revision;
    int window,pages,input;
    float zoom,panX,panY;
    qboolean fit,creating;
    int newId,parent;
    char pendingKey[24];
    qboolean logOpen,advanced;
    int reach[FLOW_LIMIT];
    char idText[6];
    flowNode_t node[FLOW_LIMIT];
} flow;
// A builder can leave the graph to activate a terminal in person.
static struct {
    int version,until,events,dropped,offset;
    char log[64][100];
} flowHistory;
static void FlowCancel(void) {
    flow.input=0;flow.source=flow.dest=flow.drag=-1;
    flow.typing=flow.connecting=qfalse;
}
static void FlowLayout(void) {
    int y[3]={65,65,65},depth[FLOW_LIMIT]={0};
    int incoming=0;
    for(int i=1;i<flow.n;i++) if(flow.reach[i]&1) incoming=1;
    for(int i=0;i<flow.n;i++){
        flowNode_t *n=&flow.node[i];
        if(!i) depth[i]=incoming;
        else if(flow.reach[0]&(1<<i)){
            for(int j=0;j<i;j++) for(int k=0;k<flow.node[j].n;k++)
                if(flow.node[j].out[k].mask&(1<<i)) depth[i]=Q_max(depth[i],Q_min(2,depth[j]+1));
        } else if(!(flow.reach[i]&1)){
            for(int j=1;j<3;j++) if(y[j]<y[depth[i]])depth[i]=j;
        }
        int col=depth[i];
        n->x=24+210*col;
        n->y=y[col];
        y[col]+=63+22*n->n;
    }
}
// Persist only explicit saves. A layout belongs to one map and ordered node set.
// Names supplied by the server never become filesystem paths.
static qboolean FlowBookmark(qboolean save){
    unsigned hash=(unsigned)page.entity;
    for(const char *s=cgs.mapname;*s;s++)hash=(hash^(unsigned char)*s)*16777619u;
    char path[64],text[40];
    Com_sprintf(path,sizeof(path),"builder/view-%08x.dat",hash);
    fileHandle_t file=0;
    int len=trap->FS_Open(path,&file,save?FS_WRITE:FS_READ);
    if(!file)return qfalse;
    if(save){
        Com_sprintf(text,sizeof(text),"%d %d",flow.pin,flow.window);
        trap->FS_Write(text,(int)strlen(text),file);
        trap->FS_Close(file);
        return qtrue;
    }
    if(len<=0 || len>=sizeof(text)){trap->FS_Close(file);return qfalse;}
    trap->FS_Read(text,len,file);trap->FS_Close(file);text[len]=0;
    int pin,window;
    if(sscanf(text,"%5d %5d",&pin,&window)!=2 || pin<0 || window<0)return qfalse;
    if(pin>=MAX_CLIENTS){
        flow.pin=pin;
        Com_sprintf(flow.idText,sizeof(flow.idText),"%d",pin);
    }
    flow.window=window;
    return qtrue;
}
static qboolean FlowPositions(qboolean save){
    unsigned hash=2166136261u;
    for(const char *s=cgs.mapname;*s;s++)hash=(hash^(unsigned char)*s)*16777619u;
    for(int i=0;i<flow.n;i++){
        hash=(hash^flow.node[i].id)*16777619u;
        for(const char *s=flow.node[i].type;*s;s++)hash=(hash^(unsigned char)*s)*16777619u;
    }
    char path[64],text[512];
    Com_sprintf(path,sizeof(path),"builder/layout-%08x.dat",hash);
    fileHandle_t file=0;
    int len=trap->FS_Open(path,&file,save?FS_WRITE:FS_READ);
    if(!file)return qfalse;
    if(save){
        *text=0;
        for(int i=0;i<flow.n;i++)Q_strcat(text,sizeof(text),va("%d %d %d\n",flow.node[i].id,flow.node[i].x,flow.node[i].y));
        trap->FS_Write(text,(int)strlen(text),file);
        trap->FS_Close(file);
        return qtrue;
    }
    if(len<=0 || len>=sizeof(text)){trap->FS_Close(file);return qfalse;}
    trap->FS_Read(text,len,file);trap->FS_Close(file);text[len]=0;
    char *line=text;
    int x[FLOW_LIMIT],y[FLOW_LIMIT],id;
    for(int i=0;i<flow.n;i++){
        if(sscanf(line,"%5d %6d %6d",&id,&x[i],&y[i])!=3 || id!=flow.node[i].id ||
           abs(x[i])>4000 || abs(y[i])>4000)return qfalse;
        line=strchr(line,'\n');
        if(!line)return qfalse;
        line++;
    }
    for(int i=0;i<flow.n;i++){flow.node[i].x=x[i];flow.node[i].y=y[i];}
    return qtrue;
}
static void FlowTrace(int a,int b,int reason,int when){
    static const char *why[]={"Use dispatched","Inactive","No use handler","Self-link blocked","Target not found","Enabled","Disabled"};
    if(reason<0 || reason>=ARRAY_LEN(why))return;
    int row=flowHistory.events++%64;
    Com_sprintf(flowHistory.log[row],sizeof(flowHistory.log[row]),"%d.%03d   #%d  ->  %s    %s",when/1000,when%1000,a,b<0?"?":va("#%d",b),why[reason]);
    if(flowHistory.offset)flowHistory.offset=Q_min(52,flowHistory.offset+1);
    if(!flow.open || flow.version!=flowHistory.version)return;
    flow.until=cg.time+1800;
    for(int i=0;i<flow.n;i++)if(flow.node[i].id==a)
        for(int j=0;j<flow.n;j++)if(flow.node[j].id==b)flow.pulse[i][j]=flow.until;
}
static void FlowEvents(const char *op,int argc){
    if(!strcmp(op,"events") && argc>=8 && argc<=52 && !(argc%4) && flowHistory.until>cg.time && flowHistory.version==atoi(CG_Argv(2))){
        flowHistory.dropped+=Q_max(0,atoi(CG_Argv(3)));
        for(int j=4;j<argc;j+=4){
            int a=atoi(CG_Argv(j)),b=atoi(CG_Argv(j+1));
            int reason=atoi(CG_Argv(j+2)),when=atoi(CG_Argv(j+3));
            FlowTrace(a,b,reason,when);
        }
        return;
    }
}
static void FlowReceive(const char *op,int argc) {
    if(!flow.open) return;
    if(!strcmp(op,"pulse") && argc==5 && flow.version==atoi(CG_Argv(2))){
        int a=atoi(CG_Argv(3)),b=atoi(CG_Argv(4));
        if(a>=0 && a<flow.n && b>=0 && b<flow.n) {
            flow.from=a;flow.to=b;
            flow.pulse[a][b]=flow.until=cg.time+1400;
        }
        return;
    }
    if(!hub.waiting) return;
    if(!strcmp(op,"window") && argc==5 && flow.version==atoi(CG_Argv(2))){
        flow.advanced=qtrue;
        flow.window=(int)Com_Clamp(0,99999,atoi(CG_Argv(3)));
        flow.pages=(int)Com_Clamp(1,100000,atoi(CG_Argv(4)));
    }
    if(!strcmp(op,"stopped") && argc==3 && flow.version==atoi(CG_Argv(2)))flow.watch=0;
    if(!strcmp(op,"watching") && argc==3 && atoi(CG_Argv(2))==flow.version){
        if(!flow.watch || cg.time>=flow.watch)memset(&flowHistory,0,sizeof(flowHistory));
        flow.watch=cg.time+(flow.advanced?90000:30000);
        flowHistory.version=flow.version;
        flowHistory.until=flow.watch;
    }
    if(!strcmp(op,"flow") && argc==5){
        int n=atoi(CG_Argv(3));
        if(n<1 || n>FLOW_LIMIT) return;
        FlowCancel();
        flow.version=atoi(CG_Argv(2));flow.n=n;flow.loaded=0;
        flow.revision=page.version;
        flow.linked=atoi(CG_Argv(4));flow.select=0;
        flow.advanced=qfalse;flow.pages=1;flow.watch=flow.until=0;
        memset(flow.reach,0,sizeof(flow.reach));
        memset(flow.pulse,0,sizeof(flow.pulse));
        return;
    }
    if(!strcmp(op,"node") && argc>=7 && argc<=7+5*FLOW_OUTPUTS && !((argc-7)%5)) {
        int i=atoi(CG_Argv(2));
        if(i!=flow.loaded || i>=flow.n) return;
        flowNode_t *n=&flow.node[i];
        int id=atoi(CG_Argv(3));
        if(id<MAX_CLIENTS || id>99999) return;
        if(i>=flow.ready || id!=n->id || n->n!=(argc-7)/5) flow.ready=0;
        n->id=id;
        n->edit=atoi(CG_Argv(4))&1;
        n->noUse=atoi(CG_Argv(4))&2;
        Q_strncpyz(n->type,CG_Argv(5),sizeof(n->type));
        Q_strncpyz(n->name,CG_Argv(6),sizeof(n->name));
        n->n=(argc-7)/5;
        for(int k=0;k<n->n;k++){
            flowPort_t *port=&n->out[k];
            int a=7+k*5;
            Q_strncpyz(port->key,CG_Argv(a),sizeof(port->key));
            port->mask=atoi(CG_Argv(a+1))&((1<<flow.n)-1);
            port->matches=atoi(CG_Argv(a+2));
            port->away=flow.advanced && port->matches<=-MAX_CLIENTS && port->matches>=-99999?-port->matches:0;
            if(port->away)port->matches=1;
            Q_strncpyz(port->value,CG_Argv(a+3),sizeof(port->value));
            Q_strncpyz(port->caption,CG_Argv(a+4),sizeof(port->caption));
            for(char *c=port->caption;*c;c++) if(*c=='_')*c=' ';
            flow.reach[i]|=port->mask;
        }
        if(++flow.loaded==flow.n){
            for(int k=0;k<flow.n;k++) for(int a=0;a<flow.n;a++)
                if(flow.reach[a]&(1<<k)) flow.reach[a]|=flow.reach[k];
            if(flow.ready!=flow.n){
                if(!FlowPositions(qfalse))FlowLayout();
                flow.fit=qtrue;
            }
            if(flow.newId){
                for(int j=0;j<flow.n;j++)if(flow.node[j].id==flow.newId){
                    flow.select=j;
                    if(flow.node[0].id==flow.parent && j && flow.node[0].edit)
                        for(int k=0;k<flow.node[0].n;k++)if(!strcmp(flow.pendingKey,flow.node[0].out[k].key)){
                            flow.source=0;flow.port=k;flow.dest=-1;
                        }
                }
                flow.newId=0;flow.pendingKey[0]=0;
            }
            flow.ready=flow.n;
        }
    }
}
static void StudioSend(const char *suffix);
static qboolean FlowBack(void) {
    if(!flow.open) return qfalse;
    if(flow.logOpen){flow.logOpen=qfalse;return qtrue;}
    if(studio.queued) {studio.queued=0;flow.refresh=qfalse;StudioNote("Request canceled.");}
    else if(flow.source>=0 || flow.typing) FlowCancel();
    else {
        if(flow.advanced && flow.watch>cg.time && !hub.waiting)StudioSend(va("watch %d off",flow.version));
        flow.open=qfalse;flow.refresh=qfalse;
    }
    return qtrue;
}
