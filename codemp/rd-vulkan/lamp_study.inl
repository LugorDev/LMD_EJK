// Temporary lighting studies for local maps. No server commands, persistent
// settings or spawned entities. Map changes invalidate every undo snapshot.
namespace LampStudy {
struct Fixture {
    vec3_t pos;
    vec3_t color;
    float radius, strength, falloff;
    bool enabled, shadow;
};
struct Layout { Fixture fixtures[8]; int selected; };
struct Editor {
    Layout current, history[16];
    int count, next;
    unsigned map;
    vec3_t eye, forward;
    void commit(const Layout &layout) {
        history[next]=current;
        next=(next+1)%16;
        if(count<16)++count;
        current=layout;
    }
    void undo() {
        if(!count)return;
        --count;
        next=(next+15)%16;
        current=history[next];
    }
};
static Editor editor;
static bool local() {
    const char *ip=ri.Cvar_VariableString("cl_currentServerIP");
    return ip && (!Q_stricmp(ip,"loopback") || !strcmp(ip,"127.0.0.1") ||
        !strncmp(ip,"127.0.0.1:",10) || !strcmp(ip,"::1") || !strncmp(ip,"[::1]:",6));
}
static bool number(int arg,float lo,float hi,float &result) {
    const char *s=ri.Cmd_Argv(arg);
    char *end=nullptr;
    float v=strtof(s,&end);
    if(end==s || *end || !(v>=lo && v<=hi))return false;
    result=v;
    return true;
}
static void help() {
    ri.Printf(PRINT_ALL,"vkLamp aim | above | add x y z | select 1..8 | move dx dy dz\n"
        "vkLamp color R G B (0..255) | radius 32..1200 | strength 0..2 | falloff 0..1 | shadow 0/1\n"
        "vkLamp list | delete | clear | undo. Local preview only. Changes expire on map reload.\n");
}
static void list() {
    int used=0;
    for(int i=0;i<8;i++) {
        const Fixture &l=editor.current.fixtures[i];
        if(!l.enabled)continue;
        ++used;
        ri.Printf(PRINT_ALL,"%c%d at %.1f %.1f %.1f RGB %.0f %.0f %.0f radius %.1f strength %.2f falloff %.2f shadow %d\n",
            i==editor.current.selected?'*':' ',i+1,l.pos[0],l.pos[1],l.pos[2],l.color[0],l.color[1],l.color[2],
            l.radius,l.strength,l.falloff,int(l.shadow));
    }
    if(!used)ri.Printf(PRINT_ALL,"No preview lamps.\n");
}
static bool point(vec3_t out,bool above) {
    const vec3_t up={0,0,1};
    vec3_t end;
    const float *dir=above?up:editor.forward;
    VectorMA(editor.eye,2048.f,dir,end);
    trace_t t={};
    ri.CM_BoxTrace(&t,editor.eye,end,NULL,NULL,0,CONTENTS_SOLID|CONTENTS_TERRAIN,qfalse);
    if(t.startsolid || t.allsolid || t.fraction>=1 || (t.surfaceFlags&SURF_SKY))return false;
    VectorMA(t.endpos,8.f,t.plane.normal,out);
    return true;
}
static void command() {
    if(!tr.world || !editor.map || editor.map!=tr.world->transportId || !local()) {
        ri.Printf(PRINT_ALL,"vkLamp needs a running local map.\n");return;
    }
    int n=ri.Cmd_Argc();
    const char *op=ri.Cmd_Argv(1);
    auto is=[&](const char *name,int argc){return n==argc && !Q_stricmp(op,name);};
    if(is("list",2))return list();
    if(is("undo",2)){editor.undo();return list();}
    Layout next=editor.current;
    if(is("clear",2))next=Layout{};
    else if(is("select",3)) {
        float slot;
        if(!number(2,1,8,slot)||int(slot)!=slot||!next.fixtures[int(slot)-1].enabled)return help();
        editor.current.selected=int(slot)-1;
        return list();
    } else {
        const bool add=is("add",5) || is("aim",2) || is("above",2);
        if(add) {
            int i=0;
            while(i<8 && next.fixtures[i].enabled)++i;
            if(i==8){ri.Printf(PRINT_ALL,"All eight preview slots are in use.\n");return;}
            next.selected=i;
        }
        Fixture &l=next.fixtures[next.selected];
        if(add) {
            l=Fixture{{},{255,213,167},380,0.8f,0,true,true};
            if(is("add",5)) {
                for(int i=0;i<3;i++)if(!number(i+2,-65536,65536,l.pos[i]))return help();
            } else if(!point(l.pos,is("above",2))) {
                ri.Printf(PRINT_ALL,"Aim at a nearby solid surface.\n");return;
            }
        } else if(!l.enabled)return help();
        else if(is("color",5)) {
            for(int i=0;i<3;i++)if(!number(i+2,0,255,l.color[i]))return help();
        } else if(is("move",5)) {
            for(int i=0;i<3;i++){
                float amount;
                if(!number(i+2,-4096,4096,amount))return help();
                l.pos[i]+=amount;
                if(fabsf(l.pos[i])>65536)return help();
            }
        } else if(is("radius",3)){if(!number(2,32,1200,l.radius))return help();}
        else if(is("strength",3)){if(!number(2,0,2,l.strength))return help();}
        else if(is("falloff",3)){if(!number(2,0,1,l.falloff))return help();}
        else if(is("shadow",3)){
            float enabled;
            if(!number(2,0,1,enabled) || (enabled!=0 && enabled!=1))return help();
            l.shadow=enabled!=0;
        } else if(is("delete",2)) {
            l=Fixture{};
            for(int i=0;i<8;i++)if(next.fixtures[i].enabled){next.selected=i;break;}
        } else return help();
        if(l.enabled && (ri.CM_PointContents(l.pos,0)&(CONTENTS_SOLID|CONTENTS_TERRAIN))) {
            ri.Printf(PRINT_ALL,"Preview lamp inside solid geometry.\n");return;
        }
    }
    editor.commit(next);
    list();
}
static void render(const refdef_t *fd) {
    if(!tr.world || (fd->rdflags&(RDF_NOWORLDMODEL|RDF_SKYBOXPORTAL)))return;
    if(editor.map!=tr.world->transportId)editor=Editor{};
    editor.map=tr.world->transportId;
    VectorCopy(fd->vieworg,editor.eye);
    VectorCopy(fd->viewaxis[0],editor.forward);
    if(!editor.current.fixtures[editor.current.selected].enabled)return;
    if(!local()){editor=Editor{};return;}
    if(!r_dynamiclight->integer || r_vertexLight->integer || r_dlightMode->integer!=2)return;
    for(const Fixture &l:editor.current.fixtures) {
        if(!l.enabled || l.strength<=0 || r_numdlights>=ARRAY_LEN(backEndData->dlights))continue;
        trace_t t={};
        ri.CM_BoxTrace(&t,fd->vieworg,l.pos,NULL,NULL,0,CONTENTS_SOLID|CONTENTS_TERRAIN,qfalse);
        if(t.startsolid || t.fraction<1)continue;
        const int before=r_numdlights;
        const float k=l.strength/255.f;
        RE_AddDynamicLightToScene(l.pos,l.radius,l.color[0]*k,l.color[1]*k,l.color[2]*k,0);
        if(before<r_numdlights) {
            auto &light=backEndData->dlights[before];
            light.ceiling=true;
            light.noShadow=!l.shadow;
            light.falloff=l.falloff;
        }
    }
}
}
void R_LampStudy_f(){LampStudy::command();}
