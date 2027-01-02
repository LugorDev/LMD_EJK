/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/
// tr_light.c

#include "tr_local.h"
extern cvar_t *r_vkShadowFill;

#define	DLIGHT_AT_RADIUS		16
// at the edge of a dlight's influence, this amount of light will be added

#define	DLIGHT_MINIMUM_RADIUS	16
// never calculate a range less than this to prevent huge light numbers

/*
===============
R_TransformDlights

Transforms the origins of an array of dlights.
Used by both the front end (for DlightBmodel) and
the back end (before doing the lighting calculation)
===============
*/
void R_TransformDlights( int count, dlight_t *dl, orientationr_t *ori) {
	int		i;
	vec3_t	temp, temp2;

	for ( i = 0 ; i < count ; i++, dl++ ) {
		VectorSubtract( dl->origin, ori->origin, temp );
		dl->transformed[0] = DotProduct( temp, ori->axis[0] );
		dl->transformed[1] = DotProduct( temp, ori->axis[1] );
		dl->transformed[2] = DotProduct( temp, ori->axis[2] );
		if (dl->linear) {
			VectorSubtract(dl->origin2, ori->origin, temp2);
			dl->transformed2[0] = DotProduct(temp2, ori->axis[0]);
			dl->transformed2[1] = DotProduct(temp2, ori->axis[1]);
			dl->transformed2[2] = DotProduct(temp2, ori->axis[2]);
		}

	}
}

/*
=============================================================================

LIGHT SAMPLING

=============================================================================
*/

extern	cvar_t	*r_ambientScale;
extern	cvar_t	*r_directedScale;
extern	cvar_t	*r_debugLight;

//rwwRMG - VectorScaleVector is now a #define

/*
=================
R_SetupEntityLightingGrid

=================
*/
template<bool probe>
static void R_SampleLightingGrid(const vec3_t origin, int renderfx, vec3_t ambientLight,
                                 vec3_t directedLight, vec3_t lightDir) {
	vec3_t			lightOrigin;
	int				pos[3];
	int				i, j;
	float			frac[3];
	int				gridStep[3];
	vec3_t			direction;
	float			totalFactor;
	int             startIndex;

#ifdef RF_FULLBRIGHT
	if (r_fullbright->integer || r_ambientScale->integer == -1 || (renderfx & RF_FULLBRIGHT))
#else
	if (r_fullbright->integer || r_ambientScale->integer == -1)
#endif
	{
		ambientLight[0] = ambientLight[1] = ambientLight[2] = 255.0;
		directedLight[0] = directedLight[1] = directedLight[2] = 255.0;
		VectorCopy( tr.sunDirection, lightDir );
		return;
	}

	VectorSubtract( origin, tr.world->lightGridOrigin, lightOrigin );
	for ( i = 0 ; i < 3 ; i++ ) {
		float	v;

		v = lightOrigin[i]*tr.world->lightGridInverseSize[i];
		// Outside the BSP grid a probe must not blend with the next row or layer.
		if (probe)
			v = Com_Clamp(0.f, float(tr.world->lightGridBounds[i] - 1), v);
		pos[i] = floor( v );
		frac[i] = v - pos[i];
		if ( pos[i] < 0 ) {
			pos[i] = 0;
		} else if ( pos[i] >= tr.world->lightGridBounds[i] - 1 ) {
			pos[i] = tr.world->lightGridBounds[i] - 1;
		}
	}

	VectorClear( ambientLight );
	VectorClear( directedLight );
	VectorClear( direction );

	// trilerp the light value
	gridStep[0] = 1;
	gridStep[1] = tr.world->lightGridBounds[0];
	gridStep[2] = tr.world->lightGridBounds[0] * tr.world->lightGridBounds[1];
	startIndex = (pos[0] * gridStep[0] + pos[1] * gridStep[1] + pos[2] * gridStep[2]);

	totalFactor = 0;
	for ( i = 0 ; i < 8 ; i++ ) {
		float			factor;
		mgrid_t			*data;
		int             gridPos;
		int				lat, lng;
		vec3_t			normal;

		factor = 1.0;
		gridPos = startIndex;
		for ( j = 0 ; j < 3 ; j++ ) {
			if ( i & (1<<j) ) {
				factor *= frac[j];
				gridPos += gridStep[j];
			} else {
				factor *= (1.0 - frac[j]);
			}
		}

		if ((probe && factor == 0.f) || gridPos < 0 || gridPos >= tr.world->numGridArrayElements)
		{
			continue;
		}
		data = tr.world->lightGridData + tr.world->lightGridArray[gridPos];

		if ( data->styles[0] == LS_LSNONE )
		{
			continue;	// ignore samples in walls
		}

		totalFactor += factor;

		for(j=0;j<MAXLIGHTMAPS;j++)
		{
			if (data->styles[j] != LS_LSNONE)
			{
				const byte	style= data->styles[j];

				ambientLight[0] += factor * data->ambientLight[j][0] * styleColors[style][0] / 255.0f;
				ambientLight[1] += factor * data->ambientLight[j][1] * styleColors[style][1] / 255.0f;
				ambientLight[2] += factor * data->ambientLight[j][2] * styleColors[style][2] / 255.0f;

				directedLight[0] += factor * data->directLight[j][0] * styleColors[style][0] / 255.0f;
				directedLight[1] += factor * data->directLight[j][1] * styleColors[style][1] / 255.0f;
				directedLight[2] += factor * data->directLight[j][2] * styleColors[style][2] / 255.0f;
			}
			else
			{
				break;
			}
		}

		lat = data->latLong[1];
		lng = data->latLong[0];
		lat *= (FUNCTABLE_SIZE/256);
		lng *= (FUNCTABLE_SIZE/256);

		// decode X as cos( lat ) * sin( long )
		// decode Y as sin( lat ) * sin( long )
		// decode Z as cos( long )

		normal[0] = tr.sinTable[(lat + (FUNCTABLE_SIZE / 4)) & FUNCTABLE_MASK] * tr.sinTable[lng];
		normal[1] = tr.sinTable[lat] * tr.sinTable[lng];
		normal[2] = tr.sinTable[(lng + (FUNCTABLE_SIZE / 4)) & FUNCTABLE_MASK];

		VectorMA( direction, factor, normal, direction );
	}

	if ( totalFactor > 0 && totalFactor < 0.99 )
	{
		totalFactor = 1.0 / totalFactor;
		VectorScale( ambientLight, totalFactor, ambientLight );
		VectorScale( directedLight, totalFactor, directedLight );
	}

	VectorScale( ambientLight, r_ambientScale->value, ambientLight );
	VectorScale( directedLight, r_directedScale->value, directedLight );

	VectorNormalize2( direction, lightDir );
}

static void R_SetupEntityLightingGrid(trRefEntity_t *ent) {
	const float *origin = (ent->e.renderfx & RF_LIGHTING_ORIGIN) ? ent->e.lightingOrigin : ent->e.origin;
	R_SampleLightingGrid<false>(origin, ent->e.renderfx, ent->ambientLight, ent->directedLight, ent->lightDir);
}

// Called from probe workers after the grid availability check.
void R_LightForProbe(const vec3_t point, vec3_t ambient, vec3_t directed, vec3_t direction) {
	R_SampleLightingGrid<true>(point, 0, ambient, directed, direction);
}

/*
===============
LogLight
===============
*/
static void LogLight( const trRefEntity_t *ent ) {
	int	max1, max2;

	if ( !(ent->e.renderfx & RF_FIRST_PERSON ) ) {
		return;
	}

	max1 = ent->ambientLight[0];
	if ( ent->ambientLight[1] > max1 ) {
		max1 = ent->ambientLight[1];
	} else if ( ent->ambientLight[2] > max1 ) {
		max1 = ent->ambientLight[2];
	}

	max2 = ent->directedLight[0];
	if ( ent->directedLight[1] > max2 ) {
		max2 = ent->directedLight[1];
	} else if ( ent->directedLight[2] > max2 ) {
		max2 = ent->directedLight[2];
	}

	ri.Printf( PRINT_ALL, "amb:%i  dir:%i\n", max1, max2 );
}

#ifdef USE_PMLIGHT
// Ghoul2 models use a single lighting probe, outside the world light pass.
// Gather the strongest nearby blades before tracing to bound work in crowds.
static void R_SaberProbe(const trRefdef_t *view, trRefEntity_t *ent, const vec3_t origin, vec3_t lightDir) {
	struct Sample { float weight; const dlight_t *light; vec3_t nearest; };
	Sample best[4] = {};
	for (int i = 0; i < view->num_dlights; ++i) {
		const dlight_t *dl = &view->dlights[i];
		if (!dl->linear || dl->radius <= 0.0f) continue;
		vec3_t axis, delta, nearest;
		VectorSubtract(dl->origin2, dl->origin, axis);
		VectorSubtract(origin, dl->origin, delta);
		float t = DotProduct(axis, delta) / fmaxf(DotProduct(axis, axis), 1e-6f);
		VectorMA(dl->origin, Com_Clamp(0.0f, 1.0f, t), axis, nearest);
		VectorSubtract(nearest, origin, delta);
		float x = DotProduct(delta, delta) / (dl->radius * dl->radius);
		if (!(x < 1.0f)) continue;
		float weight = Square(1.0f - x) / (1.0f + 2.0f * x);
		int slot = 0;
		for (int j = 1; j < ARRAY_LEN(best); ++j)
			if (best[j].weight < best[slot].weight) slot = j;
		if (weight <= best[slot].weight) continue;
		best[slot].weight = weight;
		best[slot].light = dl;
		VectorCopy(nearest, best[slot].nearest);
	}

	// Process the strongest candidates first so blocked lights leave free slots.
	for (int i = 1; i < ARRAY_LEN(best); ++i) {
		Sample s = best[i];
		int j = i;
		while (j && best[j-1].weight < s.weight) { best[j] = best[j-1]; --j; }
		best[j] = s;
	}
	int count = 0;
	vec3_t fill = {0, 0, 0};
	for (const Sample &sample : best) {
		if (!sample.light) continue;
		trace_t trace;
		ri.CM_BoxTrace(&trace, origin, sample.nearest, NULL, NULL, 0, CONTENTS_SOLID | CONTENTS_TERRAIN, qfalse);
		if (trace.startsolid || trace.fraction < 1.0f) continue;
		vec3_t dir;
		VectorSubtract(sample.nearest, origin, dir);
		VectorNormalize(dir);
		float weight = sample.weight;
#ifdef USE_VBO_GHOUL2
		if (r_vkSaberLighting->integer == 2 && count < 2) {
			vec4_t *blade = ent->bladeSamples[count++];
			VectorCopy(sample.light->origin, blade[0]);
			blade[0][3] = sample.light->radius;
			VectorSubtract(sample.light->origin2, sample.light->origin, blade[1]);
			blade[1][3] = 1.0f / fmaxf(DotProduct(blade[1], blade[1]), 1e-6f);
			VectorCopy(sample.light->color, blade[2]);
			weight *= 0.25f;
		}
#endif
		VectorMA(fill, weight, sample.light->color, fill);
		VectorMA(lightDir, 65.0f * weight, dir, lightDir);
	}
	for (int i = 0; i < 3; ++i) {
		const float energy = fill[i] / (1.0f + fill[i]);
		ent->ambientLight[i] += 46.0f * energy;
		ent->directedLight[i] += 128.0f * energy;
	}
}
#endif

#ifdef USE_PMLIGHT
// Test a light segment against opaque mover triangles in model space.
// Static geometry was already traced against the world collision model.
static bool R_LampBlocked(const trRefdef_t *scene, const vec3_t start, const vec3_t end) {
	for(int i=0;i<scene->num_entities;++i) {
		const auto &e=scene->entities[i].e;
		if(e.reType!=RT_MODEL || e.ghoul2 || !e.hModel || (e.renderfx & RF_DEPTHHACK)) continue;
		const model_t *model=R_GetModelByHandle(e.hModel);
		if(!model || model->type!=MOD_BRUSH || model->bspInstance || !model->data.bmodel ||
			model->data.bmodel==tr.world->bmodels) continue;
		const bmodel_t &b=*model->data.bmodel;
		vec3_t a,d,local,ray;
		VectorSubtract(start,e.origin,a);
		VectorSubtract(end,start,d);
		bool missed=false;
		for(int j=0;j<3;j++) {
			float norm=DotProduct(e.axis[j],e.axis[j]);
			if(norm<1e-6f) {missed=true;break;}
			local[j]=DotProduct(a,e.axis[j])/norm;
			ray[j]=DotProduct(d,e.axis[j])/norm;
			float farPoint=local[j]+ray[j];
			if(fmaxf(local[j],farPoint)<b.bounds[0][j] || fminf(local[j],farPoint)>b.bounds[1][j]) {missed=true;break;}
		}
		if(missed) continue;
		for(int k=0;k<b.numSurfaces;++k) {
			const auto &surf=b.firstSurface[k];
			if(!surf.data || *surf.data!=SF_FACE || !surf.shader || surf.shader->sort!=SS_OPAQUE) continue;
			const auto *f=(const srfSurfaceFace_t *)surf.data;
			const auto *idx=(const int *)((const byte *)f+f->ofsIndices);
			for(int j=0;j+2<f->numIndices;j+=3,idx+=3) {
				if((unsigned)idx[0]>=(unsigned)f->numPoints || (unsigned)idx[1]>=(unsigned)f->numPoints ||
					(unsigned)idx[2]>=(unsigned)f->numPoints) continue;
				vec3_t u,v,h,t,q;
				VectorSubtract(f->points[idx[1]],f->points[idx[0]],u);
				VectorSubtract(f->points[idx[2]],f->points[idx[0]],v);
				CrossProduct(ray,v,h);
				const float det=DotProduct(u,h);
				if(fabsf(det)<1e-6f) continue;
				VectorSubtract(local,f->points[idx[0]],t);
				const float x=DotProduct(t,h)/det;
				if(x<0 || x>1) continue;
				CrossProduct(t,u,q);
				const float y=DotProduct(ray,q)/det, z=DotProduct(v,q)/det;
				if(y>=0 && x+y<=1 && z>0.001f && z<0.999f) return true;
			}
		}
	}
	return false;
}
#endif

/*
=================
R_SetupEntityLighting

Calculates all the lighting values that will be used
by the Calc_* functions
=================
*/
void R_SetupEntityLighting( const trRefdef_t *refdef, trRefEntity_t *ent ) {
	int				i;
	const dlight_t	*dl;
	float			power;
	vec3_t			dir;
	float			d;
	vec3_t			lightDir;
	vec3_t			lightOrigin;
#ifdef USE_PMLIGHT
	vec3_t			shadowLightDir;
#endif

	// lighting calculations
	if (ent->lightingCalculated) {
		return;
	}
	ent->lightingCalculated = qtrue;

	//
	// trace a sample point down to find ambient light
	//
	if (ent->e.renderfx & RF_LIGHTING_ORIGIN) {
		// seperate lightOrigins are needed so an object that is
		// sinking into the ground can still be lit, and so
		// multi-part models can be lit identically
		VectorCopy(ent->e.lightingOrigin, lightOrigin);
	}
	else {
		VectorCopy(ent->e.origin, lightOrigin);
	}

	// if NOWORLDMODEL, only use dynamic lights (menu system, etc)
	if (!(refdef->rdflags & RDF_NOWORLDMODEL)
		&& tr.world->lightGridData) {
		R_SetupEntityLightingGrid(ent);
		// Wrap a small part of the baked key around dark character silhouettes.
		// Dynamic lights and item minimums are applied separately below.
		if (r_vkShadowFill->value > 0 && ent->e.ghoul2 && !(ent->e.renderfx & RF_MINLIGHT)
			&& !r_fullbright->integer && tr.identityLightByte > 0) {
			const float peak = fmaxf(ent->ambientLight[0], fmaxf(ent->ambientLight[1], ent->ambientLight[2]));
			const float room = fmaxf(0.0f, 0.60f * tr.identityLightByte - peak);
			for (int c = 0; c < 3; ++c) {
				const float key = fminf(1.0f, ent->directedLight[c] / tr.identityLightByte);
				ent->ambientLight[c] += room * (0.12f + 0.30f * key) * r_vkShadowFill->value;
			}
		}
	}
	else {
		ent->ambientLight[0] = ent->ambientLight[1] =
			ent->ambientLight[2] = tr.identityLight * 150;
		ent->directedLight[0] = ent->directedLight[1] =
			ent->directedLight[2] = tr.identityLight * 150;
		VectorCopy(tr.sunDirection, ent->lightDir);
	}

	// bonus items and view weapons have a fixed minimum add
	if (1 /* ent->e.renderfx & RF_MINLIGHT */) {
		// give everything a minimum light add
		ent->ambientLight[0] += tr.identityLight * 32;
		ent->ambientLight[1] += tr.identityLight * 32;
		ent->ambientLight[2] += tr.identityLight * 32;
	}

	if (ent->e.renderfx & RF_MINLIGHT)
	{ //the minlight flag is now for items rotating on their holo thing
		if (ent->e.shaderRGBA[0] == 255 &&
			ent->e.shaderRGBA[1] == 255 &&
			ent->e.shaderRGBA[2] == 0)
		{
			ent->ambientLight[0] += tr.identityLight * 255;
			ent->ambientLight[1] += tr.identityLight * 255;
			ent->ambientLight[2] += tr.identityLight * 0;
		}
		else
		{
			ent->ambientLight[0] += tr.identityLight * 16;
			ent->ambientLight[1] += tr.identityLight * 96;
			ent->ambientLight[2] += tr.identityLight * 150;
		}
	}

	//
	// modify the light by dynamic lights
	//
	d = VectorLength(ent->directedLight);
	VectorScale(ent->lightDir, d, lightDir);

#ifdef USE_PMLIGHT
	if (r_dlightMode->integer == 2) {
		if (r_vkSaberLighting->integer && ent->e.ghoul2 && !(refdef->rdflags & RDF_NOWORLDMODEL))
			R_SaberProbe(refdef, ent, lightOrigin, lightDir);
		if (ent->e.ghoul2 && tr.world && !(refdef->rdflags & RDF_NOWORLDMODEL) &&
			(r_vkCeilingLights->value > 0 || r_vkCharacter->value > 0)) {
			vec3_t pulse={};
			for (int j = 0; j < refdef->num_dlights; ++j) {
				const dlight_t &lamp = refdef->dlights[j];
				if (lamp.linear || lamp.radius <= 0 || (!lamp.ceiling && !r_vkCharacter->value)) continue;
				VectorSubtract(lamp.origin, lightOrigin, dir);
				float range = VectorNormalize(dir);
				if ((lamp.ceiling && dir[2] <= 0.28f) || range >= lamp.radius) continue;
				trace_t trace;
				ri.CM_BoxTrace(&trace, lightOrigin, lamp.origin, NULL, NULL, 0, CONTENTS_SOLID | CONTENTS_TERRAIN, qfalse);
				if (trace.startsolid || trace.fraction < 1) continue;
				if (r_vkCharacter->value && !lamp.noShadow && R_LampBlocked(refdef,lightOrigin,lamp.origin)) continue;
				if(!lamp.ceiling) {
					float response=Square(1.0f-Square(range/lamp.radius));
					VectorMA(pulse,response,lamp.color,pulse);
					continue;
				}
				float cone = Com_Clamp(0, 1, (dir[2] - 0.28f) / 0.5f);
				float k = cone * cone * (3 - 2*cone) * (1 - Square(range / lamp.radius));
				if(lamp.falloff>0)k*=1.f-lamp.falloff*Square(range/lamp.radius);
				VectorMA(ent->directedLight, k * 110, lamp.color, ent->directedLight);
				VectorMA(ent->ambientLight, k * 26, lamp.color, ent->ambientLight);
				VectorMA(lightDir, k * 65, dir, lightDir);
			}
			for(int c=0;c<3;c++)
				ent->ambientLight[c]+=r_vkCharacter->value*55.0f*pulse[c]/(1.0f+fabsf(pulse[c]));
		}
		// only direct lights
		// but we need to deal with shadow light direction
		VectorCopy(lightDir, shadowLightDir);
		if (r_shadows->integer == 2) {
			for (i = 0; i < refdef->num_dlights; i++) {
				dl = &refdef->dlights[i];
				if (dl->linear) // no support for linear lights atm
					continue;
				VectorSubtract(dl->origin, lightOrigin, dir);
				d = VectorNormalize(dir);
				power = DLIGHT_AT_RADIUS * (dl->radius * dl->radius);
				if (d < DLIGHT_MINIMUM_RADIUS) {
					d = DLIGHT_MINIMUM_RADIUS;
				}
				d = power / (d * d);
				VectorMA(shadowLightDir, d, dir, shadowLightDir);
			}
		} // if ( r_shadows->integer == 2 )
	}  // if ( r_dlightMode->integer == 2 )
	else
#endif
	{
		for (i = 0; i < refdef->num_dlights; i++) {
			dl = &refdef->dlights[i];
			VectorSubtract(dl->origin, lightOrigin, dir);
			d = VectorNormalize(dir);

			power = DLIGHT_AT_RADIUS * (dl->radius * dl->radius);
			if (d < DLIGHT_MINIMUM_RADIUS) {
				d = DLIGHT_MINIMUM_RADIUS;
			}
			d = power / (d * d);

			VectorMA(ent->directedLight, d, dl->color, ent->directedLight);
			VectorMA(lightDir, d, dir, lightDir);
		}
	}

	// clamp ambient
	for ( i = 0 ; i < 3 ; i++ ) {
		if ( ent->ambientLight[i] > tr.identityLightByte ) {
			ent->ambientLight[i] = tr.identityLightByte;
		}
	}

	if ( r_debugLight->integer ) {
		LogLight( ent );
	}

	// save out the byte packet version
	((byte *)&ent->ambientLightInt)[0] = Q_ftol( ent->ambientLight[0] );
	((byte *)&ent->ambientLightInt)[1] = Q_ftol( ent->ambientLight[1] );
	((byte *)&ent->ambientLightInt)[2] = Q_ftol( ent->ambientLight[2] );
	((byte *)&ent->ambientLightInt)[3] = 0xff;

	// transform the direction to local space
	VectorNormalize( lightDir );
	VectorCopy(lightDir, ent->lightDir);

	ent->modelLightDir[0] = DotProduct( lightDir, ent->e.axis[0] );
	ent->modelLightDir[1] = DotProduct( lightDir, ent->e.axis[1] );
	ent->modelLightDir[2] = DotProduct( lightDir, ent->e.axis[2] );

#ifdef USE_PMLIGHT
	if (r_shadows->integer == 2 && r_dlightMode->integer == 2) {
		VectorNormalize(shadowLightDir);
		ent->shadowLightDir[0] = DotProduct(shadowLightDir, ent->e.axis[0]);
		ent->shadowLightDir[1] = DotProduct(shadowLightDir, ent->e.axis[1]);
		ent->shadowLightDir[2] = DotProduct(shadowLightDir, ent->e.axis[2]);
	}
#endif
}

/*
=================
R_LightForPoint
=================
*/
int R_LightForPoint( vec3_t point, vec3_t ambientLight, vec3_t directedLight, vec3_t lightDir )
{
	if ( !tr.world->lightGridData || !tr.world->lightGridArray )
		return qfalse;

	R_SampleLightingGrid<false>(point, 0, ambientLight, directedLight, lightDir);

	return qtrue;
}
