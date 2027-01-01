static void StudioPivot(vec3_t out) {
    VectorClear(out);
    if(!studio.n) return;
    if(studio.pivot==2) {VectorCopy(studio.custom,out);return;}
    if(studio.pivot==1) {VectorCopy(studio.group[0].pos,out);return;}
    for(int i=0;i<studio.n;i++) VectorAdd(out,studio.group[i].pos,out);
    VectorScale(out,1.f/studio.n,out);
}
static void StudioPosition(int i,int r,vec3_t pos) {
    vec3_t pivot,d;
    StudioPivot(pivot);
    VectorSubtract(studio.group[i].pos,pivot,d);
    if(studio.mirror) d[studio.mirror-1]*=-1;
    float a=DEG2RAD(studio.yaw*r);
    pos[0]=pivot[0]+d[0]*cosf(a)-d[1]*sinf(a);
    pos[1]=pivot[1]+d[0]*sinf(a)+d[1]*cosf(a);
    pos[2]=pivot[2]+d[2];
    VectorMA(pos,r,studio.offset,pos);
}
static void StudioGhosts(void) {
    if(studio.previewTime && page.version && build.obj.model && !BuilderPending()){
        buildObject_t obj=build.obj;
        vec3_t v;
        float f=(cg.time-studio.previewTime)/2600.f;
        if(f>=1 || f<0) studio.previewTime=0;
        else if(sscanf(BuilderValue("movement"),"%f %f %f",v,v+1,v+2)==3) {
            VectorMA(obj.origin,1-fabsf(f*2-1),v,obj.origin);
            BuilderGhost(&obj);
        }
    }
    if(!studio.preview || studio.tab!=2) return;
    for(int i=0;i<studio.n;i++) {
        buildObject_t obj={0};
        obj.model=studio.group[i].model;
        if(!obj.model) continue;
        obj.scale=studio.group[i].scale;
        for(int r=1;r<=(studio.manip?studio.copies:1);r++) {
            StudioPosition(i,r,obj.origin);
            VectorCopy(studio.group[i].angles,obj.angles);
            if(studio.mirror) obj.angles[YAW]=(studio.mirror==1?180:0)-obj.angles[YAW];
            obj.angles[YAW]+=studio.yaw*r;
            BuilderGhost(&obj);
        }
    }
}
static qboolean StudioPoint(vec3_t pos) {
    vec3_t ray;
    trace_t tr;
    BuilderTrace(&tr,ray,ENTITYNUM_NONE);
    if(tr.startsolid || tr.fraction>=1 || (tr.surfaceFlags&SURF_SKY)) return qfalse;
    VectorCopy(tr.endpos,pos);
    return qtrue;
}
static void StudioMark(vec3_t pos,const char *label,vec4_t color) {
    float x,y;
    if(!CG_WorldCoordToScreenCoord(pos,&x,&y) || x<6 || x>630 || y<72 || y>390) return;
    CG_DrawRect(x-4,y-4,9,9,1,color);
    float left=Com_Clamp(10,studio.tab?267:492,x+7),top=y-11;
    for(int i=0;i<studio.marks;i++) if(fabsf(left-studio.lx[i])<137 && fabsf(top-studio.ly[i])<18){
        top=studio.ly[i]+19;
        i=-1;
    }
    if(top>378 || studio.marks>=32) return;
    studio.lx[studio.marks]=left;studio.ly[studio.marks++]=top;
    CG_LmdLabel(left,top,136,label,color);
}
static void StudioLine(vec3_t a,vec3_t b,vec4_t col) {
    float x,y,u,v;
    if(CG_WorldCoordToScreenCoord(a,&x,&y) && CG_WorldCoordToScreenCoord(b,&u,&v)) Segment(x,y,u,v,col);
}
static const int studioRanges[]={2048,8192,-1,256,512,1024};
static const char *studioCategory[]={"All","Logic","Triggers","Brushes","Models"};
static void StudioBrowse(int mode,int start) {
    if(BuilderBusy() || BuilderPending() || studio.queued) return;
    studio.mode=mode;
    studio.until=0;
    studio.reported=qfalse;
    studio.first=studio.total=0;
    memset(studio.rows,0,sizeof(studio.rows));
    studio.searching=qfalse;
    if(!mode && (hub.mask&512)) StudioSend(va("near %d %d %d %s %d",Q_max(0,start),studioRanges[studio.range],
        studio.category,*studio.filter?studio.filter:"-",studio.owner));
    else StudioSend(va("%s %d",workModes[mode],Q_max(0,start)));
}
static void StudioWorld(void) {
    studio.marks=0;
    if (studio.bounds && studio.capable && page.version) {
        vec3_t zero={0};
        GuideBoxDraw(zero,studio.lo,studio.hi,gold);
        StudioMark(studio.lo,"Server bounds",gold);
    }
    if(studio.ruler){
        vec3_t end;
        VectorCopy(studio.measure[1],end);
        if(studio.ruler==2 || StudioPoint(end)){
            StudioLine(studio.measure[0],end,gold);
            StudioMark(end,va("%.2f units",Distance(studio.measure[0],end)),gold);
        }
    }
    if(studio.tab==2) for(int i=0;i<studio.n;i++){
        if(!studio.preview) StudioMark(studio.group[i].pos,studio.group[i].id?va("Group #%d",studio.group[i].id):va("Part %d",i+1),mint);
        if(studio.preview) for(int k=1;k<=(studio.manip?studio.copies:1);k++){
            vec3_t pos;
            StudioPosition(i,k,pos);
            StudioLine(studio.group[i].pos,pos,gold);
            StudioMark(pos,va("%d.%d",k,i+1),gold);
        }
    }
    if(studio.tab==3) for(int i=0;i<8 && i+studio.first<studio.total;i++){
        workspaceRow_t *r=&studio.rows[i];
        if(r->id<0) continue;
        if(studio.mode==1) {
            qboolean incoming=!strncmp(r->detail,"FROM",4);
            StudioLine(page.center,r->pos,incoming?gold:mint);
            vec3_t arrow;
            VectorSubtract(r->pos,page.center,arrow);
            VectorMA(page.center,incoming?.35f:.65f,arrow,arrow);
            float x,y,a,b;
            if(CG_WorldCoordToScreenCoord(arrow,&x,&y) && CG_WorldCoordToScreenCoord(incoming?page.center:r->pos,&a,&b)){
                float dx=a-x,dy=b-y,len=sqrtf(dx*dx+dy*dy);
                if(len>1){dx/=len;dy/=len;
                    for(int sign=-1;sign<=1;sign+=2) Segment(x,y,x-13*dx+sign*7*dy,y-13*dy-sign*7*dx,incoming?gold:mint);
                }
            }
        }
        StudioMark(r->pos,va("#%d %.12s",r->id,r->label),mint);
    }
}
static void StudioApplyGroup(int stamp) {
    if(!studio.n){StudioNote("Use Add first.");return;}
    if(!studio.preview || stamp!=studio.manip) {
        studio.preview=qtrue;
        studio.manip=stamp;
        StudioNote("Review gold positions. Confirm to save. Esc cancels.");
        return;
    }
    if(stamp && !studio.mirror && !studio.yaw && VectorLength(studio.offset)<.01f){
        StudioNote("Set an offset to avoid stacking identical copies.");return;
    }
    vec3_t pivot;
    StudioPivot(pivot);
    StudioSend(va("%s %.3f %.3f %.3f %.2f %.3f %.3f %.3f %d %d",stamp?"stamp":"move",
        studio.offset[0],studio.offset[1],studio.offset[2],studio.yaw,pivot[0],pivot[1],pivot[2],studio.copies,studio.mirror));
}
// Snap a selected corner to the actual oriented bounds of a rendered prop.
static qboolean StudioCorner(vec3_t point) {
    trace_t tr;
    vec3_t ray;
    BuilderTrace(&tr,ray,page.entity);
    if(tr.entityNum<MAX_CLIENTS || tr.entityNum>=ENTITYNUM_WORLD) return qfalse;
    centity_t *obj=&cg_entities[tr.entityNum];
    qhandle_t h=BuilderModel(&obj->currentState);
    if(!h) return qfalse;
    vec3_t lo,hi,axis[3],pos;
    trap->R_ModelBounds(h,lo,hi);
    AnglesToAxis(obj->lerpAngles,axis);
    float scale=obj->currentState.iModelScale>0?obj->currentState.iModelScale*.01f:1,best=1e30f;
    for(int k=0;k<8;k++) {
        VectorCopy(obj->lerpOrigin,pos);
        for(int j=0;j<3;j++) VectorMA(pos,scale*((k&(1<<j))?hi[j]:lo[j]),axis[j],pos);
        float d=DistanceSquared(pos,tr.endpos);
        if(d<best){best=d;VectorCopy(pos,point);}
    }
    return qtrue;
}
static void StudioPickPoint(void) {
    vec3_t pos,pivot;
    if(studio.point==4 && studio.anchor==3) {
        if(!StudioCorner(pos)){StudioNote("Pick a corner on another visible model.");return;}
    } else if(!StudioPoint(pos)) {StudioNote("Aim at a solid surface.");return;}
    switch(studio.point){
    case 1:
        if(!studio.ruler){VectorCopy(pos,studio.measure[0]);studio.ruler=1;return;}
        VectorCopy(pos,studio.measure[1]);studio.ruler=2;
        StudioNote(va("Distance %.2f   X %.1f   Y %.1f   Z %.1f",Distance(studio.measure[0],pos),
            pos[0]-studio.measure[0][0],pos[1]-studio.measure[0][1],pos[2]-studio.measure[0][2]));
        break;
    case 2: VectorCopy(pos,studio.custom); studio.pivot=2;break;
    case 3: StudioPivot(pivot);VectorSubtract(pos,pivot,studio.offset); break;
    case 4: {
        float best=1e30f;
        vec3_t from,to;
        BuilderPoint(-1,from);
        if(studio.anchor==1 || studio.anchor==3) {
            for(int i=0;i<8;i++){
                BuilderPoint(i,to);
                float d=DistanceSquared(pos,to);
                if(d<best){best=d;VectorCopy(to,from);}
            }
        } else if(studio.anchor==2) VectorCopy(build.obj.origin,from);
        VectorSubtract(pos,from,to);
        VectorAdd(build.obj.origin,to,build.obj.origin);
        build.tool=BUILD_MOVE;
        build.changed=1;
        break;
    }
    }
    studio.point=0;
}
static void StudioFloor(void) {
    vec3_t start,end,p;
    BuilderPoint(-1,start);
    float low=start[2];
    for(int i=0;i<8;i++){BuilderPoint(i,p);low=Q_min(low,p[2]);}
    VectorCopy(start,end); end[2]-=8192;
    trace_t tr;
    CG_Trace(&tr,start,NULL,NULL,end,page.entity,MASK_PLAYERSOLID);
    if(tr.fraction>=1 || tr.startsolid || tr.plane.normal[2]<.7f) { StudioNote("No clear floor below the center.");return; }
    build.obj.origin[2]+=tr.endpos[2]-low;
    build.tool=BUILD_MOVE;
    build.changed=1;
}
static void StudioSearch(void){
    if(*studio.query=='@'){
        if(!Decimal(studio.query+1) || strlen(studio.query)>10 || atoi(studio.query+1)<=0){
            StudioNote("Enter @ followed by a builder account number.");return;
        }
        studio.owner=atoi(studio.query+1);
    }else {
        studio.owner=studio.ownerDraft;
        Q_strncpyz(studio.filter,studio.query,sizeof(studio.filter));
    }
    StudioBrowse(0,0);
}
static void StudioPanel(qboolean draw) {
    if(draw) {
        StudioWorld();
        Button(538,38,86,studio.tab?"Hide tools":"Tools",studio.tab!=0);
    }
    if(draw && (page.version || (hub.mask&64)) && (hub.mask&512)) Button(452,38,81,"Logic",flow.open);
    if(!studio.tab) return;
    if(draw) CG_FillRect(406,69,226,326,bg);
    static const char *tabs[]={"Edit","Set","Map","Snap"};
    for(int i=0;i<4;i++) if(GuideButton(411+i*54,74,53,tabs[i],studio.tab==i+1,draw)){
        StudioStop();
        studio.tab=i+1;
        if(studio.tab==3) StudioBrowse(0,0);
        return;
    }
    if(!page.version && !(studio.tab==3 && (hub.mask&256))){
        if(draw) CatalogWrap(416,124,206,6,"Select an object in the world or use Properties to enter an entity number.");
        return;
    }
    if(studio.tab==1){
        if(GuideButton(411,106,84,"Configure",qfalse,draw)){StudioEdit(-1);return;}
        if(GuideButton(498,106,60,"Flags",qfalse,draw)){StudioEdit(-2);return;}
        if(GuideButton(560,106,66,"Live",qfalse,draw)){StudioEdit(-1);if(studio.editing)DraftPrepare();return;}
        if(draw) CG_LmdLabel(415,134,206,va("#%d   %s",page.entity,build.type),gold);
        for(int i=0;i<7 && i+studio.inspectTop<page.pairs;i++){
            int y=155+i*23,k=i+studio.inspectTop;
            pairUI_t *kv=&page.pair[k];
            if(draw) {
                CG_FillRect(412,y,213,22,Hit(412,y,213,22)?focus:card);
                CG_LmdLabel(415,y+1,94,kv->key,mint);
                const char *shortName=strrchr(kv->value,'/');
                ClipText(510,y+1,112,shortName?shortName+1:kv->value,colorWhite);
                if(Hit(412,y,213,22)) {
                    StudioNote(va("%s   %.96s",kv->key,kv->value));
                    if (strlen(kv->value)>18) {
                        CG_FillRect(116,y-10,286,62,bg);
                        CG_LmdLabel(122,y-8,274,kv->key,gold);
                        CatalogWrap(122,y+11,274,3,kv->value);
                    }
                }
            } else if(Hit(412,y,213,22)){
                if(!Q_stricmp(kv->key,"origin")) BuilderAction(BT_MOVE);
                else if(!Q_stricmp(kv->key,"classname")) StudioNote("The class is fixed.");
                else StudioEdit(k);
                return;
            }
        }
        if(GuideButton(412,319,103,"Bounds",studio.bounds,draw)){
            if(studio.capable) studio.bounds=!studio.bounds;
            else StudioNote("Server bounds require the new jampgame.");
        }
        if(GuideButton(517,319,108,"Connections",qfalse,draw)){studio.tab=3;StudioBrowse(1,0);return;}
        if(*BuilderValue("movement")){
            if(GuideButton(412,351,213,"Preview door travel",studio.previewTime!=0,draw)) studio.previewTime=cg.time;
        } else if(GuideButton(412,351,213,"Reload selection",qfalse,draw) && !BuilderPending()) BuilderSelect(page.entity);
    } else if(studio.tab==4) {
        if(GuideButton(412,108,213,studio.ruler?"Reset ruler":"Measure two points",studio.point==1,draw)){
            studio.ruler=0;studio.point=1;
        }
        if(GuideButton(412,140,213,"Align to floor",qfalse,draw) && !BuilderPending()) StudioFloor();
        if(GuideButton(412,172,213,"Snap origin to grid",qfalse,draw) && !BuilderPending()){
            for(int j=0;j<3;j++) build.obj.origin[j]=roundf(build.obj.origin[j]/page.step)*page.step;
            build.tool=BUILD_MOVE;build.changed=1;
        }
        static const char *anchor[]={"Anchor: center","Anchor: closest corner","Anchor: origin","Corner to corner"};
        if(GuideButton(412,204,213,anchor[studio.anchor],qfalse,draw)) studio.anchor=(studio.anchor+1)%4;
        if(GuideButton(412,236,213,"Snap anchor to point",studio.point==4,draw) && !BuilderPending()) studio.point=4;
        if(GuideButton(412,268,213,"Match object rotation",studio.point==5,draw) && !BuilderPending()) studio.point=5;
        if(draw) CatalogWrap(415,304,205,5,"Pick a point on the map. Grab snaps to faces. Apply saves the preview. Esc discards it.");
    } else if(!studio.capable && !(studio.tab==3 && (hub.mask&256))){
        if(draw) CatalogWrap(415,120,204,8,"Group and map tools need the updated Lugormod server. Edit and Snap are still available.");
    } else if(studio.tab==2){
        if(!draw && !Hit(412,322,213,26)) studio.preview=qfalse;
        int selected=-1;
        for(int i=0;i<studio.n;i++) if(studio.group[i].id==page.entity) selected=i;
        qboolean prefab=studio.n && !studio.group[0].id;
        if(GuideButton(412,104,62,prefab?"Prefab":selected<0?"Add":"Remove",selected>=0,draw) && !prefab) StudioSend("pick");
        if(GuideButton(476,104,48,"Clear",qfalse,draw)) StudioSend("clear");
        if(GuideButton(526,104,49,"Undo",!!(studio.history&1),draw)) StudioSend("history");
        if(GuideButton(577,104,49,"Redo",!!(studio.history&2),draw)) StudioSend("redo");
        if(draw) CG_LmdLabel(415,132,207,va("%d / 12 objects    Step %d",studio.n,page.step),mint);
        for(int j=0;j<5;j++){
            int y=152+28*j;
            float v=j<3?studio.offset[j]:j==3?studio.yaw:studio.copies;
            if(draw) CG_LmdLabel(449,y+3,136,va("%s    %.1f",j<3?(j==0?"X":j==1?"Y":"Z"):j==3?"Yaw":"Copies",v),colorWhite);
            int dir=GuideButton(412,y,34,"-",qfalse,draw)?-1:GuideButton(590,y,35,"+",qfalse,draw)?1:0;
            if(dir){
                studio.preview=qfalse;
                if(j<3) studio.offset[j]+=dir*page.step;
                else if(j==3) studio.yaw=fmodf(studio.yaw+dir*build.angleStep,360);
                else studio.copies=(int)Com_Clamp(1,12/Q_max(1,studio.n),studio.copies+dir);
            }
        }
        if(GuideButton(412,292,75,studio.pivot==2?"Picked":studio.pivot?"First":"Center",studio.point==2,draw)){
            studio.pivot=(studio.pivot+1)%3;studio.point=studio.pivot==2?2:0;studio.preview=qfalse;
        }
        if(GuideButton(489,292,66,studio.mirror==1?"Flip X":studio.mirror==2?"Flip Y":"Mirror",studio.mirror!=0,draw)){
            studio.mirror=(studio.mirror+1)%3;studio.preview=qfalse;
        }
        if(GuideButton(557,292,68,"Pick spot",studio.point==3,draw)){ studio.point=3;studio.preview=qfalse; }
        if(prefab){
            if(GuideButton(412,322,104,"Reset offset",qfalse,draw)) StudioZero();
        } else if(GuideButton(412,322,104,studio.preview && !studio.manip?"Confirm move":"Move set",studio.preview && !studio.manip,draw)) StudioApplyGroup(0);
        if(GuideButton(518,322,107,studio.preview && studio.manip?"Confirm copy":"Stamp set",studio.preview && studio.manip,draw)) StudioApplyGroup(1);
        if(GuideButton(412,353,64,va("Slot %d",studio.slot+1),studio.slots[studio.slot]!=0,draw)) {studio.slot=(studio.slot+1)%3;studio.confirm=0;}
        if(!prefab && GuideButton(478,353,70,studio.confirm?"Replace":"Save",studio.confirm!=0,draw)) {
            if(studio.slots[studio.slot] && !studio.confirm) studio.confirm=1;
            else {StudioSend(va("save %d",studio.slot));studio.confirm=0;}
        }
        if(prefab && draw) CG_LmdLabel(480,357,64,"Loaded",gold);
        if(GuideButton(550,353,75,va("Load %d",studio.slots[studio.slot]),qfalse,draw)){
            StudioZero();StudioSend(va("load %d",studio.slot));
        }
    } else {
        static const char *mode[]={"Nearby","Wiring","Team","Check"};
        for(int i=0;i<4;i++) {
            if(!page.version && (i==1 || i==2)) continue;
            if(GuideButton(412+54*i,106,52,mode[i],studio.mode==i,draw)){StudioBrowse(i,0);return;}
        }
        qboolean filters=!studio.mode && (hub.mask&512);
        if(filters) {
            if(GuideButton(412,135,62,studioCategory[studio.category],studio.category!=0,draw)){
                studio.category=(studio.category+1)%ARRAY_LEN(studioCategory);StudioBrowse(0,0);return;
            }
            int range=studioRanges[studio.range];
            if(GuideButton(476,135,52,range<0?"Map":va("%du",range),studio.range!=0,draw)){
                studio.range=(studio.range+1)%ARRAY_LEN(studioRanges);StudioBrowse(0,0);return;
            }
            if(GuideButton(530,135,96,*studio.filter?studio.filter:studio.owner==-1?"Unknown":studio.owner==-2?"Mine":studio.owner?va("@%d",studio.owner):"Search",*studio.filter || studio.owner,draw)){
                studio.ownerDraft=studio.owner;
                studio.searching=qtrue;
                Q_strncpyz(studio.query,studio.filter,sizeof(studio.query));return;
            }
            if(draw && Hit(412,135,214,25)) {StudioNote("Filter by type, radius, or a class, model, target name or entity ID.");studio.until=cg.time+100;}
            if(studio.searching){
                if(draw){
                    CG_FillRect(412,166,214,175,bg);
                    CG_LmdLabel(417,175,199,"Class, name, model or ID",gold);
                    CG_FillRect(416,200,205,27,focus);
                    CG_LmdLabel(420,204,196,va("%s_",studio.query),colorWhite);
                    CG_LmdLabel(417,236,199,"@ID filters by builder account",muted);
                }
                for(int j=0;j<3;j++){
                    if(GuideButton(416+j*70,259,66,j==0?"Any":j==1?"Unknown":"Mine",studio.ownerDraft==-j,draw)){
                        studio.ownerDraft=-j;return;
                    }
                }
                if(GuideButton(418,298,95,"Search",qfalse,draw)){
                    StudioSearch();
                }
                if(GuideButton(520,298,95,"Clear",qfalse,draw)){
                    studio.owner=0;studio.filter[0]=0;StudioBrowse(0,0);
                }
                return;
            }
        }
        for(int i=0;i<8 && i+studio.first<studio.total;i++){
            workspaceRow_t *r=&studio.rows[i];
            int h=filters?23:27,y=(filters?166:136)+i*h;
            if(draw) {
                CG_FillRect(412,y,214,h-1,Hit(412,y,214,h-1)?focus:card);
                const char *role=r->detail;
                if(studio.mode==1 && !strncmp(role,"TO:",3)){
                    if(!Q_stricmp(build.type,"lmd_playercheck")) role=!strcmp(role,"TO:target")?"Pass":!strcmp(role,"TO:target2")?"Fail":role;
                    if(!Q_stricmp(build.type,"lmd_terminal") && !strncmp(role,"TO:target",9)) role=va("Option %s",role[9]?role+9:"1");
                    if(!strcmp(role,"TO:opentarget")) role="On open";
                    if(!strcmp(role,"TO:closetarget")) role="On close";
                }
                CG_LmdLabel(415,y+3,205,r->id<0?va("%s %s",r->label,r->detail):
                    va("#%d  %s  %s",r->id,role,r->label),r->id<0?colorRed:r->id==page.entity?gold:colorWhite);
                if(Hit(412,y,214,h-1)) StudioNote(va("%s    %s    %.1f units",r->label,r->detail,Distance(cg.refdef.vieworg,r->pos)));
            } else if(Hit(412,y,214,h-1) && !BuilderPending() && r->id>=MAX_CLIENTS) {
                studio.off=studio.mode+1;
                BuilderSelect(r->id);
                return;
            }
        }
        if(!page.version && draw) CG_LmdLabel(469,108,102,"Pick a row",gold);
        if(!studio.total && draw && !BuilderBusy() && !studio.queued) CG_LmdLabel(416,177,200,studio.mode==3 && studio.reported?"No warnings reported":"No entries. Click a tab to refresh.",muted);
        if(GuideButton(412,357,59,"Prev",qfalse,draw) && studio.first) StudioBrowse(studio.mode,studio.first-8);
        if(GuideButton(567,357,59,"Next",qfalse,draw) && studio.first+8<studio.total) StudioBrowse(studio.mode,studio.first+8);
        if(draw) CG_LmdLabel(475,360,87,va("%d / %d",Q_min(studio.total,studio.first+8),studio.total),mint);
    }
}
static qboolean StudioKey(int key) {
    if (studio.queued || (studio.editing && hub.waiting)) return qtrue;
    if(studio.searching){
        int len=(int)strlen(studio.query);
        if(key&K_CHAR_FLAG){
            int c=key&255;
            if(c && c<127 && strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./@",c) && len<sizeof(studio.query)-1) {
                studio.query[len]=c;studio.query[len+1]=0;
            }
        } else if(key==A_BACKSPACE && len)studio.query[len-1]=0;
        else if(key==A_ENTER){StudioSearch();}
        else if(key==A_MOUSE1) {
            if(Hit(406,69,226,326))StudioPanel(qfalse);
            else studio.searching=qfalse;
        }
        return qtrue;
    }
    if((page.version || (hub.mask&64)) && (hub.mask&512) && ((key==A_MOUSE1 && Hit(452,38,81,26)) || key=='o' || key=='O')){
        FlowOpen();return qtrue;
    }
    if(key==A_MOUSE1 && Hit(489,436,66,26)) StudioStop();
    if (key=='i' || key=='I' || (key==A_MOUSE1 && Hit(538,38,86,26))) {
        StudioStop();
        studio.tab=studio.tab?0:1;
        return qtrue;
    }
    if(!studio.tab) return qfalse;
    if(studio.preview && !(key==A_MOUSE1 && Hit(406,69,226,326))) {
        if(key==A_MOUSE1 && Hit(489,436,66,26)) StudioStop();
        else StudioNote("Confirm the set preview or press Esc to cancel.");
        return qtrue;
    }
    if(Hit(406,69,226,326)){
        if(key==A_MOUSE1) { if(!BuilderBusy()) StudioPanel(qfalse); return qtrue; }
        if(key==A_MWHEELDOWN || key==A_MWHEELUP){
            if(studio.tab==3 && !BuilderBusy()){
                int start=studio.first+(key==A_MWHEELUP?-8:8);
                if(start>=0 && start<studio.total)StudioBrowse(studio.mode,start);
            }
            if(studio.tab==1) studio.inspectTop=Com_Clamp(0,Q_max(0,page.pairs-7),studio.inspectTop+(key==A_MWHEELUP?-1:1));
            return qtrue;
        }
    }
    if(key==A_MOUSE1 && Hit(0,66,406,332) && !BuilderBusy()){
        if(studio.tab==3 && !studio.point && !BuilderPending()) {
            for(int i=0;i<8 && i+studio.first<studio.total;i++){
                workspaceRow_t *r=&studio.rows[i];
                float x,y;
                if(r->id>=MAX_CLIENTS && CG_WorldCoordToScreenCoord(r->pos,&x,&y) && Hit(x-7,y-7,14,14)) {
                    studio.off=studio.mode+1;BuilderSelect(r->id);return qtrue;
                }
            }
        }
        if(studio.point==5) {
            int id=BuilderPick();
            if(id>=MAX_CLIENTS && id<ENTITYNUM_WORLD){
                VectorCopy(cg_entities[id].lerpAngles,build.obj.angles);
                build.tool=BUILD_ROTATE;build.changed=1;studio.point=0;
            }
            return qtrue;
        }
        if(studio.point){ StudioPickPoint();return qtrue; }
        if(studio.preview) {StudioNote("Confirm the set preview or press Esc.");return qtrue;}
    }
    return qfalse;
}
