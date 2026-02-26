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
#include "boqui.h"
#include "resinst.h"

#include "uqm/globdata.h"
#include "libs/log.h"


#define MAX_CREW 20
#define MAX_ENERGY 24
#define ENERGY_REGENERATION 1
#define SPECIAL_ENERGY_COST MAX_ENERGY
#define ENERGY_WAIT 12
#define MAX_THRUST 36
#define THRUST_INCREMENT 6
#define TURN_WAIT 1
#define THRUST_WAIT 2
#define SPECIAL_WAIT 0

#define SHIP_MASS 4
#define MISSILE_SPEED DISPLAY_TO_WORLD (30)
#define MISSILE_LIFE 20

#define MISSILE_HITS 1
#define MISSILE_DAMAGE 1
#define MISSILE_OFFSET 3

#define POSTULE_SPEED DISPLAY_TO_WORLD (14)

#define BOQUI_OFFSET 20
#define WEAPON_ENERGY_COST 4
#define WEAPON_WAIT 2

#define LEVEL_COUNTER 34
#define MAX_PUMP 4
#define PUMPUP_SPEED DISPLAY_TO_WORLD (8)
#define PUMPUP_LIFE 12
#define PUMPUP_DAMAGE 4
#define MIN_PUMPITUDE_ANIMS 3
#define NUM_PUMP_ANIMS 5
#define REVERSE_DIR (BYTE)(1 << 7)

static RACE_DESC boqui_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE,
		26, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		BOQUI_RACE_STRINGS,
		BOQUI_ICON_MASK_PMAP_ANIM,
		BOQUI_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		0, /* Initial SoI radius */
		{ /* Known location (center of SoI) */
			0,0,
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
			BOQUI_BIG_MASK_PMAP_ANIM,
			BOQUI_MED_MASK_PMAP_ANIM,
			BOQUI_SML_MASK_PMAP_ANIM,
		},
		{
			SPU_BIG_MASK_PMAP_ANIM,
			SPU_MED_MASK_PMAP_ANIM,
			SPU_SML_MASK_PMAP_ANIM,
		},
		{
			GAS_BIG_MASK_PMAP_ANIM,
			GAS_MED_MASK_PMAP_ANIM,
			GAS_SML_MASK_PMAP_ANIM,
		},
		{
			BOQUI_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		BOQUI_VICTORY_SONG,
		BOQUI_SHIP_SOUNDS,
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		{ NULL, NULL, NULL },
		NULL, NULL
	},
	{
		0,
		(MISSILE_SPEED * MISSILE_LIFE),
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
boqui_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
						COUNT ConcernCounter)
{
	BYTE old_count;
	STARSHIP *StarShipPtr;
	EVALUATE_DESC *lpEvalDesc;
	BYTE in_gas_cloud = 0;
	
	GetElementStarShip (ShipPtr, &StarShipPtr);
	old_count = StarShipPtr->weapon_counter;
	
	// Don't spawn gas unless specifically told to.
	StarShipPtr->ship_input_state &= ~SPECIAL;
	
	// See if there is gas sticking to OUR ship.
	lpEvalDesc = &ObjectsOfConcern[ENEMY_WEAPON_INDEX];
	if (lpEvalDesc->ObjectPtr)
	{
		if (lpEvalDesc->ObjectPtr->mass_points == 0
			&& lpEvalDesc->which_turn <= 1)
			in_gas_cloud = 1;
	}
	
	// Now that we're done with the gas examinations, examine enemy ship.
	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
	
	// Actions towards enemy ship: 
	if (lpEvalDesc->ObjectPtr)
	{
#define STATIONARY_SPEED WORLD_TO_VELOCITY (DISPLAY_TO_WORLD(4)) // JMS_GFX
		SIZE dx, dy;
		
		GetCurrentVelocityComponents (&lpEvalDesc->ObjectPtr->velocity, &dx, &dy);
		
		// Chase the ship if it's within a reasonable distance and there's no gas sticking to OUR ship.
		if ((lpEvalDesc->which_turn < 20
			|| (long)dx * dx + (long)dy * dy <= (long)STATIONARY_SPEED * STATIONARY_SPEED)
			&& !in_gas_cloud)
			lpEvalDesc->MoveState = PURSUE;
		// Otherwise, entice.
		else
			lpEvalDesc->MoveState = ENTICE;
	}
	
	// Normal ship intelligence.
	ship_intelligence (ShipPtr, ObjectsOfConcern, ConcernCounter);
	
	if (lpEvalDesc->ObjectPtr)
	{	
		STARSHIP *EnemyStarShipPtr;
		GetElementStarShip (lpEvalDesc->ObjectPtr, &EnemyStarShipPtr);
		
		// If the enemy is very close, don't shoot him with the primary to avoid damage to self.
		// We shoot however, if the enemy ship has lazer or tries to shoot us.
		// The philosophy: Better to kill both than do nothing and die.
		if (StarShipPtr->ship_input_state & WEAPON && lpEvalDesc->which_turn < 8
			&& !(EnemyStarShipPtr->RaceDescPtr->ship_info.ship_flags & IMMEDIATE_WEAPON)
			&& !(EnemyStarShipPtr->ship_input_state & WEAPON)
			&& !(EnemyStarShipPtr->ship_input_state & SPECIAL) )
			StarShipPtr->ship_input_state &= ~WEAPON;
	}
	
	// Drop gas whenever the battery tops off and when we are far away from the enemy.
	if ((StarShipPtr->RaceDescPtr->ship_info.energy_level 
		 == StarShipPtr->RaceDescPtr->ship_info.max_energy)
		&& lpEvalDesc->which_turn > 12
		&& !in_gas_cloud)
		StarShipPtr->ship_input_state |= SPECIAL;
	
	// Consider dropping gas also when the enemy is in our sights.
	if (StarShipPtr->special_counter == 0)
	{
		BYTE old_input_state;
		old_input_state = StarShipPtr->ship_input_state;
		
		// The final decision of "to gas or not to gas" is made by evaluating a test weapon function.
		//StarShipPtr->RaceDescPtr->init_weapon_func = initialize_test_gas;
		ship_intelligence (ShipPtr, ObjectsOfConcern, ENEMY_SHIP_INDEX + 1);
		
		// Since we faked using primary weapon even though we really are gonna use special,
		// change the WEAPON button press to SPECIAL.
		if (StarShipPtr->ship_input_state & WEAPON)
		{
			StarShipPtr->ship_input_state &= ~WEAPON;
			StarShipPtr->ship_input_state |= SPECIAL;
		}
		
		StarShipPtr->ship_input_state = (unsigned char)(old_input_state | (StarShipPtr->ship_input_state & SPECIAL));
	}
	
	// Return the original stats.
	StarShipPtr->weapon_counter = old_count;
	//StarShipPtr->RaceDescPtr->init_weapon_func = initialize_spray;
}

static void
spu_preprocess(ELEMENT* ElementPtr)
{
	if (--ElementPtr->thrust_wait & 1)
	{
		COUNT frame_index;

		frame_index = GetFrameIndex(ElementPtr->current.image.frame);
		if (((ElementPtr->turn_wait & REVERSE_DIR)
			&& (frame_index % NUM_PUMP_ANIMS) != 0)
			|| (!(ElementPtr->turn_wait & REVERSE_DIR)
				&& ((frame_index + 1) % NUM_PUMP_ANIMS) == 0))
		{
			--frame_index;
			ElementPtr->turn_wait |= REVERSE_DIR;
		}
		else
		{
			++frame_index;
			ElementPtr->turn_wait &= ~REVERSE_DIR;
		}

		ElementPtr->next.image.frame = SetAbsFrameIndex(
			ElementPtr->current.image.frame, frame_index);

		ElementPtr->state_flags |= CHANGING;
	}
}

static COUNT initialize_speed_pump_up(ELEMENT* ShipPtr, HELEMENT PumpUpArray[]);

static void
spu_postprocess(ELEMENT* ElementPtr)
{
	if (ElementPtr->state_flags & APPEARING)
	{
		ZeroVelocityComponents(&ElementPtr->velocity);
	}
	else
	{
		HELEMENT hPumpUp;
		ELEMENT* EPtr;
		ELEMENT* ShipPtr;
		STARSHIP* StarShipPtr;

		GetElementStarShip(ElementPtr, &StarShipPtr);
		LockElement(StarShipPtr->hShip, &ShipPtr);
		initialize_speed_pump_up(ShipPtr, &hPumpUp);
		DeltaEnergy(ShipPtr, 0);
		UnlockElement(StarShipPtr->hShip);

		LockElement(hPumpUp, &EPtr);

		EPtr->current.image.frame = ElementPtr->current.image.frame;
		EPtr->turn_wait = ElementPtr->turn_wait;
		EPtr->thrust_wait = ElementPtr->thrust_wait;
		if (--EPtr->thrust_wait == 0)
		{
			if ((EPtr->turn_wait & ~REVERSE_DIR) < MAX_PUMP - 1)
			{
				++EPtr->turn_wait;
				EPtr->current.image.frame = SetRelFrameIndex(
					EPtr->current.image.frame, NUM_PUMP_ANIMS);
				ProcessSound(SetAbsSoundIndex(
					StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 0),
					EPtr);
			}
			EPtr->thrust_wait = LEVEL_COUNTER * ((EPtr->turn_wait & ~REVERSE_DIR) + 1);
		}

		//EPtr->mass_points = EPtr->hit_points =
		//	(PUMPUP_DAMAGE << (ElementPtr->turn_wait & ~REVERSE_DIR));
		SetElementStarShip(EPtr, StarShipPtr);
		if (EPtr->thrust_wait & 1)
		{
			COUNT animation_wait;
			if (animation_wait != 0) {
				--animation_wait;
			}
			else 
			{
				COUNT frame_index;

				frame_index = GetFrameIndex(EPtr->current.image.frame);
				if (((EPtr->turn_wait & REVERSE_DIR)
					&& (frame_index % NUM_PUMP_ANIMS) != 0)
					|| (!(EPtr->turn_wait & REVERSE_DIR)
						&& ((frame_index + 1) % NUM_PUMP_ANIMS) == 0))
				{
					--frame_index;
					EPtr->turn_wait |= REVERSE_DIR;
				}
				else
				{
					++frame_index;
					EPtr->turn_wait &= ~REVERSE_DIR;
				}

				EPtr->current.image.frame = SetAbsFrameIndex(
					EPtr->current.image.frame, frame_index);
				animation_wait = 2;
			}
		}

		if (StarShipPtr->cur_status_flags & StarShipPtr->old_status_flags
			& WEAPON)
		{
			StarShipPtr->weapon_counter = WEAPON_WAIT;
		}
		else
		{
			COUNT angle;

			EPtr->life_span = PUMPUP_LIFE;
			EPtr->preprocess_func = spu_preprocess;
			EPtr->postprocess_func = 0;
			EPtr->current.location.x = ElementPtr->current.location.x;
			EPtr->current.location.y = ElementPtr->current.location.y;

			angle = FACING_TO_ANGLE(StarShipPtr->ShipFacing);
			if ((ElementPtr->turn_wait & ~REVERSE_DIR) != 3) {
				SetVelocityComponents(&EPtr->velocity,
					COSINE(angle, WORLD_TO_VELOCITY((PUMPUP_SPEED << (ElementPtr->turn_wait & ~REVERSE_DIR)))),
					SINE(angle, WORLD_TO_VELOCITY((PUMPUP_SPEED << (ElementPtr->turn_wait & ~REVERSE_DIR)))));
			}
			else {
				SetVelocityComponents(&EPtr->velocity,
					COSINE(angle, WORLD_TO_VELOCITY((DISPLAY_TO_WORLD(6) << (ElementPtr->turn_wait & ~REVERSE_DIR)))),
					SINE(angle, WORLD_TO_VELOCITY((DISPLAY_TO_WORLD(6) << (ElementPtr->turn_wait & ~REVERSE_DIR)))));
			}

			ProcessSound(SetAbsSoundIndex(
				StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 2), EPtr);
		}

		UnlockElement(hPumpUp);
		PutElement(hPumpUp);

		SetPrimType(&(GLOBAL(DisplayArray))[ElementPtr->PrimIndex],
			NO_PRIM);
		ElementPtr->state_flags |= NONSOLID;
	}
}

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

static void
spu_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	RECT r;
	BYTE old_thrust_wait;
	HELEMENT hBlastElement;

	GetFrameRect(ElementPtr0->next.image.frame, &r);

	old_thrust_wait = ElementPtr0->thrust_wait;
	ElementPtr0->blast_offset = r.extent.width >> 1;
	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	ElementPtr0->thrust_wait = old_thrust_wait;

	if (hBlastElement)
	{
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);

		ElementPtr0->state_flags &= ~DISAPPEARING;
	}
}

static COUNT
initialize_speed_pump_up(ELEMENT* ShipPtr, HELEMENT PumpUpArray[])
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
	MissileBlock.pixoffs = 9;
	MissileBlock.speed = DISPLAY_TO_WORLD(BOQUI_OFFSET);
	MissileBlock.hit_points = PUMPUP_DAMAGE;
	MissileBlock.damage = PUMPUP_DAMAGE;
	MissileBlock.life = 2;
	MissileBlock.preprocess_func = 0;
	MissileBlock.blast_offs = 0;
	PumpUpArray[0] = initialize_missile(&MissileBlock);

	if (PumpUpArray[0])
	{
		ELEMENT* PumpUpPtr;

		LockElement(PumpUpArray[0], &PumpUpPtr);
		PumpUpPtr->postprocess_func = spu_postprocess;
		PumpUpPtr->collision_func = spu_collision;
		PumpUpPtr->thrust_wait = LEVEL_COUNTER;
		UnlockElement(PumpUpArray[0]);
	}

	return (1);
}

void
collision_blackhole(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	SIZE old_life = ElementPtr0->life_span;
	HELEMENT hBlastElement;

	if (ElementPtr1->state_flags & PLAYER_SHIP)
		if (elementsOfSamePlayer(ElementPtr0, ElementPtr1))
			ElementPtr0->mass_points = 1;
		else
			ElementPtr0->mass_points = 2;
	else {
		ElementPtr1->life_span = 0;
	}
	ElementPtr0->hit_points = 100;
	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	ElementPtr0->state_flags &= ~(DISAPPEARING | NONSOLID | COLLISION);
	ElementPtr0->life_span = NORMAL_LIFE;

	if (hBlastElement)
	{
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);
	}
}

static void
blackhole_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	SIZE RndBlackhole;
	SIZE oldRndBlackhole;

	//++StarShipPtr->special_counter;
	++ElementPtr->life_span;
	ZeroVelocityComponents(&ElementPtr->velocity);
RBH:
	RndBlackhole = NORMALIZE_FACING(TFB_Random());
	if (RndBlackhole < 1 || RndBlackhole > 10 || RndBlackhole == oldRndBlackhole)
		goto RBH;
	if (ElementPtr->thrust_wait == 0) {
		//ElementPtr->next.image.frame =
		//	IncFrameIndex(ElementPtr->current.image.frame);
		//if (GetFrameIndex(ElementPtr->next.image.frame) == 10)
		ElementPtr->next.image.frame =
			SetAbsFrameIndex(
				ElementPtr->next.image.frame, RndBlackhole
			);
		oldRndBlackhole = RndBlackhole;
		ElementPtr->thrust_wait = 3;
	}
	else {
		--ElementPtr->thrust_wait;
	}

	ElementPtr->state_flags |= CHANGING;
}

BOOLEAN
BlackholeCalculateGravity(ELEMENT* ElementPtr, STARSHIP* StarshipPtr) // Basically the same function as for the planet, only added a deletion on ship's death
{
	BOOLEAN retval, HasGravity;
	HELEMENT hTestElement, hSuccElement;

	retval = FALSE;
	HasGravity = (BOOLEAN)(CollidingElement(ElementPtr)
		&& GRAVITY_MASS(ElementPtr->mass_points + 1));
	for (hTestElement = GetHeadElement();
		hTestElement != 0; hTestElement = hSuccElement)
	{
		BOOLEAN TestHasGravity;
		ELEMENT* TestElementPtr;

		LockElement(hTestElement, &TestElementPtr);
		if (TestElementPtr->state_flags & PLAYER_SHIP
			&& elementsOfSamePlayer(ElementPtr, TestElementPtr)) {
			STARSHIP* ElementStarShipPtr;

			GetElementStarShip(TestElementPtr, &ElementStarShipPtr);
			if (ElementStarShipPtr->RaceDescPtr->ship_info.crew_level == 0) {
				ElementPtr->life_span = 0;
				ElementPtr->state_flags |= DISAPPEARING;
			}
		}
		if (TestElementPtr != ElementPtr
			&& CollidingElement(TestElementPtr)
			&& (TestHasGravity =
				GRAVITY_MASS(TestElementPtr->mass_points + 1)) != HasGravity)
		{
			COUNT abs_dx, abs_dy;
			SIZE dx, dy;

			if (!(ElementPtr->state_flags & PRE_PROCESS))
			{
				dx = ElementPtr->current.location.x
					- TestElementPtr->current.location.x;
				dy = ElementPtr->current.location.y
					- TestElementPtr->current.location.y;
			}
			else
			{
				dx = ElementPtr->next.location.x
					- TestElementPtr->next.location.x;
				dy = ElementPtr->next.location.y
					- TestElementPtr->next.location.y;
			}
#ifdef DEBUG_GRAVITY
			if (TestElementPtr->state_flags & PLAYER_SHIP)
			{
				log_add(log_Debug, "CalculateGravity:");
				log_add(log_Debug, "\tdx = %d, dy = %d", dx, dy);
			}
#endif /* DEBUG_GRAVITY */
			dx = WRAP_DELTA_X(dx);
			dy = WRAP_DELTA_Y(dy);
#ifdef DEBUG_GRAVITY
			if (TestElementPtr->state_flags & PLAYER_SHIP)
				log_add(log_Debug, "\twrap_dx = %d, wrap_dy = %d", dx, dy);
#endif /* DEBUG_GRAVITY */
			abs_dx = dx >= 0 ? dx : -dx;
			abs_dy = dy >= 0 ? dy : -dy;
			abs_dx = WORLD_TO_DISPLAY(abs_dx);
			abs_dy = WORLD_TO_DISPLAY(abs_dy);
#ifdef DEBUG_GRAVITY
			if (TestElementPtr->state_flags & PLAYER_SHIP)
				log_add(log_Debug, "\tdisplay_dx = %d, display_dy = %d",
					abs_dx, abs_dy);
#endif /* DEBUG_GRAVITY */
			if (abs_dx <= GRAVITY_THRESHOLD
				&& abs_dy <= GRAVITY_THRESHOLD)
			{
				DWORD dist_squared;

				dist_squared = (DWORD)(abs_dx * abs_dx)
					+ (DWORD)(abs_dy * abs_dy);
				if (dist_squared <= (DWORD)(GRAVITY_THRESHOLD
					* GRAVITY_THRESHOLD))
				{
#ifdef NEVER
					COUNT magnitude;

#define DIFUSE_GRAVITY 175
					dist_squared += (DWORD)abs_dx * (DIFUSE_GRAVITY << 1)
						+ (DWORD)abs_dy * (DIFUSE_GRAVITY << 1)
						+ ((DWORD)(DIFUSE_GRAVITY * DIFUSE_GRAVITY) << 1);
					if ((magnitude = (COUNT)((DWORD)(GRAVITY_THRESHOLD
						* GRAVITY_THRESHOLD) / dist_squared)) == 0)
						magnitude = 1;

#define MAX_MAGNITUDE 6
					else if (magnitude > MAX_MAGNITUDE)
						magnitude = MAX_MAGNITUDE;
					log_add(log_Debug, "magnitude = %u", magnitude);
#endif /* NEVER */

#ifdef DEBUG_GRAVITY
					if (TestElementPtr->state_flags & PLAYER_SHIP)
						log_add(log_Debug, "dist_squared = %lu", dist_squared);
#endif /* DEBUG_GRAVITY */
					if (TestHasGravity)
					{
						retval = TRUE;
						UnlockElement(hTestElement);
						break;
					}
					else
					{
						COUNT angle;

						angle = ARCTAN(dx, dy);
						DeltaVelocityComponents(&TestElementPtr->velocity,
							COSINE(angle, WORLD_TO_VELOCITY(1)),
							SINE(angle, WORLD_TO_VELOCITY(1)));
						if (TestElementPtr->state_flags & PLAYER_SHIP)
						{
							STARSHIP* StarShipPtr;

							GetElementStarShip(TestElementPtr, &StarShipPtr);
							StarShipPtr->cur_status_flags &= ~SHIP_AT_MAX_SPEED;
							StarShipPtr->cur_status_flags |= SHIP_IN_GRAVITY_WELL;
						}
					}
				}
			}
		}

		hSuccElement = GetSuccElement(TestElementPtr);
		UnlockElement(hTestElement);
	}

	return (retval);
}

static void
postule_postprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;
	GetElementStarShip(ElementPtr, &StarShipPtr);

	SIZE blackhole_x;
	SIZE blackhole_y;

	HELEMENT hPlanetElement;

	hPlanetElement = AllocElement();
	if (hPlanetElement)
	{
		ELEMENT* PlanetElementPtr;

		LockElement(hPlanetElement, &PlanetElementPtr);
		PlanetElementPtr->playerNr = ElementPtr->playerNr;
		PlanetElementPtr->hit_points = 100;
		PlanetElementPtr->state_flags = APPEARING | COLLISION;
		PlanetElementPtr->life_span = NORMAL_LIFE + 1;
		SetPrimType(&DisplayArray[PlanetElementPtr->PrimIndex], STAMP_PRIM);
		PlanetElementPtr->current.image.farray = StarShipPtr->RaceDescPtr->ship_data.special;
		PlanetElementPtr->current.image.frame =
			PlanetElementPtr->current.image.farray[0];
		PlanetElementPtr->collision_func = collision;
		PlanetElementPtr->postprocess_func =
			(void (*) (struct element* ElementPtr))BlackholeCalculateGravity;
		ZeroVelocityComponents(&PlanetElementPtr->velocity);
		//do
		//{
		PlanetElementPtr->current.location.x =
			blackhole_x = ElementPtr->current.location.x; //WRAP_X(DISPLAY_ALIGN_X(TFB_Random()));
		PlanetElementPtr->current.location.y =
			blackhole_y = ElementPtr->current.location.y; //WRAP_Y(DISPLAY_ALIGN_Y(TFB_Random()));;
		//} while (CalculateGravity(PlanetElementPtr)
		//	|| TimeSpaceMatterConflict(PlanetElementPtr));
		PlanetElementPtr->mass_points = PlanetElementPtr->hit_points;
		UnlockElement(hPlanetElement);

		PutElement(hPlanetElement);


		HELEMENT hBlackhole;

		hBlackhole = AllocElement();
		if (hBlackhole)
		{
			ELEMENT* BlackholePtr;

			LockElement(hBlackhole, &BlackholePtr);
			BlackholePtr->hit_points = 100;
			BlackholePtr->mass_points = 99;
			BlackholePtr->life_span = 2;
			BlackholePtr->playerNr = ElementPtr->playerNr;
			BlackholePtr->state_flags = APPEARING | FINITE_LIFE;
			SetPrimType(
				&GLOBAL(DisplayArray[BlackholePtr->PrimIndex]),
				STAMP_PRIM
			);
			BlackholePtr->current.location.x = blackhole_x;
			BlackholePtr->current.location.y = blackhole_y;
			BlackholePtr->current.image.farray =
				StarShipPtr->RaceDescPtr->ship_data.special;
			BlackholePtr->current.image.frame =
				SetAbsFrameIndex(
					StarShipPtr->RaceDescPtr->ship_data.special[0], 1
				);

			BlackholePtr->preprocess_func = blackhole_preprocess;
			BlackholePtr->collision_func = collision_blackhole;

			SetElementStarShip(BlackholePtr, StarShipPtr);
			UnlockElement(hBlackhole);

			InsertElement(hBlackhole, GetSuccElement(ElementPtr));
		}
	}
}

static void
postule_preprocess(ELEMENT* ElementPtr)
{
	STARSHIP* StarShipPtr;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	++StarShipPtr->special_counter;
	if (StarShipPtr->cur_status_flags & SPECIAL
		&& ElementPtr->thrust_wait == 8) {
			++StarShipPtr->energy_counter;
			ElementPtr->life_span = 9; /* keep it going while key pressed */
			//ElementPtr->thrust_wait = 8;
		
	}
	else
	{
		ZeroVelocityComponents(&ElementPtr->velocity);
		ElementPtr->next.image.frame = IncFrameIndex(ElementPtr->current.image.frame);
		
		--ElementPtr->thrust_wait;
		ElementPtr->state_flags |= NONSOLID;
	}
	if (ElementPtr->thrust_wait == 7) {
		ProcessSound(SetAbsSoundIndex // Spawn gas.
		(StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 3), ElementPtr);
	}
	if (ElementPtr->thrust_wait == 0) {
		ElementPtr->postprocess_func = postule_postprocess;
	}
	ElementPtr->state_flags |= CHANGING;
}

static void
postule_collision(ELEMENT* ElementPtr0, POINT* pPt0,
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

static void
initialize_postule(ELEMENT* ShipPtr)
{
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;
	HELEMENT hMissile;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.special;
	MissileBlock.face = NORMALIZE_FACING(StarShipPtr->ShipFacing
		+ ANGLE_TO_FACING(HALF_CIRCLE));
	MissileBlock.index = 11;
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = 16;
	MissileBlock.speed = POSTULE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = postule_preprocess;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	hMissile = initialize_missile(&MissileBlock);

	if (hMissile)
	{
		ELEMENT* BlackholePtr;

		LockElement(hMissile, &BlackholePtr);
		BlackholePtr->thrust_wait = 8;
		BlackholePtr->collision_func = postule_collision;
		UnlockElement(hMissile);
		SetElementStarShip(BlackholePtr, StarShipPtr);

		UnlockElement(hMissile);
		PutElement(hMissile);
	}
}

static void
blackhole_collision(ELEMENT* ElementPtr0, POINT* pPt0,
	ELEMENT* ElementPtr1, POINT* pPt1)
{
	STARSHIP* StarShipPtr;
	GetElementStarShip(ElementPtr0, &StarShipPtr);
	HELEMENT hBlastElement;

	if (ElementPtr1->state_flags & PLAYER_SHIP)
		ElementPtr0->mass_points = 3;
	else
		ElementPtr0->mass_points = 50;

	ElementPtr0->hit_points = 100;
	hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
	ElementPtr0->state_flags &= ~(DISAPPEARING | NONSOLID | COLLISION);
	ElementPtr0->life_span = NORMAL_LIFE;

	if (hBlastElement)
	{
		RemoveElement(hBlastElement);
		FreeElement(hBlastElement);
	}
}



// Gas spawning happens in postprocess, because  the game seems to like to put specials on the playing field
// in postprocess (I guess it has something to do with keeping the queue of elements in the right order.)
static void
boqui_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;
	
	GetElementStarShip (ElementPtr, &StarShipPtr);
	
	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->special_counter == 0
		&& StarShipPtr->RaceDescPtr->characteristics.special_wait <= 2
		&& DeltaEnergy (ElementPtr, -SPECIAL_ENERGY_COST))
	{
		initialize_postule(ElementPtr);
		++StarShipPtr->RaceDescPtr->characteristics.special_wait;
			ProcessSound(SetAbsSoundIndex // Spawn gas.
			(StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);


			//StarShipPtr->special_counter = SPECIAL_WAIT;
		
	}
}

static void
boqui_preprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;
	
	GetElementStarShip (ElementPtr, &StarShipPtr);
}

RACE_DESC*
init_boqui (void)
{
	RACE_DESC *RaceDescPtr;
	
		boqui_desc.preprocess_func = boqui_preprocess;
		boqui_desc.postprocess_func = boqui_postprocess;
		boqui_desc.init_weapon_func = initialize_speed_pump_up;
		boqui_desc.cyborg_control.intelligence_func = boqui_intelligence;
		RaceDescPtr = &boqui_desc;
	
	return (RaceDescPtr);
}
