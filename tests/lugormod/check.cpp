#include "cgame/cg_local.h"
#include "cgame/cg_lugormod.h"
#include "cgame/cg_lmd_saber.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\\n", __LINE__, #x); return 1; } } while (0)

// mp/ffa3 with t2_dpred and t2_wedge reproduces the former 512-slot drop.
constexpr int wedgeEnd = 9 + 334 + 206;
static_assert(ARRAY_LEN(cgs.inlineDrawModel) >= wedgeEnd, "all brush handles fit");
static_assert(ARRAY_LEN(cgs.inlineModelMidpoints) == ARRAY_LEN(cgs.inlineDrawModel), "parallel tables");
static_assert(MAX_MODELS == 512, "model configstring layout must stay compatible");

int main()
{
	saberInfo_t saber = {};
	lmdSaberSize_t base = {};
	saber.numBlades = 2;
	saber.blade[0].lengthMax = 32;
	saber.blade[0].length = 16;
	saber.blade[0].radius = 3;
	saber.blade[1].lengthMax = 20;
	saber.blade[1].radius = 2;
	CG_LmdScaleSaber(&base, &saber, 150);
	CHECK(saber.blade[0].lengthMax == 48 && saber.blade[0].length == 24);
	CHECK(saber.blade[0].radius == 4.5f && saber.blade[1].radius == 3);
	CG_LmdScaleSaber(&base, &saber, 50);
	CHECK(saber.blade[1].lengthMax == 10 && saber.blade[1].length == 0);
	CG_LmdScaleSaber(&base, &saber, 0);
	CHECK(saber.blade[0].lengthMax == 32 && saber.blade[0].radius == 3);
	saber.blade[0].lengthMax = 44;
	CG_LmdRememberSaber(&base, &saber);
	CG_LmdScaleSaber(&base, &saber, 150);
	CHECK(saber.blade[0].lengthMax == 66);
	playerState_t ps = {};
	entityState_t es = {};
	es.eType = ET_PLAYER;
	es.weapon = WP_MELEE;
	ps.stats[STAT_LMD_PROFESSION] = 3;
	CHECK(CG_LmdMeleeHolster(&es, &ps));
	es.weapon = WP_SABER;
	es.saberHolstered = 2;
	saberInfo_t closed[MAX_SABERS] = {};
	closed[0].numBlades = 2;
	closed[1].numBlades = 1;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	es.saberEntityNum = 100;
	CHECK(!CG_LmdClosedHolster(&es, closed, 0));
	CHECK(CG_LmdClosedHolster(&es, closed, 1));
	closed[1].blade[0].length = 1;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	closed[1].blade[0].length = 0;
	closed[0].blade[1].length = 1;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	closed[0].blade[1].length = 0;
	es.saberHolstered = 1;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	es.saberHolstered = 0;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	es.saberHolstered = 2;
	es.saberInFlight = qtrue;
	CHECK(!CG_LmdClosedHolster(&es, closed, 1));
	es.saberInFlight = qfalse;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
	es.weapon = WP_BLASTER;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
	es.weapon = WP_MELEE;
	ps.stats[STAT_LMD_PROFESSION] = 4;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
	es.number = 1;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
	es.userInt3 = 1;
	CHECK(CG_LmdMeleeHolster(&es, &ps));
	es.eFlags = EF_DEAD;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
	es.eFlags = 0;
	es.saberInFlight = qtrue;
	CHECK(!CG_LmdMeleeHolster(&es, &ps));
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
	ps.stats[STAT_WJTIME] = BOTH_FORCEHEAL_START;
	CHECK(STAT_WJTIME == 15);
	CHECK(CG_DecodeLugormodSnapshot(SVMOD_JAPRO, &ps) == 0);
	CHECK(ps.stats[STAT_WJTIME] == BOTH_FORCEHEAL_START);
	CHECK(ps.stats[STAT_RACEMODE] && ps.stats[STAT_RESTRICTIONS]);
	CHECK(ps.fd.forcePowerLevel[FP_LEVITATION] == 1 && ps.viewheight == -56);
	CHECK(CG_DecodeLugormodSnapshot(SVMOD_LMD, &ps) == BOTH_FORCEHEAL_START);
	CHECK(!ps.stats[STAT_WJTIME]);
	CHECK(ps.stats[STAT_LMD_PROFESSION] == 3 && ps.stats[STAT_LMD_LEVEL] == 40);
	CHECK(!ps.stats[STAT_RACEMODE] && !ps.stats[STAT_RESTRICTIONS]);
	CHECK(ps.fd.forcePowerLevel[FP_LEVITATION] == 5);
	CHECK(ps.fd.forcePowerLevel[FP_SEE] == 4 && ps.fd.forcePowerLevel[FP_PUSH] == 3);
	CHECK(ps.viewheight == 456 && ps.standheight == -24 && ps.crouchheight == -1);
	playerState_t invalid = {};
	invalid.stats[STAT_WJTIME] = BOTH_STAND1;
	CHECK(!CG_DecodeLugormodSnapshot(SVMOD_LMD, &invalid) && !invalid.stats[STAT_WJTIME]);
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
