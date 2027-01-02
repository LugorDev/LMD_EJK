"""Generate seamless, linear PBR fields for the LugormodJK Vulkan sampler.
No game images are ingested. Run with an empty output directory and NumPy.
"""
from pathlib import Path
import numpy as np
import struct
import sys
import zlib

SIZE = 512
X, Y = np.meshgrid(np.arange(SIZE)/SIZE, np.arange(SIZE)/SIZE)
GROUPS = {
    'limestone': 'quicktrip/pillar quicktrip/new_qt_wall2_pilars quicktrip/new_qt_pilar_tops quicktrip/modern_qt_trim_top quicktrip/qt_underside quicktrip/modern_qt_basestone quicktrip/qt_basestone_phong quicktrip/qt_uncut_phong quicktrip/qt_pillarbase quicktrip/qt_domebase korriban/os_basic_pillar korriban/k_basic3 korriban/k_basic2 korriban/os_outsidebasec yavin/bblock3 yavin/templewall_1 yavin/gardenwall3',
    'marble': 'yavin/marbly korriban/marble_pass quicktrip/qt_stonefloor_phong quicktrip/qt_wall2_phong quicktrip/new_qt_wall2_entrance',
    'cutstone': 'korriban/os_basic_walkway korriban/k_trim3 korriban/os_rock',
    'satin': 'byss/byss_doorlining2 cairn/trim_2a desert/mos_eisley_door_jamb imperial/pipe_small quicktrip/qt_trim2 quicktrip/qt_trim3 desert/door_heel desert/door_1024 quicktrip/qt_trim1 byss/bay_trim1 factory/basic4_railing hoth/exit_plate hoth/exit_beam_side danger/danger_pipe',
    'enamel': 'kejim/mp_barrel taspir/floor danger/trim_danger danger/edge1_danger danger/wall1_danger imp_mine/blastdoor_piece hoth/crate1 bounty/basic1_dark korriban/door',
    'sandstone': 'mp/h_sandstone desert/s_wall1 desert/s_wall2 mp/s_wall2_nophong desert/stucco_trim1',
    'plaster': 'desert/stucco_top_grime desert/stucco_ceiling_512_seamless desert/stucco desert/stucco_grime_top_bottom desert/stucco_grime desert/concrete_wall desert/s_basic',
    'aggregate': 'yavin/ground_phong_vertex quicktrip/new_qt_spillway danger/sand desert/sandfloor2b desert/s_floor1 desert/concrete_floor_dark yavin/floor yavin/mudside_b yavin/temple_basicwall3',
    'shale': 'yavin/streakshale yavin/rockwall yavin/obsidian_templebasic2 yavin/obsidian_templebasic yavin/obsidian_walkway',
    'ice': 'hoth/ice_phong hoth/grey_snow_phong',
    'steel': 'cairn/pod_floor vjun/basemetal3 kejim/metalpanel1b desert/vent_tube yavin/met_pipe01 factory/basic5 impgarrison/metal bespin/basic2 bespin/basic bespin/u_floor04 mp/s_metal_lg mp/s_metal_lg_dk mp/s_metalc mp/s_metalc_dark hoth/h_control_metal hoth/trim_01',
    'paint': 'impdetention/hangerdoor impdetention/512_128 taspir/t_wall taspir/t_pillar byss/tracpanel wedge/wall_inset quicktrip/qt_wall_insets mp/s_basic cairn/outerhull cairn/outsidewall cairn/catfloor imperial/wallnew2 hoth/h_tile_02 hoth/h_tile impdetention/metalpanel1c hoth/h_basicwall_2 hoth/h_wall_03 hoth/h_wall_04b hoth/h_floor hoth/h_floor_01 hoth/h_floor_02 hoth/floorpanel_02',
    'oxide': 'taspir/rustmetal1 rooftop/grey_rusty_wall1 imperial/outside_wall_base bespin/u_metalorange'
}

def field(rng, w, h=None):
    """Periodic cubic value noise with independent horizontal/vertical pitch."""
    h = h or w
    def interp(data, count):
        t = np.arange(SIZE) * count / SIZE
        i = t.astype(int)
        f = t-i
        f = f*f*(3-2*f)
        return data[:, i]*(1-f)+data[:, (i+1)%count]*f
    return interp(interp(rng.standard_normal((h,w)),w).T,h).T

def fractures(rng, n):
    # Periodic distance to the two closest cells for fine mineral seams.
    u = n*X + 0.06*field(rng,12)
    v = n*Y + 0.06*field(rng,12)
    x,y = np.floor(u).astype(int),np.floor(v).astype(int)
    points = rng.uniform(.12,.88,(n,n,2))
    first = second = np.full_like(X, 10.0)
    for dx in (-1,0,1):
        for dy in (-1,0,1):
            q = points[(y+dy)%n,(x+dx)%n]
            d = (x+dx+q[:,:,0]-u)**2+(y+dy+q[:,:,1]-v)**2
            second = np.minimum(second,np.maximum(first,d))
            first = np.minimum(first,d)
    return np.exp(-27*(np.sqrt(second)-np.sqrt(first)))

def make(name, kind):
    rng = np.random.default_rng(zlib.crc32(name.encode()))
    fleck = field(rng,188)
    pitted = np.clip(-fleck-1.1,0,1)
    grain = field(rng,64)
    macro = field(rng,6)
    grit = rng.standard_normal(X.shape)
    h = .50+.02*grain+.015*fleck+.006*grit
    rough = .78+.04*grain
    metal = np.zeros_like(h)
    if kind=='marble':
        # Fine mineral bands below the polished surface. More roughness than
        # displacement keeps the stone from looking like corrugated metal.
        phase = 2*np.pi*(X+2*Y+.13*macro+.035*field(rng,18))
        veins = np.exp(-13*np.abs(np.sin(phase)))
        h = .50+.005*grain+.003*grit-.018*veins+.009*macro
        rough = .30+.12*veins+.045*macro+.015*fleck
    elif kind in ('limestone','cutstone'):
        strata = field(rng,9,65)
        pores = np.clip(-field(rng,162)-1.0,0,1)
        h += .045*macro-.063*pores+.034*strata
        rough = .74+.07*pores+.04*strata+.04*grain
        if kind=='cutstone':
            h -= .052*fractures(rng,8)
            rough += .05
    elif kind in ('satin','enamel'):
        marks = field(rng,6,365)
        chips = np.clip(.46*macro+.26*grain+.24*fleck-.78,0,1)
        gouge = np.clip(field(rng,9,226)-1.20,0,1)
        if kind=='satin':
            h = .5+.008*marks+.004*grit-.027*gouge
            rough = .32+.05*marks+.14*gouge+.025*grain
            metal = .85-.18*chips+.02*macro
        else:
            h = .5+.012*grain+.006*grit-.047*chips-.024*gouge
            metal = .045+.90*chips+.36*gouge
            rough = .46+.04*macro+.03*grain-.16*chips+.04*gouge
    elif kind=='sandstone':
        phase = Y*31 + .55*field(rng,4)+.09*grain
        bedding = np.sin(2*np.pi*phase)
        h += .046*macro+.075*field(rng,6,54)+.019*bedding-.081*pitted
        rough += .09*pitted-.035*bedding
    elif kind=='plaster':
        h += .04*field(rng,19)+.025*fleck-.09*pitted
        rough += .095*pitted+.045*macro
    elif kind=='aggregate':
        gritband = np.maximum(0,field(rng,112)-.48)
        h += .049*gritband-.06*pitted+.02*macro
        rough += .04*pitted-.09*gritband
    elif kind in ('shale','ice'):
        seam = fractures(rng,6)
        if kind=='shale':
            ledge = field(rng,8,31)
            h += .05*macro+.10*ledge-.11*seam-.045*pitted
            rough += .12*seam+.04*ledge
            if 'obsidian' in name: rough -= .41
        else:
            h = .5+.035*macro+.009*fleck-.085*seam
            rough = .19+.24*seam+.035*grain
            if 'snow' in name:
                rough += .52
                h += .017*grit
    else:
        brush = field(rng,3,382)
        scratches = np.maximum(field(rng,12,244)-1.5,0)
        wear = np.clip(field(rng,15)+.25*fleck+.22*macro-1.1,0,1)
        h = .50+.008*grain+.007*grit+.015*brush-.048*scratches
        if kind=='steel':
            rough = .36+.06*brush+.045*grain+.08*scratches
            metal = .81-.14*wear+.055*macro
        elif kind=='paint':
            h -= .034*wear
            rough = .50+.05*grain+.043*macro-.18*wear
            metal = .19+.55*wear
        else:
            corrosion = np.clip(.52+.3*macro+.21*grain+.17*fleck,0,1)
            h += corrosion*(.075-.09*pitted)
            rough = .31+.56*corrosion
            metal = .82-.74*corrosion
    h = np.clip(h,.025,.975)
    dx = (np.roll(h,1,1)-np.roll(h,-1,1))*2.2
    dy = (np.roll(h,1,0)-np.roll(h,-1,0))*2.2
    inv = .5/np.sqrt(1+dx*dx+dy*dy)
    cavity = sum(np.maximum(0,np.roll(h,d,a)-h) for a in (0,1) for d in (-4,4,-12,12))/8
    left = np.stack([.5+dx*inv,.5+dy*inv,rough],-1)
    right = np.stack([h,metal,np.maximum(.55,1-1.45*cavity)],-1)
    packed = (np.clip(np.concatenate([left,right],1),0,1)*255+.5).astype('uint8')
    return struct.pack('<BBB9xHHBB',0,0,2,SIZE*2,SIZE,24,32)+packed[:,:,::-1].tobytes()

if __name__=='__main__':
    count = 0
    for category, names in GROUPS.items():
        for key in names.split():
            path = Path(sys.argv[1])/'textures'/(key+'_pbr.tga')
            path.parent.mkdir(exist_ok=True,parents=True)
            data = make(key,category)
            with path.open('xb') as f:
                f.write(data)
            count += 1
    print(count, 'material maps generated')
