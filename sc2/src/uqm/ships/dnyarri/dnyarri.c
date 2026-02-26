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
#include "dnyarri.h"
#include "resinst.h"
#include "uqm/colors.h"
#include "uqm/nameref.h"
#include "uqm/globdata.h"
#include "libs/mathlib.h"

 // Core characteristics
#define MAX_CREW 40
#define MAX_ENERGY 30
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 4
#define MAX_THRUST 35
#define THRUST_INCREMENT 8
#define THRUST_WAIT 4
#define TURN_WAIT 2
#define SHIP_MASS 5

// Blaster
#define WEAPON_ENERGY_COST 2
#define WEAPON_WAIT 1
#define DNYARRI_OFFSET 16
#define MISSILE_OFFSET 1
#define MISSILE_SPEED 64
#define MISSILE_LIFE 9
#define MISSILE_HITS 2
#define MISSILE_DAMAGE 2
#define BLASTER_RANGE (MISSILE_SPEED * MISSILE_LIFE) // for cyborg use

// Tech Stealer
#define SPECIAL_ENERGY_COST 20
#define SPC_OFF_ENERGY_COST 20
#define SPECIAL_WAIT 20
#define MIMIC_SPEED 64
#define MIMIC_LIFE 40
#define MIMIC_HITS 1
#define TRACK_WAIT 6
#define LAUNCH_OFFS DISPLAY_TO_WORLD (8)
#define MIMIC_RANGE (MIMIC_SPEED * MIMIC_LIFE) // for cyborg use


static RACE_DESC dnyarri_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE | FIRES_AFT | SEEKING_SPECIAL,
		18, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		DNYARRI_RACE_STRINGS,
		DNYARRI_ICON_MASK_PMAP_ANIM,
		DNYARRI_MICON_MASK_PMAP_ANIM,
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
			DNYARRI_BIG_MASK_PMAP_ANIM,
			DNYARRI_MED_MASK_PMAP_ANIM,
			DNYARRI_SML_MASK_PMAP_ANIM,
		},
		{
			MISSILE_BIG_MASK_PMAP_ANIM,
			MISSILE_MED_MASK_PMAP_ANIM,
			MISSILE_SML_MASK_PMAP_ANIM,
		},
		{
			CONFUSION_BIG_MASK_PMAP_ANIM,
			CONFUSION_MED_MASK_PMAP_ANIM,
			CONFUSION_SML_MASK_PMAP_ANIM,
		},
		{
			DNYARRI_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		DNYARRI_VICTORY_SONG,
		DNYARRI_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		MIMIC_RANGE,
		NULL,
	},
	(UNINIT_FUNC*)NULL,
	(PREPROCESS_FUNC*)NULL,
	(POSTPROCESS_FUNC*)NULL,
	(INIT_WEAPON_FUNC*)NULL,
	0,
	0, /* CodeRef */
};

static COUNT
initialize_pewpew(ELEMENT* ShipPtr, HELEMENT MissileArray[])
{
	COUNT i;
	SIZE offs_x, offs_y;
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.face = StarShipPtr->ShipFacing;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = DNYARRI_OFFSET;
	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;

	offs_x = -SINE(FACING_TO_ANGLE(MissileBlock.face), LAUNCH_OFFS);
	offs_y = COSINE(FACING_TO_ANGLE(MissileBlock.face), LAUNCH_OFFS);

	for (i = 0; i < 2; ++i)
	{
		if (i == 0)
		{
			MissileBlock.cx = ShipPtr->next.location.x + offs_x;
			MissileBlock.cy = ShipPtr->next.location.y + offs_y;
		}
		else
		{
			MissileBlock.cx = ShipPtr->next.location.x - offs_x;
			MissileBlock.cy = ShipPtr->next.location.y - offs_y;
		}

		if ((MissileArray[i] = initialize_missile(&MissileBlock)))
		{
			SIZE dx, dy;
			ELEMENT* MissilePtr;

			MissileBlock.index = TFB_Random();

			LockElement(MissileArray[i], &MissilePtr);

			GetCurrentVelocityComponents(&ShipPtr->velocity, &dx, &dy);
			dx = dx / 2;
			dy = dy / 2;

			// Add some of the ship's velocity to its projectiles
			DeltaVelocityComponents(&MissilePtr->velocity, dx, dy);
			MissilePtr->current.location.x -= VELOCITY_TO_WORLD(dx);
			MissilePtr->current.location.y -= VELOCITY_TO_WORLD(dy);

			UnlockElement(MissileArray[i]);
		}
	}

	return (2);
}

static void
dnyarri_intelligence(ELEMENT* ShipPtr, EVALUATE_DESC* ObjectsOfConcern,
	COUNT ConcernCounter)
{
	EVALUATE_DESC* lpEvalDesc;
	STARSHIP* StarShipPtr, * EnemyStarShipPtr;
	RACE_DESC* RDPtr;
	BOOLEAN WantToSteal = FALSE;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	RDPtr = StarShipPtr->RaceDescPtr;
	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];

	if (lpEvalDesc->ObjectPtr)
		GetElementStarShip(lpEvalDesc->ObjectPtr, &EnemyStarShipPtr);

	// Conditions for eschewing the Tech Stealer
	if (RDPtr->init_weapon_func == initialize_pewpew
		&& lpEvalDesc->ObjectPtr)
	{
		// Ignore list; do not steal tech from these ships
		if (StarShipPtr->control & STANDARD_RATING
			|| (EnemyStarShipPtr->SpeciesID == 28 // Dnyarri
				|| EnemyStarShipPtr->SpeciesID == 5 // Pkunk
				|| EnemyStarShipPtr->SpeciesID == 6 // Shofixti
				|| EnemyStarShipPtr->SpeciesID == 7 // Spathi
				|| EnemyStarShipPtr->SpeciesID == 12 // Yehat
				|| EnemyStarShipPtr->SpeciesID == 15 // Ilwrath
				|| EnemyStarShipPtr->SpeciesID == 16 // Mycon - sad about this one
				|| EnemyStarShipPtr->SpeciesID == 17 // Slylandro
				|| EnemyStarShipPtr->SpeciesID == 18 // Umgah
				|| EnemyStarShipPtr->SpeciesID == 20 // Zoq-Fot-Pik
				|| EnemyStarShipPtr->SpeciesID == 21)) // Syreen
		{
			WantToSteal = FALSE;
			RDPtr->cyborg_control.WeaponRange = BLASTER_RANGE;
			RDPtr->ship_info.ship_flags &= ~(FIRES_AFT | SEEKING_SPECIAL);
		}
		else
		{
			WantToSteal = TRUE;
			RDPtr->cyborg_control.WeaponRange = MIMIC_RANGE;
			RDPtr->ship_info.ship_flags |= (FIRES_AFT | SEEKING_SPECIAL);
		}

		// Be aggressive when cornered by opponent
		if (lpEvalDesc->which_turn <= 6
			|| (MANEUVERABILITY(&EnemyStarShipPtr->RaceDescPtr->cyborg_control) >= FAST_SHIP
				&& lpEvalDesc->which_turn <= 10))
			lpEvalDesc->MoveState = PURSUE;

		// Don't be timid vs Umgah cone when right outside their reach
		if (EnemyStarShipPtr->SpeciesID == 18
			&& lpEvalDesc->which_turn > 2
			&& lpEvalDesc->which_turn < 6
			&& MISSILE_HITS > 1)
			ObjectsOfConcern[ENEMY_WEAPON_INDEX].ObjectPtr = 0;
	}

	StarShipPtr->ship_input_state &= ~SPECIAL;

	// Instructions for Tech Stealer
	if (WantToSteal == TRUE)
	{
		SIZE delta_x, delta_y;
		BOOLEAN EnemyBehind;

		delta_x = lpEvalDesc->ObjectPtr->next.location.x - ShipPtr->next.location.x;
		delta_y = lpEvalDesc->ObjectPtr->next.location.y - ShipPtr->next.location.y;

		EnemyBehind = (BOOLEAN)(NORMALIZE_ANGLE(ARCTAN(delta_x, delta_y)
			- (FACING_TO_ANGLE(StarShipPtr->ShipFacing) + HALF_CIRCLE) + OCTANT)
			<= QUADRANT - (OCTANT >> 2));

		if (lpEvalDesc->which_turn <= WORLD_TO_TURN(MIMIC_RANGE)
			&& EnemyBehind
			&& PlotIntercept(ShipPtr, lpEvalDesc->ObjectPtr, MIMIC_LIFE, MIMIC_RANGE >> 1)
			&& RDPtr->ship_info.energy_level >= SPECIAL_ENERGY_COST)
			StarShipPtr->ship_input_state |= SPECIAL;
	}

	ship_intelligence(ShipPtr, ObjectsOfConcern, ConcernCounter);

	// Instructions for copied homing weapons
	if (lpEvalDesc->ObjectPtr
		&& StarShipPtr->weapon_counter == 0
		&& (RDPtr->ship_info.ship_flags & SEEKING_WEAPON)
		&& RDPtr->ship_info.energy_level >= RDPtr->characteristics.weapon_energy_cost
		&& lpEvalDesc->which_turn <= WORLD_TO_TURN(RDPtr->cyborg_control.WeaponRange)) // Is enemy ship close enough to hit?
	{
		COUNT travel_angle, direction_angle;
		SIZE delta_x, delta_y,
			ship_delta_x, ship_delta_y,
			other_delta_x, other_delta_y;

		GetCurrentVelocityComponents(&ShipPtr->velocity,
			&ship_delta_x, &ship_delta_y);
		GetCurrentVelocityComponents(&lpEvalDesc->ObjectPtr->velocity,
			&other_delta_x, &other_delta_y);
		delta_x = ship_delta_x - other_delta_x;
		delta_y = ship_delta_y - other_delta_y;
		travel_angle = ARCTAN(delta_x, delta_y);

		delta_x = lpEvalDesc->ObjectPtr->next.location.x - ShipPtr->next.location.x;
		delta_y = lpEvalDesc->ObjectPtr->next.location.y - ShipPtr->next.location.y;
		direction_angle = ARCTAN(delta_x, delta_y);


		if (RDPtr->characteristics.weapon_energy_cost == 20) // Mycon plasmoid - not very effective currently
		{
			if (NORMALIZE_ANGLE(direction_angle - FACING_TO_ANGLE(StarShipPtr->ShipFacing) + QUADRANT) <= HALF_CIRCLE
				&& !(StarShipPtr->cur_status_flags & (SHIP_AT_MAX_SPEED | SHIP_BEYOND_MAX_SPEED | SHIP_IN_GRAVITY_WELL)
					|| NORMALIZE_ANGLE(direction_angle - travel_angle + OCTANT) <= QUADRANT))
			{
				StarShipPtr->ship_input_state |= WEAPON;
			}
		}
		else if (NORMALIZE_ANGLE(direction_angle - FACING_TO_ANGLE(StarShipPtr->ShipFacing) + QUADRANT) <= HALF_CIRCLE)
		{
			StarShipPtr->ship_input_state |= WEAPON;
		}
	}
}

static void
mimic_collision(ELEMENT* ElementPtr0, POINT* pPt0, ELEMENT* ElementPtr1, POINT* pPt1)
{
	STARSHIP* StarShipPtr;
	GetElementStarShip(ElementPtr0, &StarShipPtr);

	if (ElementPtr1->state_flags & PLAYER_SHIP)
	{
		STARSHIP* EnemyStarShipPtr;
		GetElementStarShip(ElementPtr1, &EnemyStarShipPtr);

		// Some ships primaries won't work properly on this ship. Instead of fixing it we just won't allow it to steal a primary
		if (EnemyStarShipPtr
			&& (EnemyStarShipPtr->SpeciesID != 17)  // Slylandro
			&& (EnemyStarShipPtr->SpeciesID != 22) // Kohr-Ah
			&& (EnemyStarShipPtr->SpeciesID != 24) // Chenjesu
			&& (EnemyStarShipPtr->SpeciesID != 28) // Dnyarri
			&& (EnemyStarShipPtr->SpeciesID != 30) // Gleeg
			//&& (EnemyStarShipPtr->SpeciesID != 31) // Boqui
			&& (EnemyStarShipPtr->SpeciesID != 34)) // IFL 
		{
			StarShipPtr->RaceDescPtr->characteristics.weapon_wait = EnemyStarShipPtr->RaceDescPtr->characteristics.weapon_wait;
			StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost = EnemyStarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost;

			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr0);

			load_animation(StarShipPtr->RaceDescPtr->ship_data.weapon,
				EnemyStarShipPtr->RaceDescPtr->ship_data.weapon_rsc[0],
				EnemyStarShipPtr->RaceDescPtr->ship_data.weapon_rsc[1],
				EnemyStarShipPtr->RaceDescPtr->ship_data.weapon_rsc[2]);
			StarShipPtr->RaceDescPtr->init_weapon_func = EnemyStarShipPtr->RaceDescPtr->init_weapon_func;

			load_animation(StarShipPtr->RaceDescPtr->ship_data.ship,
				EnemyStarShipPtr->RaceDescPtr->ship_data.ship_rsc[0],
				EnemyStarShipPtr->RaceDescPtr->ship_data.ship_rsc[1],
				EnemyStarShipPtr->RaceDescPtr->ship_data.ship_rsc[2]);

			StarShipPtr->RaceDescPtr->ship_data.ship_sounds = CaptureSound(LoadSound(EnemyStarShipPtr->RaceDescPtr->ship_data.ship_sounds_rsc));

			StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = EnemyStarShipPtr->RaceDescPtr->cyborg_control.WeaponRange;
			StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~(FIRES_AFT | SEEKING_SPECIAL);

			if (EnemyStarShipPtr->SpeciesID == 33) // Black Spathi
			{
				// Tell the cyborg that BSS torpedos are a rear-firing weapon | Avoid the "SEEKING_WEAPON" flag in this instance
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= (FIRES_AFT | DONT_CHASE);
				StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~FIRES_FORE;
			}
			else if (EnemyStarShipPtr->SpeciesID == 18) // Umgah
			{
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= IMMEDIATE_WEAPON;
				StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = CLOSE_RANGE_WEAPON;
			}
			else if (EnemyStarShipPtr->SpeciesID == 25) // Mmrnmhrm
			{
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= SEEKING_WEAPON;
				StarShipPtr->RaceDescPtr->characteristics.weapon_wait = 20; // Use correct settings for missiles
				StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = LONG_RANGE_WEAPON - 1;
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds = SetAbsSoundIndex(EnemyStarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2);
			}
			else if (EnemyStarShipPtr->RaceDescPtr->ship_info.ship_flags & SEEKING_WEAPON)
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= SEEKING_WEAPON;
			else if (EnemyStarShipPtr->RaceDescPtr->ship_info.ship_flags & IMMEDIATE_WEAPON)
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= IMMEDIATE_WEAPON;
		}
		else
		{
			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), ElementPtr0);
		}
	}

	ElementPtr0->hit_points = 0;
	ElementPtr0->life_span = 0;
	ElementPtr0->state_flags |= DISAPPEARING | COLLISION | NONSOLID;

	(void)pPt0;  /* Satisfying compiler (unused parameter) */
	(void)pPt1;  /* Satisfying compiler (unused parameter) */
}

static void
mimic_preprocess(ELEMENT* ElementPtr)
{
	COUNT facing;

	// Re-aquire any missing target lock
	if (ElementPtr->hTarget == 0)
		TrackShip(ElementPtr, &facing);

	// Smart missile tracking system
	if (ElementPtr->turn_wait > 0)
		--ElementPtr->turn_wait;
	else if (ElementPtr->hTarget)
	{
		COUNT num_frames;
		SIZE delta_x, delta_y, delta_facing;
		ELEMENT* TargetPtr;

		facing = ANGLE_TO_FACING(GetVelocityTravelAngle(&ElementPtr->velocity));
		GetCurrentVelocityComponents(&ElementPtr->velocity, &delta_x, &delta_y);

		LockElement(ElementPtr->hTarget, &TargetPtr);

		if (TargetPtr->hit_points
			&& !OBJECT_CLOAKED(TargetPtr))
		{
			delta_x = TargetPtr->current.location.x
				- ElementPtr->current.location.x;
			delta_x = WRAP_DELTA_X(delta_x);
			delta_y = TargetPtr->current.location.y
				- ElementPtr->current.location.y;
			delta_y = WRAP_DELTA_Y(delta_y);

			num_frames = (square_root((long)delta_x * delta_x
				+ (long)delta_y * delta_y)) / MIMIC_SPEED;

			if (num_frames == 0)
				num_frames = 1;

			GetNextVelocityComponents(&TargetPtr->velocity,
				&delta_x, &delta_y, num_frames);

			delta_x = (TargetPtr->current.location.x + (delta_x * 3 / 4))
				- ElementPtr->current.location.x;
			delta_y = (TargetPtr->current.location.y + (delta_y * 3 / 4))
				- ElementPtr->current.location.y;

			delta_facing = NORMALIZE_FACING(ANGLE_TO_FACING(ARCTAN(delta_x, delta_y)) - facing);

			if (delta_facing > 0)
			{
				if (delta_facing == ANGLE_TO_FACING(HALF_CIRCLE))
					facing += (((BYTE)TFB_Random() & 1) << 1) - 1;
				else if (delta_facing < ANGLE_TO_FACING(HALF_CIRCLE))
					++facing;
				else
					--facing;

				facing = NORMALIZE_FACING(facing);
			}

			ElementPtr->state_flags |= CHANGING;

			ElementPtr->next.image.frame =
				SetAbsFrameIndex(ElementPtr->next.image.frame, facing);

			SetVelocityVector(&ElementPtr->velocity, MIMIC_SPEED, facing);

			ElementPtr->turn_wait = TRACK_WAIT;
		}

		UnlockElement(ElementPtr->hTarget);
	}
}

static void
initialize_mimic(ELEMENT* ElementPtr)
{
	HELEMENT Missile, hObject, hNextObject, hTarget;
	STARSHIP* StarShipPtr;
	ELEMENT* ObjectPtr;
	MISSILE_BLOCK MissileBlock;

	hTarget = 0;

	// Find enemy ship for tracking
	for (hObject = GetPredElement(ElementPtr); hObject; hObject = hNextObject)
	{
		LockElement(hObject, &ObjectPtr);
		hNextObject = GetPredElement(ObjectPtr);

		if (!elementsOfSamePlayer(ObjectPtr, ElementPtr)
			&& (ObjectPtr->state_flags & PLAYER_SHIP)
			&& ObjectPtr->crew_level)
			hTarget = hObject;

		UnlockElement(hObject);
	}

	GetElementStarShip(ElementPtr, &StarShipPtr);
	MissileBlock.cx = ElementPtr->next.location.x;
	MissileBlock.cy = ElementPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.special;
	MissileBlock.face = MissileBlock.index = NORMALIZE_FACING(StarShipPtr->ShipFacing
		+ ANGLE_TO_FACING(HALF_CIRCLE));
	MissileBlock.sender = ElementPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = DNYARRI_OFFSET;
	MissileBlock.speed = MIMIC_SPEED;
	MissileBlock.hit_points = MIMIC_HITS;
	MissileBlock.damage = 0;
	MissileBlock.life = MIMIC_LIFE;
	MissileBlock.preprocess_func = mimic_preprocess;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	Missile = initialize_missile(&MissileBlock);

	if (Missile)
	{
		ELEMENT* MissilePtr;

		LockElement(Missile, &MissilePtr);
		SetElementStarShip(MissilePtr, StarShipPtr);
		MissilePtr->turn_wait = TRACK_WAIT;
		MissilePtr->collision_func = mimic_collision;

		if (hTarget)
			MissilePtr->hTarget = hTarget; // Target acquired

		UnlockElement(Missile);
		PutElement(Missile);
	}
}

static COUNT LastSound = 0;

static void
dnyarri_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->special_counter == 0)
	{
		if (StarShipPtr->RaceDescPtr->init_weapon_func == initialize_pewpew)
		{
			if (DeltaEnergy(ElementPtr, -SPECIAL_ENERGY_COST))
			{
				initialize_mimic(ElementPtr);

				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 3), ElementPtr);
			}
		}
		else {
			if (DeltaEnergy(ElementPtr, -SPC_OFF_ENERGY_COST))
			{
				// Restore original weapon
				StarShipPtr->RaceDescPtr->init_weapon_func = initialize_pewpew;

				StarShipPtr->RaceDescPtr->characteristics.weapon_wait = WEAPON_WAIT;
				StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost = WEAPON_ENERGY_COST;
				load_animation(StarShipPtr->RaceDescPtr->ship_data.weapon,
					StarShipPtr->RaceDescPtr->ship_data.weapon_rsc[0],
					StarShipPtr->RaceDescPtr->ship_data.weapon_rsc[1],
					StarShipPtr->RaceDescPtr->ship_data.weapon_rsc[2]);

				load_animation(StarShipPtr->RaceDescPtr->ship_data.ship,
					StarShipPtr->RaceDescPtr->ship_data.ship_rsc[0],
					StarShipPtr->RaceDescPtr->ship_data.ship_rsc[1],
					StarShipPtr->RaceDescPtr->ship_data.ship_rsc[2]);

				StarShipPtr->RaceDescPtr->ship_data.ship_sounds = CaptureSound(LoadSound(StarShipPtr->RaceDescPtr->ship_data.ship_sounds_rsc));

				// Restore old ship flags
				StarShipPtr->RaceDescPtr->ship_info.ship_flags |= (FIRES_FORE | FIRES_AFT | SEEKING_SPECIAL);
				StarShipPtr->RaceDescPtr->ship_info.ship_flags &= ~DONT_CHASE;
				StarShipPtr->RaceDescPtr->cyborg_control.WeaponRange = MIMIC_RANGE;

				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);
			}
		}

		StarShipPtr->special_counter = SPECIAL_WAIT;
	}
}

static void
dnyarri_preprocess(ELEMENT* ElementPtr)
{
	if (!(ElementPtr->state_flags & APPEARING))
	{
		STARSHIP* StarShipPtr;

		GetElementStarShip(ElementPtr, &StarShipPtr);

		if (StarShipPtr->RaceDescPtr->init_weapon_func == initialize_pewpew) {
			StarShipPtr->static_counter = 0;
		}
		else {
			StarShipPtr->static_counter = 1;
		}

		PRIMITIVE* lpPrim;

		lpPrim = &(GLOBAL(DisplayArray))[ElementPtr->PrimIndex];

		if (StarShipPtr->static_counter > 0)
		{

			static const Color colorTable[] =
			{
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x00), 0x7A),

				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x00), 0x7A),

				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x00, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x00, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x00, 0x1F), 0x7A),


				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x00), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x00), 0x7A),


				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x1F, 0x1F), 0x7A),


				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x1F), 0x7A),


				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x1F), 0x7A),
				BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x1F, 0x1F), 0x7A),

			};
			const size_t colorTableCount =
				sizeof colorTable / sizeof colorTable[0];
			//colorCycleIndex is actually 1 higher than the entry in colorTable
			//which is currently used, as it is 0 when the shield is off,
			//and we don't want to skip over the first entry of the table.
			ElementPtr->colorCycleIndex++;
			if (ElementPtr->colorCycleIndex == colorTableCount + 1)
				ElementPtr->colorCycleIndex = 1;

			SetPrimColor(lpPrim, colorTable[ElementPtr->colorCycleIndex - 1]);

			SetPrimType(lpPrim, STAMPFILL_PRIM);
		}
		else if (StarShipPtr->special_counter == 0)
		{
			SetPrimColor(lpPrim,
				BUILD_COLOR(MAKE_RGB15(0x1F, 0x1C, 0x00), 0x78));
			ElementPtr->colorCycleIndex = 0;
			ElementPtr->life_span = NORMAL_LIFE;
			SetPrimType(lpPrim, STAMP_PRIM);
		}

	}
}

RACE_DESC*
init_dnyarri(void)
{
	RACE_DESC* RaceDescPtr;

	dnyarri_desc.preprocess_func = dnyarri_preprocess;
	dnyarri_desc.postprocess_func = dnyarri_postprocess;
	dnyarri_desc.init_weapon_func = initialize_pewpew;
	dnyarri_desc.cyborg_control.intelligence_func = dnyarri_intelligence;

	RaceDescPtr = &dnyarri_desc;

	return (RaceDescPtr);
}
