// The gallery only registers the four previews on the current page.
static struct { char path[8][MAX_QPATH]; } recentAssets[2];
static void RememberAsset(const char *name) {
    char (*paths)[MAX_QPATH]=recentAssets[assets.models?1:0].path;
    int i=0;
    while(i<7 && Q_stricmp(paths[i],name)) i++;
    if(i) memmove(paths+1,paths,i*MAX_QPATH);
    Q_strncpyz(paths[0],name,MAX_QPATH);
}
static void AssetThumbnail(int index,int x,int y) {
    const char *path=AssetPath(index);
    if(!assets.tried[index]) {
        assets.tried[index]=qtrue;
        assets.thumb[index]=assets.models?trap->R_RegisterModel(va("%s.md3",path)):trap->R_RegisterShaderNoMip(path);
    }
    qhandle_t h=assets.thumb[index];
    CG_FillRect(x,y,84,86,Hit(x,y,84,86)?focus:card);
    if(h && assets.models && cg_drawIcons.integer && cg_draw3DIcons.integer){
        vec3_t lo,hi,c,axis[3],pos,angles={12,Hit(x,y,84,86)?cg.time*.05f:35,0};
        trap->R_ModelBounds(h,lo,hi);
        VectorAdd(lo,hi,c); VectorScale(c,.5f,c);
        AnglesToAxis(angles,axis);
        for(int i=0;i<3;i++) pos[i]=-c[0]*axis[0][i]-c[1]*axis[1][i]-c[2]*axis[2][i];
        pos[0]+=Q_max(8.f,Distance(lo,hi)*2.1f);
        CG_Draw3DModel((x+9)*cgs.screenXScale,y*cgs.screenYScale,65*cgs.screenXScale,65*cgs.screenYScale,h,NULL,0,0,pos,angles);
    } else if(h && !assets.models) { trap->R_SetColor(NULL); CG_DrawPic(x+9,y,65,65,h); }
    ClipText(x+3,y+65,78,strrchr(path,'/')+1,colorWhite);
}
static qboolean Gallery(qboolean draw) {
    if(GuideButton(166,423,97,assets.grid?"Preview":"Gallery",assets.grid,draw)){
        assets.grid=!assets.grid;
        assets.start=assets.current<0?0:assets.current/4*4;
        assets.recent=qfalse;
        return qtrue;
    }
    if(GuideButton(271,423,97,"Recent",assets.recent,draw)){
        assets.recent=!assets.recent;
        assets.grid=qfalse;
        return qtrue;
    }
    if(assets.recent){
        char (*paths)[MAX_QPATH]=recentAssets[assets.models?1:0].path;
        if(draw && !paths[0][0]) CG_LmdLabel(415,140,165,"No recent previews.",muted);
        for(int i=0;i<8 && paths[i][0];i++){
            const char *label=strrchr(paths[i],'/');
            if(GuideButton(411,123+32*i,175,label?label+1:paths[i],qfalse,draw)){
                assets.query[0]=0;
                FilterAssets();
                for(int j=0;j<assets.count;j++) if(!Q_stricmp(paths[i],AssetPath(j))){RevealAsset(j);break;}
                return qtrue;
            }
        }
        return draw || Hit(411,122,175,265);
    }
    if(!assets.grid) return qfalse;
    for(int i=0;i<4 && assets.start+i<assets.count;i++) {
        int x=412+88*(i%2),y=125+90*(i/2);
        if(draw) {
            AssetThumbnail(assets.start+i,x,y);
            if(Hit(x,y,84,86)) CG_LmdLabel(215,395,371,AssetPath(assets.start+i),mint);
        } else if(Hit(x,y,84,86)) {RevealAsset(assets.start+i);return qtrue;}
    }
    if(GuideButton(411,314,85,"Prev",qfalse,draw)) assets.start=Q_max(0,assets.start-4);
    if(GuideButton(501,314,85,"Next",qfalse,draw) && assets.start+4<assets.count) assets.start+=4;
    if(draw) CG_LmdLabel(416,354,162,va("%d / %d files",Q_min(assets.start+4,assets.count),assets.count),gold);
    return draw || Hit(411,122,175,265);
}
