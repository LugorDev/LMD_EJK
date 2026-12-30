#include "cgame/cg_local.h"
#include "cgame/cg_lugormod.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\\n", __LINE__, #x); return 1; } } while (0)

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
	return 0;
}
