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
#include "ompha.h"
#include "resinst.h"

#include "uqm/globdata.h"
#include "libs/mathlib.h"

// Core characteristics
#define MAX_CREW 30
#define MAX_ENERGY 24
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 5
#define MAX_THRUST 20
#define THRUST_INCREMENT 3
#define THRUST_WAIT 0
#define TURN_WAIT 5
#define SHIP_MASS 8

// Forward gun
#define WEAPON_ENERGY_COST 6
#define WEAPON_WAIT 8
#define OMPHA_FORWARD_OFFSET 16
#define MISSILE_SPEED DISPLAY_TO_WORLD (30)
#define MISSILE_LIFE 12
#define MISSILE_HITS 2
#define MISSILE_DAMAGE 3
#define MISSILE_OFFSET 1
#define MISSILE_RANGE (MISSILE_SPEED * MISSILE_LIFE)
		/* This is for the cyborg only. */

// Secondary
#define SPECIAL_ENERGY_COST 12
#define SPECIAL_WAIT 7
#define OMPHA_REAR_OFFSET 20
#define DISCRIMINATOR_SPEED DISPLAY_TO_WORLD (8)
#define DISCRIMINATOR_LIFE 30
#define DISCRIMINATOR_HITS 1
#define DISCRIMINATOR_DAMAGE 2
#define DISCRIMINATOR_OFFSET 4
#define TRACK_WAIT 1

static RACE_DESC ompha_desc =
{
	{ /* SHIP_INFO */
		FIRES_RIGHT | FIRES_LEFT | NO_ION_TRAIL, // NO_ION_TRAIL not needed here no more but can be used in future ships:)
		22, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		OMPHA_RACE_STRINGS,
		OMPHA_ICON_MASK_PMAP_ANIM,
		OMPHA_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		1000 / SPHERE_RADIUS_INCREMENT * 2, /* Initial SoI radius */
		{ /* Known location (center of SoI) */
			2549, 3600,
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
			OMPHA_BIG_MASK_PMAP_ANIM,
			OMPHA_MED_MASK_PMAP_ANIM,
			OMPHA_SML_MASK_PMAP_ANIM,
		},
		{
			MISSILE_BIG_MASK_PMAP_ANIM,
			MISSILE_MED_MASK_PMAP_ANIM,
			MISSILE_SML_MASK_PMAP_ANIM,
		},
		{
			LESSOMPHA_BIG_MASK_PMAP_ANIM,
			LESSOMPHA_MED_MASK_PMAP_ANIM,
			LESSOMPHA_SML_MASK_PMAP_ANIM,
		},
		{
			OMPHA_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		OMPHA_VICTORY_SONG,
		OMPHA_SHIP_SOUNDS,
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

static void
pod_preprocess(ELEMENT* ElementPtr)
{
	if (ElementPtr->turn_wait > 0)
		--ElementPtr->turn_wait;
	else
	{
		if (GetFrameIndex(ElementPtr->current.image.frame) < 15) {
			ElementPtr->next.image.frame =
				IncFrameIndex(ElementPtr->current.image.frame);
			ElementPtr->state_flags |= CHANGING;
		}
		else {
			ElementPtr->next.image.frame =
				SetAbsFrameIndex(ElementPtr->next.image.frame,
					0);
			ElementPtr->state_flags |= CHANGING;
		}

		ElementPtr->turn_wait = ElementPtr->next_turn;
	}
}

static void
pod_death_preprocess(ELEMENT* ElementPtr)
{
	if (ElementPtr->turn_wait > 0)
		--ElementPtr->turn_wait;
	else
	{
		if (GetFrameIndex(ElementPtr->current.image.frame) < 15) {
			ElementPtr->next.image.frame =
				SetAbsFrameIndex(ElementPtr->next.image.frame,
					16);
			ElementPtr->state_flags |= CHANGING;
		}
		else {
			ElementPtr->next.image.frame =
				IncFrameIndex(ElementPtr->current.image.frame);

			ElementPtr->state_flags |= CHANGING;
		}

		ElementPtr->turn_wait = ElementPtr->next_turn;
	}
}

static void
pod_death(ELEMENT* ElementPtr)
{

	ElementPtr->state_flags &= ~DISAPPEARING;
	ElementPtr->state_flags |= NONSOLID | FINITE_LIFE;
	ElementPtr->life_span = 3;

	{
		ElementPtr->preprocess_func = pod_death_preprocess;
	}


	ElementPtr->death_func = NULL;
	ElementPtr->collision_func = NULL;

	ElementPtr->turn_wait = ElementPtr->next_turn = 0;
}

void
spawn_pod(ELEMENT* ElementPtr)
{
	HELEMENT hPodElement;
	if ((hPodElement = AllocElement()) != 0)
	{
		COUNT angle;
		ELEMENT* PodElementPtr;
		STARSHIP* StarShipPtr;

		ElementPtr->state_flags |= DEFY_PHYSICS;

		PutElement(hPodElement);
		LockElement(hPodElement, &PodElementPtr);
		PodElementPtr->hit_points = 1;
		PodElementPtr->mass_points = 3;
		PodElementPtr->thrust_wait = 0;
		PodElementPtr->playerNr = ElementPtr->playerNr;
		PodElementPtr->state_flags = APPEARING;
		PodElementPtr->life_span = NORMAL_LIFE;
		SetPrimType(&(GLOBAL(DisplayArray))[PodElementPtr->PrimIndex],
			STAMP_PRIM);
		{
			PodElementPtr->preprocess_func = pod_preprocess;
			PodElementPtr->postprocess_func = NULL;
			PodElementPtr->collision_func = collision;
			PodElementPtr->death_func = pod_death;
		}

		GetElementStarShip(ElementPtr, &StarShipPtr);
		angle = FACING_TO_ANGLE(StarShipPtr->ShipFacing) + HALF_CIRCLE;
		PodElementPtr->current.location.x = ElementPtr->next.location.x
			+ COSINE(angle, DISPLAY_TO_WORLD(16 + 18));
		PodElementPtr->current.location.y = ElementPtr->next.location.y
			+ SINE(angle, DISPLAY_TO_WORLD(16 + 18));
		PodElementPtr->current.image.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
		PodElementPtr->current.image.frame = SetAbsFrameIndex(StarShipPtr->RaceDescPtr->ship_data.weapon[0],
			NORMALIZE_FACING(angle));

		SetVelocityVector(&PodElementPtr->velocity,
			40, NORMALIZE_FACING(ANGLE_TO_FACING(angle)));

		SetElementStarShip(PodElementPtr, StarShipPtr);

		UnlockElement(hPodElement);
	}
}

static void
ompha_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	STARSHIP *StarShipPtr;
	EVALUATE_DESC *lpEvalDesc;

	ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);

	GetElementStarShip (ShipPtr, &StarShipPtr);
	StarShipPtr->ship_input_state &= ~SPECIAL;
	StarShipPtr->ship_input_state &= ~THRUST;

	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
	if (StarShipPtr->special_counter == 0
			&& lpEvalDesc->ObjectPtr
			&& lpEvalDesc->which_turn <= 24)
	{
		COUNT travel_facing, direction_facing;
		SIZE delta_x, delta_y;

		travel_facing = NORMALIZE_FACING (
				ANGLE_TO_FACING (GetVelocityTravelAngle (&ShipPtr->velocity)
				+ HALF_CIRCLE)
				);
		delta_x = lpEvalDesc->ObjectPtr->current.location.x
				- ShipPtr->current.location.x;
		delta_y = lpEvalDesc->ObjectPtr->current.location.y
				- ShipPtr->current.location.y;
		direction_facing = NORMALIZE_FACING (
				ANGLE_TO_FACING (ARCTAN (delta_x, delta_y))
				);

		if (NORMALIZE_FACING (direction_facing
				- (StarShipPtr->ShipFacing + ANGLE_TO_FACING (HALF_CIRCLE))
				+ ANGLE_TO_FACING (QUADRANT))
				<= ANGLE_TO_FACING (HALF_CIRCLE)
				&& (lpEvalDesc->which_turn <= 8
				|| NORMALIZE_FACING (direction_facing
				+ ANGLE_TO_FACING (QUADRANT)
				- ANGLE_TO_FACING (GetVelocityTravelAngle (
						&lpEvalDesc->ObjectPtr->velocity
						))
				+ ANGLE_TO_FACING (QUADRANT))
				<= ANGLE_TO_FACING (QUADRANT))
				&& (!(StarShipPtr->cur_status_flags &
				(SHIP_BEYOND_MAX_SPEED | SHIP_IN_GRAVITY_WELL))
				|| NORMALIZE_FACING (direction_facing
				- travel_facing + ANGLE_TO_FACING (QUADRANT))
				<= ANGLE_TO_FACING (HALF_CIRCLE))
			&& StarShipPtr->RaceDescPtr->ship_info.energy_level > (WEAPON_ENERGY_COST + 3)
			&& lpEvalDesc->MoveState == ENTICE
			&& (lpEvalDesc->which_turn >= 4))
			StarShipPtr->ship_input_state |= SPECIAL;

		if (StarShipPtr->special_counter == 0
			&& StarShipPtr->RaceDescPtr->ship_info.energy_level > 18
			//&& StarShipPtr->RaceDescPtr->ship_info.crew_level < 20
			&& StarShipPtr->RaceDescPtr->ship_info.max_crew != 20
			&& lpEvalDesc->MoveState == ENTICE || lpEvalDesc->MoveState == AVOID)
		{
			StarShipPtr->ship_input_state |= THRUST | SPECIAL;
		}

	}
}

static void
spawn_blazer_trail(ELEMENT* ElementPtr)
{
#define START_BLAZER_COLOR BUILD_COLOR (MAKE_RGB15 (0x00, 0x15, 0x1F), 0x7a)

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
			SetPrimColor(&DisplayArray[TrailElementPtr->PrimIndex], START_BLAZER_COLOR);
			TrailElementPtr->current.image.frame = ElementPtr->current.image.frame;
			TrailElementPtr->current.image.farray = ElementPtr->current.image.farray;
			TrailElementPtr->current.location = ElementPtr->current.location;
			TrailElementPtr->death_func = spawn_blazer_trail;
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

		if (StarShipPtr->RaceDescPtr->ship_info.max_crew > 20) {
			static const Color colorTab[] =
			{
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x11, 0x1F), 0x7b),
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x0E, 0x1F), 0x7c),
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x0A, 0x1F), 0x7d),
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
		else if (StarShipPtr->RaceDescPtr->ship_info.max_crew >= 10) {
		
			static const Color colorTab[] =
			{
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x11, 0x1F), 0x7b),
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x0E, 0x1F), 0x7c),
			BUILD_COLOR(MAKE_RGB15_INIT(0x00, 0x0A, 0x1F), 0x7d),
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
}

static void
standard_missile_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	HELEMENT hBlastElement;

	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	if (hBlastElement)
	{
		ELEMENT* BlastElementPtr;

		LockElement(hBlastElement, &BlastElementPtr);
		BlastElementPtr->life_span = 6;
		BlastElementPtr->turn_wait = BlastElementPtr->next_turn = 0;

		BlastElementPtr->current.image.farray = ElementPtr0->next.image.farray;
		BlastElementPtr->current.image.frame =
			SetAbsFrameIndex(BlastElementPtr->current.image.farray[0],
				35);

		UnlockElement(hBlastElement);
	}
}

static COUNT
initialize_standard_missile (ELEMENT *ShipPtr, HELEMENT MissileArray[])
{
	SIZE offs_x, offs_y;
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;
	COUNT CountMissiles;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.weapon;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = OMPHA_FORWARD_OFFSET;
	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = NULL;
	MissileBlock.blast_offs = MISSILE_OFFSET;


	if (StarShipPtr->RaceDescPtr->ship_info.max_crew != 10) {

		MissileBlock.face = MissileBlock.index =
			NORMALIZE_FACING(StarShipPtr->ShipFacing
				+ ANGLE_TO_FACING(QUADRANT));

		MissileBlock.index = MissileBlock.index + 19;

		offs_x = SINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));
		offs_y = -COSINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));

		MissileBlock.cx = ShipPtr->next.location.x + offs_x;
		MissileBlock.cy = ShipPtr->next.location.y + offs_y;
		MissileArray[0] = initialize_missile(&MissileBlock);

		if (MissileArray[0])
		{
			ELEMENT* MissilePtr;

			LockElement(MissileArray[0], &MissilePtr);
			MissilePtr->collision_func = standard_missile_collision;
			UnlockElement(MissileArray[0]);
		}

		MissileBlock.face = MissileBlock.index =
			NORMALIZE_FACING(StarShipPtr->ShipFacing
				- ANGLE_TO_FACING(QUADRANT));

		MissileBlock.index = MissileBlock.index + 19;

		offs_x = SINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));
		offs_y = -COSINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));

		MissileBlock.cx = ShipPtr->next.location.x - offs_x;
		MissileBlock.cy = ShipPtr->next.location.y - offs_y;
		MissileArray[1] = initialize_missile(&MissileBlock);

		if (MissileArray[1])
		{
			ELEMENT* MissilePtr;

			LockElement(MissileArray[1], &MissilePtr);
			MissilePtr->collision_func = standard_missile_collision;
			UnlockElement(MissileArray[1]);
		}

		CountMissiles = 2;

		if (StarShipPtr->RaceDescPtr->ship_info.max_crew > 10) {

			MissileBlock.cx = ShipPtr->next.location.x;
			MissileBlock.cy = ShipPtr->next.location.y;

			MissileBlock.face = MissileBlock.index =
				NORMALIZE_FACING(StarShipPtr->ShipFacing
					+ ANGLE_TO_FACING(QUADRANT));;

			MissileBlock.index = MissileBlock.index + 19;
			MissileArray[2] = initialize_missile(&MissileBlock);
			if (MissileArray[2])
			{
				ELEMENT* MissilePtr;

				LockElement(MissileArray[2], &MissilePtr);
				MissilePtr->collision_func = standard_missile_collision;
				UnlockElement(MissileArray[2]);
			}

			MissileBlock.face = MissileBlock.index =
				NORMALIZE_FACING(StarShipPtr->ShipFacing
					- ANGLE_TO_FACING(QUADRANT));;

			MissileBlock.index = MissileBlock.index + 19;
			MissileArray[3] = initialize_missile(&MissileBlock);

			if (MissileArray[3])
			{
				ELEMENT* MissilePtr;

				LockElement(MissileArray[3], &MissilePtr);
				MissilePtr->collision_func = standard_missile_collision;
				UnlockElement(MissileArray[3]);
			}

			CountMissiles = 4;

			if (StarShipPtr->RaceDescPtr->ship_info.max_crew > 20) {

				MissileBlock.face = MissileBlock.index =
					NORMALIZE_FACING(StarShipPtr->ShipFacing
						+ ANGLE_TO_FACING(QUADRANT));

				MissileBlock.index = MissileBlock.index + 19;

				offs_x = -SINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));
				offs_y = COSINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));

				MissileBlock.cx = ShipPtr->next.location.x + offs_x;
				MissileBlock.cy = ShipPtr->next.location.y + offs_y;
				MissileArray[4] = initialize_missile(&MissileBlock);

				if (MissileArray[4])
				{
					ELEMENT* MissilePtr;

					LockElement(MissileArray[4], &MissilePtr);
					MissilePtr->collision_func = standard_missile_collision;
					UnlockElement(MissileArray[4]);
				}

				MissileBlock.face = MissileBlock.index =
					NORMALIZE_FACING(StarShipPtr->ShipFacing
						- ANGLE_TO_FACING(QUADRANT));

				MissileBlock.index = MissileBlock.index + 19;

				offs_x = -SINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));
				offs_y = COSINE(FACING_TO_ANGLE(MissileBlock.face), DISPLAY_TO_WORLD(16));

				MissileBlock.cx = ShipPtr->next.location.x - offs_x;
				MissileBlock.cy = ShipPtr->next.location.y - offs_y;
				MissileArray[5] = initialize_missile(&MissileBlock);

				if (MissileArray[5])
				{
					ELEMENT* MissilePtr;

					LockElement(MissileArray[5], &MissilePtr);
					MissilePtr->collision_func = standard_missile_collision;
					UnlockElement(MissileArray[5]);
				}
				CountMissiles = 6;
			}
		}
	}
	else {
	CountMissiles = 2;

		MissileBlock.cx = ShipPtr->next.location.x;
		MissileBlock.cy = ShipPtr->next.location.y;

		MissileBlock.face = MissileBlock.index =
			NORMALIZE_FACING(StarShipPtr->ShipFacing
				+ ANGLE_TO_FACING(QUADRANT));;

		MissileBlock.index = MissileBlock.index + 19;
		MissileArray[0] = initialize_missile(&MissileBlock);
		if (MissileArray[0])
		{
			ELEMENT* MissilePtr;

			LockElement(MissileArray[0], &MissilePtr);
			MissilePtr->collision_func = standard_missile_collision;
			UnlockElement(MissileArray[0]);
		}

		MissileBlock.face = MissileBlock.index =
			NORMALIZE_FACING(StarShipPtr->ShipFacing
				- ANGLE_TO_FACING(QUADRANT));;

		MissileBlock.index = MissileBlock.index + 19;
		MissileArray[1] = initialize_missile(&MissileBlock);

		if (MissileArray[1])
		{
			ELEMENT* MissilePtr;

			LockElement(MissileArray[1], &MissilePtr);
			MissilePtr->collision_func = standard_missile_collision;
			UnlockElement(MissileArray[1]);
		}
	}

	return (CountMissiles);
}

static void
ompha_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);


}

static void
ompha_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);

	if (StarShipPtr->RaceDescPtr->ship_info.max_crew == 10) {

		if (GetFrameIndex(ElementPtr->current.image.frame) < 16) {
			ElementPtr->next.image.frame =
				SetAbsFrameIndex(ElementPtr->next.image.frame,
					GetFrameIndex(ElementPtr->current.image.frame) + 16);
			ElementPtr->state_flags |= CHANGING;
		}
	}

	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& !(StarShipPtr->cur_status_flags & THRUST)
		&& StarShipPtr->special_counter == 0
		&& DeltaEnergy(ElementPtr, -1))
	{
		StarShipPtr->special_counter = 3;
	}

	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->special_counter > 0)
	{
		ZeroVelocityComponents(&ElementPtr->velocity);
	}

	if (ElementPtr->thrust_wait)
		--ElementPtr->thrust_wait;
	else if (StarShipPtr->special_counter == 0)
	{
		STATUS_FLAGS thrust_status;

		thrust_status = inertial_thrust(ElementPtr);
		StarShipPtr->cur_status_flags &=
			~(SHIP_AT_MAX_SPEED
				| SHIP_BEYOND_MAX_SPEED
				| SHIP_IN_GRAVITY_WELL);
		StarShipPtr->cur_status_flags |= thrust_status;

		ElementPtr->thrust_wait = StarShipPtr->RaceDescPtr->characteristics.thrust_wait;
		spawn_blazer_trail(ElementPtr);
	}

	if (!(ElementPtr->state_flags & APPEARING))
	{
		if ((StarShipPtr->cur_status_flags & SPECIAL)
			&& (StarShipPtr->cur_status_flags & THRUST))
		{
			if (StarShipPtr->RaceDescPtr->ship_info.max_crew != 10) {
				/* Either we transform or text will flash */
				if (DeltaEnergy(ElementPtr, -18))
				{
					if (ElementPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.ship)
					{
						ElementPtr->next.image.farray =
							StarShipPtr->RaceDescPtr->ship_data.special;
						ElementPtr->next.image.frame =
							SetEquFrameIndex(ElementPtr->next.image.farray[0],
								ElementPtr->next.image.frame);
						ElementPtr->state_flags |= CHANGING;
						StarShipPtr->RaceDescPtr->characteristics.max_thrust = 34;
						StarShipPtr->RaceDescPtr->ship_info.max_crew = 20;
						SetVelocityVector(&ElementPtr->velocity,
							34, StarShipPtr->ShipFacing);
						if (StarShipPtr->RaceDescPtr->ship_info.crew_level > 20) {
							DeltaCrew(ElementPtr, -(StarShipPtr->RaceDescPtr->ship_info.crew_level - 20));
						}
						spawn_pod(ElementPtr);
					}
					else if (StarShipPtr->RaceDescPtr->ship_info.max_crew == 20)
					{
						StarShipPtr->RaceDescPtr->ship_data.special_rsc[0] = EVENLESSOMPHA_BIG_MASK_PMAP_ANIM;
						StarShipPtr->RaceDescPtr->ship_data.special_rsc[1] = EVENLESSOMPHA_MED_MASK_PMAP_ANIM;
						StarShipPtr->RaceDescPtr->ship_data.special_rsc[2] = EVENLESSOMPHA_SML_MASK_PMAP_ANIM;

						load_animation(StarShipPtr->RaceDescPtr->ship_data.special,		// Can be useful later! Used to change textures of special by loading another .ani
							StarShipPtr->RaceDescPtr->ship_data.special_rsc[0],
							StarShipPtr->RaceDescPtr->ship_data.special_rsc[1],
							StarShipPtr->RaceDescPtr->ship_data.special_rsc[2]);		// One downside: can lag a game a little. (Should be checked on synthronization issues in pvp!)

						ElementPtr->next.image.farray =
							StarShipPtr->RaceDescPtr->ship_data.special;
						ElementPtr->next.image.frame =
							SetEquFrameIndex(ElementPtr->next.image.farray[0],
								ElementPtr->next.image.frame);
						ElementPtr->state_flags |= CHANGING;
						StarShipPtr->RaceDescPtr->characteristics.max_thrust = 40;
						StarShipPtr->RaceDescPtr->characteristics.weapon_wait = 3;
						StarShipPtr->RaceDescPtr->characteristics.weapon_energy_cost = 4;
						StarShipPtr->RaceDescPtr->ship_info.max_crew = 10;
						SetVelocityVector(&ElementPtr->velocity,
							40, StarShipPtr->ShipFacing);
						if (StarShipPtr->RaceDescPtr->ship_info.crew_level > 10) {
							DeltaCrew(ElementPtr, -(StarShipPtr->RaceDescPtr->ship_info.crew_level - 10));
						}
						spawn_pod(ElementPtr);
					}
				}
			}
		}
	}



}


RACE_DESC*
init_ompha (void)
{
	RACE_DESC *RaceDescPtr;

	ompha_desc.preprocess_func = ompha_preprocess;
	ompha_desc.postprocess_func = ompha_postprocess;
	ompha_desc.init_weapon_func = initialize_standard_missile;
	ompha_desc.cyborg_control.intelligence_func = ompha_intelligence;

	RaceDescPtr = &ompha_desc;

	return (RaceDescPtr);
}
