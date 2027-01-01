static void FlowLoad(void) {
    flow.refresh=qfalse;
    flow.loaded=flow.n=0;
    FlowCancel();
    StudioSend(va("flow %d %d",flow.pin,flow.window));
}
static void FlowOpen(void) {
    if(BuilderPending() || BuilderBusy() || studio.queued || (page.version && !studio.capable)){
        StudioNote("Select an entity and finish editing first.");return;
    }
    memset(&flow,0,sizeof(flow));
    flow.zoom=1;FlowCancel();
    if(page.version)FlowBookmark(qfalse);
    flow.open=qtrue;
    studio.until=0;
    if(page.version)FlowLoad();
}
static void FlowNew(void) {
    if(!(hub.mask&64)){StudioNote("Place permission required.");return;}
    if(BuilderBusy() || studio.queued || flow.refresh)return;
    CatalogOpen();
    if(palette.mode!=CAT_EDIT)return;
    flow.creating=qtrue;
    flow.parent=flow.source>=0?flow.node[flow.source].id:page.version?page.entity:0;
    flow.pendingKey[0]=0;
    if(flow.source>=0)Q_strncpyz(flow.pendingKey,flow.node[flow.source].out[flow.port].key,sizeof(flow.pendingKey));
    flow.open=qfalse;
    flow.drag=-1;flow.connecting=flow.typing=qfalse;
    palette.group=2;palette.search[0]=0;CatalogFilter();
    CatalogNotice("Choose a class, then Position and Place. Return here to wire it.");
}
static void FlowReturnFromCreate(int id) {
    if(!flow.creating)return;
    flow.creating=qfalse;flow.open=qtrue;
    if(!id)return;
    palette.mode=CAT_OFF;
    FlowCancel();
    flow.newId=id;
    flow.pin=flow.parent?id:0;
    flow.window=flow.ready=flow.n=0;
    if(flow.pin)Com_sprintf(flow.idText,sizeof(flow.idText),"%d",flow.pin);
    else flow.idText[0]=0;
    flow.revision=page.version;flow.refresh=qtrue;
    BuilderSelect(flow.parent?flow.parent:id);
    StudioNote(va("Created #%d. Choose an output and input, then confirm Connect.",id));
}

// Store layout in graph units. Only the viewport changes when zooming or panning.
static float FX(float x){return x*flow.zoom+flow.panX;}
static float FY(float y){return y*flow.zoom+flow.panY;}
static float GraphX(void){return (cgs.cursorX-flow.panX)/flow.zoom;}
static float GraphY(void){return (cgs.cursorY-flow.panY)/flow.zoom;}
static qboolean GraphHit(int x,int y,int w,int h){
    return cgs.cursorY>=78 && cgs.cursorY<399 && GraphX()>=x && GraphX()<x+w && GraphY()>=y && GraphY()<y+h;
}
static void GraphRect(int x,int y,int w,int h,vec4_t color){
    CG_FillRect(FX(x),FY(y),Q_max(1.f,w*flow.zoom),Q_max(1.f,h*flow.zoom),color);
}
static void GraphLabel(int x,int y,int width,const char *s,vec4_t color){
    float scale=flow.zoom;
    int w=trap->R_Font_StrLenPixels(s,lmdStyle.body,1);
    if(w>width)scale*=width/(float)w;
    trap->R_Font_DrawString((int)FX(x),(int)FY(y),s,color,lmdStyle.body,-1,scale);
}
static void GraphZoom(float scale,float x,float y){
    scale=Com_Clamp(.04f,2.f,scale);
    flow.panX=x-(x-flow.panX)*scale/flow.zoom;
    flow.panY=y-(y-flow.panY)*scale/flow.zoom;
    flow.zoom=scale;
}
static void GraphFit(void){
    if(!flow.n)return;
    float x=4001,y=4001,r=-4001,b=-4001;
    for(int i=0;i<flow.n;i++){
        flowNode_t *n=&flow.node[i];
        x=Q_min(x,n->x);y=Q_min(y,n->y);
        r=Q_max(r,n->x+170);b=Q_max(b,n->y+46+n->n*22);
    }
    flow.zoom=Q_min(1.f,Q_min(600.f/(r-x),296.f/(b-y)));
    flow.panX=320-(x+r)*flow.zoom*.5f;flow.panY=238-(y+b)*flow.zoom*.5f;
    flow.fit=qfalse;
}
static const char *FlowTitle(flowNode_t *n,int k) {
    flowPort_t *p=&n->out[k];
    if(strcmp(p->caption,"-"))return va("%d  %s",k+1,p->caption);
    if(!strcmp(n->type,"lmd_playercheck")){
        if(!strcmp(p->key,"target")) return "Pass";
        if(!strcmp(p->key,"target2")) return "Fail";
    }
    if(!strcmp(n->type,"lmd_door") || !strcmp(n->type,"t2_door")){
        if(!strcmp(p->key,"target")) return "Opening";
        if(!strcmp(p->key,"target2")) return "Closing";
    }
    if(!strcmp(p->key,"opentarget"))return "Fully open";
    if(!strcmp(p->key,"closetarget"))return "Fully closed";
    if(!strcmp(p->key,"globaltarget"))return "Any command";
    if(!strcmp(p->key,"usetarget"))return "On use";
    return p->key;
}
static void FlowDrag(void) {
    if(flow.drag<0) return;
    int x=(int)cgs.cursorX,y=(int)cgs.cursorY;
    if(flow.drag==FLOW_LIMIT){
        flow.panX+=x-flow.dx;flow.panY+=y-flow.dy;
    }else if(flow.drag<flow.n){
        x=(int)GraphX();y=(int)GraphY();
        flowNode_t *n=&flow.node[flow.drag];
        n->x=(int)Com_Clamp(-4000,4000,n->x+x-flow.dx);
        n->y=(int)Com_Clamp(-4000,4000,n->y+y-flow.dy);
    }
    flow.dx=x;flow.dy=y;
}
// Keep the dropped header reachable and avoid covering another node's sockets.
static void FlowSettle(void) {
    if(flow.drag<0 || flow.drag>=flow.n)return;
    flowNode_t *n=&flow.node[flow.drag];
    int h=46+n->n*22;
    for(int pass=0;pass<flow.n;pass++){
        int y=n->y;
        for(int i=0;i<flow.n;i++){
            flowNode_t *b=&flow.node[i];
            if(b==n || abs(b->x-n->x)>=186)continue;
            int bottom=b->y+62+22*b->n;
            if(n->y<bottom && n->y+h+16>b->y)n->y=bottom;
        }
        if(y==n->y) break;
    }
    n->y=Q_min(4000,n->y);
    if(FY(n->y)>370)flow.panY-=FY(n->y)-220;
    if(FY(n->y)<78)flow.panY+=80-FY(n->y);
}
static void FlowMoveTo(int i) {
    FlowCancel();
    BuilderSelect(flow.node[i].id);
    flow.open=qfalse;
    studio.tab=1;
}
static void FlowDestination(int i) {
    flowNode_t *n=&flow.node[i];
    if(flow.source<0) StudioNote("Select an output first, then click this input.");
    else if(flow.source==i) StudioNote("Choose a different destination.");
    else if(!n->edit && !strcmp(n->name,"-")) StudioNote("Use Keys to name this destination first.");
    else {
        flow.dest=i;studio.until=0;
        flow.input=!flow.advanced || GraphX()<n->x+50 ? 0 : GraphX()<n->x+105?1:2;
    }
}
static qboolean FlowKey(int key,qboolean down) {
    if(!down) {
        if(key==A_MOUSE1) {
            FlowDrag();FlowSettle();flow.drag=-1;
            if(flow.connecting && flow.source>=0 && cgs.cursorY>=78 && cgs.cursorY<399){
                for(int i=flow.n-1;i>=0;i--){
                    flowNode_t *n=&flow.node[i];
                    if(GraphHit(n->x-5,n->y+23,180,23)){FlowDestination(i);break;}
                }
            }
            flow.connecting=qfalse;
        }
        return qtrue;
    }
    if(flow.typing && (key&K_CHAR_FLAG)){
        int c=key&255,len=(int)strlen(flow.idText);
        if(c>='0' && c<='9' && len<5){flow.idText[len]=c;flow.idText[len+1]=0;}
        return qtrue;
    }
    if(key&K_CHAR_FLAG) return qtrue;
    if(key==A_MOUSE1 && Hit(550,10,78,26))return FlowBack();
    if(flow.logOpen){
        if(key==A_MWHEELUP)flowHistory.offset=Q_min(Q_max(0,flowHistory.events-12),flowHistory.offset+1);
        if(key==A_MWHEELDOWN)flowHistory.offset=Q_max(0,flowHistory.offset-1);
        if(key==A_MOUSE1)flow.logOpen=qfalse;
        return qtrue;
    }
    if(BuilderBusy() || studio.queued || flow.refresh) return qtrue;
    if(!flow.typing && (key=='n'||key=='N')){FlowNew();return qtrue;}
    if(key==A_MOUSE1 && Hit(13,44,114,26)){FlowNew();return qtrue;}
    if(!page.version)return qtrue;
    if(key==A_MOUSE1 && Hit(134,44,153,26)){
        if(cgs.cursorX<171)GraphZoom(flow.zoom/1.2f,320,238);
        else if(cgs.cursorX>=250)GraphZoom(flow.zoom*1.2f,320,238);
        else GraphZoom(1,320,238);
        return qtrue;
    }
    if((key==A_MOUSE1 && Hit(295,44,67,26)) || (!flow.typing && (key=='f'||key=='F'))){
        GraphFit();return qtrue;
    }
    if(flow.typing && key==A_BACKSPACE){
        if(*flow.idText) flow.idText[strlen(flow.idText)-1]=0;
        return qtrue;
    }
    if((flow.typing && key==A_ENTER) || (key==A_MOUSE1 && Hit(100,10,61,26))){
        int id=atoi(flow.idText);
        if(*flow.idText && id<MAX_CLIENTS){StudioNote("Enter an entity number, or leave blank to clear.");return qtrue;}
        flow.pin=id;flow.window=0;
        FlowLoad();return qtrue;
    }
    if(key==A_MWHEELUP || key==A_MWHEELDOWN) {
        if(flow.drag<0)GraphZoom(flow.zoom*(key==A_MWHEELUP?1.2f:1/1.2f),cgs.cursorX,cgs.cursorY);
        return qtrue;
    }
    if(key!=A_MOUSE1)return qtrue;
    flow.typing=Hit(13,10,84,26);
    if(flow.typing) return qtrue;
    if(Hit(166,10,78,26)){
        // A stale root needs a new editor revision before reading the graph.
        FlowCancel();
        studio.until=0;
        flow.revision=page.version;
        flow.refresh=qtrue;
        BuilderSelect(page.entity);
        return qtrue;
    }
    if(!flow.n || flow.loaded!=flow.n || flow.revision!=page.version) return qtrue;
    if(Hit(249,10,73,26)){FlowLayout();return qtrue;}
    if(Hit(327,10,88,26)){if(flow.advanced)StudioSend(va("watch %d %s",flow.version,flow.watch>cg.time?"off":"live"));
        else StudioSend(va("watch %d",flow.version));
        return qtrue;}
    if(Hit(420,10,60,26) || Hit(484,10,60,26)){
        FlowCancel();
        StudioSend(cgs.cursorX<482?"history":"redo");flow.refresh=qtrue;return qtrue;
    }
    if(Hit(11,437,109,26)){FlowMoveTo(flow.select);return qtrue;}
    if(flow.source<0 && cgs.cursorY>=437 && cgs.cursorY<463){
        if(Hit(125,437,65,26) && flow.window){flow.window--;FlowLoad();}
        else if(Hit(254,437,65,26) && flow.window+1<flow.pages){flow.window++;FlowLoad();}
        else if(Hit(324,437,86,26)){
            if(flow.watch>cg.time && flow.advanced){
                Com_Printf("Watching for up to 90 seconds. Return with /builder %d and open Logic > Log.\n",page.entity);
                CG_PanelClose();return qtrue;
            }
            flow.pin=flow.node[flow.select].id;
            Com_sprintf(flow.idText,sizeof(flow.idText),"%d",flow.pin);FlowLoad();
        }
        else if(Hit(415,437,106,26))StudioNote(FlowPositions(qtrue) && FlowBookmark(qtrue)?"Layout saved for this map and node set.":"Could not save this layout.");
        else if(Hit(526,437,102,26)){flow.logOpen=qtrue;flowHistory.offset=0;}
        return qtrue;
    }
    if(flow.source>=0){
        if(Hit(126,437,115,26)){FlowCancel();return qtrue;}
        if(Hit(246,437,127,26) && strcmp(flow.node[flow.source].out[flow.port].value,"-")){
            flow.dest=-2;return qtrue;
        }
        if(Hit(433,437,191,26) && flow.dest!=-1){
            if(flow.dest>=0 && (flow.reach[flow.dest]&(1<<flow.source))){
                StudioNote("This connection would form a loop. Choose a different input.");return qtrue;
            }
            if(flow.input && flow.dest>=0)
                StudioSend(va("connect %d %d %d %d %d",flow.version,flow.source,flow.port,flow.dest,flow.input));
            else StudioSend(va("connect %d %d %d %d",flow.version,flow.source,flow.port,Q_max(flow.dest,-1)));
            FlowCancel();flow.refresh=qtrue;
            return qtrue;
        }
    }
    if(cgs.cursorY<78 || cgs.cursorY>=399) return qtrue;
    flow.dx=cgs.cursorX;flow.dy=cgs.cursorY;
    for(int i=flow.n-1;i>=0;i--){
        flowNode_t *n=&flow.node[i];
        if(!GraphHit(n->x-5,n->y,180,46+n->n*22)) continue;
        flow.select=i;
        int y=(int)GraphY()-n->y;
        if(y<23) {flow.drag=i;flow.dx=(int)GraphX();flow.dy=(int)GraphY();return qtrue;}
        if(y<46) {FlowDestination(i);return qtrue;}
        flowPort_t *port=&n->out[(y-46)/22];
        if(port->away && GraphX()>=n->x+114){
            // Recenter on the receiver and keep its sender visible.
            flow.pin=n->id;flow.window=0;
            Com_sprintf(flow.idText,sizeof(flow.idText),"%d",flow.pin);
            flow.revision=page.version;flow.refresh=qtrue;
            FlowCancel();BuilderSelect(port->away);return qtrue;
        }
        flow.connecting=qtrue;
        if(!n->edit){StudioNote("Read only. Inspect this entity to edit individual keys.");return qtrue;}
        flow.source=i;flow.port=(y-46)/22;flow.dest=-1;studio.until=0;
        return qtrue;
    }
    flow.drag=FLOW_LIMIT;return qtrue;
}
// Draw a wire with a directional arrowhead. Bound drawing to the viewport.
static void FlowWire(int x,int y,int a,int b,vec4_t col) {
    int m=x<a-16?(x+a)/2:x+13;
    if(x>=a-16){
        int bend=b-42;
        CG_FillRect(x,y,14,2,col);
        CG_FillRect(m,Q_min(y,bend),2,abs(bend-y)+2,col);
        CG_FillRect(a-12,bend,m-a+14,2,col);
        CG_FillRect(a-12,bend,2,44,col);
        CG_FillRect(a-12,b,12,2,col);
        Segment(a,b,a-7,b-4,col);Segment(a,b,a-7,b+4,col);
        return;
    }
    if(y>=50 && y<399) CG_FillRect(x,y,m-x+1,2,col);
    if(m>0 && m<640) CG_FillRect(m,Q_min(y,b),2,abs(b-y)+2,col);
    if(b>=50 && b<399) {
        CG_FillRect(Q_min(a,m),b,abs(a-m)+1,2,col);
        int d=a>m?-1:1;
        Segment(a,b,a+7*d,b-4,col);Segment(a,b,a+7*d,b+4,col);
    }
}
static void FlowDraw(void) {
    if(flow.refresh && !BuilderBusy() && !studio.queued){
        flow.refresh=qfalse;
        if(page.version!=flow.revision && page.version) FlowLoad();
    }
    if(flow.open && flow.advanced && flow.watch>cg.time && flow.watch-cg.time<15000 &&
       !BuilderBusy() && !studio.queued && !flow.refresh && cg.time>hub.lastRequest+PANEL_COMMAND_GAP){
        StudioSend(va("watch %d live",flow.version));
    }
    if(flow.fit && flow.n && flow.loaded==flow.n)GraphFit();
    FlowDrag();
    CG_FillRect(0,0,640,480,bg);
    const char *hint="Click an output, then an input. Drag headers or the background. Wheel zooms.";
    qboolean ready=flow.n && flow.loaded==flow.n && page.version==flow.revision;
    if(ready) {
        for(int i=0;i<flow.n;i++){
            flowNode_t *n=&flow.node[i];
            for(int k=0;k<n->n;k++)for(int j=0;j<flow.n;j++) if(n->out[k].mask&(1<<j)){
                flowNode_t *other=&flow.node[j];
                FlowWire(FX(n->x+171),FY(n->y+56+22*k),FX(other->x-4),FY(other->y+33),
                    cg.time<flow.pulse[i][j]?colorWhite:flow.reach[j]&(1<<i)?colorRed:
                    i==flow.select || j==flow.select?gold:muted);
            }
        }
        for(int i=0;i<flow.n;i++){
            flowNode_t *n=&flow.node[i];
            int x=n->x,y=n->y;
            if(FX(x)>639 || FX(x+175)<0 || FY(y)>399 || FY(y+46+22*n->n)<78)continue;
            GraphRect(x,y,170,46+22*n->n,bg);
            GraphRect(x,y,170,23,flow.select==i?focus:card);
            GraphRect(x,y,170,2,(flow.reach[i]&(1<<i))?colorRed:i==0?gold:i<flow.linked?mint:muted);
            GraphLabel(x+4,y+3,161,va("#%d  %s",n->id,n->type),flow.select==i?gold:colorWhite);
            GraphRect(x-4,y+30,9,9,flow.dest==i?gold:mint);
            if(flow.advanced && flow.source>=0 && flow.source!=i){
                for(int j=0;j<3;j++){
                    int bx=x+(j==0?0:j==1?50:105),w=j==0?50:j==1?55:65;
                    GraphRect(bx,y+23,w-1,22,GraphHit(bx,y+23,w,22)?focus:card);
                    GraphLabel(bx+4,y+25,w-6,j==0?"In":j==1?"Enable":"Disable",flow.dest==i && flow.input==j?gold:mint);
                }
            }else GraphLabel(x+9,y+24,156,va("In   %s",strcmp(n->name,"-")?n->name:n->edit?"Auto-name":"Unnamed"),flow.dest==i?gold:mint);
            for(int k=0;k<n->n;k++){
                flowPort_t *p=&n->out[k];
                int top=y+46+22*k;
                qboolean chosen=i==flow.source && k==flow.port;
                qboolean hover=GraphHit(x,top,174,22);
                if(chosen || hover)GraphRect(x,top,170,21,focus);
                GraphLabel(x+5,top+2,102,FlowTitle(n,k),chosen?gold:colorWhite);
                const char *status=p->away?"Go >":p->matches>1?va("%d links",p->matches):p->matches?p->mask?"Linked":"Away":strcmp(p->value,"-")?"Missing":"Free";
                GraphRect(x+111,top+2,1,16,focus);
                GraphLabel(x+116,top+2,44,status,!p->matches && strcmp(p->value,"-")?colorRed:muted);
                GraphRect(x+165,top+7,9,9,n->edit?gold:muted);
                if(hover && p->away)hint=va("Click Go to follow %s to #%d and pin this source.",p->key,p->away);
                else if(hover && !p->matches && strcmp(p->value,"-")) hint=va("No entity named '%s'. Click %s to repair this connection.",p->value,p->key);
                else if(hover)hint=va("#%d   %s   ->   %s    %s",n->id,p->key,p->value,n->edit?"Click to edit":"Read only");
            }
        }
    }
    if(ready && flow.connecting && flow.source>=0){
        flowNode_t *n=&flow.node[flow.source];
        Segment(FX(n->x+171),FY(n->y+56+22*flow.port),cgs.cursorX,cgs.cursorY,gold);
    }
    vec4_t bar={.025f,.03f,.14f,1};
    CG_FillRect(0,0,640,78,bar);CG_FillRect(0,399,640,81,bar);
    Button(13,10,84,flow.typing?va("#%s_",flow.idText):*flow.idText?va("#%s",flow.idText):"Entity ID",flow.typing);
    Button(100,10,61,"Pin",qfalse);Button(166,10,78,"Refresh",qfalse);Button(249,10,73,"Arrange",qfalse);
    Button(327,10,88,flow.watch>cg.time?(flow.advanced?"Stop Live":"Live"):"Watch",qfalse);
    Button(420,10,60,"Undo",!!(studio.history&1));Button(484,10,60,"Redo",!!(studio.history&2));Button(550,10,78,"Back",qfalse);
    if(hub.mask&64)Button(13,44,114,"+ New node",qfalse);
    Button(134,44,36,"-",qfalse);Button(173,44,74,va("%d%%",(int)(flow.zoom*100+.5f)),qfalse);
    Button(250,44,36,"+",qfalse);Button(295,44,67,"Fit",qfalse);
    CG_LmdLabel(375,48,248,"Wheel zooms   /   Drag to pan",muted);
    if(!page.version && !BuilderBusy())CG_LmdLabel(127,221,395,"Create your first node with + New node.",mint);
    if(ready) Button(11,437,109,va("Edit #%d",flow.node[flow.select].id),qfalse);
    if(ready && flow.source>=0){
        flowNode_t *n=&flow.node[flow.source];
        flowPort_t *p=&n->out[flow.port];
        hint=va("#%d  %s    Current: %s    Choose the input to activate.",n->id,p->key,p->value);
        Button(126,437,115,"Cancel",qfalse);
        if(strcmp(p->value,"-"))Button(246,437,127,"Disconnect",flow.dest==-2);
        if(flow.dest!=-1) {
            if(flow.dest>=0) {
                flowNode_t *to=&flow.node[flow.dest];
                hint=va("#%d  %s  %s  ->  #%d  %s%s",n->id,p->key,p->value,to->id,
                    !strcmp(to->name,"-")?"Auto-name":to->name,to->noUse?"   No use action. Check the target type.":"");
            }
            else hint=va("Remove #%d  %s   ->   %s",n->id,p->key,p->value);
            if(flow.dest>=0 && flow.input)hint=va("#%d %s -> new target_%s -> #%d   Uses one logical entity",
                n->id,p->key,flow.input==1?"activate":"deactivate",flow.node[flow.dest].id);
            Button(433,437,191,flow.dest==-2?"Confirm disconnect":strcmp(p->value,"-")?"Replace connection":"Connect",qtrue);
        }
    } else if(ready){
        if(flow.until>cg.time)hint=flowHistory.events?flowHistory.log[(flowHistory.events-1)%64]:va("Live   #%d fired #%d",flow.node[flow.from].id,flow.node[flow.to].id);
        Button(125,437,65,"Prev",qfalse);
        CG_LmdLabel(194,441,60,va("%d/%d",flow.window+1,flow.pages),mint);
        Button(254,437,65,"Next",qfalse);
        Button(324,437,86,flow.watch>cg.time && flow.advanced?"Play test":"Pin node",qfalse);
        if(flow.watch>cg.time && flow.advanced && Hit(324,437,86,26))
            hint=va("Try it yourself. Return with /builder %d and open Logic > Log.",page.entity);
        Button(415,437,106,"Save layout",qfalse);
        Button(526,437,102,va("Log (%d)",Q_min(64,flowHistory.events)),flow.logOpen);
    }
    else if(!page.version)hint="N   Create an entity and place it in the world to start a graph.";
    else hint="No graph received. Refresh or return to the inspector.";
    if(ready && flow.pin && flow.node[0].id!=flow.pin && (flow.n<2 || flow.node[1].id!=flow.pin) && flow.source<0)
        hint="Pinned ID unavailable. Check the number or clear it and press Pin.";
    if(cg.time<studio.until) hint=studio.reply;
    if(BuilderBusy() || studio.queued) hint="Waiting for the server...";
    CG_LmdLabel(16,407,603,hint,gold);
    if(flow.logOpen){
        CG_FillRect(38,54,564,340,bar);
        CG_LmdLabel(52,65,535,va("Newest first    Wheel to scroll    Click to close    Dropped %d",flowHistory.dropped),gold);
        if(!flowHistory.events)CG_LmdLabel(52,104,520,"Press Watch and trigger an entity to see dispatched or blocked uses.",mint);
        for(int i=0;i<12 && flowHistory.offset+i<Q_min(64,flowHistory.events);i++)
            CG_LmdLabel(52,96+23*i,532,flowHistory.log[(flowHistory.events-1-flowHistory.offset-i)%64],colorWhite);
    }
}
