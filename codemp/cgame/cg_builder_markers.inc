// Invisible entities aren't necessarily networked. The server sends a small
// private list of editable objects, never collision proxies or player data.
typedef struct {
    int id,trigger;
    char type[32];
    vec3_t lo,hi;
    float x,y;
    qboolean visible;
} builderMarker_t;
static struct {
    int mode,count,received,next,expires;
    vec3_t origin;
    builderMarker_t items[32];
} marks;

static void MarkerReceive(void) {
    if(!InBuilder() || !(hub.mask&1024) || !marks.mode)return;
    int start=atoi(CG_Argv(2)),total=atoi(CG_Argv(3)),args=trap->Cmd_Argc()-4;
    if(args<0 || args%9 || total<0 || total>32 || start<0 || start>total || args/9>total-start)return;
    if(!start)marks.count=marks.received=0;
    if(start!=marks.received)return;
    for(int k=4;k<args+4;k+=9){
        builderMarker_t *m=&marks.items[marks.received];
        m->id=atoi(CG_Argv(k));
        if(m->id<MAX_CLIENTS || m->id>99999)return;
        Q_strncpyz(m->type,CG_Argv(k+1),sizeof(m->type));
        if(!BuilderPath(m->type))return;
        m->trigger=atoi(CG_Argv(k+2));
        for(int j=0;j<3;j++){
            m->lo[j]=atof(CG_Argv(k+3+j));
            m->hi[j]=atof(CG_Argv(k+6+j));
            if(!(m->lo[j]>=-131072 && m->hi[j]<=131072 && m->lo[j]<=m->hi[j]))return;
        }
        m->visible=qfalse;
        marks.received++;
    }
    if(marks.received==total){marks.count=total;marks.expires=cg.time+12000;}
}

static int MarkerAtCursor(void) {
    if(!marks.mode || cg.time>=marks.expires || !Hit(0,66,640,332))return -1;
    int pick=-1;
    float best=121;
    for(int i=0;i<marks.count;i++){
        builderMarker_t *m=&marks.items[i];
        if(!m->visible)continue;
        float dx=cgs.cursorX-m->x,dy=cgs.cursorY-m->y,d=dx*dx+dy*dy;
        if(d<best){pick=i;best=d;}
    }
    return pick;
}
// Allow picking anywhere inside a visible trigger outline. Never intercept
// clicks on rendered objects or trap the camera inside a room-sized trigger.
static int MarkerVolumes(builderHit_t *hits,int *count) {
    vec3_t ray,end;
    BuilderRay(ray);
    VectorMA(cg.refdef.vieworg,8192,ray,end);
    trace_t tr;
    trap->CM_Trace(&tr,cg.refdef.vieworg,end,NULL,NULL,0,MASK_SOLID,0);
    float best=8192*tr.fraction;
    int pick=-1;
    for(int i=0;i<marks.count && marks.mode && cg.time<marks.expires;i++){
        builderMarker_t *m=&marks.items[i];
        if(!m->visible || !m->trigger || Hit(m->x-11,m->y-11,22,22))continue;
        float start=0,limit=8192*tr.fraction;
        for(int j=0;j<3;j++){
            float a=m->lo[j]-cg.refdef.vieworg[j],b=m->hi[j]-cg.refdef.vieworg[j];
            if(fabsf(ray[j])<.00001f){
                if(a>0 || b<0){limit=-1;break;}
            }else{
                a/=ray[j];b/=ray[j];
                start=Q_max(start,Q_min(a,b));limit=Q_min(limit,Q_max(a,b));
            }
        }
        if(start<=0 || start>limit)continue;
        if(start<best){best=start;pick=m->id;}
        BuilderCollect(hits,count,m->id,start/8192.f);
    }
    return pick;
}
static void MarkerDraw(void) {
    if(!(hub.mask&1024) || !marks.mode || !cg.snap || BuilderPending() || build.drag)return;
    if(!BuilderBusy() && !studio.queued && cg.time>=marks.next && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP &&
       (cg.time>=marks.expires-3000 || DistanceSquared(cg.snap->ps.origin,marks.origin)>256*256)){
        VectorCopy(cg.snap->ps.origin,marks.origin);
        marks.next=cg.time+3000;
        hub.lastRequest=cg.time;
        trap->SendClientCommand(marks.mode==1?"spawnstring panel markers 1":"spawnstring panel markers");
    }
    if(cg.time>=marks.expires)return;
    for(int i=marks.count-1;i>=0;i--){
        builderMarker_t *m=&marks.items[i];
        m->visible=qfalse;
        if(marks.mode==1 && !m->trigger)continue;
        vec3_t center;
        VectorAdd(m->lo,m->hi,center);VectorScale(center,.5f,center);
        if(!CG_WorldCoordToScreenCoord(center,&m->x,&m->y) ||
           m->x<7 || m->x>633 || m->y<72 || m->y>391 || (studio.tab && m->x>=401))continue;
        trace_t tr;
        trap->CM_Trace(&tr,cg.refdef.vieworg,center,NULL,NULL,0,MASK_SOLID,0);
        if(tr.fraction<.99f)continue;
        m->visible=qtrue;
        vec4_t color;
        memcpy(color,page.version && page.entity==m->id?colorWhite:m->trigger?gold:mint,sizeof(color));
        if(m->trigger || Hit(m->x-10,m->y-10,20,20)){
            float x[8],y[8];qboolean seen[8];
            color[3]=.46f;
            for(int j=0;j<8;j++){
                vec3_t p;
                for(int k=0;k<3;k++)p[k]=(j&(1<<k))?m->hi[k]:m->lo[k];
                seen[j]=CG_WorldCoordToScreenCoord(p,&x[j],&y[j]);
                if(!seen[j])continue;
                for(int bit=1;bit<8;bit*=2)if((j&bit) && seen[j-bit])
                    Segment(x[j],y[j],x[j-bit],y[j-bit],color);
            }
            color[3]=1;
        }
        CG_FillRect(m->x-7,m->y-7,14,14,bg);
        CG_DrawRect(m->x-7,m->y-7,14,14,1,color);
        Paint(m->x-4,m->y-7,.60f,color,m->trigger?"T":"+");
    }
    int pick=MarkerAtCursor();
    if(pick>=0){
        builderMarker_t *m=&marks.items[pick];
        int x=Q_min((int)m->x+12,440),y=Q_min((int)m->y+10,373);
        CG_FillRect(x,y,192,23,bg);
        CG_LmdLabel(x+4,y+2,184,va("#%d  %s",m->id,m->type),gold);
    }
}
