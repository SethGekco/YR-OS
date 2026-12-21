// AnimClass::Update (gamemd 0x423AC0), the animation's frame.

#include "anim/animclass.h"

#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "map/mapclass.h"
#include "mission/missionclass.h"
#include "mission/missioncontrolclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>

namespace {

// A type's End learnt from its picture (the word at +6), halved for a type
// with Shadow, and LoopEnd -1 made End: the fix-up the constructor does,
// inlined twice here. Without a picture the original reads through a null
// pointer; End stays -1 here (as in the constructor).
void Learn_End(AnimTypeClass * type)
{
	if (type->End == -1) { // +0x2C0
		if (SHPStruct const * const image = type->GetImage()) { // slot 39
			type->End = image->Frames;
			if (type->Shadow) { // +0x372
				type->End /= 2;
			}
		}
	}
	if (type->LoopEnd == -1) { // +0x2BC
		type->LoopEnd = type->End;
	}
}

} // namespace

// gamemd 0x423AC0 AnimClass::Update()
void AnimClass::Update()
{
	CoordStruct buffer;

	if constexpr (Library::Points) {
		// LIBRARY Delta3 Layer.UseObjectLayer= (Phobos 0.3): into its
		// object's new layer.
		Library::Delta3::Anim_Update(this);
		// LIBRARY Delta6 Anim.Update= (Phobos 0.5): a firing anim follows
		// its firer's facing and muzzle.
		Library::Delta6::Update_Firing_Anim(this);
	}

	// The start sound follows the animation.
	if (!IsInert && Type->Report != -1) { // +0x198; +0x2F8
		VocClass::UpdateAt(*GetCoords(&buffer), &StartSoundAudioController); // slot 18; +0x1A0; 0x750D40
	}
	if (Type->IsFlamingGuy) { // +0x354
		UpdateFlamingGuy(); // 0x425670
		ObjectClass::Update(); // 0x5F3E70
	}
	if (Type->PsiWarning) { // +0x373
		CoordStruct const at = *GetCoords(&buffer);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y}); // 0x565730
		Invisible = !BuildingClass::PsychicDetects(Owner, cell); // +0x19D; +0x180; 0x43B4C0
	}
	if (Type == RulesClass::Instance->Behind) { // 0x8871E0, +0xB8
		Invisible = !GameOptionsClass::Instance.ShowHidden; // 0xA8EB7F
	}
	if (Type->HideIfNoOre) { // +0x359
		CellClass * const cell = GetCell(); // slot 111
		// LIBRARY Delta3 HideIfNoOre.Threshold= (Phobos 0.3).
		Invisible = cell == nullptr || cell->GetContainedTiberiumValue() == 0 // 0x485020
			|| (Library::Points && Library::Delta3::Below_Ore_Threshold(Type, cell));
	}
	if (Type->MakeInfantry != -1) { // +0x34C
		CoordStruct const here = Location; // +0x9C
		MarkAllOccupationBits(here); // slot 60
	}
	if (Unpaused && PausedAnimFrame == Animation.Value) { // +0x11B; +0x11C, +0xAC
		Unpaused = false;
	}

	// A tumbling animation (Bouncer, IsMeteor) that bounced (1) or hit
	// (2) this frame.
	if (HasExtras) { // +0x194
		int const status = AnimExtras(); // slot 122
		if (status == 2 || status == 1) {
			CoordStruct const here = Location;
			CellClass * const under = MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y});
			bool const water = under->Land == LandType::Water; // +0xEC
			bool const high = Location.Z >= MapClass::Instance.GetZPos(here) + Unsorted::BridgeHeight; // 0x578080; 0x89A1B4
			// LIBRARY Delta4 ExplodeOnWater=, WakeAnim=, SplashAnims= (Phobos
			// 0.4).
			if (water && !high && !(Library::Points && Library::Delta4::Water_Impact(Type, Type->IsMeteor, Location, 3))) {
				if (Type->IsMeteor) { // +0x356
					// The last of the rules' SplashList (+0xBC0), 3 leptons up.
					CoordStruct const splash{Location.X, Location.Y, Location.Z + 3};
					DynamicVectorClass<AnimTypeClass *> const & list = RulesClass::Instance->SplashList;
					GameNew<AnimClass>(list.Items[list.Count - 1], splash, 0, 1, 0x600u, 0, false); // +0xBC4, +0xBD0; 0x421EA0
				} else {
					GameNew<AnimClass>(RulesClass::Instance->Wake, Location, 0, 1, 0x600u, 0, false); // +0x94
					CoordStruct const splash{Location.X, Location.Y, Location.Z + 3};
					GameNew<AnimClass>(RulesClass::Instance->SplashList.Items[0], splash, 0, 1, 0x600u, 0, false);
				}
			} else if (Type->ExpireAnim != nullptr // +0x304
				&& !(Library::Points && Library::Delta4::Splash_Only(Type, water && !high))) {
				// The tumble's position (Bounce.Coords, +0x140), each float
				// truncated (_ftol).
				Vector3D<float> const tumble = Bounce.Coords;
				CoordStruct const where{FPU::Ftol(tumble.X), FPU::Ftol(tumble.Y), FPU::Ftol(tumble.Z)};
				GameNew<AnimClass>(Type->ExpireAnim, where, 0, 1, 0x2600u, -30, false);
				if constexpr (Library::Points) {
					// LIBRARY Gamma4 (Ares 0.4): the animation's owner for
					// the warhead's AffectsAllies= and AffectsEnemies=.
					Library::Gamma4::Anim_Damage(this);
				}
				// LIBRARY Gamma11 [Animation] Weapon= (Ares 2.0); Delta4
				// Warhead.Detonate= (Phobos 0.4).
				if (Library::Points ? !Library::Gamma11::Anim_Weapon(this, FPU::Ftol(Type->Damage), *Bounce.GetCoords(&buffer))
							&& !Library::Delta4::Impact_Detonated(this, Type, Type->Warhead, FPU::Ftol(Type->Damage),
								*Bounce.GetCoords(&buffer), Owner)
									: true) {
					MapClass::DamageArea(*Bounce.GetCoords(&buffer), FPU::Ftol(Type->Damage), nullptr, Type->Warhead, true, // +0x2A8, +0x330; 0x4399A0; 0x489280
						nullptr);
				}
				if constexpr (Library::Points) {
					Library::Gamma4::Anim_Damage(nullptr);
				}
				int const damage = FPU::Ftol(Type->Damage);
				MapClass::FlashbangWarheadAt(damage,
					Library::Points ? Library::Delta4::Flash_Warhead(this, Type->Warhead) : Type->Warhead,
					*Bounce.GetCoords(&buffer), false, 0); // 0x48A620
			}
			if (!water || high) {
				CoordStruct const at = *Bounce.GetCoords(&buffer);
				if (Type->Spawns != nullptr && Type->SpawnCount > 0) { // +0x2F0, +0x2F4
					Randomizer & random = ScenarioClass::Instance->Random; // +0x218
					int const first = random.RandomRanged(0, Type->SpawnCount); // 0x65C7E0
					int const count = random.RandomRanged(0, Type->SpawnCount) + first;
					for (int i = count; i > 0; --i) {
						GameNew<AnimClass>(Type->Spawns, at, 0, 1, 0x600u, 0, false);
					}
				}
				// An IsTiberium type that landed seeds ore around it, and
				// the cells it changed are redrawn.
				if (Type->IsTiberium && !high) { // +0x358
					RectangleStruct dirty{0, 0, 0, 0};
					for (int x = -Type->TiberiumSpreadRadius; x <= Type->TiberiumSpreadRadius; ++x) { // +0x33C, read each time
						double const across = FPU::Chop_Multiply(static_cast<double>(x), static_cast<double>(x));
						for (int y = -Type->TiberiumSpreadRadius; y <= Type->TiberiumSpreadRadius; ++y) {
							double const square = FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(y), static_cast<double>(y)), across);
							if (FPU::Ftol(Math::sqrt(square)) > Type->TiberiumSpreadRadius) { // 0x4CAC40
								continue;
							}
							// Quirk kept: the cell is a neighbour of the
							// landing cell, the one in direction x & 7
							// (Unsorted::AdjacentCell), whatever y is.
							CellStruct const & step = Unsorted::AdjacentCell[x & 7]; // 0x89F688
							CellStruct const position{static_cast<short>(step.X + static_cast<short>(at.X / 256)),
								static_cast<short>(step.Y + static_cast<short>(at.Y / 256))};
							CellClass * const cell = MapClass::Instance.GetCellAt(position); // 0x5657A0
							if (!cell->CanTiberiumGerminate(nullptr) || Type->TiberiumSpawnType == nullptr) { // 0x4838E0; +0x338
								continue;
							}
							// One of the four overlays from the spawn type on
							// (the pick is drawn once the block is had).
							CellStruct const cellAt = cell->MapCoords; // +0x24
							int const pick = ScenarioClass::Instance->Random.RandomRanged(0, 3);
							GameNew<OverlayClass>(OverlayTypeClass::Array.Items[Type->TiberiumSpawnType->ArrayIndex + pick], cellAt, -1); // 0xB0 bytes; +0x294; 0xA83D84; 0x5FC380
							cell->OverlayData = static_cast<unsigned char>(ScenarioClass::Instance->Random.RandomRanged(0, 2)); // +0x11E
							RectangleStruct rect;
							cell->GetContainingRect(&rect); // 0x47FB90
							rect.Y -= DSurface::ViewBounds.Y; // 0x886FA4
							Drawing::Union(&dirty, dirty, rect); // inlined
						}
					}
					TacticalClass::Instance->RegisterDirtyArea(dirty, false); // 0x887324; 0x6D2790
				}
			}
			UnInit(); // slot 62
			return;
		}
	}

	// The trailer every TrailerSeperation frames: a separation of 0 divides
	// by zero (an integer divide fault).
	if (IsAlive && !UnableToContinue && Type->TrailerAnim != nullptr) { // +0x90; +0x19B; +0x308
		int const separation = Type->TrailerSeperation; // +0x30C
		bool divide = separation != 1;
		if constexpr (Fixes::Enabled) {
			// FIX AnimTrailerNoSeparation: the executable divides the frame
			// by a TrailerSeperation of 0 (a fault); this makes no trailer
			// then.
			if (separation == 0) {
				divide = false;
			}
		}
		if (separation == 1 || (divide && Unsorted::CurrentFrame % separation == 0)) { // 0xA8ED84
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the trailer takes this one's
				// owner.
				Library::Delta3::Own_Anim(GameNew<AnimClass>(Type->TrailerAnim, *GetCoords(&buffer), 1, 1, 0x600u, 0, false),
					Owner);
			} else {
				GameNew<AnimClass>(Type->TrailerAnim, *GetCoords(&buffer), 1, 1, 0x600u, 0, false);
			}
		}
	}
	// The drop zone marker goes once a building stands on it.
	if (Type == RulesClass::Instance->DropZoneAnim) { // +0x147C
		CoordStruct const at = *GetCoords(&buffer);
		if (MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->GetBuilding() != nullptr) { // 0x47C520
			UnableToContinue = true;
		}
	}
	if (UnableToContinue) {
		UnInit();
		return;
	}
	if (SkipProcessOnce) { // +0x19C
		SkipProcessOnce = false;
		return;
	}
	if (LoopDelay != 0) { // +0x184
		--LoopDelay;
		if (LoopDelay == 0) {
			Start(); // 0x424CE0
		}
		return;
	}
	if (!IsAlive) {
		return;
	}
	// An ore animation whose ore went: the cell 1.5 cells up and left of it
	// no longer holds an overlay that has it as its CellAnim.
	if (Type->IsAnimatedTiberium) { // +0x360
		CoordStruct const at = *GetCoords(&buffer);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X - 0x180, at.Y - 0x180});
		if (cell->OverlayTypeIndex == -1 // +0x44
			|| OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->CellAnim != Type) { // +0x29C
			UnableToContinue = true;
		}
	}
	Learn_End(Type);
	Mark(MarkType::Change); // slot 73
	if (PowerOff || Paused) { // +0x19E; +0x11A
		return;
	}

	// The stage counter's step (StageClass's update, inlined).
	if (Animation.Timer.GetTimeLeft() != 0 || Animation.Rate == 0) { // +0xB4; 0x426630; +0xC0
		Animation.HasChanged = false; // +0xB0
		return;
	}
	Animation.HasChanged = true;
	Animation.Value += Animation.Step; // +0xAC, +0xC4
	// The Clock word gets an uninitialized stack word in the executable;
	// it is left alone here.
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Timer.TimeLeft = Animation.Rate;
	int const frame = Animation.Value;

	// Damage over time: the type's Damage (five times on a tree) gathers
	// in Accum; each whole point is dealt where the animation is, with
	// C4Warhead for INVISO, else FlameDamage2.
	// LIBRARY Gamma11 Damage.Delay= (Ares 2.0): dealt there instead.
	// LIBRARY Delta3 Damage.Delay=, Damage.ApplyOncePerLoop= (Phobos 0.3):
	// before Ares's.
	if (Type->Damage > 0.0 && !HasExtras // 0x7E2800
		&& (Library::Points ? !Library::Delta3::Delayed_Damage(this) && !Library::Gamma11::Delayed_Damage(this) : true)) {
		double step = Type->Damage;
		if (OwnerObject != nullptr && OwnerObject->WhatAmI() == AbstractType::Terrain) { // +0xCC; slot 11
			step = FPU::Chop_Multiply(Type->Damage, 5.0); // 0x7E3568
		}
		Accum = FPU::Chop_Add(step, Accum); // +0x188
		// fcomp 1.0 (0x7E1718) with C0 tested: below one, or not a
		// number, deals nothing.
		if (!(Accum < 1.0) && !IsInert) {
			int const damage = FPU::Ftol(Accum);
			Accum = FPU::Chop_Subtract(Accum, static_cast<double>(damage));
			WarheadTypeClass * warhead = std::strcmp(Type->ID, "INVISO") == 0 // +0x24; 0x8182F8
				? RulesClass::Instance->C4Warhead      // +0xFA8
				: RulesClass::Instance->FlameDamage2;  // +0xF88
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): the animation's own Warhead=.
				warhead = Library::Gamma1::Anim_Warhead(Type, warhead);
				// LIBRARY Beta4 (NPatch Extended): the same key.
				warhead = Library::Beta4::Anim_Warhead(Type, warhead);
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma4 (Ares 0.4): as above.
				Library::Gamma4::Anim_Damage(this);
			}
			// LIBRARY Gamma11 [Animation] Weapon= (Ares 2.0); Delta3 Weapon=,
			// Damage.DealtByInvoker= (Phobos 0.3) before it.
			if (Library::Points ? !Library::Delta3::Anim_Hit(this, damage, *GetCoords(&buffer), warhead)
					&& !Library::Gamma11::Anim_Weapon(this, damage, *GetCoords(&buffer)) : true) {
				MapClass::DamageArea(*GetCoords(&buffer), damage, nullptr, warhead, true, nullptr); // 0x489280
			}
			if constexpr (Library::Points) {
				Library::Gamma4::Anim_Damage(nullptr);
				// LIBRARY Beta4 (NPatch Extended): the warhead's shake.
				Library::Beta4::Warhead_Shake(warhead, *GetCoords(&buffer));
			}
			if (!IsAlive) {
				return;
			}
		}
	}
	if constexpr (Library::Points) {
		// Delayed damage may have ended it.
		if (!IsAlive) {
			return;
		}
	}
	if (Type->MiddleFrameIndex != 0 && Type->Start + frame == Type->MiddleFrameIndex && !HasExtras) { // +0x298; +0x2B4
		Middle(); // 0x424F00
	}

	AnimTypeClass * type = Type;
	unsigned char const iterations = RemainingIterations; // +0x195
	// PingPong turns round at either end of the run.
	if (type->PingPong) { // +0x370
		bool turn;
		if (iterations <= 1) {
			turn = frame >= type->End || frame == 0;
		} else {
			turn = frame >= type->LoopEnd - type->Start || frame == type->Start;
		}
		if (turn) {
			Animation.Step = -Animation.Step;
			return;
		}
	}
	// The run ends at End on the last loop, else at LoopEnd (both counted
	// from Start); a reversed one (the type's Reverse or the animation's)
	// at frame 0 or before; with Shadow a forward one also at LoopEnd.
	bool done = iterations <= 1 ? frame >= type->End : frame >= type->LoopEnd - type->Start;
	if (!done) {
		bool const reversed = type->Reverse || Reverse; // +0x371; +0x120
		if (type->Shadow && !reversed && frame >= type->LoopEnd - type->Start) {
			done = true;
		} else if (!reversed || frame > 0) {
			return;
		}
	}

	// A loop is over: one fewer left (255 loops for ever).
	if constexpr (Library::Points) {
		// LIBRARY Delta3 Damage.ApplyOncePerLoop= (Phobos 0.3).
		Library::Delta3::Anim_Loop_Over(this);
	}
	if (iterations != 0 && iterations != 0xFF) {
		RemainingIterations = static_cast<unsigned char>(iterations - 1);
	}
	if (RemainingIterations != 0) {
		if (!type->Reverse && !Reverse) {
			Animation.Value = type->LoopStart - type->Start; // +0x2B8
		} else {
			Animation.Value = type->LoopEnd;
		}
		if (type->RandomLoopDelayMin == 0 && type->RandomLoopDelayMax == 0) { // +0x2DC, +0x2E0
			return;
		}
		LoopDelay = ScenarioClass::Instance->Random.RandomRanged(type->RandomLoopDelayMin, type->RandomLoopDelayMax);
		return;
	}

	// The last loop is over: the next type plays on.
	if (AnimTypeClass * const next = type->Next) { // +0x2C8
		Type = next;
		Learn_End(next);
		UnableToContinue = false;
		Accum = 0.0;
		RemainingIterations = static_cast<unsigned char>(next->LoopCount); // +0x2C4
		int rate = next->Rate; // +0x2B0
		if (next->RandomRateMin != 0 || next->RandomRateMax != 0) { // +0x2E4, +0x2E8
			rate = ScenarioClass::Instance->Random.RandomRanged(next->RandomRateMin, next->RandomRateMax);
		}
		if (next->Normalized) { // +0x362
			rate = GameOptionsClass::Instance.GetAnimSpeed(rate); // 0xA8EB60; 0x5FB2E0
		}
		// The Clock word gets an uninitialized stack word; left alone.
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4
		Animation.Timer.TimeLeft = rate;                    // +0xBC
		Animation.Rate = rate;                              // +0xC0
		Animation.Value = next->Start;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 AttachedSystem= (Phobos 0.4): the next type's.
			Library::Delta4::Anim_System(this);
		}
		Start();
		return;
	}

	// Or an infantryman steps out of it (MakeInfantry, an index into the
	// rules' AnimToInfantry), for the animation's house or, when it has
	// none or that house is defeated, the first Civilian house.
	if (type->MakeInfantry != -1) {
		CoordStruct const here = Location;
		UnmarkAllOccupationBits(here); // slot 61
		RulesClass const * const rules = RulesClass::Instance;
		// The executable passes an index equal to the count (`jg`) and
		// reads past the list (as it does any index below -1).
		bool make = type->MakeInfantry <= rules->AnimToInfantry.Count; // +0xCF4
		if constexpr (Fixes::Enabled) {
			// FIX AnimMakeInfantryBound: the executable lets MakeInfantry
			// equal to the AnimToInfantry count (or below -1) through and
			// reads the word past (or before) the list as a type; this makes
			// an infantryman only for an index inside the list.
			make = type->MakeInfantry >= 0 && type->MakeInfantry < rules->AnimToInfantry.Count;
		}
		if (make) {
			if (Owner == nullptr || Owner->Defeated) { // +0x180; +0x1F5
				int const houses = HouseClass::ArrayCount; // 0xA80238, read first
				int const civilian = SideClass::FindIndex("Civilian"); // 0x818164; 0x6A46D0
				for (int i = 0; i < houses; ++i) {
					if (HouseClass::ArrayItems[i]->Type->SideIndex == civilian) { // 0xA8022C; +0x34, +0xBC
						Owner = HouseClass::ArrayItems[i];
						break;
					}
				}
			}
			if (Owner != nullptr) {
				// The kind through its own place in InfantryTypeClass::Array.
				InfantryTypeClass * const kind = InfantryTypeClass::Array.Items[
					rules->AnimToInfantry.Items[type->MakeInfantry]->ArrayIndex]; // +0xCE8; +0xDF8; 0xA8E34C
				ObjectClass * const infantry = kind->CreateObject(Owner); // slot 35
				CoordStruct const at = Location;
				if (!infantry->Unlimbo(at, static_cast<DirType>(0x60))) { // slot 54
					// Quirk kept: the made infantryman stays in limbo; the
					// frame steps back so the next frame tries again.
					if constexpr (Library::Points) {
						// LIBRARY Gamma1 (Ares 0.1): the animation goes, and
						// the infantryman with it.
						// LIBRARY Beta4 fix 4 (NPatch Extended): the same.
						if (Library::Gamma1::Delete_Stuck_Mutation() || Library::Beta4::Delete_Stuck_Mutation()) {
							delete infantry;
							TimeToDie = true;
							UnInit();
							return;
						}
					}
					--Animation.Value;
					return;
				}
				CoordStruct const own = *GetCoords(&buffer);
				CellStruct const position{static_cast<short>(own.X / 256), static_cast<short>(own.Y / 256)};
				CellClass * const cell = MapClass::Instance.GetCellAt(position);
				if (cell != nullptr && (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
					CoordStruct ground;
					if (cell->GetCoords(&ground)->Z < Location.Z) { // slot 18
						infantry->Mark(MarkType::Up); // slot 73
						infantry->OnBridge = true; // +0x8C
						infantry->Mark(MarkType::Down);
					}
				}
				if (!Owner->IsHumanPlayer) { // +0x1EC
					static_cast<MissionClass *>(infantry)->QueueMission(Mission::Hunt, false); // slot 122
				}
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 the Scorch= and Flamer= fire keys (Phobos 0.4): in
		// the series over Gamma 6's.
		if (!Library::Delta4::Expired_Fires(this)) {
			// LIBRARY Gamma6 Scorch=, Flamer= (Ares 0.8): fires as it expires.
			Library::Gamma6::Expired(this);
		}
		// LIBRARY Delta3 CreateUnit= (Phobos 0.3): a vehicle where it was.
		Library::Delta3::Anim_Ended(this);
	}
	TimeToDie = true; // +0x179
	UnInit();
}
