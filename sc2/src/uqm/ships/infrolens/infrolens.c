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
#include "infrolens.h"
#include "resinst.h"
#include "uqm/tactrans.h"


#include "uqm/colors.h"
#include "uqm/globdata.h"

// Core characteristics
#define MAX_CREW 28
#define MAX_ENERGY 34
#define ENERGY_REGENERATION 1
#define ENERGY_WAIT 4
#define MAX_THRUST 38
#define THRUST_INCREMENT 8
#define TURN_WAIT 3
#define THRUST_WAIT 4
#define SHIP_MASS 6

// Buzzsaw
#define WEAPON_ENERGY_COST 6
#define WEAPON_WAIT 4
#define MISSILE_OFFSET 9
#define INFROLENS_OFFSET 28
#define MISSILE_SPEED DISPLAY_TO_WORLD (18)
#define MISSILE_LIFE 10
#define MISSILE_HITS 10
#define MISSILE_DAMAGE 4
#define SAW_RATE 0
#define MAX_SAWS 8
#define ACTIVATE_RANGE 224
		/* Originally SPACE_WIDTH - the distance within which
		 * stationary sawblades will home */
#define TRACK_WAIT 4
#define FRAGMENT_SPEED MISSILE_SPEED
#define FRAGMENT_LIFE 10
#define FRAGMENT_RANGE (FRAGMENT_LIFE * FRAGMENT_SPEED)

// F.R.I.E.D.
#define GAS_OFFSET 2
#define GAS_SPEED 16
#define GAS_RATE 2 /* Controls animation of the gas cloud decay - the decay
                    * animation advances one frame every GAS_RATE frames. */
#define GAS_HITS 100
#define GAS_DAMAGE 3
#define GAS_ALT_DAMAGE 50
#define NUM_GAS_CLOUDS 16

#define SPECIAL_ENERGY_COST 22
#define SPECIAL_WAIT 20
#define STUNBALL_SPEED DISPLAY_TO_WORLD (16) // JMS_GFX
#define STUNBALL_LIFE 11
#define STUNBALL_HITS 10
#define STUNBALL_DAMAGE 0
#define STUNBALL_START_OFFSET 0 // JMS_GFX
#define STUNBALL_BLAST_OFFSET 4 // JMS_GFX
#define SHOCKWAVE_RANGE_MID 85 // JMS_GFX
#define SHOCKWAVE_RANGE_END 125 // JMS_GFX
#define FULL_STUN_DURATION 200
#define PARTIAL_STUN_DURATION 200

#define ION_LIFE 1
#define START_ION_COLOR BUILD_COLOR (MAKE_RGB15 (0x1F, 0x1C, 0x00), 0x78)

static RACE_DESC infrolens_desc =
{
	{ /* SHIP_INFO */
		FIRES_FORE,
		22, /* Super Melee cost */
		MAX_CREW, MAX_CREW,
		MAX_ENERGY, MAX_ENERGY,
		INFROLENS_RACE_STRINGS,
		INFROLENS_ICON_MASK_PMAP_ANIM,
		INFROLENS_MICON_MASK_PMAP_ANIM,
		NULL, NULL, NULL
	},
	{ /* FLEET_STUFF */
		2666 / SPHERE_RADIUS_INCREMENT * 2, /* Initial SoI radius */
		{ /* Known location (center of SoI) */
			6000, 6250,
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
			INFROLENS_BIG_MASK_PMAP_ANIM,
			INFROLENS_MED_MASK_PMAP_ANIM,
			INFROLENS_SML_MASK_PMAP_ANIM,
		},
		{
			FIRE_BIG_MASK_PMAP_ANIM,
			FIRE_MED_MASK_PMAP_ANIM,
			FIRE_SML_MASK_PMAP_ANIM,
		},
		{
			AURA_BIG_MASK_PMAP_ANIM,
			AURA_MED_MASK_PMAP_ANIM,
			AURA_SML_MASK_PMAP_ANIM,
		},
		{
			INFROLENS_CAPTAIN_MASK_PMAP_ANIM,
			NULL, NULL, NULL, NULL, NULL
		},
		INFROLENS_VICTORY_SONG,
		INFROLENS_SHIP_SOUNDS,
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
	(UNINIT_FUNC *) NULL,
	(PREPROCESS_FUNC *) NULL,
	(POSTPROCESS_FUNC *) NULL,
	(INIT_WEAPON_FUNC *) NULL,
	0,
	0, /* CodeRef */
};




static void
fire_preprocess(ELEMENT* ElementPtr)
{
	/* Originally, this table also contained the now commented out
	 * entries. It then used some if statements to skip over these.
	 * The current behaviour is the same as the old behavior.
	 */
	static const Color colorTable[] =
	{
		BUILD_COLOR(MAKE_RGB15_INIT(0x1F, 0x15, 0x00), 0x7a),
		BUILD_COLOR (MAKE_RGB15_INIT (0x1F, 0x11, 0x00), 0x7b),
	};
	const size_t colorTabCount = sizeof colorTable / sizeof colorTable[0];

	ElementPtr->colorCycleIndex++;
	ElementPtr->next.image.frame =
		IncFrameIndex(ElementPtr->current.image.frame);
	if (ElementPtr->colorCycleIndex != colorTabCount)
	{
		ElementPtr->life_span = ElementPtr->thrust_wait;

		SetPrimColor(&(GLOBAL(DisplayArray))[ElementPtr->PrimIndex],
			colorTable[ElementPtr->colorCycleIndex]);

		ElementPtr->state_flags &= ~DISAPPEARING;
		ElementPtr->state_flags |= CHANGING;
	}
}

static void
spawn_fire_trail(ELEMENT* ElementPtr, STARSHIP* StarShipPtr,
	COUNT facing)
{
	HELEMENT hIonElement;

	hIonElement = AllocElement();
	if (hIonElement)
	{
		COUNT angle;
		ELEMENT* IonElementPtr;

		angle = FACING_TO_ANGLE(facing) + HALF_CIRCLE;

		InsertElement(hIonElement, GetHeadElement());
		LockElement(hIonElement, &IonElementPtr);
		IonElementPtr->playerNr = NEUTRAL_PLAYER_NUM;
		IonElementPtr->state_flags = APPEARING | FINITE_LIFE | NONSOLID;
		IonElementPtr->thrust_wait = ION_LIFE;
		IonElementPtr->life_span = IonElementPtr->thrust_wait;
		// When the element "dies", in the death_func
		// 'cycle_ion_trail', it is given new life a number of
		// times, by setting life_span to thrust_wait.
		SetPrimType(&DisplayArray[IonElementPtr->PrimIndex], STAMP_PRIM);
		SetPrimColor(&DisplayArray[IonElementPtr->PrimIndex], START_ION_COLOR);
		IonElementPtr->current.image.frame = SetAbsFrameIndex(ElementPtr->current.image.frame, 1);
		IonElementPtr->current.image.farray = ElementPtr->current.image.farray;
		IonElementPtr->colorCycleIndex = 0;
		IonElementPtr->current.location = ElementPtr->current.location;
		IonElementPtr->death_func = fire_preprocess;

		//SetElementStarShip(IonElementPtr, StarShipPtr);

		{
			/* normally done during preprocess, but because
			 * object is being inserted at head rather than
			 * appended after tail it may never get preprocessed.
			 */
			IonElementPtr->next = IonElementPtr->current;
			--IonElementPtr->life_span;
			IonElementPtr->state_flags |= PRE_PROCESS;
		}

		UnlockElement(hIonElement);
	}
}

static void
missile_preprocess(ELEMENT* ElementPtr)
{
	ELEMENT* ShipPtr;
	STARSHIP* StarShipPtr;
	COUNT facing;

	GetElementStarShip(ElementPtr, &StarShipPtr);
	LockElement(StarShipPtr->hShip, &ShipPtr);
	facing = StarShipPtr->ShipFacing;
	spawn_fire_trail(ElementPtr, StarShipPtr, facing);

	UnlockElement(StarShipPtr->hShip);
}

static COUNT
initialize_dragon_fury(ELEMENT* ShipPtr, HELEMENT MissileArray[])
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
	MissileBlock.pixoffs = INFROLENS_OFFSET;
	MissileBlock.speed = MISSILE_SPEED;
	MissileBlock.hit_points = MISSILE_HITS;
	MissileBlock.damage = MISSILE_DAMAGE;
	MissileBlock.life = MISSILE_LIFE;
	MissileBlock.preprocess_func = missile_preprocess;
	MissileBlock.blast_offs = MISSILE_OFFSET;
	MissileArray[0] = initialize_missile(&MissileBlock);

	return (1);
}

static void
animate(ELEMENT* ElementPtr)
{
	ElementPtr->next.image.frame = IncFrameIndex(ElementPtr->current.image.frame);
	ElementPtr->state_flags |= CHANGING;
}

// Big credit to p6014 for this one:

// Stunner status effect.
static void
stun(ELEMENT* ElementPtr)
{
	if (ElementPtr->hTarget == 0)
	{
		ElementPtr->life_span = 0;
		ElementPtr->state_flags |= DISAPPEARING;
	}
	else
	{
		ELEMENT* eptr;

		LockElement(ElementPtr->hTarget, &eptr);

		ElementPtr->next.location = eptr->next.location;

		if (ElementPtr->turn_wait)
		{
			HELEMENT hEffect;
			STARSHIP* StarShipPtr;
			COUNT firstStunFrame;

			firstStunFrame = 11;


			ElementPtr->next.image.frame = SetAbsFrameIndex(ElementPtr->next.image.frame, 11);

			--ElementPtr->thrust_wait;
			GetElementStarShip(eptr, &StarShipPtr);

			// Disable energy regeneration. Do not prevent Androsynth Blazer degeneration.
			//if (!(eptr->current.image.farray == StarShipPtr->RaceDescPtr->ship_data.special))
			//	StarShipPtr->energy_counter += 1;

			// Disable propulsion.
			StarShipPtr->ship_input_state = (StarShipPtr->ship_input_state &
				~(LEFT | RIGHT | THRUST));
			if (ElementPtr->life_span == 1 || eptr->crew_level == 0 || !OpponentAlive(StarShipPtr)) {

				STAMP s;
				s.origin.x = 16 + (ElementPtr->turn_wait & 3) * 9;
				s.origin.y = 14 + (ElementPtr->turn_wait >> 2) * 11;
				s.frame = ElementPtr->next.image.frame;
				ModifySilhouette(StarShipPtr->hShip, &s, MODIFY_SWAP);
			}

			hEffect = AllocElement();
			if (hEffect)
			{
				LockElement(hEffect, &eptr);

				eptr->state_flags = FINITE_LIFE | NONSOLID | CHANGING;
				eptr->playerNr = ElementPtr->playerNr;
				eptr->life_span = 1;
				eptr->current = ElementPtr->current;
				eptr->next = ElementPtr->next;
				eptr->preprocess_func = stun;
				SetPrimType(&(GLOBAL(DisplayArray))[eptr->PrimIndex], STAMP_PRIM);

				GetElementStarShip(ElementPtr, &StarShipPtr);
				SetElementStarShip(eptr, StarShipPtr);
				eptr->hTarget = ElementPtr->hTarget;

				UnlockElement(hEffect);
				PutElement(hEffect);
			}
		}

		UnlockElement(ElementPtr->hTarget);
	}
}

// Stun ball collision.
static void
stunner_collision(ELEMENT* ElementPtr0, POINT* pPt0, ELEMENT* ElementPtr1, POINT* pPt1)
{
	COUNT firstStunFrame;
	

	firstStunFrame = 23;

	if (ElementPtr1->state_flags & PLAYER_SHIP)
	{
		HELEMENT hStunElement, hNextElement;
		ELEMENT* StunPtr;
		STARSHIP* StarShipPtr;


		GetElementStarShip(ElementPtr0, &StarShipPtr);


		// Check to see if the enemy ship is already electrified.
		for (hStunElement = GetHeadElement();
			hStunElement; hStunElement = hNextElement)
		{
			LockElement(hStunElement, &StunPtr);
			if (elementsOfSamePlayer(StunPtr, ElementPtr0)
				&& (StunPtr->preprocess_func == stun))
			{
				UnlockElement(hStunElement);
				break;
			}
			hNextElement = GetSuccElement(StunPtr);
			UnlockElement(hStunElement);
		}

		if (hStunElement || (hStunElement = AllocElement()))
		{
			LockElement(hStunElement, &StunPtr);

			// Put a status effect on the enemy ship if one is not already there.
			if (StunPtr->state_flags == 0)
			{

				InsertElement(hStunElement, GetHeadElement());

				StunPtr->current = ElementPtr0->next;
				StunPtr->current.image.frame = SetAbsFrameIndex(StunPtr->current.image.frame, firstStunFrame);
				StunPtr->next = StunPtr->current;
				StunPtr->playerNr = ElementPtr0->playerNr;
				StunPtr->state_flags = FINITE_LIFE | NONSOLID | CHANGING;
				StunPtr->preprocess_func = stun;
				SetPrimType(&(GLOBAL(DisplayArray))[StunPtr->PrimIndex], NO_PRIM);

				SetElementStarShip(StunPtr, StarShipPtr);
				GetElementStarShip(ElementPtr1, &StarShipPtr);
				StunPtr->hTarget = StarShipPtr->hShip;
			}

			StunPtr->life_span = FULL_STUN_DURATION;
			StunPtr->turn_wait = 1;
			UnlockElement(hStunElement);
		}

		ElementPtr0->hit_points = 0;
		ElementPtr0->life_span = 0;
		ElementPtr0->state_flags |= DISAPPEARING | COLLISION | NONSOLID;
	}
	// Asteroids and planets break the stun ball.
	else if (ElementPtr1->playerNr == NEUTRAL_PLAYER_NUM)
	{
		HELEMENT hBlastElement;

		hBlastElement = weapon_collision(ElementPtr0, pPt0, ElementPtr1, pPt1);
		if (hBlastElement)
		{
			ELEMENT* BlastElementPtr;

			LockElement(hBlastElement, &BlastElementPtr);
			BlastElementPtr->life_span = 9;
			BlastElementPtr->preprocess_func = animate;

			BlastElementPtr->current.image.farray = ElementPtr0->next.image.farray;
			BlastElementPtr->current.image.frame = SetAbsFrameIndex(BlastElementPtr->current.image.farray[0], firstStunFrame);

			ZeroVelocityComponents(&ElementPtr0->velocity);

			UnlockElement(hBlastElement);
		}
	}
	// Pass through enemy weapons. Sustain damage from them upon contact, but do not collide.
}

// Stunner explosion.
static void
shockwave(ELEMENT* ElementPtr)
{
	COUNT firstShockwaveFrame, lastShockwaveFrame, firstStunFrame;



	firstShockwaveFrame = 0;
	lastShockwaveFrame = 22;
	firstStunFrame = 23;


	//ZeroVelocityComponents(&ElementPtr->velocity);

	ElementPtr->state_flags |= (FINITE_LIFE | NONSOLID | CHANGING);

	ElementPtr->next.image.frame = IncFrameIndex(ElementPtr->current.image.frame);

	if (GetFrameIndex(ElementPtr->next.image.frame) > lastShockwaveFrame
		|| GetFrameIndex(ElementPtr->next.image.frame) < firstShockwaveFrame)
		ElementPtr->next.image.frame = SetAbsFrameIndex(ElementPtr->next.image.frame, firstShockwaveFrame);

	// A shockwave hit will occur at two different intervals.
	if (ElementPtr->life_span == 6 || ElementPtr->life_span == 2)
	{
		HELEMENT hElement, hNextElement, hTarget;
		STARSHIP* StarShipPtr, * EnemyStarShipPtr;

		GetElementStarShip(ElementPtr, &StarShipPtr);
		hTarget = 0;

		// Cycle through all objects in the arena.
		for (hElement = GetHeadElement();
			hElement != 0; hElement = hNextElement)
		{
			ELEMENT* ObjPtr;

			LockElement(hElement, &ObjPtr);
			hNextElement = GetSuccElement(ObjPtr);
			if (CollidingElement(ObjPtr))
			{
				SIZE delta_x, delta_y;

				// Distance check.
				if ((delta_x = ObjPtr->next.location.x
					- ElementPtr->next.location.x) < 0)
					delta_x = -delta_x;
				if ((delta_y = ObjPtr->next.location.y
					- ElementPtr->next.location.y) < 0)
					delta_y = -delta_y;
				delta_x = WORLD_TO_DISPLAY(delta_x);
				delta_y = WORLD_TO_DISPLAY(delta_y);

				// Only pay attention to objects within the shockwave.
				if ((ElementPtr->life_span == 6
					&& delta_x <= SHOCKWAVE_RANGE_MID && delta_y <= SHOCKWAVE_RANGE_MID
					&& ((long)(delta_x * delta_x) + (long)(delta_y * delta_y)) <=
					(long)(SHOCKWAVE_RANGE_MID * SHOCKWAVE_RANGE_MID))
					|| (ElementPtr->life_span == 2
						&& delta_x <= SHOCKWAVE_RANGE_END && delta_y <= SHOCKWAVE_RANGE_END
						&& ((long)(delta_x * delta_x) + (long)(delta_y * delta_y)) <=
						(long)(SHOCKWAVE_RANGE_END * SHOCKWAVE_RANGE_END)))
				{
					// Enemy ship check.
					if ((ObjPtr->state_flags & PLAYER_SHIP)
						&& !elementsOfSamePlayer(ElementPtr, ObjPtr)
						&& !OBJECT_CLOAKED(ObjPtr))
					{
						hTarget = hElement;
						GetElementStarShip(ObjPtr, &EnemyStarShipPtr);
					}
				}
			}

			UnlockElement(hElement);
		}

		if (hTarget) // Did the enemy ship get hit?
		{
			ELEMENT* StunPtr;
			STAMP s;

			// Check to see if the enemy ship is already electrified.
			for (hElement = GetHeadElement();
				hElement; hElement = hNextElement)
			{
				LockElement(hElement, &StunPtr);
				if (elementsOfSamePlayer(StunPtr, ElementPtr)
					&& (StunPtr->preprocess_func == stun))
				{
					UnlockElement(hElement);
					break;
				}
				hNextElement = GetSuccElement(StunPtr);
				UnlockElement(hElement);
			}

			if (hElement || (hElement = AllocElement()))
			{
				LockElement(hElement, &StunPtr);

				// Put a status effect on the enemy ship if one is not already there.
				if (StunPtr->state_flags == 0)
				{
					InsertElement(hElement, GetHeadElement());

					StunPtr->current = ElementPtr->next;
					StunPtr->current.image.frame = SetAbsFrameIndex(StunPtr->current.image.frame, firstStunFrame + 1);
					StunPtr->next = StunPtr->current;
					StunPtr->state_flags = FINITE_LIFE | NONSOLID | CHANGING;
					StunPtr->playerNr = ElementPtr->playerNr;
					StunPtr->preprocess_func = stun;
					StunPtr->collision_func = stunner_collision;

					s.origin.x = 16;
					s.origin.y = 14;
					s.frame = SetAbsFrameIndex(
						StarShipPtr->RaceDescPtr->ship_data.special[0], 12
					);
					ModifySilhouette(hTarget, &s, 0);

					SetPrimType(&(GLOBAL(DisplayArray))[StunPtr->PrimIndex], NO_PRIM);

					SetElementStarShip(StunPtr, StarShipPtr);
					StunPtr->hTarget = EnemyStarShipPtr->hShip;
				}

				StunPtr->life_span = PARTIAL_STUN_DURATION;
				StunPtr->turn_wait = 1;
				UnlockElement(hElement);
			}
		}

		UnlockElement(hTarget);
	}
}


static void
initialize_stunner(ELEMENT* ShipPtr)
{
	SIZE dx, dy;
	HELEMENT SMissile;
	STARSHIP* StarShipPtr;
	MISSILE_BLOCK MissileBlock;

	GetElementStarShip(ShipPtr, &StarShipPtr);
	ShipPtr->life_span = STUNBALL_LIFE + NORMAL_LIFE;
	MissileBlock.cx = ShipPtr->next.location.x;
	MissileBlock.cy = ShipPtr->next.location.y;
	MissileBlock.farray = StarShipPtr->RaceDescPtr->ship_data.special;
	MissileBlock.face = StarShipPtr->ShipFacing;
	MissileBlock.index = 0; // 0
	MissileBlock.sender = ShipPtr->playerNr;
	MissileBlock.flags = IGNORE_SIMILAR;
	MissileBlock.pixoffs = STUNBALL_START_OFFSET;
	MissileBlock.speed = 0;
	MissileBlock.hit_points = STUNBALL_HITS;
	MissileBlock.damage = STUNBALL_DAMAGE;
	MissileBlock.life = STUNBALL_LIFE;
	MissileBlock.preprocess_func = shockwave;
	MissileBlock.blast_offs = STUNBALL_BLAST_OFFSET;
	SMissile = initialize_missile(&MissileBlock);
	GetCurrentVelocityComponents(&ShipPtr->velocity, &dx, &dy);
	if (SMissile)
	{
		ELEMENT* StunballPtr;

		LockElement(SMissile, &StunballPtr);
		SetElementStarShip(StunballPtr, StarShipPtr);
		StunballPtr->death_func = NULL;
		StunballPtr->collision_func = stunner_collision;
		DeltaVelocityComponents(&StunballPtr->velocity, dx, dy);
		UnlockElement(SMissile);
		PutElement(SMissile);
	}
}

static void
infrolens_intelligence (ELEMENT *ShipPtr, EVALUATE_DESC *ObjectsOfConcern,
		COUNT ConcernCounter)
{
	EVALUATE_DESC *lpEvalDesc;
	STARSHIP *StarShipPtr;

	lpEvalDesc = &ObjectsOfConcern[ENEMY_WEAPON_INDEX];
	if (lpEvalDesc->ObjectPtr
			&& lpEvalDesc->MoveState == ENTICE
			&& (lpEvalDesc->ObjectPtr->state_flags & CREW_OBJECT)
			&& lpEvalDesc->which_turn <= 8)
		lpEvalDesc->MoveState = PURSUE;

	ship_intelligence (ShipPtr,
			ObjectsOfConcern, ConcernCounter);

	GetElementStarShip (ShipPtr, &StarShipPtr);
	StarShipPtr->ship_input_state &= ~SPECIAL;

	if (StarShipPtr->special_counter == 0
			&& StarShipPtr->RaceDescPtr->ship_info.energy_level >= SPECIAL_ENERGY_COST
			&& lpEvalDesc->ObjectPtr
			&& lpEvalDesc->which_turn <= 8)
		StarShipPtr->ship_input_state |= SPECIAL;

	lpEvalDesc = &ObjectsOfConcern[ENEMY_SHIP_INDEX];
	if (lpEvalDesc->ObjectPtr)
	{
		HELEMENT h, hNext;
		ELEMENT *BuzzSawPtr;

		h = (StarShipPtr->old_status_flags & WEAPON) ?
				GetSuccElement (ShipPtr) : (HELEMENT)0;
		for (; h; h = hNext)
		{
			LockElement (h, &BuzzSawPtr);
			hNext = GetSuccElement (BuzzSawPtr);
			if (!(BuzzSawPtr->state_flags & NONSOLID)
					&& BuzzSawPtr->next.image.farray == StarShipPtr->RaceDescPtr->ship_data.weapon
					&& BuzzSawPtr->life_span > MISSILE_LIFE * 3 / 4
					&& elementsOfSamePlayer (BuzzSawPtr, ShipPtr))
			{
				{
					//COUNT which_turn;

					if (!PlotIntercept (BuzzSawPtr,
							lpEvalDesc->ObjectPtr, BuzzSawPtr->life_span,
							FRAGMENT_RANGE / 2))
						StarShipPtr->ship_input_state &= ~WEAPON;
					else if (StarShipPtr->weapon_counter == 0)
						StarShipPtr->ship_input_state |= WEAPON;

					UnlockElement (h);
					break;
				}
				hNext = 0;
			}
			UnlockElement (h);
		}

		if (h == 0)
		{
			if (StarShipPtr->old_status_flags & WEAPON)
				StarShipPtr->ship_input_state &= ~WEAPON;
			else if (StarShipPtr->weapon_counter == 0
					&& ship_weapons (ShipPtr, lpEvalDesc->ObjectPtr, FRAGMENT_RANGE / 2))
				StarShipPtr->ship_input_state |= WEAPON;

			if (StarShipPtr->special_counter == 0
					&& !(StarShipPtr->ship_input_state & WEAPON)
					&& lpEvalDesc->which_turn <= 8
					&& (StarShipPtr->ship_input_state & (LEFT | RIGHT))
					&& StarShipPtr->RaceDescPtr->ship_info.energy_level >=
					SPECIAL_ENERGY_COST)
				StarShipPtr->ship_input_state |= SPECIAL;
		}
	}
}


static void
infrolens_postprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	GetElementStarShip (ElementPtr, &StarShipPtr);

}

static void
infrolens_preprocess (ELEMENT *ElementPtr)
{
	STARSHIP *StarShipPtr;

	GetElementStarShip (ElementPtr, &StarShipPtr);

	if (ElementPtr->life_span > NORMAL_LIFE)
		--ElementPtr->life_span;

	if ((StarShipPtr->cur_status_flags & SPECIAL)
		&& StarShipPtr->special_counter == 0
		&& DeltaEnergy(ElementPtr, -SPECIAL_ENERGY_COST))
	{
		initialize_stunner(ElementPtr);

		ProcessSound(SetAbsSoundIndex
		(StarShipPtr->RaceDescPtr->ship_data.ship_sounds, 1), ElementPtr);

		StarShipPtr->special_counter = SPECIAL_WAIT;
	}

}

RACE_DESC*
init_infrolens(void)
{
	RACE_DESC *RaceDescPtr;

	infrolens_desc.preprocess_func = infrolens_preprocess;
	infrolens_desc.postprocess_func = infrolens_postprocess;
	infrolens_desc.init_weapon_func = initialize_dragon_fury;
	infrolens_desc.cyborg_control.intelligence_func = infrolens_intelligence;

	RaceDescPtr = &infrolens_desc;

	return (RaceDescPtr);
}
