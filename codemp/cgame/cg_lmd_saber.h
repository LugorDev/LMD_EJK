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

// Jedi and Sith share PROF_JEDI (3). Remote players have no stats array
// in snapshots, so use the explicit Lugormod entity flag for them.
static qboolean CG_LmdMeleeHolster(const entityState_t *es, const playerState_t *viewer)
{
	if (es->eType != ET_PLAYER || es->weapon != WP_MELEE ||
		es->saberInFlight || (es->eFlags & (EF_DEAD | EF_NODRAW)))
		return qfalse;
	if (es->number == viewer->clientNum)
		return (qboolean)(viewer->stats[STAT_LMD_PROFESSION] == 3);
	return (qboolean)(es->userInt3 == 1);
}
