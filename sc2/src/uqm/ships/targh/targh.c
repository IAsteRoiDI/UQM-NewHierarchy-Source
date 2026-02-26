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
#include "targh.h"
#include "resinst.h"

#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 10
#define MAX_ENERGY 18
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 13
#define MAX_THRUST 54
#define THRUST_INCREMENT 5
#define THRUST_WAIT 1
#define TURN_WAIT 2
#define SHIP_MASS 4

// Main weapon
#define WEAPON_ENERGY_COST 4
#define WEAPON_WAIT 1
#define TARGH_OFFSET 13
#define MISSILE_OFFSET 0
#define MISSILE_SPEED DISPLAY_TO_WORLD (10)
		/* Used by the cyborg only. */
#define MISSILE_LIFE 8	
#define MISSILE_RANGE (MISSILE_SPEED * MISSILE_LIFE)
#define MISSILE_DAMAGE 1
#define MISSILE_HITS 1
#define SPIT_WAIT 2
		/* Controls the main weapon color change animation's speed.
		 * The animation advances one frame every SPIT_WAIT frames. */

// Special
#define SPECIAL_ENERGY_COST 2
#define SPECIAL_WAIT 0

// Laser
#define LASER_BASE 150
#define LOFFSET 50
#define LASER_RANGE DISPLAY_TO_WORLD (LASER_BASE + LOFFSET)

#define ABANDONER_RANGE 208 /* originally SPACE_HEIGHT */
#define MAX_ABANDONERS 3

static RACE_DESC targh_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE | CHANGING_SPEED,
		18, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		TARGH_RACE_STRINGS,
		TARGH_ICON_MASK_PMAP_ANIM,
		TARGH_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		320 / SPHERE_RADIUS_INCREMENT * 2, /* Initial SoI radius */
		{ /* Known location (center of SoI) */
			3761, 5333,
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
			TARGH_BIG_MASK_PMAP_ANIM,
			TARGH_MED_MASK_PMAP_ANIM,
			TARGH_SML_MASK_PMAP_ANIM,
		},
		{
			SHOTGUN_BIG_MASK_PMAP_ANIM,
			SHOTGUN_MED_MASK_PMAP_ANIM,
			SHOTGUN_SML_MASK_PMAP_ANIM,
		},
		{
			BEAM_BIG_MASK_PMAP_ANIM,
			BEAM_MED_MASK_PMAP_ANIM,
			BEAM_SML_MASK_PMAP_ANIM,
		},
		{
			TARGH_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		TARGH_VICTORY_SONG,
		TARGH_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		MISSILE_RANGE,
		NULL,
	},
	(UNINIT_FUNC *) NULL,
	(PREPROCESS_FUNC *) NULL,
	(POSTPROCESS_FUNC *) NULL,
	(INIT_WEAPON_FUNC *) NULL,
	0,
	0, /* CodeRef */
};

typedef struct
{
	ElementCollisionFunc* collision_func;
} TARGH_DATA;

// Local typedef
typedef TARGH_DATA CustomShipData_t;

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
spit_preprocess(ELEMENT* ElementPtr)
{
	/* turn_wait is abused here to control the animation speed. */
	if (ElementPtr->turn_wait > 0)
		--ElementPtr->turn_wait;
	else
	{
		COUNT index, angle, speed;

		ElementPtr->next.image.frame =
			IncFrameIndex(ElementPtr->next.image.frame);
		angle = GetVelocityTravelAngle(&ElementPtr->velocity);
		if ((index = GetFrameIndex(ElementPtr->next.image.frame)) == 1)
			angle = angle + (((COUNT)TFB_Random() % 6) - 3);

		speed = WORLD_TO_VELOCITY(DISPLAY_TO_WORLD(
			GetFrameCount(ElementPtr->next.image.frame) - index) << 1);
		SetVelocityComponents(&ElementPtr->velocity,
			(SIZE)COSINE(angle, speed),
			(SIZE)SINE(angle, speed));

		/* turn_wait is abused here to control the animation speed. */
		ElementPtr->turn_wait = SPIT_WAIT;
		ElementPtr->state_flags |= CHANGING;
	}
}

static COUNT
initialize_spit(ELEMENT* ShipPtr, HELEMENT SpitArray[])
{
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.face = StarShipPtr->ShipFacing;
	MissileBlock.index = 0;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = TARGH_OFFSET;
	MissileBlock.speed = DISPLAY_TO_WORLD(
		GetFrameCount(StarShipPtr->RaceDescPtr->ship_data.weapon[0])) << 1;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = spit_preprocess;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	SpitArray[0] = initialize_missile(&MissileBlock);
	SpitArray[1] = initialize_missile(&MissileBlock);
	SpitArray[2] = initialize_missile(&MissileBlock);
	SpitArray[3] = initialize_missile(&MissileBlock);
	SpitArray[4] = initialize_missile(&MissileBlock);
	SpitArray[5] = initialize_missile(&MissileBlock);

	return (6);
}

static void
beam_collision(ELEMENT* ElementPtr0, POINT* pPt0, // Scapped :P
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	HELEMENT hBlastElement;

	ElementPtr0->mass_points = 0;

	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	
	if ((ElementPtr1->state_flags & PLAYER_SHIP)
		&& !elementsOfSamePlayer(ElementPtr0, ElementPtr1))
	{
		STARSHIP* StarShipPtr;
		STARSHIP* EnemyStarShipPtr;

		GetElementStarShip(ElementPtr0, &StarShipPtr);
		GetElementStarShip(ElementPtr1, &EnemyStarShipPtr);
		if (EnemyStarShipPtr->RaceDescPtr->ship_info.energy_level < 3) {
			DeltaEnergy(ElementPtr1, -EnemyStarShipPtr->RaceDescPtr->ship_info.energy_level);
			DeltaEnergy(ElementPtr0, EnemyStarShipPtr->RaceDescPtr->ship_info.energy_level);
		}
		else {
			DeltaEnergy(ElementPtr1, -3);
			DeltaEnergy(ElementPtr0, 3);
		}
	
	}

	if (hBlastElement)
	{
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);
		
		ElementPtr0->state_flags &= ~DISAPPEARING;
	}
}

static COUNT
initialize_beam(ELEMENT* ShipPtr, HELEMENT BeamArray[])
{
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.special;
	MissileBlock.face = MissileBlock.index = StarShipPtr->ShipFacing;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = TARGH_OFFSET;
	MissileBlock.speed = 0;
	MissileBlock.hit_points = 100;
	MissileBlock.damage = 1;
	MissileBlock.life = 1;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	BeamArray[0] = initialize_missile(&MissileBlock);

	if (BeamArray[0])
	{
		ELEMENT* MissilePtr;

		LockElement(BeamArray[0], &MissilePtr);
		MissilePtr->collision_func = beam_collision;
		SetElementStarShip(MissilePtr, StarShipPtr);
		UnlockElement(BeamArray[0]);
	}

	return (1);
}

static void
spawn_trail(ELEMENT* ElementPtr)
{
#define START_ION_COLOR BUILD_COLOR (MAKE_RGB15 (0x1F, 0x15, 0x00), 0x7A)

	if (ElementPtr->state_flags & PLAYER_SHIP)
	{
		HELEMENT hTrailElement;

		hTrailElement = AllocElement();
		if (hTrailElement)
		{
			HELEMENT hHeadElement;
			ELEMENT* TrailElementPtr, * HeadElementPtr;
			STARSHIP* StarShipPtr;

			GetElementStarShip(ElementPtr, &StarShipPtr);

			hHeadElement = GetHeadElement();
			LockElement(hHeadElement, &HeadElementPtr);
			if (HeadElementPtr == ElementPtr)
				InsertElement(hTrailElement, GetHeadElement());
			else
				InsertElement(hTrailElement, GetPredElement(ElementPtr));
			UnlockElement(hHeadElement);

			LockElement(hTrailElement, &TrailElementPtr);
			TrailElementPtr->state_flags = APPEARING | FINITE_LIFE | NONSOLID;
			TrailElementPtr->life_span = TrailElementPtr->thrust_wait = 1;
			SetPrimType(&DisplayArray[TrailElementPtr->PrimIndex], STAMPFILL_PRIM);
			SetPrimColor(&DisplayArray[TrailElementPtr->PrimIndex], START_ION_COLOR);
			TrailElementPtr->current.image.frame = ElementPtr->current.image.frame;
			TrailElementPtr->current.image.farray = ElementPtr->current.image.farray;
			TrailElementPtr->current.location = ElementPtr->current.location;
			TrailElementPtr->death_func = spawn_trail;
			TrailElementPtr->turn_wait = 0;

			SetElementStarShip(TrailElementPtr, StarShipPtr);

			{
				/* normally done during preprocess, but because
				 * object is being inserted at head rather than
				 * appended after tail it may never get preprocessed.
				 */
				TrailElementPtr->next = TrailElementPtr->current;
				--TrailElementPtr->life_span;
				TrailElementPtr->state_flags |= PRE_PROCESS;
			}

			UnlockElement(hTrailElement);
		}
	}
	else
	{
		STARSHIP* StarShipPtr;

		GetElementStarShip(ElementPtr, &StarShipPtr);

		static const Color colorTab[] =
		{
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x15, 0x00), 0x7a),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x11, 0x00), 0x7b),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x0E, 0x00), 0x7c),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x0A, 0x00), 0x7d),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x07, 0x00), 0x7e),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x03, 0x00), 0x7f),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x00, 0x00), 0x2a),
		BUILD_COLOR(MAKE_RGB15_INIT(0x1B, 0x00, 0x00), 0x2b),
		BUILD_COLOR(MAKE_RGB15_INIT(0x17, 0x00, 0x00), 0x2c),
		BUILD_COLOR(MAKE_RGB15_INIT(0x13, 0x00, 0x00), 0x2d),
		BUILD_COLOR(MAKE_RGB15_INIT(0x0F, 0x00, 0x00), 0x2e),
		BUILD_COLOR(MAKE_RGB15_INIT(0x0B, 0x00, 0x00), 0x2f),
		};
		const size_t colorTabCount = sizeof colorTab / sizeof colorTab[0];

		assert(!(ElementPtr->state_flags & PLAYER_SHIP));

		if (ElementPtr->turn_wait < colorTabCount)
		{
			ElementPtr->life_span = ElementPtr->thrust_wait;
			// Reset the life span

			++ElementPtr->turn_wait;

			SetPrimColor(&DisplayArray[ElementPtr->PrimIndex],
				colorTab[ElementPtr->colorCycleIndex]);

			ElementPtr->state_flags &= ~DISAPPEARING;
			ElementPtr->state_flags |= CHANGING;
		} // else, the element disappears

		ElementPtr->colorCycleIndex++;
		
	}

}

static void
dash_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	BYTE old_offs;
	COUNT old_crew_level;
	COUNT old_life;
	STARSHIP* StarShipPtr;
	
	old_crew_level = ElementPtr0->crew_level;
	old_life = ElementPtr0->life_span;
	old_offs = ElementPtr0->blast_offset;
	ElementPtr0->blast_offset = 10;
	ElementPtr0->mass_points = 6;
	GetElementStarShip(ElementPtr0, &StarShipPtr);
	weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	if (ElementPtr1->state_flags & PLAYER_SHIP)
	{
		//spawn_crew(ElementPtr0);
		SetVelocityVector(&ElementPtr1->velocity,
			90, StarShipPtr->ShipFacing);
	}
	//ProcessSound(SetAbsSoundIndex(
	//	GameSounds, 2), ElementPtr0);
	ElementPtr0->blast_offset = old_offs;
	ElementPtr0->life_span = old_life;
	ElementPtr0->crew_level = old_crew_level;

	ElementPtr0->state_flags &= ~(DISAPPEARING | NONSOLID);
	collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
}

static void
targh_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	BOOLEAN GiveTongueJob;
	STARSHIP *StarShipPtr;

	GetElementStarShip (ShipPtr, &StarShipPtr);

	GiveTongueJob = FALSE;
	if (StarShipPtr->special_counter == 0)
	{
		EVALUATE_DESC *lpEnemyEvalDesc;

		StarShipPtr->ship_input_state &= ~SPECIAL;

		lpEnemyEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
		if (lpEnemyEvalDesc->ObjectPtr
				&& lpEnemyEvalDesc->which_turn <= 4
#ifdef NEVER
				&& StarShipPtr->RaceDescPtr->ship_info.energy_level >= SPECIAL_ENERGY_COST
#endif /* NEVER */
				)
		{
			SIZE delta_x, delta_y;

			GiveTongueJob = TRUE;

			lpEnemyEvalDesc->MoveState = PURSUE;
			delta_x = lpEnemyEvalDesc->ObjectPtr->next.location.x
					- ShipPtr->next.location.x;
			delta_y = lpEnemyEvalDesc->ObjectPtr->next.location.y
					- ShipPtr->next.location.y;
			if (StarShipPtr->ShipFacing == NORMALIZE_FACING (
					ANGLE_TO_FACING (ARCTAN (delta_x, delta_y))
					))
				StarShipPtr->ship_input_state |= SPECIAL;
		}
	}

	++StarShipPtr->weapon_counter;
	ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);
	--StarShipPtr->weapon_counter;

	if (StarShipPtr->weapon_counter == 0)
	{
		StarShipPtr->ship_input_state &= ~WEAPON;
		if (!GiveTongueJob)
		{
			ObjectsOfConcern += ConcernCounter;
			while (ConcernCounter--)
			{
				--ObjectsOfConcern;
				if (ObjectsOfConcern->ObjectPtr
						&& (ConcernCounter == ENEMY_SHIP_INDEX
						|| (ConcernCounter == ENEMY_WEAPON_INDEX
						&& ObjectsOfConcern->MoveState != AVOID
#ifdef NEVER
						&& !(StarShipPtr->control & STANDARD_RATING)
#endif /* NEVER */
						))
						&& ship_weapons (ShipPtr,
						ObjectsOfConcern->ObjectPtr, DISPLAY_TO_WORLD (20)))
				{
					StarShipPtr->ship_input_state |= WEAPON;
					break;
				}
			}
		}
	}
}

static void
targh_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;
	TARGH_DATA targhspeed_desc;

	GetElementStarShip (ElementPtr, &StarShipPtr);
	//targhspeed_desc.max_thrust = (StarShipPtr->RaceDescPtr->ship_info.energy_level * 2);
	//SetCustomShipData(StarShipPtr->RaceDescPtr, &targhspeed_desc);
	StarShipPtr->RaceDescPtr->characteristics.max_thrust = (StarShipPtr->RaceDescPtr->ship_info.energy_level * 3);
	if ((StarShipPtr->cur_status_flags & SPECIAL)
			&& StarShipPtr->special_counter == 0
			&& DeltaEnergy(ElementPtr, -MAX_ENERGY))
	{
		SetVelocityVector(&ElementPtr->velocity,
			170, StarShipPtr->ShipFacing);

		StarShipPtr->special_counter = 8;

		{
			const TARGH_DATA shipData = { ElementPtr->collision_func };
			SetCustomShipData(StarShipPtr->RaceDescPtr, &shipData);
			ElementPtr->collision_func = dash_collision;
		}

		ProcessSound(SetAbsSoundIndex(
			StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);

		/*HELEMENT Beam;

		initialize_beam(ElementPtr, &Beam);
		if (Beam)
		{
			ELEMENT* BMissilePtr;
			LockElement(Beam, &BMissilePtr);

			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), BMissilePtr);

			UnlockElement(Beam);
			PutElement(Beam);
		}*/
	}
	if (StarShipPtr->special_counter > 1)
	{

		spawn_trail(ElementPtr);
	}
	if (StarShipPtr->special_counter == 1)
	{
		ZeroVelocityComponents(&ElementPtr->velocity);
		ElementPtr->collision_func =
			GetCustomShipData(StarShipPtr->RaceDescPtr)->collision_func;
	}
}

static void
targh_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;
	STATUS_FLAGS cur_status_flags;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	StarShipPtr->RaceDescPtr->characteristics.max_thrust = (StarShipPtr->RaceDescPtr->ship_info.energy_level * 3);

	cur_status_flags = StarShipPtr->cur_status_flags;

	if (StarShipPtr->special_counter > 1)
	{
		cur_status_flags &= ~(LEFT | RIGHT | WEAPON | THRUST);
	}
	StarShipPtr->cur_status_flags = cur_status_flags;
}

static void
uninit_targh(RACE_DESC* pRaceDesc)
{
	SetCustomShipData(pRaceDesc, NULL);
}

RACE_DESC*
init_targh (void)
{
	RACE_DESC *RaceDescPtr;

	targh_desc.postprocess_func = targh_postprocess;
	targh_desc.preprocess_func = targh_preprocess;
	targh_desc.uninit_func = uninit_targh;
	targh_desc.init_weapon_func = initialize_spit;
	targh_desc.cyborg_control.intelligence_func = targh_intelligence;

	RaceDescPtr = &targh_desc;

	return (RaceDescPtr);
}

