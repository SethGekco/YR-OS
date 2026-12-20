#include "foot/footclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha5.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particlesystemclass.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/vectorclass.h"
#include "saveload/classids.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

namespace {

// ForceCreate's way back: the objects taken off go back where they stood
// (their own Location, copied first, facing north), the last taken first;
// one that cannot be put back is removed (UnInit, slot 62).
void PutBack(DynamicVectorClass<ObjectClass *> const & taken)
{
	for (int i = taken.Count - 1; i >= 0; --i) {
		ObjectClass * const object = taken.Items[i];
		CoordStruct const where = object->Location; // +0x9C
		if (!object->Unlimbo(where, DirType::North)) { // slot 54
			object->UnInit();
		}
	}
}

} // namespace

// gamemd 0x41C090 FootClass::Draw_A_SHP(SHPStruct *, int, Point2D *, RectangleStruct *, DWORD, DWORD, DWORD, ZGradient, DWORD, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)
void FootClass::Draw_A_SHP(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
	int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags)
{
	DrawObject(shape, frame, location, bounds, unknown5, unknown6, zAdjust, zGradient, zWrite, brightness, tint,
		zShape, zFrame, zOffsetX, zOffsetY, removeFlags); // 0x705E00
}

// gamemd 0x4DAF10 FootClass::Draw_A_VXL(VoxelStruct *, int, int, IndexClass<VoxelIndexKey, VoxelCacheStruct *> *, RectangleStruct *, Point2D *, Matrix3D *, int, BlitterFlags, DWORD)
void FootClass::Draw_A_VXL(VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
	RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
	int unknown10)
{
	// Both are copied first (rep movsd for the matrix, two dwords for the
	// point).
	Matrix3D const transform = *matrix;
	Point2D at = *location;
	if (Locomotor != nullptr) { // +0x674 (the _com_issue_error branch cannot be taken)
		Point2D const offset = Locomotor->Draw_Point(); // ILocomotion slot 11
		at.X = location->X + offset.X;
		at.Y = location->Y + offset.Y;
	}
	// Quirk kept: the last two arguments go on in the other order (a
	// direct call, not through the table).
	TechnoClass::DrawVoxel(*voxel, frame, key, cache, bounds, &at, &transform, intensity, unknown10,
		static_cast<unsigned>(tint)); // 0x706640
}

// gamemd 0x4DA4E0 FootClass::VisualCharacter(VARIANT_BOOL, HouseClass *) const
int FootClass::VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const
{
	if (Locomotor != nullptr) { // +0x674
		// The VARIANT_BOOL's dword goes on as the locomotor's `raw`.
		int const character = Locomotor->Visual_Character(specificOwner != 0); // ILocomotion slot 13
		if (character != 0) {
			return character;
		}
	}
	return TechnoClass::VisualCharacter(specificOwner, whoIsAsking); // 0x703860
}

// gamemd 0x4D98C0 FootClass::Destroyed(ObjectClass *)
void FootClass::Destroyed(ObjectClass * killer)
{
	(void)killer; // not read
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return;
	}
	if (GetTechnoType()->Spawned) { // slot 33, +0xD54
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 DontSayUnitLost (1.08).
		if (Library::Alpha5::Dont_Say_Unit_Lost(GetTechnoType())) {
			return;
		}
		// LIBRARY Gamma5 EVA.Lost=none; DontScore=, Insignificant= (Ares
		// 0.5).
		if (Library::Gamma5::Unit_Lost_Silent(GetTechnoType())) {
			return;
		}
		// LIBRARY Gamma8 UnitLost.Suppress= (Ares 0.C).
		if (Library::Gamma8::Unit_Lost_Suppressed(this)) {
			return;
		}
	}
	CellStruct cell;
	CellStruct const * const at = GetMapCoords(&cell); // slot 110
	if (RadarEventClass::Create(7, *at)) { // 0x65FA70; YRpp RadarEventType::UnitLost
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 EVA.Lost= (Ares 0.5).
			VoxClass::Play(Library::Gamma5::Unit_Lost_Eva(GetTechnoType()), -1, -1);
		} else {
			VoxClass::Play("EVA_UnitLost", -1, -1); // 0x822620; 0x752700
		}
	}
}

// gamemd 0x4D94B0 FootClass::SetDestination(AbstractClass *, bool)
void FootClass::SetDestination(AbstractClass * destination, bool unknown)
{
	(void)unknown;
	unknown_5A0 = nullptr; // +0x5A0
	if (destination != nullptr
		&& (IsAttackedByLocomotor || InOpenToppedTransport || BunkerLinkedItem != nullptr)) { // +0x6AD, +0x82, +0x2E4
		return;
	}
	if (LocomotorTarget != nullptr && destination != nullptr) { // +0x2AC
		ReleaseLocomotor(true); // 0x70FEE0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the sync log's notes.
		if (Library::Delta3::Sync_Notes && Destination != destination) {
			Library::Delta3::Note_Target(this, destination, true);
		}
	}
	Destination = destination; // +0x5A4
	if (destination == nullptr && IsAttackedByLocomotor && LocomotorSource != nullptr) { // +0x2B0
		LocomotorSource->LocomotorTarget = nullptr;
		LocomotorSource = nullptr;
		IsLetGoByLocomotor = true; // +0x6AE
	}

	// Whether the locomotor is there to be called; without one the
	// executable raises before each call.
	auto held = [this]() {
		if constexpr (Fixes::Enabled) {
			// FIX FootDestinationNoLocomotor: the executable raises a COM
			// error (0x7DC720 with E_POINTER) for a foot without a
			// locomotor (at the IPersist query, before Move_To and before
			// Stop_Moving); this skips the locomotor.
			return Locomotor != nullptr; // +0x674
		} else {
			if (Locomotor == nullptr) { // +0x674
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			return true;
		}
	};
	if (Destination != nullptr) {
		if (FireParticleSystem != nullptr) { // +0x304
			FireParticleSystem->UnInit(); // slot 62
			FireParticleSystem = nullptr;
		}
		// The locomotor is asked for IPersist (0x45AEA0) and its class id
		// (slot 3), the interface released at the end (0x4B4D50).
		if (held()) {
			COM::IPersist * persist = nullptr;
			LocomotionClass::AssignPersist(&persist, &Locomotor); // 0x45AEA0
			ClassID id{};
			if (persist != nullptr) {
				persist->GetClassID(&id); // IPersist slot 3
			} else if (!Fixes::Enabled) {
				// No locomotor of the game fails the query; the executable
				// raises E_POINTER here (FIX FootDestinationNoLocomotor).
				ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
			}
			LocomotionClass::ReleaseHolder(&persist); // 0x4B4D50
			if (Platform_SameId(id, ClassIds::HoverLocomotion) && PathDelayTimer.GetTimeLeft() == 0) { // 0x7E9A40; +0x640
				// The clock word gets whatever the stack held. The restart at
				// the end overwrites all of it: only Move_To below sees it.
				PathDelayTimer.Start(1);
			}
		}
		if (unknown_bool_6AC) { // +0x6AC
			unknown_bool_6AC = false;
		} else {
			CoordStruct to;
			Destination->GetDestination(&to, this); // slot 19
			if (held()) {
				Locomotor->Move_To(to); // ILocomotion slot 17
			}
		}
	} else if (WhatAmI() != AbstractType::Aircraft // slot 11
		|| (CurrentMission != Mission::Attack && QueuedMission != Mission::Attack) || Target == nullptr) { // +0xAC, +0xB4; +0x2B4
		if (held()) {
			Locomotor->Stop_Moving(); // ILocomotion slot 18
		}
		Destination = destination;
	}

	IsWaitingBlockagePath = false; // +0x6B7
	BlockagePathTimer.Start(RulesClass::Instance->BlockagePathDelay); // +0x668; Rules +0x1768
	PathDelayTimer.Start(0); // +0x640
}

// gamemd 0x4DF510 FootClass::ForceCreate(CoordStruct &, unsigned int)
bool FootClass::ForceCreate(CoordStruct & coord, unsigned facing)
{
	// The cell of the position, each coordinate divided by 256 toward zero.
	CellStruct const at{static_cast<short>((coord.X + ((coord.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coord.Y + ((coord.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
	DynamicVectorClass<ObjectClass *> taken; // 0x40BD00 with (0, 0), growing by 10

	// The cell's first object again after each one leaves (Limbo takes it
	// off the cell; one that stays would be asked about forever, as in the
	// executable).
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = cell->FirstObject) { // +0xE4
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 // +0x14
			|| object->WhatAmI() == AbstractType::Building) { // slot 11
			PutBack(taken);
			return false;
		}
		// (AddItem inlined; an object it cannot hold is still taken off
		// and not put back.)
		taken.AddItem(object);
		object->Limbo(); // slot 53
	}

	if (!Unlimbo(coord, static_cast<DirType>(facing))) { // slot 54
		UnInit(); // slot 62
		PutBack(taken);
		return false;
	}

	for (int i = taken.Count - 1; i >= 0; --i) {
		ObjectClass * const object = taken.Items[i];
		CellStruct own;
		object->GetMapCoords(&own); // slot 110
		CellStruct const anywhere{0, 0};
		CellStruct found;
		MapClass::Instance.NearByLocation(found, own, object->GetTechnoType()->SpeedType, -1, MovementZone::Normal, false,
			1, 1, false, false, false, true, anywhere, false, false); // 0x56DC20; slot 33, +0x67C
		CoordStruct where;
		MapClass::Instance.GetCellAt(found)->GetCoords(&where); // slot 18
		if (!object->Unlimbo(where, DirType::North)) {
			object->UnInit();
		}
	}
	return true;
}

// gamemd 0x4D9720 FootClass::Disappear(bool)
void FootClass::Disappear(bool permanently)
{
	if (permanently) {
		if (Team != nullptr && Unsorted::ScenarioInit == 0) { // +0x5D4; 0xA8E7AC
			Team->LiberateMember(this, -1, false); // 0x6EA870
		}
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
	} else {
		TechnoClass * const link = GetNthLink(0); // 0x65AD30
		if (link != nullptr && !Owner->IsAlliedWith(static_cast<ObjectClass const *>(link))) { // +0x21C; 0x4F9A90
			SendToFirstLink(RadioCommand::NotifyUnlink);
		}
	}
	ObjectClass::Disappear(permanently); // 0x5F5280
}

// gamemd 0x4DE5D0 FootClass::UnInit()
void FootClass::UnInit()
{
	if (CaptureManager != nullptr) { // +0x2BC
		CaptureManager->FreeAll(); // 0x472140
	}
	if (LocomotorTarget != nullptr) { // +0x2AC
		ReleaseLocomotor(true); // 0x70FEE0
	}
	if (Team != nullptr) { // +0x5D4
		Team->LiberateMember(this, -1, false); // 0x6EA870
	}
	ObjectClass::UnInit(); // 0x5F65F0
}

// gamemd 0x4D9920 FootClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * FootClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	if (IsScanLimited) { // +0x688
		// Only the low byte is masked in the original; the same bits.
		threat = (threat & ~2u) | 1u;
	}
	AbstractClass * const found = TechnoClass::GreatestThreat(threat, coords, onlyTargetHouseEnemy); // 0x6F8DF0
	if (IsScanLimited && found == nullptr) {
		IsScanLimited = false;
	}
	return found;
}

// gamemd 0x4D7330 FootClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState FootClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	// A sonic warhead shakes off a parasite; its owner loses its target.
	if (warhead != nullptr && warhead->Sonic && ParasiteEatingMe != nullptr) { // +0x14B; +0x694
		ParasiteEatingMe->ParasiteImUsing->ExitUnit(); // +0x69C; 0x62A4A0
		// The original calls slot 242 of any attacker; only a techno has
		// that slot, so another attacker is left alone here.
		if (attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			static_cast<TechnoClass *>(attacker)->SetTarget(nullptr); // slot 242
		}
	}
	// A hit harder than the parasite's SuppressionThreshold (from anyone
	// but the parasite) holds the parasite off for twice the damage less
	// the threshold.
	if (ParasiteEatingMe != nullptr && attacker != ParasiteEatingMe
		&& *damage > ParasiteEatingMe->GetTechnoType()->SuppressionThreshold) { // slot 33, +0xD6C
		int const threshold = ParasiteEatingMe->GetTechnoType()->SuppressionThreshold;
		ParasiteEatingMe->ParasiteImUsing->SuppressionTimer.Start(*damage * 2 - threshold); // +0x2C
	}
	// Healing: 50 frames of suppression and the parasite leaves.
	// LIBRARY Delta4 RemoveParasite= (Phobos 0.4): the warhead's say.
	// LIBRARY Delta6 RemoveParasite.Allow=, .Disallow= (Phobos 0.5).
	if (ParasiteEatingMe != nullptr
		&& (Library::Points ? Library::Delta4::Removes_Parasite(warhead, *damage < 0)
				&& Library::Delta6::Parasite_Removable(warhead, ParasiteEatingMe)
							: *damage < 0)) {
		ParasiteEatingMe->ParasiteImUsing->SuppressionTimer.Start(50);
		ParasiteEatingMe->ParasiteImUsing->ExitUnit();
	}
	DamageState const result = TechnoClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse); // 0x701900
	if constexpr (Library::Points) {
		// LIBRARY Gamma8 UnitLost.Suppress= (Ares 0.C): the killing warhead,
		// for Destroyed (the derived classes' next call).
		if (result == DamageState::NowDead) {
			Library::Gamma8::Killed_By(this, warhead);
		}
	}
	if (result == DamageState::PostMortem) {
		return result;
	}
	// LIBRARY Delta4 Nonprovocative= (Phobos 0.4): the team is not told.
	if (result != DamageState::Unaffected && Team != nullptr // +0x5D4
		&& !(Library::Points && Library::Delta4::Nonprovocative(warhead))) {
		Team->TookDamage(this, result, attacker); // 0x6EB380
		return result;
	}
	if (result != DamageState::NowDead && result != DamageState::Unaffected) {
		// The team was ruled out above; the test is kept as the original
		// makes it.
		if (Team != nullptr && Team->Type->Whiner && !Owner->IsControlledByHuman() // +0x24, +0xAC; +0x21C; 0x50B730
			&& !(Library::Points && Library::Delta4::Nonprovocative(warhead))) {
			if (attacker == nullptr) {
				return result;
			}
			BaseIsAttacked(static_cast<TechnoClass *>(attacker)); // 0x708080
		}
		// A mission that takes no threats (and is not a zombie's) ends:
		// idle.
		if (attacker != nullptr && GetMissionControl()->NoThreat && !GetMissionControl()->Zombie) { // 0x5B3A00; +0x04, +0x05
			EnterIdleMode(false, true); // slot 289
		}
	}
	return result;
}

// gamemd 0x4DBED0 FootClass::SetOwningHouse(HouseClass *, bool)
bool FootClass::SetOwningHouse(HouseClass * house, bool announce)
{
	// `announce` is not passed on: TechnoClass's body is always told to
	// announce (quirk kept).
	(void)announce;
	// The sensors come off for the old owner and go back on for the new
	// one (or the old, when the change was refused).
	if (GetTechnoType()->SensorsSight != 0) { // slot 33, +0x5F0
		CellStruct cell;
		RemoveSensorsAt(*GetMapCoords(&cell)); // slot 110; slot 315
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Convert.HumanToComputer=, Convert.ComputerToHuman=
		// (Phobos 0.4): who controlled it before.
		Library::Delta4::Owner_Changing(this);
	}
	bool const changed = TechnoClass::SetOwningHouse(house, true); // 0x7014A0
	if (changed) {
		if (Owner->IsHumanPlayer && Team != nullptr) { // +0x21C, +0x1EC; +0x5D4
			Team->LiberateMember(this, -1, false); // 0x6EA870
		}
		if (!IsInAir()) { // slot 21
			CellStruct cell;
			LastMapCoords = *GetMapCoords(&cell); // +0x55C
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): none of the old owner's orders;
			// the type for its new controller.
			Library::Delta4::Drop_Orders(this);
			Library::Delta4::Owner_Changed(this);
		}
	}
	if (GetTechnoType()->SensorsSight != 0) {
		CellStruct cell;
		AddSensorsAt(*GetMapCoords(&cell)); // slot 314
	}
	return changed;
}

// gamemd 0x4DED70 FootClass::GetImage() const
SHPStruct * FootClass::GetImage() const
{
	CoordStruct here;
	GetCoords(&here); // slot 18
	CellStruct const cell{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
	CellClass * const under = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	ObjectTypeClass * disguise = nullptr;
	bool shown = false;
	// LIBRARY Delta4 DisguiseBlinkingVisibility= (Phobos 0.4): an enemy's
	// disguise blinking to the player goes to IsClearlyVisibleTo's.
	if (!Owner->IsAlliedWith(player) && IsDisguised() // +0x21C; 0x4F9A50; slot 49
		&& !under->DisguiseSensors_InclHouse(player->ArrayIndex) // 0x4870F0; +0x30
		&& !(Library::Points && Library::Delta4::Disguise_Blinks(this))) {
		disguise = GetDisguise(false); // slot 51
		shown = true;
	} else if (!IsClearlyVisibleTo(player)) { // slot 272
		disguise = GetDisguise(true);
		shown = true;
	}
	if (shown) {
		// The disguise's Image (+0xA4) is read unchecked: a disguised
		// object without a disguise type reads it through the null.
		if constexpr (Fixes::Enabled) {
			// FIX FootDisguiseImageNoType: the executable reads the Image
			// of the disguise type GetDisguise answers without a check (a
			// disguised object without one: a fault); this shows the
			// object's own image then.
			if (disguise == nullptr) {
				return ObjectClass::GetImage(); // 0x5F3E30
			}
		}
		return disguise->Image;
	}
	return ObjectClass::GetImage(); // 0x5F3E30
}

// gamemd 0x4DEAE0 FootClass::IronCurtain(int, HouseClass *, bool)
void FootClass::IronCurtain(int duration, HouseClass * source, bool forceShield)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 IronCurtain.Effect=ignore (Phobos 0.4).
		if (Library::Delta4::Curtain_Effect(this, forceShield) == 2) {
			return;
		}
	}
	// LIBRARY Delta4 IronCurtain.Effect=invulnerable, .KillWarhead=
	// (Phobos 0.4).
	if (GetTechnoType()->Organic // slot 33; +0xD97
		&& !(Library::Points && Library::Delta4::Curtain_Effect(this, forceShield) == 1)) {
		int damage = GetTechnoType()->Strength; // +0xA0 (kept in the forceShield argument's slot)
		ReceiveDamage(&damage, 0,
			Library::Points ? Library::Delta4::Curtain_Warhead(this, forceShield, RulesClass::Instance->C4Warhead)
							: RulesClass::Instance->C4Warhead,
			nullptr, false, false, nullptr); // slot 91; +0xFA8
		return;
	}
	if (ParasiteEatingMe != nullptr) { // +0x694
		ParasiteEatingMe->ParasiteImUsing->SuppressionTimer.Start(50); // +0x69C, +0x2C
		ParasiteEatingMe->ParasiteImUsing->ExitUnit();                 // 0x62A4A0
	}
	ParalysisTimer.Start(0); // +0x6A0
	TechnoClass::IronCurtain(duration, source, forceShield); // 0x70E2B0
}

// gamemd 0x4D9E70 FootClass::CanBeSold() const
bool FootClass::CanBeSold() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 UnitSell=, Unsellable= (Ares 3.0): docked on the
		// building's cells, by its key and the unit's.
		int const sold = Library::Gamma12::Docked_Sellable(this);
		if (sold != -1) {
			return sold == 1 || ObjectClass::CanBeSold();
		}
	}
	AbstractType const kind = WhatAmI(); // slot 11
	if ((kind == AbstractType::Unit || kind == AbstractType::Aircraft) && HasAnyLink()) { // 0x65AE30
		TechnoClass * const link = const_cast<FootClass *>(this)->GetNthLink(0); // 0x65AD40
		bool linked = true;
		if constexpr (Fixes::Enabled) {
			// FIX FootSoldNoLink: the executable asks an empty first link
			// its kind (another link being held); this takes it as no
			// building.
			linked = link != nullptr;
		}
		if (linked && link->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(link)->Type->UnitRepair) { // +0x520, +0x16A9
			CoordStruct there;
			link->GetCoords(&there); // slot 18
			CoordStruct here;
			GetCoords(&here);
			double const dx = static_cast<double>(here.X - there.X);
			double const dy = static_cast<double>(here.Y - there.Y);
			double const dz = static_cast<double>(here.Z - there.Z);
			if (FPU::Ftol(Math::sqrt(dx * dx + dy * dy + dz * dz)) < 0x80) { // 0x4CAC40; 0x7C5F00
				return true;
			}
		}
	}
	return ObjectClass::CanBeSold(); // 0x5F42C0
}

// gamemd 0x4D9F70 FootClass::Sell(int)
void FootClass::Sell(int control)
{
	if (control == 0) {
		return;
	}
	if (Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		// LIBRARY Delta3 EVA.Sold=, SellSound= (Phobos 0.3): the type's, the
		// sound where the unit stands.
		VoxClass::Play(Library::Points ? Library::Delta3::Sold_Eva(GetTechnoType(), "EVA_UnitSold") : "EVA_UnitSold",
			-1, -1); // 0x822630; 0x752700
		if (!(Library::Points && Library::Delta3::Sell_Sound_At(this))) {
			VocClass::PlayGlobal(RulesClass::Instance->SellSound, 0x2000, 1.0f, nullptr); // +0x6A4; 0x750920
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): out of a Tank Bunker first.
		Library::Gamma1::Leave_Bunker(this);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 [AudioVisual] DisplayIncome= (Phobos 0.4).
		Library::Delta4::Sale_Start(this);
	}
	Owner->GiveMoney(GetRefund()); // slot 175; 0x4F9950
	if constexpr (Library::Points) {
		Library::Delta4::Sale_Shown(this);
	}
	Stun();    // slot 232
	Limbo();   // slot 53
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): an Ivan bomb on it goes off.
		Library::Gamma2::Sold_Bomb(this);
	}
	UnInit();  // slot 62
}

// gamemd 0x4DB810 FootClass::SetLocation(CoordStruct const &)
void FootClass::SetLocation(CoordStruct const & coords)
{
	bool const moved = coords.X != Location.X || coords.Y != Location.Y || coords.Z != Location.Z; // +0x9C
	if (IsOnMap) { // +0x74
		Mark(MarkType::Up); // slot 73
		ObjectClass::SetLocation(coords); // 0x5F6940
		Mark(MarkType::Down);
	} else {
		ObjectClass::SetLocation(coords);
	}
	if (moved && GetTechnoType()->OpenTopped) { // slot 33; +0x5E4
		UpdatePassengerCoords(); // 0x7104F0
	}
}

// gamemd 0x4D8560 FootClass::GetAttackCoordinates(CoordStruct *) const
CoordStruct * FootClass::GetAttackCoordinates(CoordStruct * result) const
{
	CoordStruct buffer;
	CoordStruct const * answer = nullptr;
	if (GetCurrentMission() != Mission::Attack) { // slot 97
		if (unknown_5A0 != nullptr) { // +0x5A0
			answer = unknown_5A0->GetCenterCoords(&buffer); // slot 22
		} else if (Destination != nullptr) { // +0x5A4
			answer = Destination->GetCenterCoords(&buffer);
		}
	}
	if (answer == nullptr) {
		answer = TechnoClass::GetAttackCoordinates(&buffer); // 0x705CA0
	}
	*result = *answer;
	return result;
}

// gamemd 0x4DA030 FootClass::NextNavigation() (?)
void FootClass::NextNavigation()
{
	if (Destination != nullptr || NavQueue.Count == 0) { // +0x5A4; +0x5BC
		return;
	}
	AbstractClass * const next = NavQueue.Items[0]; // +0x5B0
	if (next == nullptr) {
		return;
	}
	SetDestination(next, true); // slot 288
	NavQueue.RemoveItem(0);     // inline in the executable
	if (NavQueueLoops) {        // +0x6B1
		NavQueue.AddItem(next); // inline; a full queue that may not grow keeps it out
	}
}

#include "session/sessionclass.h"

// gamemd 0x4DCE80 FootClass::IsHarvestableCell(CellStruct const *) const (?)
bool FootClass::IsHarvestableCell(CellStruct const * cell) const
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (!map.IsWithinUsableArea(*cell, true)) { // 0x578460
		return false;
	}
	if (SessionClass::Instance.GameMode == 0 && IsOwnedByCurrentPlayer) { // 0xA8B238; +0x41A
		CoordStruct centre{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
		centre.Z = map.GetZPos(centre); // 0x578080
		if (map.IsLocationShrouded(centre)) { // 0x586360
			return false;
		}
	}
	CoordStruct heading;
	GetDestination(&heading, nullptr); // slot 19
	CellStruct const from(static_cast<short>(heading.X / 256), static_cast<short>(heading.Y / 256));
	bool const onBridge = IsOnBridge(nullptr);       // slot 47
	TechnoTypeClass * const type = GetTechnoType(); // slot 33
	if (!map.AreCellsInSameZone(&from, cell, type->MovementZone, onBridge, false, false)) { // 0x56D100; +0x5B4
		return false;
	}
	CellClass * const target = map.GetCellAt(*cell); // 0x5657A0
	if (target->Land != LandType::Tiberium) { // +0xEC
		return false;
	}
	return IsCellOccupied(target, FacingType::None, -1, nullptr, true) == 0; // slot 107
}

// gamemd 0x4DD0A0 FootClass::ScanForTiberium(CellStruct *, int, int) const
CellStruct * FootClass::ScanForTiberium(CellStruct * result, int range, int unknown) const
{
	(void)unknown;
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct best = Jumpjet_NoCell; // 0x8B3D88
	CoordStruct where;
	CoordStruct const & position = *GetCoords(&where); // slot 18
	CellStruct const home(static_cast<short>(position.X / 256), static_cast<short>(position.Y / 256));
	if (map.GetCellAt(home)->Land == LandType::Tiberium) { // 0x5657A0; +0xEC
		*result = home;
		return result;
	}
	int bestValue = -1;
	// A candidate whose ore is worth more than the best so far replaces it.
	auto consider = [&](CellStruct const & cell) {
		if (IsHarvestableCell(&cell)) { // 0x4DCE80
			int const value = map.GetCellAt(cell)->GetContainedTiberiumValue(); // 0x485020
			if (value > bestValue) {
				bestValue = value;
				best = cell;
			}
		}
	};
	for (int ring = 1; ring < range; ++ring) {
		for (int i = -ring; i <= ring; ++i) {
			consider(CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y - ring)));
			consider(CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y + ring)));
			consider(CellStruct(static_cast<short>(home.X - ring), static_cast<short>(home.Y + i)));
			consider(CellStruct(static_cast<short>(home.X + ring), static_cast<short>(home.Y + i)));
		}
		if (bestValue != -1) {
			break;
		}
	}
	*result = best;
	return result;
}

#include "game/initialvalues.h"

// gamemd 0x4D8FB0 FootClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand FootClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	switch (command) {
	case RadioCommand::QueryOnBuilding: {
		CoordStruct where;
		CoordStruct const * const position = GetCoords(&where); // slot 18
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{position->X, position->Y}); // 0x565730
		ObjectClass const * const building = cell->GetBuilding(); // 0x47C520
		return building == static_cast<ObjectClass const *>(from) ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative;
	}
	case RadioCommand::RequestRepair:
		if (Destination != nullptr) { // +0x5A4
			return RadioCommand::AnswerNegative;
		}
		break;
	case RadioCommand::NotifyLeave:
		if (HasAnyLink() && Destination == static_cast<RadioClass const *>(this)->GetNthLink(0)) { // 0x65AE30, 0x65AD30
			SetDestination(nullptr, true); // slot 288
		}
		if (GetCurrentMission() == Mission::Sleep) { // slot 97
			QueueMission(Mission::Guard, false); // slot 122
			if (ReadyToNextMission()) {           // slot 128
				NextMission();                    // slot 123
			}
		}
		if (GetCurrentMission() == Mission::Enter) {
			QueueMission(Mission::Guard, false);
		}
		if (!unknown_bool_6AF && Destination == nullptr) { // +0x6AF
			CoordStruct const zero{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0}; // 0x8B3DA8
			Scatter(zero, true, true); // slot 93
		}
		break;
	case RadioCommand::QueryMoving:
		data = Destination;
		if (Destination != nullptr) {
			// The executable raises a COM error (E_POINTER) for a missing
			// locomotor; here such a foot is not moving.
			if (Locomotor != nullptr && Locomotor->Is_Moving()) { // +0x674; ILocomotion slot 4
				return RadioCommand::AnswerNegative;
			}
		}
		return RadioCommand::AnswerPositive;
	case RadioCommand::RequestMoveTo: {
		if (data != nullptr) {
			CoordStruct there;
			CoordStruct const * const position = data->GetCoords(&there); // slot 18
			short const x = static_cast<short>(position->X / 256);
			short const y = static_cast<short>(position->Y / 256);
			CellStruct mine;
			CellStruct const * const cell = GetMapCoords(&mine); // slot 110
			if (cell->X == x && cell->Y == y) {
				return RadioCommand::AnswerAwaiting;
			}
		}
		if (GetCurrentMission() == Mission::Guard && QueuedMission == Mission::None) { // +0xB4
			QueueMission(Mission::Move, false);
		}
		if (QueuedMission == Mission::Enter && ReadyToNextMission()) {
			NextMission();
		}
		SetDestination(data, true); // slot 288
		// UpdateTimer (+0xC8) restarted at 0 frames; its Clock word is
		// stored from a stack word (the coordinates' Y when `data` was
		// given), which carries nothing and is left here.
		UpdateTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		UpdateTimer.TimeLeft = 0;
		return RadioCommand::AnswerPositive;
	}
	case RadioCommand::QueryWantEnter:
		if (GetCurrentMission() == Mission::Enter || QueuedMission == Mission::Enter) {
			TechnoClass::ReceiveCommand(from, command, data); // 0x6F4AB0, the answer dropped
			return RadioCommand::AnswerPositive;
		}
		break;
	default:
		break;
	}
	return TechnoClass::ReceiveCommand(from, command, data); // 0x6F4AB0
}
