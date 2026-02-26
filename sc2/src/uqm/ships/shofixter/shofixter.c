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
#include "shofixter.h"
#include "resinst.h"

#include "uqm/globdata.h"
#include "uqm/tactrans.h"
#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 14
#define MAX_ENERGY 4
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 9
#define MAX_THRUST 29
#define THRUST_INCREMENT 5
#define TURN_WAIT 1
#define THRUST_WAIT 0
#define WEAPON_WAIT 3
#define SPECIAL_WAIT 0
#define SHIP_MASS 1

// Dart Gun
#define WEAPON_ENERGY_COST 1
#define SHOFIXTER_OFFSET 15
#define MISSILE_OFFSET 1
#define MISSILE_SPEED DISPLAY_TO_WORLD (24)
#define MISSILE_LIFE 10
#define MISSILE_HITS 1
#define MISSILE_DAMAGE 1

// Glory Device
#define SPECIAL_ENERGY_COST 4 // CHANGED
#define DESTRUCT_RANGE 180
#define MAX_DESTRUCTION (DESTRUCT_RANGE / 10)

// Laser
#define LASER_BASE 150
#define LOFFSET 12
#define LASER_RANGE DISPLAY_TO_WORLD (LASER_BASE + LOFFSET)
#define CENTER_OFFS DISPLAY_TO_WORLD (4)
#define WING_OFFS DISPLAY_TO_WORLD (11/10)

#define CONE_OFFSET 0
#define CONE_SPEED 0
#define CONE_HITS 100
#define CONE_DAMAGE 2
#define CONE_LIFE 1

// Full game: Tanaka/Katana's damaged ships
#define NUM_LIMPETS 3

static RACE_DESC shofixter_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE,
		19, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		SHOFIXTER_RACE_STRINGS,
		SHOFIXTER_ICON_MASK_PMAP_ANIM,
		SHOFIXTER_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		0, /* Initial sphere of influence radius */
		{ /* Known location (center of SoI) */
			0, 0,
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
			SHOFIXTER_BIG_MASK_PMAP_ANIM,
			SHOFIXTER_MED_MASK_PMAP_ANIM,
			SHOFIXTER_SML_MASK_PMAP_ANIM,
		},
		{
			DART_BIG_MASK_PMAP_ANIM,
			DART_MED_MASK_PMAP_ANIM,
			DART_SML_MASK_PMAP_ANIM,
		},
		{
			GLORY_BIG_MASK_ANIM,
			GLORY_MED_MASK_ANIM,
			GLORY_SML_MASK_ANIM,
		},
		{
			SHOFIXTER_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
			SHOFIXTER_VICTORY_SONG,
		SHOFIXTER_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		MISSILE_SPEED * MISSILE_LIFE,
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
} SHOFIXTER_DATA;

// Local typedef
typedef SHOFIXTER_DATA CustomShipData_t;

// Retrieve race-specific ship data from a race desc
static CustomShipData_t*
GetCustomShipData(RACE_DESC* pRaceDesc)
{
	return pRaceDesc->data;
}

// Set the race-specific data in a race desc
// (Re)Allocates its own storage for the data.
static void
SetCustomShipData(RACE_DESC* pRaceDesc, const CustomShipData_t* data)
{
	if (pRaceDesc->data == data)
		return;  // no-op

	if (pRaceDesc->data) // Out with the old
	{
		HFree(pRaceDesc->data);
		pRaceDesc->data = NULL;
	}

	if (data) // In with the new
	{
		CustomShipData_t* newData = HMalloc(sizeof(*data));
		*newData = *data;
		pRaceDesc->data = newData;
	}
}

static COUNT
initialize_standard_missile (ELEMENT *ShipPtr, HELEMENT MissileArray[])
{

	STARSHIP *StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip (ShipPtr, &StarShipPtr);
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.face = MissileBlock.index = StarShipPtr->ShipFacing;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = SHOFIXTER_OFFSET;
	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	MissileArray[0] = initialize_missile (&MissileBlock);

	return (1);
}

static void
cone_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->ship_data.special[0] =
		SetRelFrameIndex(StarShipPtr->RaceDescPtr->ship_data.special[0],
			ANGLE_TO_FACING(FULL_CIRCLE));

	ElementPtr->state_flags |= APPEARING;
}

static void
cone_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	HELEMENT hBlastElement;

	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	if (hBlastElement)
	{
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);

		ElementPtr0->state_flags &= ~DISAPPEARING;
	}
}

static COUNT
initialize_cone(ELEMENT* ShipPtr, HELEMENT ConeArray[])
{
	STARSHIP* StarShipPtr;
	SHOFIXTER_DATA* ShofixterData;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.special;
	MissileBlock.face = StarShipPtr->ShipFacing;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = 0;
	MissileBlock.speed = CONE_SPEED;
	MissileBlock.hit_points = CONE_HITS;
	MissileBlock.damage = CONE_DAMAGE;
	MissileBlock.life = CONE_LIFE;
	MissileBlock.preprocess_func = cone_preprocess;
	MissileBlock.blast_offs = CONE_OFFSET;

	// This func is called every frame while the player is holding down WEAPON
	// Don't reset the cone FRAME to the first image every time
	ShofixterData = GetCustomShipData(StarShipPtr->RaceDescPtr);
	if (!ShofixterData || StarShipPtr->ShipFacing != ShofixterData->prevFacing)
	{
		const SHOFIXTER_DATA shipData = { StarShipPtr->ShipFacing };

		SetCustomShipData(StarShipPtr->RaceDescPtr, &shipData);

		StarShipPtr->RaceDescPtr->ship_data.special[0] =
			SetAbsFrameIndex(
				StarShipPtr->RaceDescPtr->ship_data.special[0],
				StarShipPtr->ShipFacing);
	}

	MissileBlock.index = GetFrameIndex(StarShipPtr->RaceDescPtr->ship_data.special[0]);
	ConeArray[0] = initialize_missile(&MissileBlock);

	if (ConeArray[0])
	{
		ELEMENT* ConePtr;

		LockElement(ConeArray[0], &ConePtr);
		ConePtr->collision_func = cone_collision;
		ConePtr->state_flags &= ~APPEARING;
		ConePtr->next = ConePtr->current;
		InitIntersectStartPoint(ConePtr);
		InitIntersectEndPoint(ConePtr);
		ConePtr->IntersectControl.IntersectStamp.frame =
			StarShipPtr->RaceDescPtr->ship_data.special[0];
		SetElementStarShip(ConePtr, StarShipPtr);
		UnlockElement(ConeArray[0]);
	}

	return (1);
}


static void
shofixter_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	STARSHIP *StarShipPtr;

	ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);

	GetElementStarShip (ShipPtr, &StarShipPtr);
	if (StarShipPtr->special_counter != 0)
		return;

	if (StarShipPtr->ship_input_state & SPECIAL)
		StarShipPtr->ship_input_state &= ~SPECIAL;
	else
	{
		EVALUATE_DESC *lpWeaponEvalDesc;
		EVALUATE_DESC *lpShipEvalDesc;

		lpWeaponEvalDesc = &ObjectsOfConcern[ENEMY_WEAPON_INDEX];
		lpShipEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
		if (StarShipPtr->RaceDescPtr->ship_data.special[0]
				&& (GetFrameCount (StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special)
				- GetFrameIndex (StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special) > 5
				|| (lpShipEvalDesc->ObjectPtr != NULL
				&& lpShipEvalDesc->which_turn <= 4)
				|| (lpWeaponEvalDesc->ObjectPtr != NULL
							/* means IMMEDIATE WEAPON */
				&& (((lpWeaponEvalDesc->ObjectPtr->state_flags & PLAYER_SHIP)
				&& ShipPtr->crew_level == 1)
				|| (PlotIntercept (lpWeaponEvalDesc->ObjectPtr, ShipPtr, 2, 0)
				&& lpWeaponEvalDesc->ObjectPtr->mass_points >=
				ShipPtr->crew_level
				&& (TFB_Random () & 1))))))
			StarShipPtr->ship_input_state |= SPECIAL;
	}
}

static void
shofixter_postprocess (ELEMENT *ElementPtr)
{
	HELEMENT Missile;
	MISSILE_BLOCK MissileBlock;
	STARSHIP *StarShipPtr;
	COUNT facing;
	SHOFIXTER_DATA* ShofixterData;

	GetElementStarShip (ElementPtr, &StarShipPtr);


	if ((StarShipPtr->cur_status_flags												// 2024: ...All this shit can be transformed to 20 lines max.
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 3
		&& StarShipPtr->special_counter != 0)
	{
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 4), ElementPtr);

	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 3
		&& StarShipPtr->special_counter == 0
		&& DeltaEnergy(ElementPtr, -4))
	{

		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 4;
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 13);
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);

	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL										// Lot's of the same code here
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 4
		&& DeltaEnergy(ElementPtr, -4))
	{
		
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 5; // I ask you don't even try to figure it out. 2024: Took me quite a while to remember how that works
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 16);
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 5
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 6;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 19);

	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 6
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 7;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 22);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 7
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 8;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 25);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 8
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 9;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 28);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 9
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 10;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 31);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 10
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 11;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 34);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 11
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 12;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 37);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 12
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 13;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 40);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 13
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 14;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 43);
	}

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 14
		&& DeltaEnergy(ElementPtr, -4))
	{
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 15;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 46);
	}
	if (StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 15)
		StarShipPtr->special_counter = 50;

	if ((StarShipPtr->cur_status_flags
		^ StarShipPtr->old_status_flags) & SPECIAL
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 15
		&& DeltaEnergy(ElementPtr, -4))
	{

		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 0;
		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr);
		StarShipPtr->RaceDescPtr->ship_data.captain_control.special =
			SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.
				captain_control.special, 49);
	}

	if (StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 0
		&& StarShipPtr->special_counter > 1) {

		//--StarShipPtr->special_counter;

		ZeroVelocityComponents(&ElementPtr->velocity);
		StarShipPtr->RaceDescPtr->characteristics.max_thrust = 0;
		StarShipPtr->RaceDescPtr->characteristics.energy_regeneration = 0; // 2024: Could use ++StarShipPtr->energy_counter;
		

		HELEMENT Glory;

		initialize_cone(ElementPtr, &Glory);
		if (Glory)
		{
			ELEMENT* CMissilePtr;
			LockElement(Glory, &CMissilePtr);

			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), CMissilePtr);

			UnlockElement(Glory);
			PutElement(Glory);
		}


	}
	if (StarShipPtr->special_counter == 1
		&& StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 0) {

		StarShipPtr->RaceDescPtr->characteristics.max_thrust = MAX_THRUST;
		StarShipPtr->RaceDescPtr->characteristics.energy_regeneration = ENERGY_REGENERATION;

		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 3), ElementPtr);
		
		
		//StarShipPtr->cur_status_flags &= ~(SPECIAL | LEFT);

		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost = 3;

		StarShipPtr->special_counter = 200;

	}
}

static void
shofixter_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;
	STATUS_FLAGS cur_status_flags;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	cur_status_flags = StarShipPtr->cur_status_flags;

	if (StarShipPtr->RaceDescPtr->characteristics.special_energy_cost == 0
		&& StarShipPtr->special_counter > 1) {
	
		cur_status_flags &= ~(LEFT | RIGHT | WEAPON | THRUST);
	
	}

	StarShipPtr->cur_status_flags = cur_status_flags;
}


RACE_DESC*
init_shofixter (void)
{
	RACE_DESC *RaceDescPtr;
	// The caller of this func will copy the struct

	shofixter_desc.preprocess_func = shofixter_preprocess;
	shofixter_desc.postprocess_func = shofixter_postprocess;
	shofixter_desc.init_weapon_func = initialize_standard_missile;
	shofixter_desc.cyborg_control.intelligence_func = shofixter_intelligence;

	
	RaceDescPtr = &shofixter_desc;

	return (RaceDescPtr);
}

