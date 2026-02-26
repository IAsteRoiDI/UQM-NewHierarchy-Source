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
#include "faz.h"
#include "resinst.h"

 // These mf can break your game while you're playing by net

	// If you want to make some random functions DO NOT use int!

// Core characteristics
#define MAX_CREW 10
#define MAX_ENERGY 20
#define SHIP_MASS 4

// X-Wing characteristics
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 12
#define MAX_THRUST 34
#define THRUST_INCREMENT 10
#define THRUST_WAIT 1
#define TURN_WAIT 3

// Y-Wing characteristics
#define YWING_ENERGY_REGENERATION 0
#define YWING_SPECIAL_ENERGY_COST 0
#define YWING_ENERGY_WAIT 12
#define YWING_MAX_THRUST 34
#define YWING_THRUST_INCREMENT 10
#define YWING_THRUST_WAIT 1
#define YWING_TURN_WAIT 3

// X-Wing Lasers
#define FAZ_OFFSET 16
#define WEAPON_ENERGY_COST 3
#define WEAPON_WAIT 10
#define CENTER_OFFS DISPLAY_TO_WORLD (4)
#define WING_OFFS DISPLAY_TO_WORLD (10)
#define LASER_RANGE DISPLAY_TO_WORLD (125 + FAZ_OFFSET)


// Y-Wing Missiles
#define YWING_WEAPON_ENERGY_COST 1
#define YWING_WEAPON_WAIT 0
#define LAUNCH_OFFS DISPLAY_TO_WORLD (4)
#define MISSILE_OFFSET 0
#define MISSILE_SPEED DISPLAY_TO_WORLD (25)
#define MISSILE_LIFE 25
#define MISSILE_HITS 1
#define MISSILE_DAMAGE 1
#define TRACK_WAIT 5

// Transform
#define SPECIAL_ENERGY_COST 0
#define SPECIAL_WAIT 10
#define YWING_SPECIAL_WAIT 10

#define LAUNCH_XOFFS0 DISPLAY_TO_WORLD (5)
#define LAUNCH_YOFFS0 -DISPLAY_TO_WORLD (18)
#define LAUNCH_XOFFS1 DISPLAY_TO_WORLD (13)
#define LAUNCH_YOFFS1 -DISPLAY_TO_WORLD (9)
#define LAUNCH_XOFFS2 DISPLAY_TO_WORLD (17)
#define LAUNCH_YOFFS2 -DISPLAY_TO_WORLD (4)

static RACE_DESC faz_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE | IMMEDIATE_WEAPON,
		19, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		FAZ_RACE_STRINGS,
		FAZ_ICON_MASK_PMAP_ANIM,
		FAZ_MICON_MASK_PMAP_ANIM,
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
			FAZ_BIG_MASK_PMAP_ANIM,
			FAZ_MED_MASK_PMAP_ANIM,
			FAZ_SML_MASK_PMAP_ANIM,
		},
		{
			TORP_BIG_MASK_PMAP_ANIM,
			TORP_MED_MASK_PMAP_ANIM,
			TORP_SML_MASK_PMAP_ANIM,
		},
		{
			MMODE_BIG_MASK_PMAP_ANIM,
			MMODE_MED_MASK_PMAP_ANIM,
			MMODE_SML_MASK_PMAP_ANIM,
		},
		{
			FAZ_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		FAZ_VICTORY_SONG,
		FAZ_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		CLOSE_RANGE_WEAPON,
		NULL,
	},
	(UNINIT_FUNC*)NULL,
	(PREPROCESS_FUNC*)NULL,
	(POSTPROCESS_FUNC*)NULL,
	(INIT_WEAPON_FUNC*)NULL,
	0,
	0, /* CodeRef */
};

// Private per-instance ship data
typedef CHARACTERISTIC_STUFF FAZ_DATA;

// Local typedef
typedef FAZ_DATA CustomShipData_t;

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

static void
faz_intelligence(ELEMENT* ShipPtr, EVALUATE_DESC* ObjectsOfConcern,
	COUNT ConcernCounter)
{
	BOOLEAN CanTransform;
	EVALUATE_DESC* lpEvalDesc;
	STARSHIP* StarShipPtr;
	STARSHIP* EnemyStarShipPtr = NULL;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	CanTransform = (BOOLEAN)(StarShipPtr->special_counter == 0
		&& StarShipPtr->RaceDescPtr->ship_info.energy_level >=
		StarShipPtr->RaceDescPtr->characteristics.special_energy_cost);

	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
	if (lpEvalDesc->ObjectPtr)
	{
		GetElementStarShip(lpEvalDesc->ObjectPtr, &EnemyStarShipPtr);
	}

	ship_intelligence(ShipPtr, ObjectsOfConcern, ConcernCounter);

	StarShipPtr->ship_input_state &= ~SPECIAL;
	if (CanTransform
		&& lpEvalDesc->ObjectPtr
		&& !(StarShipPtr->ship_input_state & WEAPON))
	{
		SIZE delta_x, delta_y;
		COUNT travel_angle, direction_angle;

		GetCurrentVelocityComponents(&lpEvalDesc->ObjectPtr->velocity,
			&delta_x, &delta_y);
		if (delta_x == 0 && delta_y == 0)
			direction_angle = travel_angle = 0;
		else
		{
			delta_x = lpEvalDesc->ObjectPtr->current.location.x
				- ShipPtr->current.location.x;
			delta_y = lpEvalDesc->ObjectPtr->current.location.y
				- ShipPtr->current.location.y;
			direction_angle = ARCTAN(-delta_x, -delta_y);
			travel_angle = GetVelocityTravelAngle(
				&lpEvalDesc->ObjectPtr->velocity
			);
		}

		if (ShipPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.ship)
		{
			if (lpEvalDesc->which_turn > 8)
			{
				if (MANEUVERABILITY(&EnemyStarShipPtr->RaceDescPtr->cyborg_control) <= SLOW_SHIP
					|| NORMALIZE_ANGLE(
						direction_angle - travel_angle + QUADRANT
					) > HALF_CIRCLE)
					StarShipPtr->ship_input_state |= SPECIAL;
			}
		}
		else
		{
			SIZE ship_delta_x, ship_delta_y;

			GetCurrentVelocityComponents(&ShipPtr->velocity,
				&ship_delta_x, &ship_delta_y);
			delta_x -= ship_delta_x;
			delta_y -= ship_delta_y;
			travel_angle = ARCTAN(delta_x, delta_y);
			if (lpEvalDesc->which_turn < 16)
			{
				if (lpEvalDesc->which_turn <= 8
					|| NORMALIZE_ANGLE(
						direction_angle - travel_angle + OCTANT
					) <= QUADRANT)
					StarShipPtr->ship_input_state |= SPECIAL;
			}
			else if (lpEvalDesc->which_turn > 32
				&& NORMALIZE_ANGLE(
					direction_angle - travel_angle + QUADRANT
				) > HALF_CIRCLE)
				StarShipPtr->ship_input_state |= SPECIAL;
		}
	}

	if (ShipPtr->current.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
	{
		if (!(StarShipPtr->ship_input_state & SPECIAL)
			&& lpEvalDesc->ObjectPtr)
			StarShipPtr->ship_input_state |= WEAPON;
		else
			StarShipPtr->ship_input_state &= ~WEAPON;
	}
}

COUNT l, m;
static COUNT
initialize_dual_weapons(ELEMENT* ShipPtr, HELEMENT WeaponArray[])
{

	COORD cx, cy;
	COUNT facing, angle;
	SIZE offs_x, offs_y;
	STARSHIP* StarShipPtr;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	facing = StarShipPtr->ShipFacing;
	angle = FACING_TO_ANGLE(facing);
	cx = ShipPtr->next.location.x + COSINE(angle, CENTER_OFFS);
	cy = ShipPtr->next.location.y + SINE(angle, CENTER_OFFS);

	if (ShipPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.ship)
	{
		STARSHIP* StarShipPtr;
		MISSILE_BLOCK MissileBlock;

		GetElementStarShip(ShipPtr, &StarShipPtr);

		MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
		MissileBlock.face = MissileBlock.index = NORMALIZE_FACING(facing);
		MissileBlock.sender = ShipPtr->playerNr;
		MissileBlock.flags = IGNORE_SIMILAR;
		MissileBlock.pixoffs = MISSILE_OFFSET;
		MissileBlock.speed = MISSILE_SPEED;
		MissileBlock.hit_points = MISSILE_HITS;
		MissileBlock.damage = 2;
		MissileBlock.life = MISSILE_LIFE;
		MissileBlock.preprocess_func = NULL;
		MissileBlock.blast_offs = MISSILE_OFFSET;

		if (l == 1) {
			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx + offs_x;
			MissileBlock.cy = cy + offs_y;

			--l;
		}
		else {

			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx - offs_x;
			MissileBlock.cy = cy - offs_y;

			++l;
		}

		WeaponArray[0] = initialize_missile(&MissileBlock);




	}
	else
	{
		STARSHIP* StarShipPtr;
		MISSILE_BLOCK MissileBlock;

		GetElementStarShip(ShipPtr, &StarShipPtr);


		MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
		MissileBlock.face = MissileBlock.index = NORMALIZE_FACING(facing);
		MissileBlock.sender = ShipPtr->playerNr;
		MissileBlock.flags = IGNORE_SIMILAR;
		MissileBlock.pixoffs = MISSILE_OFFSET;
		MissileBlock.speed = MISSILE_SPEED;
		MissileBlock.hit_points = MISSILE_HITS;
		MissileBlock.damage = 2;
		MissileBlock.life = 15;
		MissileBlock.preprocess_func = NULL;
		MissileBlock.blast_offs = MISSILE_OFFSET;

		if (m == 1) {
			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx + offs_x * 1.5;
			MissileBlock.cy = cy + offs_y * 1.5;

			++m;
		}
		else if (m == 2) {


			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx - offs_x * 0.2;
			MissileBlock.cy = cy - offs_y * 0.2;

			++m;


		}
		else if (m == 3) {

			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx + offs_x * 1.2;
			MissileBlock.cy = cy + offs_y * 1.2;

			++m;
		}
		else if (m == 4) {

			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx - offs_x * 0.7;
			MissileBlock.cy = cy - offs_y * 0.7;

			m = 0;
		}
		else {

			offs_x = -SINE(angle, WING_OFFS);
			offs_y = COSINE(angle, WING_OFFS);

			MissileBlock.cx = cx - offs_x * 1;
			MissileBlock.cy = cy - offs_y * 1;

			++m;

		}

		WeaponArray[0] = initialize_missile(&MissileBlock);

		if (WeaponArray[0])
		{
			ELEMENT* MissilePtr;

			LockElement(WeaponArray[0], &MissilePtr);

			InitIntersectStartPoint(MissilePtr);
			InitIntersectEndPoint(MissilePtr);

			SetElementStarShip(MissilePtr, StarShipPtr);
			UnlockElement(WeaponArray[0]);
		}
	}


	return (1);
}


static void
faz_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	/* take care of transform effect */
	if (ElementPtr->next.image.farray != ElementPtr->current.image.farray)
	{
		FAZ_DATA tempShipData;
		FAZ_DATA* otherwing_desc;

		ProcessSound(SetAbsSoundIndex(
			/* TRANSFORM */
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);

		StarShipPtr->weapon_counter = 0;



		/* Swap characteristics descriptors around */
		otherwing_desc = GetCustomShipData(StarShipPtr->RaceDescPtr);
		if (!otherwing_desc)
			return;  // No ship data (?!)

		tempShipData = *otherwing_desc;
		SetCustomShipData(StarShipPtr->RaceDescPtr, &StarShipPtr->RaceDescPtr->characteristics);
		StarShipPtr->RaceDescPtr->characteristics = tempShipData;
		StarShipPtr->RaceDescPtr->cyborg_control.ManeuverabilityIndex = 0;

		if (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
		{
			StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = LONG_RANGE_WEAPON - 1;
			StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~IMMEDIATE_WEAPON;
			StarShipPtr->RaceDescPtr->ship_info.ship_flags |= SEEKING_WEAPON;
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds =
				SetAbsSoundIndex(StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2);

			StarShipPtr->cur_status_flags &=
				~(SHIP_AT_MAX_SPEED | SHIP_BEYOND_MAX_SPEED);

		}
		else
		{
			StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = CLOSE_RANGE_WEAPON;
			StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~SEEKING_WEAPON;
			StarShipPtr->RaceDescPtr->ship_info.ship_flags |= IMMEDIATE_WEAPON;
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds =
				SetAbsSoundIndex(StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 0);

			if (StarShipPtr->cur_status_flags
				& (SHIP_AT_MAX_SPEED | SHIP_BEYOND_MAX_SPEED))
				StarShipPtr->cur_status_flags |=
				SHIP_AT_MAX_SPEED | SHIP_BEYOND_MAX_SPEED;
		}
	}
}

static void
faz_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	if (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.special)
	{
		if (DeltaEnergy(ElementPtr,
			-1))
		{
			StarShipPtr->cur_status_flags &= ~(WEAPON);

			StarShipPtr->cur_status_flags |= (SPECIAL);


			HELEMENT Missile;

			initialize_dual_weapons(ElementPtr, &Missile);
			if (Missile)
			{
				ELEMENT* CMissilePtr;
				LockElement(Missile, &CMissilePtr);

				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), CMissilePtr);

				UnlockElement(Missile);
				PutElement(Missile);
			}
		}
		else {
			ElementPtr->next.image.farray = StarShipPtr->RaceDescPtr->ship_data.ship;
			ElementPtr->next.image.frame =
				SetEquFrameIndex(ElementPtr->next.image.farray[0],
					ElementPtr->next.image.frame);
			ElementPtr->state_flags |= CHANGING;
		}
	}

	if (!(ElementPtr->state_flags & APPEARING))
	{
		if ((StarShipPtr->cur_status_flags & SPECIAL)
			&& StarShipPtr->special_counter == 0
			&& (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.ship)
			&& StarShipPtr->RaceDescPtr->ship_info.energy_level > 0)
		{
			/* Either we transform or text will flash */
			if (DeltaEnergy(ElementPtr,
				-StarShipPtr->RaceDescPtr->characteristics.special_energy_cost))
			{
				
				ElementPtr->next.image.farray =	StarShipPtr->RaceDescPtr->ship_data.special;
				//else
				//	ElementPtr->next.image.farray =
				//	StarShipPtr->RaceDescPtr->ship_data.ship;
				ElementPtr->next.image.frame =
					SetEquFrameIndex(ElementPtr->next.image.farray[0],
						ElementPtr->next.image.frame);
				ElementPtr->state_flags |= CHANGING;

				StarShipPtr->special_counter =
					StarShipPtr->RaceDescPtr->ship_info.energy_level + 2;
			}
		}
	}
}

static void
uninit_faz(RACE_DESC* pRaceDesc)
{
	SetCustomShipData(pRaceDesc, NULL);
}

RACE_DESC*
init_faz(void)
{
	RACE_DESC* RaceDescPtr;
	// The caller of this func will copy the struct
	static RACE_DESC new_faz_desc;
	FAZ_DATA otherwing_desc;

	faz_desc.uninit_func = uninit_faz;
	faz_desc.preprocess_func = faz_preprocess;
	faz_desc.postprocess_func = faz_postprocess;
	faz_desc.init_weapon_func = initialize_dual_weapons;
	faz_desc.cyborg_control.intelligence_func = faz_intelligence;

	new_faz_desc = faz_desc;

	otherwing_desc.max_thrust = YWING_MAX_THRUST;
	otherwing_desc.thrust_increment = YWING_THRUST_INCREMENT;
	otherwing_desc.energy_regeneration = YWING_ENERGY_REGENERATION;
	otherwing_desc.weapon_energy_cost = YWING_WEAPON_ENERGY_COST;
	otherwing_desc.special_energy_cost = YWING_SPECIAL_ENERGY_COST;
	otherwing_desc.energy_wait = YWING_ENERGY_WAIT;
	otherwing_desc.turn_wait = YWING_TURN_WAIT;
	otherwing_desc.thrust_wait = YWING_THRUST_WAIT;
	otherwing_desc.weapon_wait = YWING_WEAPON_WAIT;
	otherwing_desc.special_wait = YWING_SPECIAL_WAIT;
	otherwing_desc.ship_mass = SHIP_MASS;

	SetCustomShipData(&new_faz_desc, &otherwing_desc);

	RaceDescPtr = &new_faz_desc;

	return (RaceDescPtr);
}

