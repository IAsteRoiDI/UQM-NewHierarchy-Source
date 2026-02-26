//Copyright Paul Reiche, Fred Ford. 1992-2002

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#include "../ship.h"
#include "gleeg.h"
#include "resinst.h"

#include "uqm/colors.h"
#include "uqm/globdata.h"
#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 24
#define MAX_ENERGY 42
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 20
#define MAX_THRUST 30
#define THRUST_INCREMENT MAX_THRUST
#define THRUST_WAIT 0
#define TURN_WAIT 0
#define SHIP_MASS 1

// Lightning weapon
#define WEAPON_ENERGY_COST 0
#define WEAPON_WAIT 0
#define GLEEG_OFFSET 9
#define LASER_LENGTH 32
		/* Total length of lighting bolts. Actual range is usually less than
		 * this, since the lightning rarely is straight. */

// Harvester
#define SPECIAL_ENERGY_COST 21
#define SPECIAL_WAIT 20
#define HARVEST_RANGE (208 * 3 / 8)
		/* Was originally (SPACE_HEIGHT * 3 / 8) */

// D Probe
#define DBROBE_ENERGY_COST 10
#define NUM_PROBES 1
#define DPROBE_OFFSET DISPLAY_TO_WORLD (38)
#define DPROBE_HITPOINTS 10
#define DPROBE_MASS 10
#define DEFENSE_RANGE (UWORD)50
#define DEFENSE_WAIT 6

// A Probe
#define ABROBE_ENERGY_COST 21
#define APROBE_OFFSET DISPLAY_TO_WORLD (80)
#define APROBE_HITPOINTS 10
#define APROBE_MASS 10
#define ATTACK_RANGE (UWORD)128
#define ATTACK_WAIT 2

// H Probe
#define HBROBE_ENERGY_COST 40
#define HPROBE_OFFSET DISPLAY_TO_WORLD (60)
#define HPROBE_HITPOINTS 10
#define HPROBE_MASS 10
#define HEAL_RANGE (UWORD)1
#define HEAL_WAIT 5
//#define PROBE_LASER_RANGE DISPLAY_TO_WORLD (40 + 4)


static RACE_DESC gleeg_desc =
{
	{ /* SHIP_INFO */
		SEEKING_WEAPON | CREW_IMMUNE | SEEKING_SPECIAL,
		25, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		GLEEG_RACE_STRINGS,
		GLEEG_ICON_MASK_PMAP_ANIM,
		GLEEG_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		INFINITE_RADIUS, /* Initial sphere of influence radius */
		{ /* Known location (center of SoI) */
			333, 9812,
		},
	},
	{
		MAX_THRUST,
		THRUST_INCREMENT,
		ENERGY_REGENERATION,
		WEAPON_ENERGY_COST,
		SPECIAL_ENERGY_COST,
		ENERGY_WAIT,
		TURN_WAIT,
		THRUST_WAIT,
		WEAPON_WAIT,
		SPECIAL_WAIT,
		SHIP_MASS,
	},
	{
		{
			GLEEG_BIG_MASK_PMAP_ANIM,
			GLEEG_MED_MASK_PMAP_ANIM,
			GLEEG_SML_MASK_PMAP_ANIM,
		},
		{
			NULL_RESOURCE,
			NULL_RESOURCE,
			NULL_RESOURCE,
		},
		{
			PROBE_BIG_MASK_PMAP_ANIM,
			PROBE_MED_MASK_PMAP_ANIM,
			PROBE_SML_MASK_PMAP_ANIM,
		},
		{
			GLEEG_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		GLEEG_VICTORY_SONG,
		GLEEG_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		CLOSE_RANGE_WEAPON << 1,
		NULL,
	},
	(UNINIT_FUNC *) NULL,
	(PREPROCESS_FUNC *) NULL,
	(POSTPROCESS_FUNC *) NULL,
	(INIT_WEAPON_FUNC *) NULL,
	0,
	0, /* CodeRef */
};

static void
animate(ELEMENT* ElementPtr)
{
	if (ElementPtr->turn_wait > 0)
		--ElementPtr->turn_wait;
	else
	{
		ElementPtr->next.image.frame =
			IncFrameIndex(ElementPtr->current.image.frame);
		ElementPtr->state_flags |= CHANGING;

		ElementPtr->turn_wait = ElementPtr->next_turn;
	}
}

static COUNT initialize_lightning (ELEMENT *ElementPtr,
		HELEMENT LaserArray[]);

static COUNT
initialize_lightning (ELEMENT *ElementPtr, HELEMENT LaserArray[])
{
	

	return (0);
}

static void
gleeg_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	EVALUATE_DESC *lpEvalDesc;
	STARSHIP *StarShipPtr;

	if (LOBYTE (GLOBAL (CurrentActivity)) == IN_ENCOUNTER)
			/* no dodging in role playing game */
		ObjectsOfConcern[ENEMY_WEAPON_INDEX].ObjectPtr = 0;

	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];

	GetElementStarShip (ShipPtr, &StarShipPtr);
	if (StarShipPtr->special_counter == 0
			&& StarShipPtr->RaceDescPtr->ship_info.energy_level == 0
			&& ObjectsOfConcern[GRAVITY_MASS_INDEX].ObjectPtr == 0)
		ConcernCounter = FIRST_EMPTY_INDEX + 1;
	if (lpEvalDesc->ObjectPtr && lpEvalDesc->MoveState == PURSUE
			&& lpEvalDesc->which_turn <= 6)
		lpEvalDesc->MoveState = ENTICE;

	++ShipPtr->thrust_wait;
	ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);
	--ShipPtr->thrust_wait;

	if (lpEvalDesc->ObjectPtr && lpEvalDesc->which_turn <= 14)
		StarShipPtr->ship_input_state |= WEAPON;
	else
		StarShipPtr->ship_input_state &= ~WEAPON;

	StarShipPtr->ship_input_state &= ~SPECIAL;
	if (StarShipPtr->RaceDescPtr->ship_info.energy_level <
			StarShipPtr->RaceDescPtr->ship_info.max_energy)
	{
		lpEvalDesc = &ObjectsOfConcern[FIRST_EMPTY_INDEX];
		if (lpEvalDesc->ObjectPtr && lpEvalDesc->which_turn <= 14)
			StarShipPtr->ship_input_state |= SPECIAL;
	}
}

static void
dprobe_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	++ElementPtr->life_span;

	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 0);

	//ElementPtr->next.image.frame =
	//	SetAbsFrameIndex(ElementPtr->current.image.frame,
	//		(GetFrameIndex(ElementPtr->current.image.frame) + 1) & 7);
	ElementPtr->state_flags |= CHANGING;

	ElementPtr->turn_wait = (BYTE)NORMALIZE_ANGLE(
		ElementPtr->turn_wait + 1
	);

	GetElementStarShip(ElementPtr, &StarShipPtr);
	if (StarShipPtr->hShip)
	{
		SIZE dx, dy;
		ELEMENT* ShipPtr;

		StarShipPtr->RaceDescPtr->ship_info.ship_flags |= POINT_DEFENSE;

		LockElement(StarShipPtr->hShip, &ShipPtr);

		dx = (ShipPtr->next.location.x
			+ COSINE(ElementPtr->turn_wait, DPROBE_OFFSET))
			- ElementPtr->current.location.x;
		dy = (ShipPtr->next.location.y
			+ SINE(ElementPtr->turn_wait, DPROBE_OFFSET))
			- ElementPtr->current.location.y;
		dx = WRAP_DELTA_X(dx);
		dy = WRAP_DELTA_Y(dy);
		if ((long)dx * dx + (long)dy * dy
			<= DISPLAY_TO_WORLD(20L) * DISPLAY_TO_WORLD(20L))
			SetVelocityComponents(&ElementPtr->velocity,
				WORLD_TO_VELOCITY(dx),
				WORLD_TO_VELOCITY(dy));
		else
		{
			COUNT angle;

			angle = ARCTAN(dx, dy);
			SetVelocityComponents(&ElementPtr->velocity,
				COSINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))),
				SINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))));
		}

		UnlockElement(StarShipPtr->hShip);
	}
}

static void
spawn_point_defense(ELEMENT* ElementPtr)
{
	BYTE weakest;
	UWORD best_dist;
	STARSHIP* StarShipPtr;
	HELEMENT hObject, hNextObject, hBestObject;
	ELEMENT* ShipPtr;
	ELEMENT* SattPtr;
	ELEMENT* ObjectPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);


	hBestObject = 0;
	best_dist = DEFENSE_RANGE + 1;
	weakest = 255;
	LockElement(StarShipPtr->hShip, &ShipPtr);
	LockElement(ElementPtr->hTarget, &SattPtr);
	for (hObject = GetPredElement(ElementPtr);
		hObject; hObject = hNextObject)
	{
		LockElement(hObject, &ObjectPtr);
		hNextObject = GetPredElement(ObjectPtr);
		if (!elementsOfSamePlayer(ObjectPtr, ShipPtr)
			//&& ObjectPtr->playerNr != NEUTRAL_PLAYER_NUM
			&& !(ObjectPtr->state_flags & PLAYER_SHIP)
			&& CollisionPossible(ObjectPtr, ShipPtr)
			&& !OBJECT_CLOAKED(ObjectPtr))
		{
			SIZE delta_x, delta_y;
			UWORD dist;

			delta_x = ObjectPtr->next.location.x
				- SattPtr->next.location.x;
			delta_y = ObjectPtr->next.location.y
				- SattPtr->next.location.y;
			if (delta_x < 0)
				delta_x = -delta_x;
			if (delta_y < 0)
				delta_y = -delta_y;
			delta_x = WORLD_TO_DISPLAY(delta_x);
			delta_y = WORLD_TO_DISPLAY(delta_y);
			if ((UWORD)delta_x <= DEFENSE_RANGE &&
				(UWORD)delta_y <= DEFENSE_RANGE &&
				(dist =
					(UWORD)delta_x * (UWORD)delta_x
					+ (UWORD)delta_y * (UWORD)delta_y) <=
				DEFENSE_RANGE * DEFENSE_RANGE
				&& (ObjectPtr->hit_points < weakest
					|| (ObjectPtr->hit_points == weakest
						&& dist < best_dist)))
			{
				hBestObject = hObject;
				best_dist = dist;
				weakest = ObjectPtr->hit_points;
			}
		}
		UnlockElement(hObject);
	}

	if (hBestObject)
	{
		LASER_BLOCK LaserBlock;
		HELEMENT hPointDefense;

		LockElement(hBestObject, &ObjectPtr);

		LaserBlock.cx = SattPtr->next.location.x;
		LaserBlock.cy = SattPtr->next.location.y;
		LaserBlock.face = 0;
		LaserBlock.ex = ObjectPtr->next.location.x
			- SattPtr->next.location.x;
		LaserBlock.ey = ObjectPtr->next.location.y
			- SattPtr->next.location.y;
		LaserBlock.sender = SattPtr->playerNr;
		LaserBlock.flags = IGNORE_SIMILAR;
		LaserBlock.pixoffs = 0;
		LaserBlock.color = BUILD_COLOR(MAKE_RGB15(0x00, 0x01, 0x1F), 0x4D);
		hPointDefense = initialize_laser(&LaserBlock);
		if (hPointDefense)
		{
			ELEMENT* PDPtr;

			LockElement(hPointDefense, &PDPtr);
			SetElementStarShip(PDPtr, StarShipPtr);
			PDPtr->hTarget = 0;
			UnlockElement(hPointDefense);

			PutElement(hPointDefense);

			SattPtr->thrust_wait = DEFENSE_WAIT;
		}

		UnlockElement(hBestObject);
	}

	UnlockElement(ElementPtr->hTarget);
	UnlockElement(StarShipPtr->hShip);
}

static void
dprobe_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	if (ElementPtr->thrust_wait || ElementPtr->life_span == 0)
		--ElementPtr->thrust_wait;
	else
	{
		HELEMENT hDefense;

		hDefense = AllocElement();
		if (hDefense)
		{
			ELEMENT* DefensePtr;

			PutElement(hDefense);

			LockElement(hDefense, &DefensePtr);
			DefensePtr->playerNr = ElementPtr->playerNr;
			DefensePtr->state_flags = APPEARING | NONSOLID | FINITE_LIFE;

			{
				ELEMENT* SuccPtr;

				LockElement(GetSuccElement(ElementPtr), &SuccPtr);
				DefensePtr->hTarget = GetPredElement(SuccPtr);
				UnlockElement(GetSuccElement(ElementPtr));

				DefensePtr->death_func = spawn_point_defense;
			}

			GetElementStarShip(ElementPtr, &StarShipPtr);
			SetElementStarShip(DefensePtr, StarShipPtr);

			UnlockElement(hDefense);
		}
	}
}

static void
dprobe_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	(void)ElementPtr0;  /* Satisfying compiler (unused parameter) */
	(void)pPt0;  /* Satisfying compiler (unused parameter) */
	(void)ElementPtr1;  /* Satisfying compiler (unused parameter) */
	(void)pPt1;  /* Satisfying compiler (unused parameter) */
}

static void
dprobe_death(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~POINT_DEFENSE;

	StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost = 0;

	ElementPtr->state_flags &= ~DISAPPEARING;
	ElementPtr->state_flags |= NONSOLID | FINITE_LIFE | CHANGING;
	ElementPtr->life_span = 4;
	ElementPtr->turn_wait = 1;
	ElementPtr->next_turn = 0;
	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 0);

	ElementPtr->preprocess_func = animate;
	ElementPtr->death_func = NULL;
	ElementPtr->postprocess_func = NULL;
	ElementPtr->collision_func = NULL;
}

static void
spawn_dprobe(ELEMENT* ElementPtr)
{
	COUNT i;
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost = 99;

	if (StarShipPtr->hShip)
	{
		LockElement(StarShipPtr->hShip, &ElementPtr);

			HELEMENT hProbe;

			hProbe = AllocElement();
			if (hProbe)
			{
				COUNT angle;
				ELEMENT* SattPtr;

				LockElement(hProbe, &SattPtr);
				SattPtr->playerNr = ElementPtr->playerNr;
				SattPtr->state_flags = IGNORE_SIMILAR | APPEARING
					| FINITE_LIFE;
				SattPtr->life_span = NORMAL_LIFE + 1;
				SattPtr->hit_points = DPROBE_HITPOINTS;
				SattPtr->mass_points = DPROBE_MASS;

				angle = (FULL_CIRCLE);
				SattPtr->turn_wait = (BYTE)angle;
				SattPtr->current.location.x = ElementPtr->next.location.x;
					//+ COSINE(angle, DPROBE_OFFSET);
				SattPtr->current.location.y = ElementPtr->next.location.y;
					//+ SINE(angle, DPROBE_OFFSET);
				SattPtr->current.image.farray =
					StarShipPtr->RaceDescPtr->ship_data.special;
				SattPtr->current.image.frame = SetAbsFrameIndex(
					StarShipPtr->RaceDescPtr->ship_data.special[0],
					0
				);

				SattPtr->preprocess_func = dprobe_preprocess;
				SattPtr->postprocess_func = dprobe_postprocess;
				SattPtr->death_func = dprobe_death;
				SattPtr->collision_func = dprobe_collision;

				SetElementStarShip(SattPtr, StarShipPtr);

				SetPrimType(&(GLOBAL(DisplayArray))[
					SattPtr->PrimIndex
				], STAMP_PRIM);

				UnlockElement(hProbe);
				PutElement(hProbe);
			}
		
		UnlockElement(StarShipPtr->hShip);
	}
}



static void
aprobe_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	++ElementPtr->life_span;

	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 1);

	//ElementPtr->next.image.frame =
	//	SetAbsFrameIndex(ElementPtr->current.image.frame,
	//		(GetFrameIndex(ElementPtr->current.image.frame) + 1) & 7);
	ElementPtr->state_flags |= CHANGING;

	ElementPtr->turn_wait = (BYTE)NORMALIZE_ANGLE(
		ElementPtr->turn_wait + 1
	);

	GetElementStarShip(ElementPtr, &StarShipPtr);
	if (StarShipPtr->hShip)
	{
		SIZE dx, dy;
		ELEMENT* ShipPtr;

		StarShipPtr->RaceDescPtr->ship_info.ship_flags |= POINT_DEFENSE;

		LockElement(StarShipPtr->hShip, &ShipPtr);

		dx = (ShipPtr->next.location.x
			+ SINE(ElementPtr->turn_wait, APROBE_OFFSET))
			- ElementPtr->current.location.x;
		dy = (ShipPtr->next.location.y
			+ COSINE(ElementPtr->turn_wait, APROBE_OFFSET))
			- ElementPtr->current.location.y;
		dx = WRAP_DELTA_X(dx);
		dy = WRAP_DELTA_Y(dy);
		if ((long)dx * dx + (long)dy * dy
			<= DISPLAY_TO_WORLD(20L) * DISPLAY_TO_WORLD(20L))
			SetVelocityComponents(&ElementPtr->velocity,
				WORLD_TO_VELOCITY(dx),
				WORLD_TO_VELOCITY(dy));
		else
		{
			COUNT angle;

			angle = ARCTAN(dx, dy);
			SetVelocityComponents(&ElementPtr->velocity,
				COSINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))),
				SINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))));
		}

		UnlockElement(StarShipPtr->hShip);
	}
}

static void
spawn_point_attack(ELEMENT* ElementPtr)
{
	BYTE weakest;
	UWORD best_dist;
	STARSHIP* StarShipPtr;
	HELEMENT hObject, hNextObject, hBestObject;
	ELEMENT* ShipPtr;
	ELEMENT* SattPtr;
	ELEMENT* ObjectPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);


	hBestObject = 0;
	best_dist = ATTACK_RANGE + 1;
	weakest = 255;
	LockElement(StarShipPtr->hShip, &ShipPtr);
	LockElement(ElementPtr->hTarget, &SattPtr);
	for (hObject = GetPredElement(ElementPtr);
		hObject; hObject = hNextObject)
	{
		LockElement(hObject, &ObjectPtr);
		hNextObject = GetPredElement(ObjectPtr);
		if (!elementsOfSamePlayer(ObjectPtr, ShipPtr)
			//&& ObjectPtr->playerNr != NEUTRAL_PLAYER_NUM
			&& ObjectPtr->state_flags & PLAYER_SHIP
			//&& CollisionPossible(ObjectPtr, ShipPtr)
			&& !OBJECT_CLOAKED(ObjectPtr)
			)
		{
			SIZE delta_x, delta_y;
			UWORD dist;

			delta_x = ObjectPtr->next.location.x
				- SattPtr->next.location.x;
			delta_y = ObjectPtr->next.location.y
				- SattPtr->next.location.y;
			if (delta_x < 0)
				delta_x = -delta_x;
			if (delta_y < 0)
				delta_y = -delta_y;
			delta_x = WORLD_TO_DISPLAY(delta_x);
			delta_y = WORLD_TO_DISPLAY(delta_y);
			if ((UWORD)delta_x <= ATTACK_RANGE &&
				(UWORD)delta_y <= ATTACK_RANGE &&
				(dist =
					(UWORD)delta_x * (UWORD)delta_x
					+ (UWORD)delta_y * (UWORD)delta_y) <=
				ATTACK_RANGE * ATTACK_RANGE
				&& (ObjectPtr->hit_points < weakest
					|| (ObjectPtr->hit_points == weakest
						&& dist < best_dist)))
			{
				hBestObject = hObject;
				best_dist = dist;
				weakest = ObjectPtr->hit_points;
			}
		}
		UnlockElement(hObject);
	}

	if (hBestObject)
	{
		LASER_BLOCK LaserBlock;
		HELEMENT hPointDefense;

		LockElement(hBestObject, &ObjectPtr);

		LaserBlock.cx = SattPtr->next.location.x;
		LaserBlock.cy = SattPtr->next.location.y;
		LaserBlock.face = 0;
		LaserBlock.ex = ObjectPtr->next.location.x
			- SattPtr->next.location.x;
		LaserBlock.ey = ObjectPtr->next.location.y
			- SattPtr->next.location.y;
		LaserBlock.sender = SattPtr->playerNr;
		LaserBlock.flags = IGNORE_SIMILAR;
		LaserBlock.pixoffs = 0;
		LaserBlock.color = BUILD_COLOR(MAKE_RGB15(0x1F, 0x00, 0x00), 0x4D);
		hPointDefense = initialize_laser(&LaserBlock);
		if (hPointDefense)
		{
			ELEMENT* PDPtr;

			LockElement(hPointDefense, &PDPtr);
			SetElementStarShip(PDPtr, StarShipPtr);
			PDPtr->hTarget = 0;
			UnlockElement(hPointDefense);

			PutElement(hPointDefense);

			SattPtr->thrust_wait = ATTACK_WAIT;
		}

		UnlockElement(hBestObject);
	}

	UnlockElement(ElementPtr->hTarget);
	UnlockElement(StarShipPtr->hShip);
}

static void
aprobe_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;


	if (ElementPtr->thrust_wait || ElementPtr->life_span == 0)
		--ElementPtr->thrust_wait;
	else
	{
		HELEMENT hDefense;


		hDefense = AllocElement();
		if (hDefense)
		{
			ELEMENT* DefensePtr;

			PutElement(hDefense);

			LockElement(hDefense, &DefensePtr);
			DefensePtr->playerNr = ElementPtr->playerNr;
			DefensePtr->state_flags = APPEARING | NONSOLID | FINITE_LIFE;

			{

				ELEMENT* SuccPtr;

				LockElement(GetSuccElement(ElementPtr), &SuccPtr);
				DefensePtr->hTarget = GetPredElement(SuccPtr);
				UnlockElement(GetSuccElement(ElementPtr));

				DefensePtr->death_func = spawn_point_attack;
			}

			GetElementStarShip(ElementPtr, &StarShipPtr);
			SetElementStarShip(DefensePtr, StarShipPtr);

			UnlockElement(hDefense);
		}
	}
}

static void
aprobe_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	(void)ElementPtr0;  /* Satisfying compiler (unused parameter) */
	(void)pPt0;  /* Satisfying compiler (unused parameter) */
	(void)ElementPtr1;  /* Satisfying compiler (unused parameter) */
	(void)pPt1;  /* Satisfying compiler (unused parameter) */
}

static void
aprobe_death(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~POINT_DEFENSE;


	//StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 100;



	if (StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 99) {
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 21;
	}


	ElementPtr->state_flags &= ~DISAPPEARING;
	ElementPtr->state_flags |= NONSOLID | FINITE_LIFE | CHANGING;
	ElementPtr->life_span = 4;
	ElementPtr->turn_wait = 1;
	ElementPtr->next_turn = 0;
	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 1);

	ElementPtr->preprocess_func = animate;
	ElementPtr->death_func = NULL;
	ElementPtr->postprocess_func = NULL;
	ElementPtr->collision_func = NULL;
}

static void
spawn_aprobe(ELEMENT* ElementPtr)
{
	COUNT i;
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 99;

	if (StarShipPtr->hShip)
	{
		LockElement(StarShipPtr->hShip, &ElementPtr);

		HELEMENT hProbe;

		hProbe = AllocElement();
		if (hProbe)
		{
			COUNT angle;
			ELEMENT* SattPtr;

			LockElement(hProbe, &SattPtr);
			SattPtr->playerNr = ElementPtr->playerNr;
			SattPtr->state_flags = IGNORE_SIMILAR | APPEARING
				| FINITE_LIFE;
			SattPtr->life_span = NORMAL_LIFE + 1;
			SattPtr->hit_points = APROBE_HITPOINTS;
			SattPtr->mass_points = APROBE_MASS;

			angle = (FULL_CIRCLE);
			SattPtr->turn_wait = (BYTE)angle;
			SattPtr->current.location.x = ElementPtr->next.location.x;
				//+ COSINE(angle, APROBE_OFFSET);
			SattPtr->current.location.y = ElementPtr->next.location.y;
				//+ SINE(angle, APROBE_OFFSET);
			SattPtr->current.image.farray =
				StarShipPtr->RaceDescPtr->ship_data.special;
			SattPtr->current.image.frame = SetAbsFrameIndex(
				StarShipPtr->RaceDescPtr->ship_data.special[0],
				1
			);

			SattPtr->preprocess_func = aprobe_preprocess;
			SattPtr->postprocess_func = aprobe_postprocess;
			SattPtr->death_func = aprobe_death;
			SattPtr->collision_func = aprobe_collision;

			SetElementStarShip(SattPtr, StarShipPtr);

			SetPrimType(&(GLOBAL(DisplayArray))[
				SattPtr->PrimIndex
			], STAMP_PRIM);

			UnlockElement(hProbe);
			PutElement(hProbe);
		}

		UnlockElement(StarShipPtr->hShip);
	}
}



static void
hprobe_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;


	++ElementPtr->life_span;

	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 2);

	//ElementPtr->next.image.frame =
	//	SetAbsFrameIndex(ElementPtr->current.image.frame,
	//		(GetFrameIndex(ElementPtr->current.image.frame) + 1) & 7);
	ElementPtr->state_flags |= CHANGING;

	ElementPtr->turn_wait = (BYTE)NORMALIZE_ANGLE(
		ElementPtr->turn_wait + 1
	);

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->special_counter = 2;
	//ZeroVelocityComponents(&ElementPtr->velocity);

	if (StarShipPtr->RaceDescPtr->ship_info.crew_level == StarShipPtr->RaceDescPtr->ship_info.max_crew) {
		ElementPtr->state_flags |= DISAPPEARING;
		ElementPtr->life_span = 0;
	}

	if (StarShipPtr->hShip)
	{
		SIZE dx, dy;
		ELEMENT* ShipPtr;

		StarShipPtr->RaceDescPtr->ship_info.ship_flags |= POINT_DEFENSE;

		LockElement(StarShipPtr->hShip, &ShipPtr);

		dx = (ShipPtr->next.location.x
			+ SINE(ElementPtr->turn_wait, HPROBE_OFFSET))
			- ElementPtr->current.location.x;
		dy = (ShipPtr->next.location.y
			+ COSINE(ElementPtr->turn_wait, HPROBE_OFFSET))
			- ElementPtr->current.location.y;
		dx = WRAP_DELTA_X(dx);
		dy = WRAP_DELTA_Y(dy);
		if ((long)dx * dx + (long)dy * dy
			<= DISPLAY_TO_WORLD(20L) * DISPLAY_TO_WORLD(20L))
			SetVelocityComponents(&ElementPtr->velocity,
				WORLD_TO_VELOCITY(dx),
				WORLD_TO_VELOCITY(dy));
		else
		{
			COUNT angle;

			angle = ARCTAN(dx, dy);
			SetVelocityComponents(&ElementPtr->velocity,
				COSINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))),
				SINE(angle, WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(20))));
		}

		UnlockElement(StarShipPtr->hShip);
	}
}

static void
spawn_point_heal(ELEMENT* ElementPtr)
{
	BYTE weakest;
	UWORD best_dist;
	STARSHIP* StarShipPtr;
	HELEMENT hObject, hNextObject, hBestObject;
	ELEMENT* ShipPtr;
	ELEMENT* SattPtr;
	ELEMENT* ObjectPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);


	hBestObject = 0;
	best_dist = HEAL_RANGE + 1;
	weakest = 255;
	LockElement(ElementPtr->pParent, &ShipPtr);
	LockElement(ElementPtr->hTarget, &SattPtr);


	if (StarShipPtr->hShip)
	{
			LockElement(StarShipPtr->hShip, &ElementPtr);

			if (StarShipPtr->RaceDescPtr->ship_info.crew_level != StarShipPtr->RaceDescPtr->ship_info.max_crew) {

				DeltaCrew(ElementPtr, +1);

				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 3), ElementPtr);
			}
			LASER_BLOCK LaserBlock;
			HELEMENT hPointDefense;
			COUNT angle;

			LockElement(hBestObject, &ObjectPtr);

			angle = (FULL_CIRCLE);
			//SattPtr->turn_wait = (BYTE)angle;
			//SattPtr->current.location.x = ElementPtr->next.location.x + COSINE(angle, DPROBE_OFFSET);
			//SattPtr->current.location.y = ElementPtr->next.location.y + SINE(angle, DPROBE_OFFSET);

			LaserBlock.cx = SattPtr->next.location.x;
			LaserBlock.cy = SattPtr->next.location.y;
			LaserBlock.face = 0;


			LaserBlock.ex = ElementPtr->next.location.x
				- SattPtr->next.location.x;
			LaserBlock.ey = ElementPtr->next.location.y
				- SattPtr->next.location.y;
			LaserBlock.sender = SattPtr->playerNr;
			LaserBlock.flags = IGNORE_SIMILAR;
			LaserBlock.pixoffs = 0;
			LaserBlock.color = BUILD_COLOR(MAKE_RGB15(0x00, 0x1F, 0x00), 0x4D);
			hPointDefense = initialize_laser(&LaserBlock);
			if (hPointDefense)
			{
				ELEMENT* PDPtr;

				LockElement(hPointDefense, &PDPtr);
				SetElementStarShip(PDPtr, StarShipPtr);
				PDPtr->hTarget = 0;
				UnlockElement(hPointDefense);

				PutElement(hPointDefense);

				SattPtr->thrust_wait = HEAL_WAIT;
			}

			UnlockElement(hBestObject);

	}
	UnlockElement(ElementPtr->hTarget);
	UnlockElement(StarShipPtr->hShip);
	//UnlockElement(ElementPtr->crew_level);
}

static void
hprobe_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	if (ElementPtr->thrust_wait || ElementPtr->life_span == 0)
		--ElementPtr->thrust_wait;
	else
	{
		HELEMENT hDefense;


		hDefense = AllocElement();
		if (hDefense)
		{
			ELEMENT* DefensePtr;

			PutElement(hDefense);

			LockElement(hDefense, &DefensePtr);
			DefensePtr->playerNr = ElementPtr->playerNr;
			DefensePtr->state_flags = APPEARING | NONSOLID | FINITE_LIFE;

			{

				ELEMENT* SuccPtr;

				LockElement(GetSuccElement(ElementPtr), &SuccPtr);
				DefensePtr->hTarget = GetPredElement(SuccPtr);
				UnlockElement(GetSuccElement(ElementPtr));

				GetElementStarShip(ElementPtr, &StarShipPtr);


				DefensePtr->death_func = spawn_point_heal;
				
			}

			GetElementStarShip(ElementPtr, &StarShipPtr);
			SetElementStarShip(DefensePtr, StarShipPtr);

			UnlockElement(hDefense);
		}
	}
}

static void
hprobe_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	(void)ElementPtr0;  /* Satisfying compiler (unused parameter) */
	(void)pPt0;  /* Satisfying compiler (unused parameter) */
	(void)ElementPtr1;  /* Satisfying compiler (unused parameter) */
	(void)pPt1;  /* Satisfying compiler (unused parameter) */
}

static void
hprobe_death(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~POINT_DEFENSE;

	//--StarShipPtr->special_counter;



	ElementPtr->state_flags &= ~DISAPPEARING;
	ElementPtr->state_flags |= NONSOLID | FINITE_LIFE | CHANGING;
	ElementPtr->life_span = 4;
	ElementPtr->turn_wait = 1;
	ElementPtr->next_turn = 0;
	ElementPtr->next.image.frame =
		SetAbsFrameIndex(ElementPtr->current.image.frame, 1);

	ElementPtr->preprocess_func = animate;
	ElementPtr->death_func = NULL;
	ElementPtr->postprocess_func = NULL;
	ElementPtr->collision_func = NULL;

}

static void
spawn_hprobe(ELEMENT* ElementPtr)
{
	COUNT i;
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);


	if (StarShipPtr->hShip)
	{
		LockElement(StarShipPtr->hShip, &ElementPtr);

		HELEMENT hProbe;

		hProbe = AllocElement();
		if (hProbe)
		{
			COUNT angle;
			ELEMENT* SattPtr;

			LockElement(hProbe, &SattPtr);
			SattPtr->playerNr = ElementPtr->playerNr;
			SattPtr->state_flags = IGNORE_SIMILAR | APPEARING
				| FINITE_LIFE;
			SattPtr->life_span = NORMAL_LIFE + 1;
			SattPtr->hit_points = HPROBE_HITPOINTS;
			SattPtr->mass_points = HPROBE_MASS;

			angle = (FULL_CIRCLE);
			SattPtr->turn_wait = (BYTE)angle;
			SattPtr->current.location.x = ElementPtr->next.location.x;
				//	+ COSINE(angle, HPROBE_OFFSET);
				SattPtr->current.location.y = ElementPtr->next.location.y;
			//	+ SINE(angle, HPROBE_OFFSET);
			SattPtr->current.image.farray =
				StarShipPtr->RaceDescPtr->ship_data.special;
			SattPtr->current.image.frame = SetAbsFrameIndex(
				StarShipPtr->RaceDescPtr->ship_data.special[0],
				2
			);

			SattPtr->preprocess_func = hprobe_preprocess;
			SattPtr->postprocess_func = hprobe_postprocess;
			SattPtr->death_func = hprobe_death;
			SattPtr->collision_func = hprobe_collision;

			SetElementStarShip(SattPtr, StarShipPtr);

			SetPrimType(&(GLOBAL(DisplayArray))[
				SattPtr->PrimIndex
			], STAMP_PRIM);

			UnlockElement(hProbe);
			PutElement(hProbe);
		}

		UnlockElement(StarShipPtr->hShip);
	}
}


static void
gleeg_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	GetElementStarShip (ElementPtr, &StarShipPtr);

	if ((StarShipPtr->cur_status_flags & WEAPON)
		&& !(StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->weapon_counter == 0
		&& StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost != 99
		&& DeltaEnergy(ElementPtr, -DBROBE_ENERGY_COST)
		) 
	{

		spawn_dprobe(ElementPtr);

		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 0), ElementPtr);

	}

	if ((StarShipPtr->cur_status_flags & SPECIAL)
		//&& StarShipPtr->special_counter == 0
		&& ((StarShipPtr->RaceDescPtr->characteristics.special_energy_cost != 99))
		&& DeltaEnergy(ElementPtr, -ABROBE_ENERGY_COST)
		)
	{

		spawn_aprobe(ElementPtr);

		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);

	}
}

static void
gleeg_preprocess (ELEMENT *ElementPtr)
{
	if (!(ElementPtr->state_flags & (APPEARING | NONSOLID)))
	{
		STARSHIP *StarShipPtr;

		GetElementStarShip (ElementPtr, &StarShipPtr);
		if ((StarShipPtr->cur_status_flags & THRUST)
				&& !(StarShipPtr->old_status_flags & THRUST))
			StarShipPtr->ShipFacing += ANGLE_TO_FACING (HALF_CIRCLE);

		

		if (!(ElementPtr->state_flags & NONSOLID))
		{
			if ((StarShipPtr->cur_status_flags & SPECIAL)
				&& StarShipPtr->cur_status_flags & WEAPON
				&& StarShipPtr->RaceDescPtr->ship_info.crew_level < StarShipPtr->RaceDescPtr->ship_info.max_crew - 4
				&& StarShipPtr->RaceDescPtr->ship_info.max_crew != 4
				&& StarShipPtr->special_counter == 0
				&& DeltaEnergy(ElementPtr, -HBROBE_ENERGY_COST)
				)
			{
				StarShipPtr->RaceDescPtr->ship_info.max_crew = StarShipPtr->RaceDescPtr->ship_info.max_crew - 4;
				spawn_hprobe(ElementPtr);
				++StarShipPtr->special_counter;


				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);

			}

		}
		if (ElementPtr->turn_wait == 0)
		{
			ElementPtr->turn_wait +=
					StarShipPtr->RaceDescPtr->characteristics.turn_wait + 1;
			if (StarShipPtr->cur_status_flags & LEFT)
				--StarShipPtr->ShipFacing;
			else if (StarShipPtr->cur_status_flags & RIGHT)
				++StarShipPtr->ShipFacing;
		}

		StarShipPtr->ShipFacing = NORMALIZE_FACING (StarShipPtr->ShipFacing);

		if (ElementPtr->thrust_wait == 0)
		{
			ElementPtr->thrust_wait +=
					StarShipPtr->RaceDescPtr->characteristics.thrust_wait + 1;

			SetVelocityVector (&ElementPtr->velocity,
					StarShipPtr->RaceDescPtr->characteristics.max_thrust,
					StarShipPtr->ShipFacing);
			StarShipPtr->cur_status_flags |= SHIP_AT_MAX_SPEED;
			StarShipPtr->cur_status_flags &= ~SHIP_IN_GRAVITY_WELL;
		}
		if (StarShipPtr->special_counter > 0) {
			ZeroVelocityComponents(&ElementPtr->velocity);
			StarShipPtr->cur_status_flags &= ~(WEAPON | SPECIAL);
			StarShipPtr->energy_counter += 1;
		}

		ElementPtr->next.image.frame = IncFrameIndex (ElementPtr->next.image.frame);
		ElementPtr->state_flags |= CHANGING;

	
	}
}

RACE_DESC*
init_gleeg (void)
{
	RACE_DESC *RaceDescPtr;

	gleeg_desc.preprocess_func = gleeg_preprocess;
	gleeg_desc.postprocess_func = gleeg_postprocess;
	gleeg_desc.init_weapon_func = initialize_lightning;
	gleeg_desc.cyborg_control.intelligence_func = gleeg_intelligence;

	RaceDescPtr = &gleeg_desc;

	return (RaceDescPtr);
}
