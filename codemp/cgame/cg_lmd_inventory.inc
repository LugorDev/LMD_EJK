// The server exposes two filtered lists. Keep their original inventory IDs
// while presenting one continuous inventory, including mixed-category pages.
#define BAG_ROWS 12
#define BAG_BATCH (BAG_ROWS*2)
typedef struct { int id,serial; char name[96], info[256]; qboolean quest; } inventoryRow_t;
typedef struct {
    inventoryRow_t rows[BAG_BATCH];
    int offset,count,total;
    qboolean complete;
} inventoryBatch_t;
static struct {
    inventoryBatch_t batch[2];
    inventoryRow_t rows[BAG_ROWS];
    int first,count,total,request;
    qboolean queued,usingItem,complete;
    char result[128];
} bag;

static qboolean InventoryPage(void) {
    return Page("inventory list General") || (Page("!trade") && page.itemPick);
}

static void InventoryQueue(int category,int offset) {
    bag.request=category;
    bag.queued=qtrue;
    bag.complete=qfalse;
    inventoryBatch_t *b=&bag.batch[category];
    memset(b,0,sizeof(*b));
    b->offset=offset;
}

static void InventoryLoad(int first) {
    memset(&bag,0,sizeof(bag));
    bag.first=first;
    hub.pending=0;
    InventoryQueue(0,0);
}

static void InventoryView(void) {
    if(page.itemPick) bag.batch[1].complete=qtrue;
    if(!bag.batch[1].complete){
        InventoryQueue(1,Q_max(0,bag.first-bag.batch[0].total));
        return;
    }
    bag.total=bag.batch[0].total+bag.batch[1].total;
    if(bag.first>=bag.total)bag.first=Q_max(0,bag.total-1)/BAG_ROWS*BAG_ROWS;
    bag.count=Q_min(BAG_ROWS,bag.total-bag.first);
    for(int i=0;i<bag.count;i++){
        int index=bag.first+i;
        int quest=index>=bag.batch[0].total;
        if(quest)index-=bag.batch[0].total;
        inventoryBatch_t *b=&bag.batch[quest];
        if(index<b->offset || index>=b->offset+b->count){
            // A whole page must fit even when its first row is a quest item.
            int start=quest?Q_max(0,bag.first-bag.batch[0].total):bag.first;
            InventoryQueue(quest,index<b->offset?Q_max(0,start-BAG_ROWS):start);
            return;
        }
        bag.rows[i]=b->rows[index-b->offset];
    }
    bag.complete=qtrue;
}
// Parse before the general console view wraps long lines. The displayed
// index belongs to the whole inventory, not the filtered list.
static void InventoryPrint(const char *text) {
    inventoryBatch_t *batch=&bag.batch[bag.request];
    while (*text) {
        char line[MAX_STRING_CHARS],*end;
        int len=(int)strcspn(text,"\r\n");
        Q_strncpyz(line,text,Q_min(len+1,(int)sizeof(line)));
        text+=len;
        text+=strspn(text,"\r\n");
        if (!strncmp(line,"^5",2) && line[2]>='0' && line[2]<='9') {
            long id=strtol(line+2,&end,10);
            if (id<0 || id>=10000 || batch->count>=BAG_BATCH || strncmp(end,"    ",4)) continue;
            end+=strspn(end," ");
            if (strncmp(end,"^2",2)) continue;
            char *name=end+2;
            // The server pads names to 25 bytes. Ignore colors inside the name.
            if (strlen(name)<28) continue;
            char *info=strstr(name+25," ^3");
            if (!info) continue;
            *info=0;
            info+=3;
            Q_CleanStr(name);
            Q_CleanStr(info);
            for (end=name+strlen(name);end>name && end[-1]==' ';) *--end=0;
            int k=batch->count++;
            batch->rows[k].id=(int)id;
            batch->rows[k].quest=bag.request!=0;
            Q_strncpyz(batch->rows[k].name,name,sizeof(batch->rows[k].name));
            Q_strncpyz(batch->rows[k].info,info,sizeof(batch->rows[k].info));
        } else if (!strncmp(line,"^2",2)) {
            Q_CleanStr(line);
            long count=strtol(line,&end,10);
            if (count==25 && !strncmp(end," out of ",8)) count=strtol(end+8,&end,10);
            if (count<0 || count>10000 || (strcmp(end," items displayed") &&
                strcmp(end," items displayed.") && strcmp(end," item displayed."))) continue;
            if (batch->count!=Q_min(count,BAG_BATCH)) continue;
            batch->total=batch->offset+(int)count;
            batch->complete=qtrue;
        }
    }
}

static void InventorySlots(void) {
    inventoryBatch_t *b=&bag.batch[bag.request];
    int argc=trap->Cmd_Argc();
    if (argc>52 || argc%2) return;
    for (int i=2;i<argc;i+=2) {
        int id=atoi(CG_Argv(i)),serial=atoi(CG_Argv(i+1));
        if (serial<=0 || serial>999999999) continue;
        for (int j=0;j<b->count;j++) if (b->rows[j].id==id) b->rows[j].serial=serial;
    }
}

static void InventoryEnd(void) {
    if (bag.usingItem) {
        InventoryLoad(bag.first);
        if (hub.lines) {
            Q_strncpyz(bag.result,hub.output[0],sizeof(bag.result));
            Q_CleanStr(bag.result);
        }
    }
    else if(bag.batch[bag.request].complete){
        inventoryBatch_t *b=&bag.batch[bag.request];
        if(!b->count && b->offset)InventoryQueue(bag.request,0);
        else InventoryView();
    }
}

static void InventoryTurn(int direction) {
    if (hub.waiting || bag.queued || !bag.complete) return;
    int first=bag.first+direction*BAG_ROWS;
    if (first<0 || first>=bag.total) return;
    hub.pending=0;
    bag.result[0]=0;
    bag.first=first;
    InventoryView();
}

static qhandle_t BagIcon(const char *name) {
    static const struct { const char *word;int id; } icons[]={
        {"medpac",HI_MEDPAC},{"medkit",HI_MEDPAC},{"jetpack",HI_JETPACK},{"shield",HI_SHIELD},
        {"binocular",HI_BINOCULARS},{"sentry",HI_SENTRY_GUN},{"seeker",HI_SEEKER}
    };
    for(int i=0;i<ARRAY_LEN(icons);i++) if(Q_stristr(name,icons[i].word)) return cgs.media.invenIcons[icons[i].id];
    return 0;
}
static void InventoryClick(void) {
    if (bag.queued || hub.waiting) return;
    if (!bag.complete) {
        if (Hit(165,423,100,26)) InventoryLoad(bag.first);
        return;
    }
    if(hub.pending) {
        int row=0;
        while(row<bag.count && bag.rows[row].id!=hub.pending-1)row++;
        if(row==bag.count){hub.pending=0;return;}
        if (Hit(215,370,110,26)) { hub.pending=0;bag.result[0]=0; }
        else if(Hit(452,370,134,26)) {
            if(bag.rows[row].quest) SelectAction(7);
            else if(page.revision) Q_strncpyz(bag.result,"Finish the pending trade first.",sizeof(bag.result));
            else {
                int id=hub.pending-1;
                SelectAction(6);
                page.itemSerial=bag.rows[row].serial;
                Com_sprintf(page.input[2],160,"%d",id);
                Q_strncpyz(page.itemLabel,bag.rows[row].name,sizeof(page.itemLabel));
            }
        } else if (Hit(329,370,119,26) && !bag.rows[row].quest) {
            if(cg.time<hub.lastRequest+PANEL_COMMAND_GAP){
                Q_strncpyz(bag.result,"Wait a moment before using this item.",sizeof(bag.result));
                return;
            }
            int id=hub.pending-1;
            hub.pending=0;
            bag.usingItem=qtrue;
            bag.complete=qfalse;
            Request(va("inventory use %d",id));
        }
        return;
    }
    if (Hit(165,423,100,26)) InventoryTurn(-1);
    else if (Hit(375,423,100,26)) InventoryTurn(1);
    else if (Hit(215,142,371,20*BAG_ROWS)) {
        int row=((int)cgs.cursorY-142)/20;
        if (row>=bag.count) return;
        if (page.itemPick) {
            page.itemPick=qfalse;
            page.confirm=0;
            page.itemSerial=bag.rows[row].serial;
            Com_sprintf(page.input[2],160,"%d",bag.rows[row].id);
            Q_strncpyz(page.itemLabel,bag.rows[row].name,sizeof(page.itemLabel));
            return;
        }
        hub.pending=bag.rows[row].id+1;
        bag.result[0]=0;
    }
}
static void InventoryDetail(int row) {
    const char *name=bag.rows[row].name;
    qhandle_t icon=BagIcon(name);
    qboolean general=!bag.rows[row].quest;
    CG_FillRect(215,122,371,74,focus);
    if(icon) CG_DrawPic(223,131,54,54,icon);
    else CG_LmdLabel(224,147,50,va("#%d",bag.rows[row].id),gold);
    CG_LmdLabel(286,135,291,name,colorWhite);
    CG_LmdLabel(286,161,290,va("%s    Item %d",general?"Inventory":"Quest items",bag.rows[row].id),mint);
    Paragraph(227,211,344,7,*bag.rows[row].info?bag.rows[row].info:
        general?"This item has no description.":"Quest items are used by map objectives.",colorWhite);
    CG_LmdLabel(225,336,355,bag.result,gold);
    Button(215,370,110,"Items",qfalse);
    if(general) Button(329,370,119,"Use item",qfalse);
    Button(452,370,134,general?"Offer in trade":"Journal",qfalse);
}

static void DrawInventory(void) {
    if (bag.queued && cg.time>=hub.lastRequest+PANEL_COMMAND_GAP) {
        bag.queued=qfalse;
        Request(va("inventory list %s %d%s",bag.request?"Quest":"General",bag.batch[bag.request].offset,bag.request?"":" slots"));
    }
    CG_FillRect(215,119,371,264,card);
    if(hub.pending && bag.complete) {
        for(int i=0;i<bag.count;i++) if(bag.rows[i].id==hub.pending-1){InventoryDetail(i);return;}
        hub.pending=0;
    }
    if (bag.queued || hub.waiting || !bag.complete || !bag.count) {
        qboolean loading=bag.queued || hub.waiting;
        CG_LmdLabel(225,144,350,loading?"Loading...":!hub.count?"Log in to view your items.":
            !bag.complete?"Unable to load items.":"Your inventory is empty.",muted);
        if (!loading && bag.result[0]) CG_LmdLabel(225,172,350,bag.result,gold);
        if (!loading && !bag.complete) CG_LmdButton(165,423,100,"RETRY");
        return;
    }
    CG_LmdLabel(222,120,31,"ID",gold);
    CG_LmdLabel(258,120,117,"Item",gold);
    CG_LmdLabel(381,120,198,"Details",gold);
    for (int i=0;i<BAG_ROWS;i++) {
        int k=i,y=142+20*i;
        if (k>=bag.count) break;
        qboolean selected=hub.pending==bag.rows[k].id+1;
        if (selected || Hit(215,y,371,20)) CG_FillRect(215,y,371,20,focus);
        CG_LmdLabel(222,y,31,va("%d",bag.rows[k].id),muted);
        qboolean general=!bag.rows[k].quest;
        qhandle_t icon=general?BagIcon(bag.rows[k].name):0;
        if(icon) CG_DrawPic(254,y+1,17,17,icon);
        else CG_LmdLabel(255,y,17,general?"+":"Q",gold);
        CG_LmdLabel(274,y,101,bag.rows[k].name,colorWhite);
        CG_LmdLabel(381,y,198,bag.rows[k].info,muted);
    }
    CG_LmdLabel(218,387,368,bag.result[0]?bag.result:page.itemPick?"Select an item for your offer. Back keeps the draft.":"Q = quest item. Select an item for details.",muted);
    if (bag.first) CG_LmdButton(165,423,100,"PREV");
    if (bag.first+BAG_ROWS<bag.total) CG_LmdButton(375,423,100,"NEXT");
    CenterText(320,426,va("%d - %d  /  %d",bag.first+1,Q_min(bag.total,bag.first+BAG_ROWS),bag.total),lmdStyle.body,1,colorWhite);
}
