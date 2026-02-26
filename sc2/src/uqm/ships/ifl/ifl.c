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
#include "ifl.h"
#include "resinst.h"
#include "uqm/colors.h"
#include "uqm/globdata.h"

#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 42
#define MAX_ENERGY 34
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 3
#define MAX_THRUST /* DISPLAY_TO_WORLD (5) */ 28
#define THRUST_INCREMENT /* DISPLAY_TO_WORLD (2) */ 7
#define THRUST_WAIT 3
#define TURN_WAIT 3
#define SHIP_MASS 6

// Antimatter cone
#define WEAPON_ENERGY_COST 0
#define WEAPON_WAIT 6
#define IFL_OFFSET 0
#define CONE_OFFSET 0
#define CONE_SPEED 0
#define CONE_HITS 100
#define CONE_DAMAGE 1
#define CONE_LIFE 1

// Retropropulsion
#define SPECIAL_ENERGY_COST 1
#define SPECIAL_WAIT 2
#define JUMP_DIST DISPLAY_TO_WORLD (40)

// BALL
#define BALL_OFFSET 18
#define BALL_SPEED 80
#define ENERGY_DRAIN 
#define BALL_HITS 3
#define BALL_MASS 4
#define BALL_DAMAGE 4
#define BALL_LIFE 50
#define TRACK_WAIT 6

static RACE_DESC ifl_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE | IMMEDIATE_WEAPON,
		26, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		IFL_RACE_STRINGS,
		IFL_ICON_MASK_PMAP_ANIM,
		IFL_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		833 / SPHERE_RADIUS_INCREMENT * 2, /* Initial SoI radius */
		{ /* Known location (center of SoI) */
			1798, 6000,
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
			IFL_BIG_MASK_PMAP_ANIM,
			IFL_MED_MASK_PMAP_ANIM,
			IFL_SML_MASK_PMAP_ANIM,
		},
		{
			LIGHTS_BIG_MASK_ANIM,
			LIGHTS_MED_MASK_ANIM,
			LIGHTS_SML_MASK_ANIM,
		},
		{
			BALL_BIG_MASK_ANIM,
			BALL_MED_MASK_ANIM,
			BALL_SML_MASK_ANIM,
		},
		{
			IFL_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		IFL_VICTORY_SONG,
		IFL_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		(LONG_RANGE_WEAPON << 2),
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
	UWORD prevFacing;
} IFL_DATA;

// Local typedef
typedef IFL_DATA CustomShipData_t;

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
ifl_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	EVALUATE_DESC *lpEvalDesc;
	STARSHIP *StarShipPtr;
	STARSHIP *EnemyStarShipPtr;

	GetElementStarShip (ShipPtr, &StarShipPtr);
	lpEvalDesc = &ObjectsOfConcern[ENEMY_WEAPON_INDEX];
	if (lpEvalDesc->ObjectPtr && lpEvalDesc->MoveState == ENTICE)
	{
		if (lpEvalDesc->which_turn > 3
				|| (StarShipPtr->old_status_flags & SPECIAL))
			lpEvalDesc->ObjectPtr = 0;
		else if ((lpEvalDesc->ObjectPtr->state_flags & FINITE_LIFE)
				&& !(lpEvalDesc->ObjectPtr->state_flags & CREW_OBJECT))
			lpEvalDesc->MoveState = AVOID;
		else
			lpEvalDesc->MoveState = PURSUE;
	}

	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
	if (StarShipPtr->special_counter
			|| ObjectsOfConcern[GRAVITY_MASS_INDEX].ObjectPtr
			|| lpEvalDesc->ObjectPtr == 0)
	{
		StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = CLOSE_RANGE_WEAPON;
		ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);

		if (lpEvalDesc->which_turn < 16)
			StarShipPtr->ship_input_state |= WEAPON;
		StarShipPtr->ship_input_state &= ~SPECIAL;
	}
	else
	{
		BYTE this_turn;
		SIZE delta_x, delta_y;
		BOOLEAN EnemyBehind, EnoughJuice;

		if (lpEvalDesc->which_turn >= 0xFF + 1)
			this_turn = 0xFF;
		else
			this_turn = (BYTE)lpEvalDesc->which_turn;

		EnoughJuice = (BOOLEAN)(WORLD_TO_TURN (
				JUMP_DIST * StarShipPtr->RaceDescPtr->ship_info.energy_level
				/ SPECIAL_ENERGY_COST
				) > this_turn);
		delta_x = lpEvalDesc->ObjectPtr->next.location.x -
				ShipPtr->next.location.x;
		delta_y = lpEvalDesc->ObjectPtr->next.location.y -
				ShipPtr->next.location.y;
		EnemyBehind = (BOOLEAN)(NORMALIZE_ANGLE (
				ARCTAN (delta_x, delta_y)
				- (FACING_TO_ANGLE (StarShipPtr->ShipFacing)
				+ HALF_CIRCLE) + (OCTANT + (OCTANT >> 2))
				) <= ((OCTANT + (OCTANT >> 2)) << 1));
		
		GetElementStarShip (lpEvalDesc->ObjectPtr, &EnemyStarShipPtr);
		if (EnoughJuice
				&& ((StarShipPtr->old_status_flags & SPECIAL)
				|| EnemyBehind
				|| (this_turn > 6
				&& MANEUVERABILITY (
				&EnemyStarShipPtr->RaceDescPtr->cyborg_control
				) <= SLOW_SHIP)
				|| (this_turn >= 16 && this_turn <= 24)))
			StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = (LONG_RANGE_WEAPON << 3);
		else
			StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = CLOSE_RANGE_WEAPON;

		ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);

		if (StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange == CLOSE_RANGE_WEAPON)
			StarShipPtr->ship_input_state &= ~SPECIAL;
		else
		{
			BOOLEAN LinedUp;

			StarShipPtr->ship_input_state &= ~THRUST;
			LinedUp = (BOOLEAN)(ShipPtr->turn_wait == 0
					&& !(StarShipPtr->old_status_flags & (LEFT | RIGHT)));
			if (((StarShipPtr->old_status_flags & SPECIAL)
					&& this_turn <= StarShipPtr->RaceDescPtr->characteristics.special_wait)
					|| (!(StarShipPtr->old_status_flags & SPECIAL)
					&& EnemyBehind && (LinedUp || this_turn < 16)))
			{
				StarShipPtr->ship_input_state |= SPECIAL;
				StarShipPtr->RaceDescPtr->characteristics.special_wait = this_turn;

				/* don't want him backing straight into ship */
				if (this_turn <= 8 && LinedUp)
				{
					if (TFB_Random () & 1)
						StarShipPtr->ship_input_state |= LEFT;
					else
						StarShipPtr->ship_input_state |= RIGHT;
				}
			}
			else if (StarShipPtr->old_status_flags & SPECIAL)
			{
				StarShipPtr->ship_input_state &= ~(SPECIAL | LEFT | RIGHT);
				StarShipPtr->ship_input_state |= THRUST;
			}
		}

		if (this_turn < 16 && !EnemyBehind)
			StarShipPtr->ship_input_state |= WEAPON;
	}

	if (!(StarShipPtr->ship_input_state & SPECIAL))
		StarShipPtr->RaceDescPtr->characteristics.special_wait = 0xFF;
}

static COUNT
initialize_nothing(ELEMENT* ElementPtr, HELEMENT LaserArray[])
{


	return (0);
}

static void
lights_collision(ELEMENT* ElementPtr0, POINT* pPt0, ELEMENT* ElementPtr1, POINT* pPt1)
{
	HELEMENT hBlastElement;


	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	if (hBlastElement)
	{
		ElementPtr0->mass_points = 1;
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);

		ElementPtr0->state_flags &= ~DISAPPEARING;
	}
}


COUNT tracked_facing, orig_facing, color;
static COUNT
initialize_lights(ELEMENT* ShipPtr, HELEMENT LightsArray[])
{
	//COUNT orig_facing;
	SIZE delta_facing;
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;
	COUNT i, angle;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	angle = FACING_TO_ANGLE(StarShipPtr->ShipFacing);


	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.face = StarShipPtr->ShipFacing;
	//if ((delta_facing = TrackShip(ShipPtr, &MissileBlock.face)) > 0)
	/*if (NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) >= 14 &&
		NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) <= 2)
		MissileBlock.face = NORMALIZE_FACING(0 + StarShipPtr->special_counter);
	else if(NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) >= 9 &&
		NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) <= 13)
		MissileBlock.face = NORMALIZE_FACING(9 + StarShipPtr->special_counter);
	else if (NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) >= 3 &&
		NORMALIZE_FACING(orig_facing + TrackShip(ShipPtr, &MissileBlock.face)) <= 8)
		MissileBlock.face = NORMALIZE_FACING(3 + StarShipPtr->special_counter);*/


	if (StarShipPtr->special_counter == 8) {
		orig_facing = StarShipPtr->ShipFacing;
		tracked_facing = TrackShip(ShipPtr, &MissileBlock.face);
	}
		MissileBlock.face = NORMALIZE_FACING(orig_facing + tracked_facing + (StarShipPtr->special_counter / 2) - 2);

	MissileBlock.index = MissileBlock.face + (16 * color);
	ShipPtr->hTarget = 0;
	//MissileBlock.index = 0;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = 0;
	MissileBlock.speed = 0;
	MissileBlock.hit_points = 100;
	MissileBlock.damage = 2;
	MissileBlock.life = 1;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = 0;
	LightsArray[0] = initialize_missile(&MissileBlock);

	if (LightsArray[0])
	{
		ELEMENT* LightsPtr;

		LockElement(LightsArray[0], &LightsPtr);
		LightsPtr->collision_func = lights_collision;
		LightsPtr->thrust_wait = 1;
		SetElementStarShip(LightsPtr, StarShipPtr);

		UnlockElement(LightsArray[0]);
	}

	return (1);
}

static void
ball_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	//GetElementStarShip(ElementPtr, &StarShipPtr);
	if (ElementPtr->thrust_wait == 0) {
		ElementPtr->state_flags |= DISAPPEARING;
		ElementPtr->state_flags |= NONSOLID;
	}
	else {
		--ElementPtr->thrust_wait;
	}
}

static void
ball_death(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	ElementPtr->state_flags &= ~DISAPPEARING;
	ElementPtr->state_flags |= NONSOLID | FINITE_LIFE;
	ElementPtr->life_span = 6;
	{
		//ElementPtr->preprocess_func = animate;
	}
	ElementPtr->death_func = NULL;
	ElementPtr->collision_func = NULL;
	ZeroVelocityComponents(&ElementPtr->velocity);

	ElementPtr->turn_wait = ElementPtr->next_turn = 0;
}

static void
ball_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	STARSHIP* StarShipPtr;

	BYTE old_offs;
	COUNT old_crew_level;
	COUNT old_life;

	GetElementStarShip(ElementPtr0, &StarShipPtr);

	ProcessSound(SetAbsSoundIndex(
		StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr0);
	if (ElementPtr1->state_flags & PLAYER_SHIP) {
		//do_damage(ElementPtr1, BALL_DAMAGE);
		ElementPtr0->mass_points = 4;
		weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
		//ProcessSound(SetAbsSoundIndex(GameSounds, 4), ElementPtr0);
	}
	else {
		collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	}
	//ElementPtr0->thrust_wait = 50;

	ElementPtr0->state_flags &= ~(DISAPPEARING | NONSOLID);
}

static void
spawn_ball(ELEMENT* ElementPtr)
{
	HELEMENT hBallElement;

	if ((hBallElement = AllocElement()) != 0)
	{
		COUNT angle;
		ELEMENT* BallElementPtr;
		STARSHIP* StarShipPtr;

		ElementPtr->state_flags |= DEFY_PHYSICS;

		PutElement(hBallElement);
		LockElement(hBallElement, &BallElementPtr);
		BallElementPtr->hit_points = BALL_HITS;
		BallElementPtr->mass_points = BALL_MASS;
		BallElementPtr->thrust_wait = 50; // life_span
		BallElementPtr->playerNr = ElementPtr->playerNr;
		BallElementPtr->state_flags = APPEARING | IGNORE_SIMILAR;
		BallElementPtr->life_span = NORMAL_LIFE;
		SetPrimType(&(GLOBAL(DisplayArray))[BallElementPtr->PrimIndex],
			STAMP_PRIM);
		{
			BallElementPtr->preprocess_func = ball_preprocess;
			BallElementPtr->postprocess_func = NULL;
			BallElementPtr->collision_func = ball_collision;
			//BallElementPtr->death_func = ball_death;
		}

		GetElementStarShip(ElementPtr, &StarShipPtr);
		angle = FACING_TO_ANGLE(StarShipPtr->ShipFacing) + HALF_CIRCLE;
		BallElementPtr->current.location.x = ElementPtr->next.location.x
			+ COSINE(angle, DISPLAY_TO_WORLD(13 + 0));
		BallElementPtr->current.location.y = ElementPtr->next.location.y
			+ SINE(angle, DISPLAY_TO_WORLD(13 + 0));
		BallElementPtr->current.image.farray = StarShipPtr->RaceDescPtr->ship_data.special;
		BallElementPtr->current.image.frame = StarShipPtr->RaceDescPtr->ship_data.special[0];

		SetVelocityVector(&BallElementPtr->velocity,
			80, NORMALIZE_FACING(ANGLE_TO_FACING(angle)));

		SetElementStarShip(BallElementPtr, StarShipPtr);

		UnlockElement(hBallElement);
	}
}

static void
ifl_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	GetElementStarShip (ElementPtr, &StarShipPtr);

	if (StarShipPtr->special_counter == 0	// ARD: special_counter for WEAPON, had some plans for it before :)
		&& (StarShipPtr->cur_status_flags & WEAPON)
		&& DeltaEnergy(ElementPtr, -14)) {

		++color;
		StarShipPtr->special_counter = 8;

		HELEMENT Lights;

		initialize_lights(ElementPtr, &Lights);
		if (Lights)
		{
			ELEMENT* LightsPtr;
			LockElement(Lights, &LightsPtr);

			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 0), LightsPtr);

			UnlockElement(Lights);
			PutElement(Lights);
		}
	}

	if (StarShipPtr->special_counter > 0) {

		HELEMENT Lights;

		initialize_lights(ElementPtr, &Lights);
		if (Lights)
		{
			ELEMENT* LightsPtr;
			LockElement(Lights, &LightsPtr);

			/*ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), LightsPtr);*/

			UnlockElement(Lights);
			PutElement(Lights);
		}
	}

	if (StarShipPtr->weapon_counter == 0  // weapon_counter for SPECIAL
		&& (StarShipPtr->cur_status_flags & SPECIAL)
		&& DeltaEnergy(ElementPtr, -15)) {

		spawn_ball(ElementPtr);
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);
		StarShipPtr->weapon_counter = 16;
	}
}

static void
ifl_preprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	STATUS_FLAGS cur_status_flags;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	cur_status_flags = StarShipPtr->cur_status_flags;
	
	if (StarShipPtr->special_counter > 0) {
	
		cur_status_flags &= ~WEAPON;

	}

}

static void
uninit_ifl (RACE_DESC *pRaceDesc)
{
	SetCustomShipData (pRaceDesc, NULL);
}

RACE_DESC*
init_ifl (void)
{
	RACE_DESC *RaceDescPtr;

	ifl_desc.uninit_func = uninit_ifl;
	ifl_desc.preprocess_func = ifl_preprocess;
	ifl_desc.postprocess_func = ifl_postprocess;
	ifl_desc.init_weapon_func = initialize_nothing;
	ifl_desc.cyborg_control.intelligence_func = ifl_intelligence;

	RaceDescPtr = &ifl_desc;

	return (RaceDescPtr);
}

