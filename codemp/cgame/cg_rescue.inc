// Wire modes match Lmd_Rescue.inc. No coordinates or names are accepted from commands.
enum { R_OFF,R_CALL,R_WAIT,R_MARK,R_NEAR,R_DRAG,R_PULL,R_AID,R_RECEIVE,R_BLOCK,R_HIT,R_UP,R_SAVED,R_DEAD };
static struct { int mode,peer,end,start,changed,expires,forced,retryAt,windowMs,holdMs; qboolean hold; } rescue;
static void RescueReceive(void){
    int argc=trap->Cmd_Argc();
    if(argc!=6 && ((argc!=7 && argc!=8 && argc!=10) || strcmp(CG_Argv(6),"hold")))return;
    int mode=atoi(CG_Argv(2)),peer=atoi(CG_Argv(3));
    if(mode<0 || mode>R_DEAD || peer< -1 || peer>=MAX_CLIENTS)return;
    if(mode!=rescue.mode || peer!=rescue.peer)rescue.changed=cg.time;
    rescue.hold=argc>=7;
    rescue.forced=argc>=8?atoi(CG_Argv(7)):-1;
    // Servers predating res4 use the original fixed durations.
    rescue.windowMs=argc==10?atoi(CG_Argv(8)):0;
    rescue.holdMs=argc==10?atoi(CG_Argv(9)):0;
    if(rescue.windowMs<=0)rescue.windowMs=20000;
    if(rescue.holdMs<=0)rescue.holdMs=3000;
    rescue.mode=mode;rescue.peer=peer;
    rescue.end=atoi(CG_Argv(4));rescue.start=atoi(CG_Argv(5));
    rescue.expires=cg.time+1750;
}
qboolean CG_RescueWaiting(void){
    return cg_draw2D.integer && rescue.expires>cg.time && rescue.end>cg.time &&
        (rescue.mode==R_CALL || rescue.mode==R_WAIT || rescue.mode==R_PULL || rescue.mode==R_RECEIVE);
}
static void RescueRing(float x,float y,float radius,float fill,vec4_t color){
    float ratio=cgs.widthRatioCoef;
    vec4_t track={.28f,.47f,.56f,.48f};
    for(int k=0;k<40;k++){
        float a=k*2*M_PI/40;
        trap->R_SetColor(k<fill*40?color:track);
        CG_DrawRotatePic2(x+sinf(a)*radius*ratio,y-cosf(a)*radius,
            1.8f*ratio,3.8f,k*9.0f,cgs.media.whiteShader);
    }
    trap->R_SetColor(NULL);
    CG_FillRect(x-5*ratio,y-1.5f,10*ratio,3,color);
    CG_FillRect(x-1.5f*ratio,y-5,3*ratio,10,color);
}
// Retry a lost join-time capability message once per death. Only a
// server response can offer a revive or supply a respawn deadline.
static void RescueHandshake(void){
    if(cg.snap->ps.pm_type!=PM_DEAD){rescue.retryAt=0;return;}
    if(cg.demoPlayback || rescue.retryAt<0 || rescue.expires>cg.time ||
       strcmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO),"lmdAch"),"1"))return;
    if(!rescue.retryAt)rescue.retryAt=cg.time+650;
    if(cg.time>=rescue.retryAt){
        trap->SendClientCommand("ach hello 1 panel1 dlg1 res1 res2 res3 res4");
        rescue.retryAt=-1;
    }
}
static const char *RescueRequestHint(int mode,int key){
    const char *action=mode==R_CALL?"request revival":"cancel request";
    if(key>=33 && key<=126)return va("Press [%c] to %s",key,action);
    if(key<0)return "Bind +use to request revival";
    return va("Press USE to %s",action);
}
static void RescueDraw(void){
    int mode=rescue.mode,id=rescue.peer;
    if(!mode || rescue.expires<=cg.time || !cg_draw2D.integer || (cg.showScores && cg.snap->ps.pm_type!=PM_DEAD) ||
       (rescue.end && rescue.end<=cg.time) || cg.predictedPlayerState.pm_type==PM_INTERMISSION)return;
    int remain=Q_max(0,rescue.end-cg.time);
    qboolean aid=mode==R_AID || mode==R_RECEIVE;
    float progress=aid?Com_Clamp(0,1,(cg.time-rescue.start)/(float)rescue.holdMs):rescue.end?Com_Clamp(0,1,remain/(float)rescue.windowMs):1;
    vec4_t teal={.28f,1,.81f,1},ice={.48f,.83f,1,1},red={1,.37f,.24f,1};
    vec4_t panel={.015f,.046f,.079f,.94f},line={.23f,.38f,.46f,.65f},paper={.83f,.92f,.98f,1};
    float *accent=aid || mode==R_UP || mode==R_SAVED?teal:mode==R_BLOCK || mode==R_HIT || remain<5000?red:ice;
    // Leave the killer heading and player rows visible during a rescue.
    if(cg.scoreBoardShowing && cg.snap->ps.pm_type==PM_DEAD &&
       (mode==R_CALL || mode==R_WAIT || mode==R_RECEIVE || mode==R_PULL || mode==R_DEAD)){
        int key=trap->Key_GetKey("+use");
        if(key>='a' && key<='z')key-='a'-'A';
        CG_FillRect(38,446,564,30,panel);
        const char *action=mode==R_DEAD?(rescue.start<0?"Revival disabled on this server":"Revival unavailable for this death"):
            mode==R_RECEIVE?"Being revived. Use to cancel":mode==R_PULL?"Being moved. Use to cancel":RescueRequestHint(mode,key);
        Paint(48,450,.56f,paper,action);
        if(mode!=R_DEAD){
            Paint(263,450,.56f,accent,aid?va("Reviving %d%%",(int)(progress*100)):va("Rescue %.1fs",remain*.001f));
            CG_FillRect(38,474,564*progress,2,accent);
        }
        const char *respawn=rescue.forced>0?va("Forced respawn in %.1fs",Q_max(0,rescue.forced-cg.time)*.001f):
            rescue.forced==0?"Forced respawn off":"Attack to respawn";
        Paint(590-CG_Text_WidthInt(respawn,.54f,FONT_MEDIUM),450,.54f,ice,respawn);
        return;
    }
    // The rescue window and the server's forced respawn deadline are independent.
    if(cg.snap->ps.pm_type==PM_DEAD && rescue.forced>=0){
        int left=Q_max(0,rescue.forced-cg.time);
        int y=mode==R_DEAD?416:421;
        const char *label=rescue.forced?va("Forced respawn in %.1fs",left*.001f):"Forced respawn off";
        CG_FillRect(185,y,270,24,panel);
        Paint(195,y+3,.52f,paper,"Attack to respawn");
        Paint(445-CG_Text_WidthInt(label,.52f,FONT_MEDIUM),y+3,.52f,
            rescue.forced && left<5000?red:ice,label);
    }
    if(mode==R_DEAD){
        if(cg.snap->ps.pm_type==PM_DEAD){
            CG_FillRect(185,391,270,24,panel);
            Paint(195,394,.52f,ice,rescue.start<0?"Revival disabled on this server":"Revival unavailable for this death");
        }
        return;
    }
    char name[64]="";
    if(id>=0 && cgs.clientinfo[id].infoValid){
        Q_strncpyz(name,cgs.clientinfo[id].name,sizeof(name));Q_CleanStr(name);
        while(*name && CG_Text_Width(name,.51f,FONT_MEDIUM)>100)name[strlen(name)-1]=0;
    }
    if(mode==R_MARK || mode==R_NEAR){
        if(id>=0 && cg_entities[id].currentValid && (cg_entities[id].currentState.eFlags&EF_DEAD)){
            vec3_t pos;
            VectorCopy(cg_entities[id].lerpOrigin,pos);pos[2]+=12;
            float x,y;
            if(CG_WorldCoordToScreenCoord(pos,&x,&y) && x>46 && x<594 && y>42 && y<415){
                float pulse=.5f+.5f*sinf(cg.time*(remain<5000?.015f:.007f));
                trap->R_SetColor(panel);
                CG_DrawRotatePic2(x,y,25*cgs.widthRatioCoef,25,45,cgs.media.whiteShader);
                trap->R_SetColor(NULL);
                RescueRing(x,y,10+pulse,progress,accent);
                if(mode==R_MARK){
                    const char *label=va("%s   %ds",name,(remain+999)/1000);
                    int w=CG_Text_WidthInt(label,.48f,FONT_MEDIUM);
                    int left=Com_Clamp(3,636-w,x-w*.5f);
                    CG_FillRect(left-3,y+17,w+6,17,panel);
                    Paint(left,y+18,.48f,paper,label);
                }
            }
        }
        if(mode==R_MARK)return;
    }
    static const char *const titles[]={"","WOUNDED","HELP REQUESTED","","RESCUE","DRAGGING","BEING MOVED",
        "REVIVING","RECEIVING AID","PATH BLOCKED","INTERRUPTED","REVIVED","RESCUE COMPLETE"};
    static const char *const hint[]={"","Use to call for help    /    Attack to respawn","Use to withdraw    /    Attack to respawn",
        "","Tap Use to drag    /    Hold Use to revive","Tap Use to let go","Use to stop being moved",
        "Hold Use and stay still","Stay still while your ally helps","Move the body to clear ground","Took damage. Hold Use to try again","Back on your feet","Your teammate is back in action"};
    float in=Com_Clamp(0,1,(cg.time-rescue.changed)/180.f);
    int y=362+(int)(5*(1-in)*(1-in));
    CG_FillRect(185,y,270,53,panel);
    CG_FillRect(185,y,2,53,accent);
    CG_FillRect(185,y,270,1,line);
    RescueRing(208,y+26,15,progress,accent);
    Paint(229,y+5,.57f,accent,titles[mode]);
    if(*name && (mode==R_DRAG || mode==R_NEAR || mode==R_AID || mode==R_RECEIVE || mode==R_PULL)){
        int x=235+CG_Text_WidthInt(titles[mode],.57f,FONT_MEDIUM);
        if(x+CG_Text_WidthInt(name,.51f,FONT_MEDIUM)<407)Paint(x,y+6,.51f,paper,name);
    }
    if(rescue.end){
        const char *clock=aid?va("%d%%",(int)(progress*100)):
            (mode==R_CALL || mode==R_WAIT)?va("Rescue %.1fs",remain*.001f):va("%.1fs",remain*.001f);
        Paint(446-CG_Text_WidthInt(clock,.58f,FONT_MEDIUM),y+5,.58f,accent,clock);
    }
    const char *help=hint[mode];
    int key=trap->Key_GetKey("+use");
    if(key>='a' && key<='z')key-='a'-'A';
    if(key>='A' && key<='Z'){
        if(mode==R_NEAR)help=va("Tap [%c] to drag    /    Hold [%c] to revive",key,key);
        if(mode==R_CALL)help=va("[%c] Call for help    /    Attack to respawn",key);
        if(mode==R_WAIT)help=va("[%c] Withdraw    /    Attack to respawn",key);
        if(mode==R_DRAG)help=va("Tap [%c] to let go",key);
        if(mode==R_AID)help=va("Hold [%c] and stay still",key);
        if(mode==R_PULL)help=va("[%c] Stop being moved",key);
    }
    if(rescue.hold){
        if(mode==R_NEAR)help=key>='A' && key<='Z'?va("Hold [%c] to revive. Move to drag.",key):"Hold Use to revive. Move to drag.";
        if(mode==R_DRAG)help="Keep holding. Stop to revive.";
        if(mode==R_AID)help="Hold Use to revive. Move to drag.";
        if(mode==R_RECEIVE)help="Being revived. Press Use to cancel.";
    }
    if(mode==R_CALL || mode==R_WAIT)help=RescueRequestHint(mode,key);
    Paint(229,y+25,.53f,paper,help);
    CG_FillRect(229,y+45,216,2,line);
    CG_FillRect(229,y+45,216*progress,2,accent);
}
