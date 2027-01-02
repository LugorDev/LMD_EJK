#pragma once

// Keep the parsed dimensions per blade. Scaling those values (instead of
// the last scaled result) also handles custom blades and resets to 100%.
typedef struct {
	float length[MAX_BLADES], radius[MAX_BLADES];
	int percent;
} lmdSaberSize_t;

static void CG_LmdRememberSaber(lmdSaberSize_t *base, const saberInfo_t *saber)
{
	for (int i = 0; i < saber->numBlades; ++i) {
		base->length[i] = saber->blade[i].lengthMax;
		base->radius[i] = saber->blade[i].radius;
	}
	base->percent = 100;
}

static void CG_LmdScaleSaber(lmdSaberSize_t *base, saberInfo_t *saber, int percent)
{
	if (percent <= 0)
		percent = 100;
	if (!base->percent)
		CG_LmdRememberSaber(base, saber);
	if (percent == base->percent)
		return;

	const float scale = percent / 100.0f;
	for (int i = 0; i < saber->numBlades; ++i) {
		bladeInfo_t *blade = &saber->blade[i];
		const float fraction = blade->lengthMax > 0 ? blade->length / blade->lengthMax : 0;
		blade->lengthMax = base->length[i] * scale;
		blade->radius = base->radius[i] * scale;
		blade->length = fraction * blade->lengthMax;
	}
	base->percent = percent;
}

// Preserve the plugin preference until a Lugormod-specific position is chosen.
static qboolean CG_StaffBackPosition(qboolean lugormod, int mode, int pluginDisable)
{
	if (lugormod && mode >= 0)
		return (qboolean)(mode != 0);
	return (qboolean)!(pluginDisable & JAPRO_PLUGIN_HOLSTEREDSABER);
}

// Mode 2 includes closed sabers. Keep the older opt-in working in saved configs.
static qboolean CG_LmdClosedEnabled(int mode, int legacy)
{
	return (qboolean)(mode == 2 || (mode == 1 && legacy));
}

// The shoulder clips share a frame range. Negative frameLerp plays the return.
static int CG_LmdStaffClip(int anim, int closed, int showClosed, int onBack)
{
    if (!onBack) return anim;
    switch (anim) {
    case BOTH_S1_S7: return BOTH_S1_S7_NEW;
    case BOTH_STAND1TO2: return BOTH_STAND1TO2_NEW;
    case BOTH_S7_S1: return closed == 2 && showClosed ? BOTH_S7_S1_NEW : anim;
    case BOTH_STAND2TO1: return closed == 2 && showClosed ? BOTH_STAND2TO1_NEW : anim;
    case TORSO_DROPWEAP1: return closed == 2 && showClosed ? anim : BOTH_S7_S1_NEW;
    default: return anim;
    }
}

// Some Lugormod servers send only the closed bit when a stationary staff shuts down.
// Start once on a witnessed transition and never mask combat or interaction poses.
enum { LMD_STAFF_CLOSE_MS = 400 };
static int CG_StaffIdleClose(int anim, int closed, int now, int *held, int *start)
{
    if (closed != 2) {
        *held = now;
        *start = 0;
        return 0;
    }
    if (*held && now >= *held && now - *held <= 250)
        *start = now;
    *held = 0;
    if (anim != BOTH_STAND1 && anim != BOTH_STAND9 && anim != BOTH_STAND2 &&
        anim != BOTH_SABERSTAFF_STANCE && anim != BOTH_SABERFAST_STANCE && anim != BOTH_SABERSLOW_STANCE)
        *start = 0;
    return *start && now >= *start && now - *start < LMD_STAFF_CLOSE_MS;
}

static int CG_StaffReturning(int anim)
{
    return anim == BOTH_S7_S1_NEW || anim == BOTH_STAND2TO1_NEW;
}

static qboolean CG_LmdOwnsSaber(const playerState_t *ps)
{
	return (qboolean)((ps->stats[STAT_WEAPONS] & (1 << WP_SABER)) != 0);
}

// An equipped saber is explicit in both local and remote snapshots. Leave
// it in hand while any blade is active, including during retraction.
static qboolean CG_LmdClosedHolster(const entityState_t *es, const saberInfo_t *sabers, int enabled)
{
	if (!enabled || es->eType != ET_PLAYER || es->weapon != WP_SABER ||
		es->saberHolstered != 2 || es->saberInFlight || !es->saberEntityNum ||
		(es->eFlags & (EF_DEAD | EF_NODRAW)))
		return qfalse;
	for (int i = 0; i < MAX_SABERS; ++i) {
		for (int j = 0; j < sabers[i].numBlades; ++j) {
			if (sabers[i].blade[j].length > 0)
				return qfalse;
		}
	}
	return qtrue;
}

// Jedi and Sith share PROF_JEDI (3). Remote players have no stats array
// in snapshots, so use the explicit Lugormod entity flag for them.
static qboolean CG_LmdMeleeHolster(const entityState_t *es, const playerState_t *viewer)
{
	if (es->eType != ET_PLAYER || es->weapon != WP_MELEE ||
		es->saberInFlight || (es->eFlags & (EF_DEAD | EF_NODRAW)))
		return qfalse;
	if (es->number == viewer->clientNum)
		return (qboolean)(viewer->stats[STAT_LMD_PROFESSION] == 3 && CG_LmdOwnsSaber(viewer));
	return (qboolean)(es->userInt3 == 1);
}
