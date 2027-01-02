"""Generate cg_entity_catalog.inc from a local Lugormod-v4 game directory."""
import json
from pathlib import Path
import re
import sys

game = Path(sys.argv[1])
root = Path(__file__).resolve().parents[1]
quoted = r'"(?:\\.|[^"\\])*"'

def source(file):
    s = file.read_text(encoding="cp1252", errors="replace")
    return re.sub(quoted + r'|//[^\n]*|/\*[\s\S]*?\*/',
                  lambda m: m[0] if m[0][0]=='"' else ' ', s)

def clean(text):
    text = re.sub(r'\^.', '', text.replace(r'\n', ' ').replace(r'\"','"').replace("\\'", "'"))
    return ' '.join(text.encode("ascii","ignore").decode().split())

def literal(s):
    return clean(''.join(i[1:-1] for i in re.findall(quoted,s)))

def entries(body):
    return re.findall(r'\{\s*(' + quoted + r')\s*,\s*(NULL|(?:' + quoted + r'\s*)+)', body)

data = {}
info = {}
for path in sorted(game.glob("*.c")):
    src = source(path)
    for name, body in re.findall(r'entityInfoData_t\s+(\w+)\s*\[\s*\]\s*=\s*\{(.*?)\}\s*;',src,re.S):
        data[name] = [(literal(k),literal(v)) for k,v in entries(body) if literal(k)]
    for name, body in re.findall(r'entityInfo_t\s+(\w+)\s*=\s*\{(.*?)\}\s*;',src,re.S):
        desc = literal(body)
        fields = re.sub(quoted,"",body).split(',')[1:] + ["",""]
        info[name] = (desc, fields[0].strip(),fields[1].strip())

spawns = source(game/"g_spawn.c").split("spawnInitValues[]",1)[1].split("};",1)[0]
spawns = re.sub(r'\{\s*q(?:true|false)[^}]*\}', "logical", spawns)
classes = {}
aliases = {}
for name, fields in re.findall(r'\{\s*"([^"]+)"\s*,([^}]+)\}',spawns):
    parts = [s.strip().lstrip('&') for s in fields.split(',')]
    classes[name] = parts[0]
    if len(parts)>2 and parts[2] in info:
        aliases[parts[0]]=parts[2]
items = source(game/"bg_misc.c").split("bg_itemlist[]",1)[1].split("};",1)[0]
for item in re.findall(r'\{\s*"(\w+)"\s*,',re.sub(r'\{\s*"models/[^}]+\}', '',items)):
    classes.setdefault(item,"pickup")

# Additional options read by the server but missing from entityInfoData_t.
# Keep these tied to the game handlers. QUAKED comments can describe unused bits.
crush = "Crush through blocked players when damage is set."
extra_flags = {
    # g_misc.c, g_weapon.c, g_nav.c
    "terrain": {1: "Suppress terrain impact damage for non-fighter vehicles."},
    "lmd_achievement": {1: "Check for an existing unlock instead of awarding progress. Does not apply to find or quest IDs."},
    "func_wall": {1: "Start hidden and non-solid."},
    "target_delay": {2: "Use a separate delay for each player."},
    "target_relay": {2: "Restrict activation to blue team."},
    "target_counter": {128: "Deactivate after the count is reached."},
    "trigger_teleport": {2: "Block teleporting during duels.", 128: "Start inactive."},
    "target_teleporter": {1: "Allow teleporting during duels.", 2: "Suppress teleport effects."},
    "trigger_hurt": {64: "Apply the electrocution effect.", 128: "Start inactive."},
    "trigger_hyperspace": {128: "Start inactive."},
    "trigger_push": {4: "Push in a straight line at the specified speed. Avoid combining with Constant or Relative."},
    "misc_bsp": {1: "Load the BSP and its brushes without spawning its map entities."},
    "misc_portal_camera": {1: "Rotate slowly.", 2: "Rotate quickly.", 4: "Disable camera swing."},
    "misc_ammo_floor_unit": {1: "Drop the ammo dispenser to the floor."},
    "misc_shield_floor_unit": {1: "Drop the shield dispenser to the floor."},
    "fx_rain": {4: "Enable heavy rain fog."},
    "light": {4: "Start switched off."},
    "emplaced_gun": {1: "Allow the gun to respawn after destruction."},
    "emplaced_eweb": {1: "Allow the gun to respawn after destruction."},
    "target_escapetrig": {1: "Single player only. Keep the level running after escape."},
    # g_mover.c and g_target.c
    "func_bobbing": {1: "Bob along X instead of Z.", 2: "Bob along Y instead of Z."},
    "func_rotating": {2: "Show on Siege radar.", 32: crush},
    "func_static": {2048: "Broadcast this brush to all clients, even outside its visible area."},
    "func_train": {4: "Disable train crush damage.", 32: crush},
    "path_corner": {1: "Stop the train here until activated again."},
    "target_score": {1: "Set the score to count instead of adding points."},
    "target_credits": {1: "Suppress the credit change notification and reward sound."},
    "target_laser": {1: "Start with the laser on."},
    # Lmd_Entities_Ents.c and Lmd_StashZone.c
    "lmd_mover": {1: "Make the model solid. Brush models use their own collision."},
    "lmd_countcheck": {128: "Start inactive until activated."},
    "target_heal": {1: "Set health and armor directly instead of adding.", 2: "If armor would go below zero, also apply the armor amount to health."},
    "lmd_stashzone": {1: "Start inactive.", 2: "Master zone. Apply the count limit to matching spawns outside the zone."},
    "lmd_stashdepo": {1: "Deposit immediately without waiting.", 2: "Hide stash availability when used."},
    "lmd_stashspawnpoint": {
        **{1 << (i*2+j): text.format(event)
           for i,event in enumerate(("spawn","pickup","drop","deposit start","deposit","reset"))
           for j,text in enumerate(("Send the {} message to everyone.", "Also show the {} message on screen."))},
        4096: "Include the credit amount in messages.", 8192: "Bypass the zone stash count check.",
        16384: "Start disabled until activated.", 65536: "Allow stashes to respawn here after a reset."},
}

# Variant selection in NPC_spawn.c. Class selectors can be overridden by NPC_type.
npc_variants = {
    "Tavion_New": {1: "Scepter", 2: "Sith sword"}, "Alora": {1: "Dual sabers"},
    "Galak": {1: "Mech"}, "Jedi": {1: "Jedi trainer"},
    "Stormtrooper": {1: "Officer", 2: "Commander", 4: "Alternate officer", 8: "Rocket trooper"},
    "Jawa": {1: "Armed Jawa"}, "Gran": {1: "Shooter", 2: "Boxer"},
    "Rodian": {1: "Rodian 2"}, "Tusken": {1: "Sniper"}, "SwampTrooper": {1: "Swamp trooper 2"},
    "Imperial": {1: "Officer", 2: "Commander"},
    "Reborn": {1: "Force user", 2: "Fencer", 4: "Acrobat", 8: "Boss"},
    "Droid_ATST": {1: "AT-ST vehicle"}, "Droid_R2D2": {1: "Imperial R2-D2"},
    "Droid_R5D2": {1: "Imperial R5-D2"}, "Droid_Protocol": {1: "Imperial protocol droid"},
    "Reborn_New": {1: "Dual sabers", 2: "Staff", 4: "Second variant"},
    "Cultist": {1: "Random saber cultist. Resets other flags.", 2: "Grip", 4: "Lightning", 8: "Drain"},
    "Cultist_Saber": {1: "Medium style", 2: "Strong style", 8: "Saber throw"},
}
for alias in ("Colombian_Soldier", "Colombian_Rebel"):
    npc_variants[alias] = npc_variants["Reborn"]
npc_variants["Cultist_Saber_Powers"] = npc_variants["Cultist_Saber"]

def spawnflags(name, func, bits):
    if name == "target_weapons":
        bits.update(data["target_weapons_spawnflags"])
    if name == "misc_exploding_crate":
        bits.update((k,v) for k,v in data["misc_model_breakable_spawnflags"] if k!="1" and k.isdecimal())
    values = {int(k):v for k,v in bits.items() if v.strip("? ")}
    values.update(extra_flags.get(name,{}))
    if name=="func_bobbing":
        # SP_func_bobbing tests 1/2 for X/Y, despite the old help listing 4/8.
        values.pop(4,None)
        values.pop(8,None)
    if name in ("trigger_multiple","trigger_once"):
        values[2048] = "Allow multiple touches in one frame. Alternate bit for 256."
    if name=="target_counter":
        values.pop(1,None)
    if func=="lmd_event":
        values.pop(128,None)
        values[512]="Start inactive."
    if name=="func_breakable" or func=="SP_misc_model_breakable" or name=="misc_exploding_crate":
        values.pop(256,None)
        values[2048]="Suppress the break explosion effect. Chunks may still appear."
    if name.startswith("waypoint"):
        values[1] = "Skip the check for starting inside solid geometry."
    if func == "pickup":
        values.update({1: "Suspend the item at the placed height.", 4: "Allow NPC pickup subject to NPC item restrictions."})
    if func == "SP_misc_model_breakable" or name=="misc_exploding_crate":
        values.update({1024: "Flag the model for portal rendering.", 4096: "Use the model bounds as a touch trigger instead of solid collision."})
    if name.startswith("NPC_") or name=="lmd_spawner":
        values.update(npc_variants.get(name[4:],{}))
        values.update({16: "Drop toward the floor. Jedi AI can also use this bit for ambush behavior.", 32: "Cinematic mode. Disable default AI.",
                       64: "Start without solid collision.", 128: "Skip the NPC solid check at spawn. Can leave the NPC stuck."})
        # NPC_Spawn tests 2048, despite 256 in the original help table.
        values.pop(256,None)
        if name!="lmd_spawner":
            values[2048] = "Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check."
    assert all(0 < k < 2**31 and not k & (k-1) and v for k,v in values.items()), name
    return {str(k):v for k,v in sorted(values.items())}

rows = []
out = []
for name,func in sorted(classes.items(),key=lambda x:x[0].lower()):
    desc, flags, keys = info.get(aliases.get(func),("", "", ""))
    fields = {}
    bits = {}
    for key,helptext in data.get(keys,[]):
        pairs = [(key,helptext)]
        if key.upper()=="#UKEYS":
            pairs=data.get("usable_key_description",[])
        if key.upper()=="#MODEL":
            pairs=[("model","Model path or brush number. Include .glm for a skeletal model.")]
        if key.upper()=="#HITBOX":
            pairs=[("mins","Lower bounding corner relative to origin, X Y Z."),("maxs","Upper bounding corner relative to origin, X Y Z.")]
        if key.lower()=="maxs/mins":
            pairs=[("mins",helptext),("maxs",helptext)]
        if re.match(r"^(Target|Cmd|Chance)[,-].*6$",key,re.I):
            stem=re.match(r"\w+",key)[0]
            pairs=[(stem+suffix,helptext) for suffix in ("","2","3","4","5","6")]
        for k,v in pairs:
            if re.fullmatch(r'[\w.]+',k) and k.lower() not in ("classname","origin","spawnflags"):
                fields[k.lower()]=v
    for bit,hint in data.get(flags,[]):
        if bit.isdecimal() and 0<int(bit)<2**31 and int(bit)&(int(bit)-1)==0 and hint:
            bits[str(int(bit))]=hint
    bits = spawnflags(name,func,bits)
    if name.startswith("NPC_") and not desc:
        desc = "NPC spawn. Set NPC_targetname to identify the spawned NPC. Some servers disable NPCs."
        fields.update(npc_targetname="Name for the spawned NPC.",count="Number of NPCs to spawn.",wait="Delay between spawns.")
    if func=="pickup" and not desc:
        desc="Item pickup. Use the surface offset to lift it above the floor."
    out.append((name,desc,len(rows),len(fields),len(bits)))
    order=["model","modelscale","message","targetname","target","target2","movement","speed","wait","mins","maxs"]
    rows.extend(sorted(fields.items(),key=lambda x: order.index(x[0]) if x[0] in order else len(order)))
    rows.extend(bits.items())

def table(kind, name, values):
    return "static const "+kind+" "+name+"[] = {\n"+"".join(
        "    {"+", ".join(json.dumps(x) for x in row)+"},\n" for row in values)+"};\n"

assert len(out)>150 and len(rows)>300
assert max(x[3] for x in out)<=56 and all(len(k)<32 for k,_ in rows)
assert all(re.fullmatch(r'\w+',n) for n in classes)
(root/"codemp/cgame/cg_entity_catalog.inc").write_text(
    "// Generated by scripts/lmd_entities.py from Lugormod-v4.\n"+
    table("catalogField_t","catalogFields",rows)+table("catalogClass_t","catalogClasses",out),encoding="ascii")
print(len(out),"classes,",sum(bool(d) for n,d,*_ in out),"descriptions,",sum(x[3] for x in out),"keys,",sum(x[4] for x in out),"flags")

reference = ["# Lugormod builder spawnflags", "",
             "Open **Create**, select a class and click **Spawnflags**. Add the values for the options you want. Zero selects no optional bits. Some options conflict or require other properties.",
             "", "This list follows the local Lugormod-v4 help tables and additional game code checks. Other server versions can differ. An empty section means no confirmed option was found.", ""]
for name,desc,start,count,size in out:
    reference.extend(["## "+name, ""])
    for bit,hint in rows[start+count:start+count+size]:
        reference.append("- **"+bit+"** "+hint)
    if not size:
        reference.append("No known spawnflags. Leave at 0 unless your server specifies a value.")
    reference.append("")
(root/"docs/lugormod-spawnflags.md").write_text("\n".join(reference),encoding="utf-8")
