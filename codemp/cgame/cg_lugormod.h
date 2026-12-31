#pragma once

// Decode once, before the snapshot is used for either rendering or prediction.
// Lugormod-v3 game/bg_public.h reuses the JAPro race slots on the wire.
static int CG_DecodeLugormodSnapshot(serverMod_t mod, playerState_t *ps)
{
	if (mod != SVMOD_LMD)
		return 0;

	// Lugormod stat 15 is a render hint. Clear the JAPro wall-jump timer
	// alias before prediction and accept only server-supported cast poses.
	const int pose = ps->stats[STAT_WJTIME];
	ps->stats[STAT_WJTIME] = 0;

	for (int power = 0; power < 16; ++power) {
		const int bits = ps->stats[power < 8 ? STAT_LMD_EXTRA_FORCE_BITS : STAT_LMD_EXTRA_FORCE_BITS2];
		if (bits & (1 << (power % 8)))
			ps->fd.forcePowerLevel[power] = FORCE_LEVEL_4 + (ps->fd.forcePowerLevel[power] & 1);
	}
	ps->stats[STAT_LMD_EXTRA_FORCE_BITS] = 0;
	ps->stats[STAT_LMD_EXTRA_FORCE_BITS2] = 0;

	// The ninth view height bit travels in userInt2. Small models can have
	// negative bounds encoded as unsigned ten-bit values.
	if (ps->pm_type != PM_DEAD)
		ps->viewheight = (unsigned char)ps->viewheight + ((ps->userInt2 & 1) << 8);
	if (ps->standheight >= 1000)
		ps->standheight -= 1024;
	if (ps->crouchheight >= 1000)
		ps->crouchheight -= 1024;

	switch (pose) {
	case BOTH_FORCEHEAL_START: case BOTH_FORCEHEAL_QUICK:
	case BOTH_FORCE_RAGE: case BOTH_FORCE_PROTECT_FAST: case BOTH_FORCE_ABSORB:
	case BOTH_MINDTRICK1: case BOTH_FORCE_DRAIN_HOLD:
		return ps->pm_type == PM_NORMAL ? pose : 0;
	default:
		return 0;
	}
}

static void CG_ExpandLegacySnapshot(snapshotExtended_t *dest, const snapshot_t *src)
{
	dest->snapFlags = src->snapFlags;
	dest->ping = src->ping;
	dest->serverTime = src->serverTime;
	memcpy(dest->areamask, src->areamask, sizeof(dest->areamask));
	dest->ps = src->ps;
	dest->vps = src->vps;
	dest->numEntities = src->numEntities >= 0 && src->numEntities <= MAX_ENTITIES_IN_SNAPSHOT
		? src->numEntities : 0;
	memcpy(dest->entities, src->entities, dest->numEntities * sizeof(entityState_t));
	dest->numServerCommands = src->numServerCommands;
	dest->serverCommandSequence = src->serverCommandSequence;
}
