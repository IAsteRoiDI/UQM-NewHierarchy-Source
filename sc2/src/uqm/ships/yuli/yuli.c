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
#include "yuli.h"
#include "resinst.h"

#include "uqm/globdata.h"
#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 8
#define MAX_ENERGY 20
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 5
#define MAX_THRUST 40
#define THRUST_INCREMENT 6
#define TURN_WAIT 3
#define THRUST_WAIT 0
#define SHIP_MASS 4

// Bubbles
#define WEAPON_ENERGY_COST 3
#define WEAPON_WAIT 2
#define YULI_OFFSET 15
#define MISSILE_OFFSET 1
#define MISSILE_SPEED DISPLAY_TO_WORLD (17)
#define MISSILE_LIFE 20
#define MISSILE_HITS 3
#define MISSILE_DAMAGE 2
#define TRACK_WAIT 2

#define BLAZER_DAMAGE 3


// Time
#define SPECIAL_ENERGY_COST MAX_ENERGY
#define SPECIAL_WAIT 20


// CLONE
#define CLONE_OFFSET 4
#define CLONE_SPEED 0
#define ONE_WAY_FLIGHT 125
#define TRACK_THRESHOLD 6
#define CLONE_LIFE 65535
#define CLONE_HITS 1
#define CLONE_MASS 0
#define CLONE_WEAPON_WAIT 8
#define CLONE_LASER_RANGE DISPLAY_TO_WORLD (400 + CLONE_OFFSET)


// CLONE
# define CLONE_ENERGY_COST MAX_ENERGY
//int clone = 0;


static RACE_DESC yuli_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE | SEEKING_SPECIAL,
		15, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		YULI_RACE_STRINGS,
		YULI_ICON_MASK_PMAP_ANIM,
		YULI_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		INFINITE_RADIUS, /* Initial sphere of influence radius */
				// XXX: Why infinite radius? Bug?
		{ /* Known location (center of SoI) */
			MAX_X_UNIVERSE >> 1, MAX_Y_UNIVERSE >> 1,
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
			YULI_BIG_MASK_PMAP_ANIM,
			YULI_MED_MASK_PMAP_ANIM,
			YULI_SML_MASK_PMAP_ANIM,
		},
		{
			MISSILE_BIG_MASK_PMAP_ANIM,
			MISSILE_MED_MASK_PMAP_ANIM,
			MISSILE_SML_MASK_PMAP_ANIM,
		},
		{
			CLONE_BIG_MASK_PMAP_ANIM,
			CLONE_MED_MASK_PMAP_ANIM,
			CLONE_SML_MASK_PMAP_ANIM,
		},
		{
			YULI_CAPT_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		YULI_VICTORY_SONG,
		YULI_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		LONG_RANGE_WEAPON >> 2,
		NULL,
	},
	(UNINIT_FUNC *) NULL,
	(PREPROCESS_FUNC *) NULL,
	(POSTPROCESS_FUNC *) NULL,
	(INIT_WEAPON_FUNC *) NULL,
	0,
	0, /* CodeRef */
};


// Private per-instance ship data
typedef struct
{
	ElementCollisionFunc* collision_func;
} YULI_DATA;

// Local typedef
typedef YULI_DATA CustomShipData_t;

// Retrieve race-specific ship data from a race desc
static CustomShipData_t *
GetCustomShipData (RACE_DESC *pRaceDesc)
{
	return pRaceDesc->data;
}

// Set the race-specific data in a race desc
// (Re)Allocates its own storage for the data.
static void
SetCustomShipData (RACE_DESC *pRaceDesc, const CustomShipData_t *data)
{
	if (pRaceDesc->data == data) 
		return;  // no-op

	if (pRaceDesc->data) // Out with the old
	{
		HFree (pRaceDesc->data);
		pRaceDesc->data = NULL;
	}

	if (data) // In with the new
	{
		CustomShipData_t* newData = HMalloc (sizeof (*data));
		*newData = *data;
		pRaceDesc->data = newData;
	}
}


static void
clone_postprocess(ELEMENT* ElementPtr)
{
	HELEMENT Missile;
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	MissileBlock.cx = ElementPtr->next.location.x;
	MissileBlock.cy = ElementPtr->next.location.y;
	MissileBlock.face = MissileBlock.index = ElementPtr->thrust_wait;
	MissileBlock.sender = ElementPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = CLONE_OFFSET;

	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;

	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	Missile = initialize_missile(&MissileBlock);
	if (Missile)
	{
		ELEMENT* MissilePtr;

		LockElement(Missile, &MissilePtr);
		SetElementStarShip(MissilePtr, StarShipPtr);

		ProcessSound(SetAbsSoundIndex(
			/* CLONE WOOF */
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), MissilePtr);

		UnlockElement(Missile);
		PutElement(Missile);
	}

	ElementPtr->postprocess_func = 0;
	ElementPtr->thrust_wait = CLONE_WEAPON_WAIT;

}


SIZE CCX, CCY;
static void
clone_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	++StarShipPtr->RaceDescPtr->characteristics.special_wait;
	++StarShipPtr->special_counter;
	if (StarShipPtr->cur_status_flags & SPECIAL
		&& DeltaEnergy(ElementPtr, -CLONE_ENERGY_COST))
	{
		StarShipPtr->special_counter = 4;
		ElementPtr->state_flags |= DISAPPEARING;

	}
	if (CLONE_LIFE - ElementPtr->life_span > TRACK_THRESHOLD
		&& !(ElementPtr->state_flags & CHANGING))
	{
		BOOLEAN Enroute;
		COUNT orig_facing, facing;
		SIZE delta_x, delta_y;
		ELEMENT* eptr;

		CCX = ElementPtr->next.location.x;
		CCY = ElementPtr->next.location.y;


		Enroute = TRUE;

		delta_x = StarShipPtr->RaceDescPtr->ship_info.crew_level;
		delta_y = ElementPtr->life_span;

		orig_facing = facing =
			GetFrameIndex(ElementPtr->current.image.frame);
		if (((delta_y & 1) || ElementPtr->hTarget
			|| TrackShip(ElementPtr, &facing) >= 0)
			)
			ElementPtr->state_flags |= IGNORE_SIMILAR;
		else if (delta_x)
		{
			LockElement(StarShipPtr->hShip, &eptr);
			delta_x = eptr->current.location.x
				- ElementPtr->current.location.x;
			delta_y = eptr->current.location.y
				- ElementPtr->current.location.y;
			UnlockElement(StarShipPtr->hShip);
			delta_x = WRAP_X(DISPLAY_ALIGN_X(delta_x));
			delta_y = WRAP_Y(DISPLAY_ALIGN_Y(delta_y));
			facing = NORMALIZE_FACING(
				ANGLE_TO_FACING(ARCTAN(delta_x, delta_y))
			);

#ifdef NEVER
			if (delta_x < 0)
				delta_x = -delta_x;
			if (delta_y < 0)
				delta_y = -delta_y;
			if (delta_x <= LASER_RANGE && delta_y <= LASER_RANGE)
#endif /* NEVER */
				ElementPtr->state_flags &= ~IGNORE_SIMILAR;

			Enroute = FALSE;
		}

		if (ElementPtr->thrust_wait > 0)
			--ElementPtr->thrust_wait;

		if (ElementPtr->hTarget)
		{
			LockElement(ElementPtr->hTarget, &eptr);
			delta_x = eptr->current.location.x
				- ElementPtr->current.location.x;
			delta_y = eptr->current.location.y
				- ElementPtr->current.location.y;
			UnlockElement(ElementPtr->hTarget);
			delta_x = WRAP_DELTA_X(delta_x);
			delta_y = WRAP_DELTA_Y(delta_y);

			if (ElementPtr->thrust_wait == 0
				&& abs(delta_x) < CLONE_LASER_RANGE * 3 / 4
				&& abs(delta_y) < CLONE_LASER_RANGE * 3 / 4
				&& delta_x * delta_x + delta_y * delta_y <
				(CLONE_LASER_RANGE * 3 / 4) * (CLONE_LASER_RANGE * 3 / 4))
			{
				ElementPtr->thrust_wait =
					(BYTE)NORMALIZE_FACING(
						ANGLE_TO_FACING(ARCTAN(delta_x, delta_y))
					);
				ElementPtr->postprocess_func = clone_postprocess;

			} 




			if (Enroute)
			{
				facing = GetFrameIndex(eptr->current.image.frame);
				if (ElementPtr->turn_wait & LEFT)
				{
					delta_x += COSINE(FACING_TO_ANGLE(facing - 4),
						DISPLAY_TO_WORLD(30));
					delta_y += SINE(FACING_TO_ANGLE(facing - 4),
						DISPLAY_TO_WORLD(30));
				}
				else
				{
					delta_x += COSINE(FACING_TO_ANGLE(facing + 4),
						DISPLAY_TO_WORLD(30));
					delta_y += SINE(FACING_TO_ANGLE(facing + 4),
						DISPLAY_TO_WORLD(30));
				}
				facing = NORMALIZE_FACING(
					ANGLE_TO_FACING(ARCTAN(delta_x, delta_y))
				);
			}
		}
		ElementPtr->state_flags |= CHANGING;

		if (facing != orig_facing)
			ElementPtr->next.image.frame = SetAbsFrameIndex(
				ElementPtr->next.image.frame, facing
			);
		SetVelocityVector(
			&ElementPtr->velocity, CLONE_SPEED, facing
		);
	}
}

static void
clone_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr0, &StarShipPtr);
	if (GRAVITY_MASS(ElementPtr1->mass_points))
	{
		HELEMENT hCloneElement;

		hCloneElement = AllocElement();
		if (hCloneElement)
		{
			COUNT primIndex, travel_facing;
			SIZE delta_facing;
			ELEMENT* CloneElementPtr;

			LockElement(hCloneElement, &CloneElementPtr);
			primIndex = CloneElementPtr->PrimIndex;
			*CloneElementPtr = *ElementPtr0;
			CloneElementPtr->PrimIndex = primIndex;
			(GLOBAL(DisplayArray))[primIndex] =
				(GLOBAL(DisplayArray))[ElementPtr0->PrimIndex];
			CloneElementPtr->state_flags &= ~PRE_PROCESS;
			CloneElementPtr->state_flags |= CHANGING;
			CloneElementPtr->next = CloneElementPtr->current;
			travel_facing = GetVelocityTravelAngle(
				&CloneElementPtr->velocity
			);
			delta_facing = NORMALIZE_ANGLE(
				ARCTAN(pPt1->x - pPt0->x, pPt1->y - pPt0->y)
				- travel_facing);
			if (delta_facing == 0)
			{
				if (CloneElementPtr->turn_wait & LEFT)
					travel_facing -= QUADRANT;
				else
					travel_facing += QUADRANT;
			}
			else if (delta_facing <= HALF_CIRCLE)
				travel_facing -= QUADRANT;
			else
				travel_facing += QUADRANT;

			travel_facing = NORMALIZE_FACING(ANGLE_TO_FACING(
				NORMALIZE_ANGLE(travel_facing)
			));
			CloneElementPtr->next.image.frame =
				SetAbsFrameIndex(CloneElementPtr->next.image.frame,
					travel_facing);
			SetVelocityVector(&CloneElementPtr->velocity,
				CLONE_SPEED, travel_facing);
			UnlockElement(hCloneElement);

			PutElement(hCloneElement);
		}

		ElementPtr0->state_flags |= DISAPPEARING | COLLISION;
	}
	else if (ElementPtr0->pParent != ElementPtr1->pParent)
	{
		ElementPtr0->blast_offset = 0;
		weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
		ElementPtr0->state_flags |= DISAPPEARING | COLLISION;
	}
	else if (ElementPtr1->state_flags & PLAYER_SHIP)
	{
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 3), ElementPtr1);
		ElementPtr0->state_flags |= COLLISION;
	}

	if (ElementPtr0->state_flags & DISAPPEARING)
	{
		ElementPtr0->state_flags &= ~DISAPPEARING;

		ElementPtr0->hit_points = 0;
		ElementPtr0->life_span = 0;
		ElementPtr0->state_flags |= NONSOLID;

		--StarShipPtr->RaceDescPtr->characteristics.special_wait;
	}
}

static void
spawn_clone(ELEMENT* ElementPtr)
{
	SIZE i;
	COUNT facing;
	SIZE delta_x, delta_y;
	HELEMENT hCloneElement;
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	facing = StarShipPtr->ShipFacing + ANGLE_TO_FACING(HALF_CIRCLE);
	delta_x = COSINE(FACING_TO_ANGLE(facing), DISPLAY_TO_WORLD(14));
	delta_y = SINE(FACING_TO_ANGLE(facing), DISPLAY_TO_WORLD(14));

	i = 1;
	while (i-- && (hCloneElement = AllocElement()))
	{
		SIZE sx, sy;
		COUNT clone_facing;
		ELEMENT* CloneElementPtr;

		PutElement(hCloneElement);
		LockElement(hCloneElement, &CloneElementPtr);
		CloneElementPtr->hit_points = CLONE_HITS;
		CloneElementPtr->mass_points = CLONE_MASS;
		CloneElementPtr->thrust_wait = TRACK_THRESHOLD + 1;
		CloneElementPtr->playerNr = ElementPtr->playerNr;
		CloneElementPtr->state_flags = APPEARING | FINITE_LIFE
			| CREW_OBJECT | IGNORE_SIMILAR;

		CloneElementPtr->life_span = CLONE_LIFE;
		
		SetPrimType(&(GLOBAL(DisplayArray))[CloneElementPtr->PrimIndex],
			STAMP_PRIM);
		{
			CloneElementPtr->preprocess_func = clone_preprocess;
			CloneElementPtr->postprocess_func = 0;
			CloneElementPtr->collision_func = clone_collision;
			CloneElementPtr->death_func = NULL;
		}

		CloneElementPtr->current.location = ElementPtr->next.location;
		if (i == 1)
		{
			CloneElementPtr->turn_wait = LEFT;
			clone_facing = NORMALIZE_FACING(facing + 2);
			CloneElementPtr->current.location.x += delta_x - delta_y;
			CloneElementPtr->current.location.y += delta_y + delta_x;
		}
		else
		{
			CloneElementPtr->turn_wait = RIGHT;
			clone_facing = NORMALIZE_FACING(facing - 2);
			CloneElementPtr->current.location.x += delta_x + delta_y;
			CloneElementPtr->current.location.y += delta_y - delta_x;
		}
		sx = COSINE(FACING_TO_ANGLE(clone_facing),
			WORLD_TO_VELOCITY(CLONE_SPEED));
		sy = SINE(FACING_TO_ANGLE(clone_facing),
			WORLD_TO_VELOCITY(CLONE_SPEED));
		SetVelocityComponents(&CloneElementPtr->velocity, sx, sy);
		CloneElementPtr->current.location.x -= VELOCITY_TO_WORLD(sx);
		CloneElementPtr->current.location.y -= VELOCITY_TO_WORLD(sy);
		if (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
		{
			CloneElementPtr->current.image.farray = StarShipPtr->RaceDescPtr->ship_data.ship;
			CloneElementPtr->current.image.frame =
				SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.ship[0],
					clone_facing);
		}
		else {
			CloneElementPtr->current.image.farray = StarShipPtr->RaceDescPtr->ship_data.special;
			CloneElementPtr->current.image.frame =
				SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.special[0],
					clone_facing);
		}
		SetElementStarShip(CloneElementPtr, StarShipPtr);
		UnlockElement(hCloneElement);
	}
}






static COUNT
initialize_pewpew(ELEMENT* ShipPtr, HELEMENT PewPewArray[]) {

	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.face = MissileBlock.index = StarShipPtr->ShipFacing;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = YULI_OFFSET;
	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;


	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	PewPewArray[0] = initialize_missile(&MissileBlock);

	return (1);

}



static void
yuli_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	EVALUATE_DESC *lpEvalDesc;
	STARSHIP *StarShipPtr;

	GetElementStarShip (ShipPtr, &StarShipPtr);

	lpEvalDesc = &ObjectsOfConcern[ENEMY_WEAPON_INDEX];
				/* in blazer form */
	if (ShipPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
	{
		ObjectsOfConcern[CREW_OBJECT_INDEX].ObjectPtr = 0;
		if (lpEvalDesc->ObjectPtr && lpEvalDesc->MoveState == ENTICE)
		{
			if ((lpEvalDesc->ObjectPtr->state_flags & FINITE_LIFE)
					&& !(lpEvalDesc->ObjectPtr->state_flags & CREW_OBJECT))
				lpEvalDesc->MoveState = AVOID;
			else
				lpEvalDesc->ObjectPtr = 0;
		}

		ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);
	}
	else
	{
		STARSHIP *pEnemyStarShip = NULL;

		lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
		if (lpEvalDesc->ObjectPtr)
		{
			GetElementStarShip (lpEvalDesc->ObjectPtr, &pEnemyStarShip);
			if (lpEvalDesc->which_turn <= 16
					&& (StarShipPtr->special_counter > 0
					|| StarShipPtr->RaceDescPtr->ship_info.energy_level < MAX_ENERGY / 3
					|| ((WEAPON_RANGE (&pEnemyStarShip->RaceDescPtr->cyborg_control) <= CLOSE_RANGE_WEAPON
					&& lpEvalDesc->ObjectPtr->crew_level > BLAZER_DAMAGE)
					|| (lpEvalDesc->ObjectPtr->crew_level > (BLAZER_DAMAGE * 3)
					&& MANEUVERABILITY (&pEnemyStarShip->RaceDescPtr->cyborg_control) > SLOW_SHIP))))
				lpEvalDesc->MoveState = ENTICE;
		}

		ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);

		if (StarShipPtr->special_counter == 0)
		{
			StarShipPtr->ship_input_state &= ~SPECIAL;
			if ((ObjectsOfConcern[ENEMY_WEAPON_INDEX].ObjectPtr
					&& ObjectsOfConcern[ENEMY_WEAPON_INDEX].which_turn <= 4)
					|| (lpEvalDesc->ObjectPtr
					&& StarShipPtr->RaceDescPtr->ship_info.energy_level >= MAX_ENERGY / 3
					&& (WEAPON_RANGE (&pEnemyStarShip->RaceDescPtr->cyborg_control) >=
					WEAPON_RANGE (&StarShipPtr->RaceDescPtr->cyborg_control) << 1
					|| (lpEvalDesc->which_turn < 16
					&& (WEAPON_RANGE (&pEnemyStarShip->RaceDescPtr->cyborg_control) > CLOSE_RANGE_WEAPON
					|| lpEvalDesc->ObjectPtr->crew_level <= BLAZER_DAMAGE)
					&& (lpEvalDesc->ObjectPtr->crew_level <= (BLAZER_DAMAGE * 3)
					|| MANEUVERABILITY (&pEnemyStarShip->RaceDescPtr->cyborg_control) <=
					SLOW_SHIP)))))
				StarShipPtr->ship_input_state |= SPECIAL;
		}

		if (!(StarShipPtr->ship_input_state & SPECIAL)
				&& StarShipPtr->weapon_counter == 0
				&& lpEvalDesc->ObjectPtr)
		{
			if (lpEvalDesc->which_turn <= 4)
				StarShipPtr->ship_input_state |= WEAPON;
			else if (lpEvalDesc->MoveState != PURSUE
					&& lpEvalDesc->which_turn <= 12)
			{
				COUNT travel_facing, direction_facing;
				SIZE delta_x, delta_y,
							ship_delta_x, ship_delta_y,
							other_delta_x, other_delta_y;

				GetCurrentVelocityComponents (&ShipPtr->velocity,
						&ship_delta_x, &ship_delta_y);
				GetCurrentVelocityComponents (&lpEvalDesc->ObjectPtr->velocity,
						&other_delta_x, &other_delta_y);
				delta_x = ship_delta_x - other_delta_x;
				delta_y = ship_delta_y - other_delta_y;
				travel_facing = ARCTAN (delta_x, delta_y);

				delta_x =
						lpEvalDesc->ObjectPtr->next.location.x -
						ShipPtr->next.location.x;
				delta_y =
						lpEvalDesc->ObjectPtr->next.location.y -
						ShipPtr->next.location.y;
				direction_facing = ARCTAN (delta_x, delta_y);

				if (NORMALIZE_ANGLE (travel_facing
						- direction_facing + OCTANT) <= QUADRANT)
					StarShipPtr->ship_input_state |= WEAPON;
			}
		}
	}
}

static void
yuli_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->special_counter == 0
		&& DeltaEnergy(ElementPtr, -SPECIAL_ENERGY_COST))
	{

		ProcessSound(SetAbsSoundIndex(
			/* CLONE SOUND */
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);
		spawn_clone(ElementPtr);

	}

}

static void
yuli_preprocess (ELEMENT *ElementPtr)
{
	STARSHIP* StarShipPtr;
	ELEMENT* ElementPtr1;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	if (!(ElementPtr->state_flags & NONSOLID))
	{

		if (StarShipPtr->special_counter > 2
			)
		{
			/* Special key is pressed; start teleport */
			ZeroVelocityComponents(&ElementPtr->velocity);
			StarShipPtr->cur_status_flags &=
				~(SHIP_AT_MAX_SPEED | LEFT | RIGHT | THRUST | WEAPON);

			ElementPtr->state_flags |= NONSOLID | FINITE_LIFE | CHANGING;
			ElementPtr->life_span = 5;


			

			ProcessSound(SetAbsSoundIndex(
				/* HYPERJUMP */
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);
		}
	}
	else
	{
		COUNT facing, original_facing;

		StarShipPtr->cur_status_flags =
			(StarShipPtr->cur_status_flags
				& ~(LEFT | RIGHT | THRUST | WEAPON | SPECIAL))
			| (StarShipPtr->old_status_flags
				& (LEFT | RIGHT | THRUST | WEAPON | SPECIAL));
		++StarShipPtr->weapon_counter;
		++StarShipPtr->energy_counter;
		++ElementPtr->turn_wait;
		++ElementPtr->thrust_wait;


			/* Ending teleport */
		if (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
		{
			STAMP s;
			ElementPtr->next.image.farray =
				StarShipPtr->RaceDescPtr->ship_data.ship;
			s.origin.x = 0;
			s.origin.y = 0;
			s.frame = SetAbsFrameIndex(
				StarShipPtr->RaceDescPtr->ship_data.captain_control.special, 16
			);
			ModifySilhouette(StarShipPtr->hShip, &s, 0);
		}
		else {
			STAMP s;
			ElementPtr->next.image.farray =
				StarShipPtr->RaceDescPtr->ship_data.special;
			s.origin.x = 0;
			s.origin.y = 0;
			s.frame = SetAbsFrameIndex(
				StarShipPtr->RaceDescPtr->ship_data.captain_control.special, 15
			);
			ModifySilhouette(StarShipPtr->hShip, &s, 0);
		}
			
			ElementPtr->next.location.x =
				WRAP_X(CCX);
			ElementPtr->next.location.y =
				WRAP_Y(CCY);


			ElementPtr->state_flags &= ~(NONSOLID | FINITE_LIFE);
			ElementPtr->state_flags |= APPEARING;
			ElementPtr->life_span = NORMAL_LIFE;

			
			//ElementPtr->current.image.farray =
			//	ElementPtr->next.image.farray =
			//	StarShipPtr->RaceDescPtr->ship_data.ship;
			//ElementPtr->current.image.frame =
			//	ElementPtr->next.image.frame =
			//	SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.ship[0],
			//		StarShipPtr->ShipFacing);
			InitIntersectStartPoint(ElementPtr);
		

		ElementPtr->state_flags |= CHANGING;
	}
}


RACE_DESC*
init_yuli (void)
{
	RACE_DESC *RaceDescPtr;

	yuli_desc.preprocess_func = yuli_preprocess;
	yuli_desc.postprocess_func = yuli_postprocess;
	yuli_desc.init_weapon_func = initialize_pewpew;
	yuli_desc.cyborg_control.intelligence_func = yuli_intelligence;

	RaceDescPtr = &yuli_desc;

	return (RaceDescPtr);
}

