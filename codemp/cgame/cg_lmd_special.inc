// Lugormod v4 catalogue. Only the list, ownership and prices are sent by the server.
// Never request help via /sskills <command> because that casts an owned active skill.
static const struct {
    const char *command, *description;
    int cooldown, cost;
    const char *resource;
} specialInfo[] = {
    {"forcebody", "Trade health for four times your normal Force regeneration for 30 seconds.", 120, 0, "Force"},
    {"destruction", "Launch a projectile of concentrated Force energy.", 40, 50, "Force"},
    {"forcecloak", "Become invisible until you reveal yourself. Staying cloaked drains Force power.", 40, 0, "Force"},
    {"forcedash", "Dash quickly in the direction you choose.", 20, 20, "Force"},
    {"disablejp", "Disable your target's jetpack for 15 seconds.", 60, 50, "Force"},
    {"forcesever", "Cut your target off from the Force for 10 seconds.", 80, 80, "Force"},
    {"forceslow", "Slow an enemy for 15 seconds.", 60, 50, "Force"},
    {"forcestomp", "Land on an enemy's head while crouching to deal damage and knock them down.", 0, 0, "Force"},
    {"repulse", "Charge a shockwave that throws nearby enemies away from you.", 80, 50, "Force"},
    {"slowregen", "Slow your target's Force regeneration for 10 seconds.", 80, 0, "jetpack fuel"},
    {"timebomb", "Plant a powerful bomb that explodes after 3 seconds.", 120, 50, "jetpack fuel"},
    {"poisondart", "Poison your target with a dart that deals damage over 10 seconds.", 40, 20, "jetpack fuel"},
    {"adrenaline", "Boost your agility for 10 seconds.", 60, 50, "jetpack fuel"},
    {"summonbacta", "Summon medium and large bacta canisters that restore health when used.", 40, 0, "jetpack fuel"},
    {"forceresist", "Resist knockdowns from Force Push and Pull. Mind Trick and Lightning no longer affect you.", 0, 0, "jetpack fuel"},
    {"weaponprof", "Spawn with advanced weapons.", 0, 0, "jetpack fuel"},
    {"forcereflex", "Gain a 75% chance to dodge Disruptor rifle shots and a better chance to evade special skills.", 0, 0, "Force"},
    {"battlemed", "Heal your buddies and improve their defense. Their profession determines whether they receive Force Boon or Ysalamiri.", 120, 100, "Force"},
    {"forcescream", "Release a shockwave that slows nearby enemies and deals minor damage.", 100, 50, "Force"},
    {"insanity", "Drive your target insane for 10 seconds. This attack cannot be evaded.", 100, 80, "Force"},
    {"forceshield", "For 30 seconds, deflect light weapons, gain vitality and block Force powers and special skills. Your own attacks and Force powers become weaker.", 120, 80, "Force"},
    {"energyball", "Launch a ball of Force energy that knocks down your target on impact.", 60, 50, "Force"},
    {"blastarmor", "With at least 70% shields, take less splash damage and make saber strikes bounce off to interrupt combos.", 0, 0, "jetpack fuel"},
    {"implant", "Meditate with melee equipped to restore health, armor and ammunition.", 0, 0, "jetpack fuel"},
    {"firewall", "Use jetpack fuel to unleash a wave of fire.", 80, 80, "jetpack fuel"},
    {"mobility", "Move faster, perform acrobatic moves and evade special skills more often.", 0, 0, "jetpack fuel"},
    {"pourfuel", "Cover your target in fuel to make them vulnerable to fire attacks.", 100, 50, "jetpack fuel"},
    {"drug", "Make your target more vulnerable to all damage for 10 seconds.", 80, 20, "jetpack fuel"},
    {"fueljump", "Use your jetpack to dash in the direction you choose.", 20, 20, "jetpack fuel"},
    {"seeing", "See through walls for a short time.", 30, 0, "jetpack fuel"},
    {"highresistance", "Gain vitality and halve the duration of enemy special skill effects on you.", 0, 0, "Force"},
    {"incinerate", "Set your target on fire. They die unless they put out the flames within 2 seconds.", 120, 70, "Force"},
    {"forcebreach", "Temporarily remove your target's buffs, including High Resistance and Blast Armor. This attack cannot be evaded.", 100, 50, "Force"},
    {"cortosisfist", "Deal double melee damage and disable your opponent's lightsaber for 2 seconds on a melee hit.", 0, 0, "jetpack fuel"},
    {"demolition", "Increase the range and damage of thermal detonators, detonation packs and trip mines. Using these explosives now costs jetpack fuel.", 0, 0, "jetpack fuel"},
    {"critical", "Direct weapon hits deal 10 to 15 extra damage and have a chance to knock the target down.", 0, 0, "jetpack fuel"},
    {"firemagic", "Become immune to fire and deal 10 to 15 extra damage with saber strikes. Saber throws gain no extra damage.", 0, 0, "Force"},
    {"combustion", "Deal heavy damage directly to your target.", 120, 70, "Force"},
    {"lshield", "Reflect some lightsaber damage back at the attacker while you have shields left.", 0, 0, "jetpack fuel"},
    {"grapple", "Use your grapple hook to choke an opponent.", 0, 0, "jetpack fuel"},
};

#define SPECIAL_PAGE 10
typedef struct {
    char command[40], name[64];
    int price;
    qboolean passive, owned;
} specialRow_t;
static specialRow_t specialRows[64];
static int specialCount;

static void SpecialPrint(const char *s) {
    while (*s && specialCount < (int)ARRAY_LEN(specialRows)) {
        char line[MAX_STRING_CHARS], type[16];
        int len=(int)strcspn(s,"\r\n"), price;
        Q_strncpyz(line,s,Q_min(len+1,(int)sizeof(line)));
        s+=len;
        s+=strspn(s,"\r\n");
        Q_CleanStr(line);
        char *cmd=line+strspn(line," \t"), *name=strstr(cmd," - ");
        if (!name || name==cmd || name-cmd >= sizeof(specialRows[0].command)) continue;
        *name=0;
        name+=3;
        char *tail=strrchr(name,'(');
        if (!tail || tail<=name+1 || tail[-1]!=' ' ||
            sscanf(tail,"(%15[^,], %d",type,&price)!=2 ||
            (strcmp(type,"passive") && strcmp(type,"active"))) continue;
        tail[-1]=0;
        specialRow_t *row=&specialRows[specialCount++];
        Q_strncpyz(row->command,cmd,sizeof(row->command));
        Q_strncpyz(row->name,name,sizeof(row->name));
        row->price=price;
        row->owned=strstr(tail,"OWNED")?qtrue:qfalse;
        row->passive=!strcmp(type,"passive")?qtrue:qfalse;
    }
}

static void SpecialTurn(int dir) {
    if (hub.pending) {
        hub.pending=(int)Com_Clamp(1,specialCount,hub.pending+dir);
        hub.top=(hub.pending-1)/SPECIAL_PAGE*SPECIAL_PAGE;
    } else {
        hub.top=(int)Com_Clamp(0,(specialCount-1)/SPECIAL_PAGE*SPECIAL_PAGE,hub.top+dir*SPECIAL_PAGE);
    }
}

static void SpecialClick(void) {
    if (Hit(165,423,100,26)) SpecialTurn(-1);
    else if (Hit(375,423,100,26)) SpecialTurn(1);
    else if (!hub.pending && Hit(215,142,371,22*SPECIAL_PAGE)) {
        int k=hub.top+((int)cgs.cursorY-142)/22;
        if (k<specialCount) hub.pending=k+1;
    }
}

static void SpecialDetail(const specialRow_t *row) {
    CG_LmdLabel(224,134,350,row->name,gold);
    CG_LmdLabel(224,160,350,va("%s    %s",row->passive?"Passive":"Active",
        row->owned?"Owned":va("%d credits",row->price)),mint);
    const char *description="No explanation is available for this server skill.";
    for (int i=0;i<(int)ARRAY_LEN(specialInfo);i++) {
        if (Q_stricmp(row->command,specialInfo[i].command)) continue;
        description=specialInfo[i].description;
        if (!row->passive && specialInfo[i].cooldown)
            CG_LmdLabel(224,305,350,va("Cooldown  %ds    %s",specialInfo[i].cooldown,
                specialInfo[i].cost?va("Cost  %d %s",specialInfo[i].cost,specialInfo[i].resource):""),mint);
        break;
    }
    for (int y=199;*description && y<300;y+=20) {
        char line[192];
        Q_strncpyz(line,description,sizeof(line));
        while (trap->R_Font_StrLenPixels(line,lmdStyle.body,1)>350) {
            char *space=strrchr(line,' ');
            if (!space) break;
            *space=0;
        }
        CG_LmdLabel(224,y,350,line,colorWhite);
        description+=strlen(line);
        description+=strspn(description," ");
    }
    CG_LmdLabel(224,337,350,row->passive?"Automatic when owned":va("Activate with /sskills %s",row->command),gold);
    if (!row->owned) CG_LmdLabel(224,370,350,"Available at a skill shop at level 40.",muted);
}

static void DrawSpecialSkills(void) {
    int first=hub.pending?hub.pending:hub.top+1;
    int last=hub.pending?hub.pending:Q_min(hub.top+SPECIAL_PAGE,specialCount);
    if (hub.pending) SpecialDetail(&specialRows[hub.pending-1]);
    else {
        CG_LmdLabel(222,120,181,"Skill",gold);
        CG_LmdLabel(408,120,68,"Type",gold);
        CG_LmdLabel(485,120,94,"Credits",gold);
        for (int k=hub.top;k<last;k++) {
            specialRow_t *row=&specialRows[k];
            int y=142+(k-hub.top)*22;
            if (Hit(215,y,371,22)) CG_FillRect(215,y,371,22,focus);
            CG_LmdLabel(222,y,181,row->name,colorWhite);
            CG_LmdLabel(408,y,68,row->passive?"Passive":"Active",muted);
            CG_LmdLabel(485,y,94,row->owned?"Owned":va("%d",row->price),row->owned?mint:colorWhite);
        }
        CG_LmdLabel(222,379,355,"Select a skill to see how it works.",muted);
    }
    if (first>1) CG_LmdButton(165,423,100,"PREV");
    if (last<specialCount) CG_LmdButton(375,423,100,"NEXT");
    CenterText(320,426,hub.pending?va("%d / %d",first,specialCount):
        va("%d - %d / %d",first,last,specialCount),lmdStyle.body,1,colorWhite);
}
