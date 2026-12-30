#include "cgame/cg_local.h"
#include "cgame/cg_lugormod.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\\n", __LINE__, #x); return 1; } } while (0)

// mp/ffa3 with t2_dpred and t2_wedge reproduces the former 512-slot drop.
constexpr int wedgeEnd = 9 + 334 + 206;
static_assert(ARRAY_LEN(cgs.inlineDrawModel) >= wedgeEnd, "all brush handles fit");
static_assert(ARRAY_LEN(cgs.inlineModelMidpoints) == ARRAY_LEN(cgs.inlineDrawModel), "parallel tables");
static_assert(MAX_MODELS == 512, "model configstring layout must stay compatible");

int main()
{
	playerState_t ps = {};
	ps.stats[9] = 3;
	ps.stats[10] = 40;
	ps.stats[11] = 1 << FP_LEVITATION;
	ps.stats[12] = 1 << (FP_SEE - 8);
	ps.fd.forcePowerLevel[FP_LEVITATION] = 1;
	ps.fd.forcePowerLevel[FP_PUSH] = 3;
	ps.viewheight = -56;
	ps.userInt2 = 1;
	ps.standheight = 1000;
	ps.crouchheight = 1023;
	CG_DecodeLugormodSnapshot(SVMOD_JAPRO, &ps);
	CHECK(ps.stats[STAT_RACEMODE] && ps.stats[STAT_RESTRICTIONS]);
	CHECK(ps.fd.forcePowerLevel[FP_LEVITATION] == 1 && ps.viewheight == -56);
	CG_DecodeLugormodSnapshot(SVMOD_LMD, &ps);
	CHECK(ps.stats[STAT_LMD_PROFESSION] == 3 && ps.stats[STAT_LMD_LEVEL] == 40);
	CHECK(!ps.stats[STAT_RACEMODE] && !ps.stats[STAT_RESTRICTIONS]);
	CHECK(ps.fd.forcePowerLevel[FP_LEVITATION] == 5);
	CHECK(ps.fd.forcePowerLevel[FP_SEE] == 4 && ps.fd.forcePowerLevel[FP_PUSH] == 3);
	CHECK(ps.viewheight == 456 && ps.standheight == -24 && ps.crouchheight == -1);
	ps.pm_type = PM_DEAD;
	ps.viewheight = -16;
	CG_DecodeLugormodSnapshot(SVMOD_LMD, &ps);
	CHECK(ps.viewheight == -16 && ps.standheight == -24);
	static snapshot_t legacy = {};
	static snapshotExtended_t extended = {};
	static_assert(ARRAY_LEN(legacy.entities) == 256, "stock cgame ABI");
	static_assert(ARRAY_LEN(extended.entities) == 512, "LMD snapshot capacity");
	legacy.numEntities = 256;
	legacy.entities[255].number = 888;
	legacy.serverCommandSequence = 1234;
	legacy.ps.clientNum = 7;
	extended.entities[256].number = 777;
	CG_ExpandLegacySnapshot(&extended, &legacy);
	CHECK(extended.numEntities == 256 && extended.entities[255].number == 888);
	CHECK(extended.entities[256].number == 777 && extended.ps.clientNum == 7);
	CHECK(extended.serverCommandSequence == 1234);
	legacy.numEntities = 257;
	CG_ExpandLegacySnapshot(&extended, &legacy);
	CHECK(extended.numEntities == 0);
	return 0;
}
