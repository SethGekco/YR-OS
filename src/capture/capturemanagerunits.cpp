#include "capture/capturemanagerclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/alpha6.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/delta6.h"
#include "library/library.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "temporal/temporalclass.h"
#include "team/teamtypeclass.h"
#include "team/teamclass.h"
#include "foot/footclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <new>

namespace {

void Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

unsigned Get32(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

// A pointer as the four bytes a saved game holds, and back (the value the
// swizzle manager then replaces).
unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

template<class T>
T * FromId(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// The node the executable makes in line (operator new of 0x14 bytes): its
// link timer started now with no time (StartTime = CurrentFrame, TimeLeft =
// 0), only when the allocation succeeded, as the executable's in-line
// construction tests it (its callers then write through a null node).
ControlNode * NewNode()
{
	ControlNode * const node = new (std::nothrow) ControlNode;
	if (node != nullptr) {
		node->LinkDrawTimer.StartTime = Unsorted::CurrentFrame; // +0x08
		node->LinkDrawTimer.TimeLeft = 0;                        // +0x10
	}
	return node;
}

} // namespace

// gamemd 0x471890 CaptureManagerClass::CaptureManagerClass()
CaptureManagerClass::CaptureManagerClass()
	: AbstractClass()
	, ControlNodes()
	, MaxControlNodes(1)
	, InfiniteMindControl(false)
	, OverloadDeathSoundPlayed(false)
	, OverloadPipState(0)
	, Owner(nullptr)
	, OverloadDamageDelay(0x1E)
{
	// DynamicVectorClass::AddItem, inlined.
	Array.AddItem(this);
}

// gamemd 0x471950 CaptureManagerClass::CaptureManagerClass(noinit_t) (?)
void CaptureManagerClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) sets the vtables only.
	ControlNodes.Items = nullptr;       // +0x28
	ControlNodes.Capacity = 0;          // +0x2C
	ControlNodes.IsInitialized = true;  // +0x30
	ControlNodes.IsAllocated = false;   // +0x31
	ControlNodes.CapacityIncrement = 10; // +0x38
	ControlNodes.Count = 0;             // +0x34
	// The list's vtable (0x7E4BA4) and the four of the object (0x7E4B40 ..)
	// have no counterpart here. MaxControlNodes is not touched.
}

// gamemd 0x4719A0 CaptureManagerClass::~CaptureManagerClass()
// gamemd 0x4729C0 CaptureManagerClass::~CaptureManagerClass() (deleting)
CaptureManagerClass::~CaptureManagerClass()
{
	// Array.Remove, inlined: the first equal entry (FindItemIndex through
	// the vector's vtable) is taken out. The node list's destructor frees
	// its storage when it is its own; the nodes are not deleted.
	Array.RemoveItem(Array.FindItemIndex(this));
}

// gamemd 0x472140 CaptureManagerClass::FreeAll()
void CaptureManagerClass::FreeAll()
{
	for (int i = ControlNodes.Count - 1; i >= 0; --i) { // +0x34
		FreeUnit(ControlNodes.Items[i]->Unit);           // +0x28
	}
}

// gamemd 0x471FF0 CaptureManagerClass::FreeUnit(TechnoClass *)
bool CaptureManagerClass::FreeUnit(TechnoClass * unit)
{
	if (unit == nullptr) {
		return false;
	}
	// The scan goes on after a match: every node of the unit is freed.
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		ControlNode * const node = ControlNodes.Items[i];
		if (node->Unit != unit) {
			continue;
		}
		if (unit->MindControlRingAnim != nullptr) { // +0x2C8
			unit->MindControlRingAnim->UnInit();    // slot 62
			unit->MindControlRingAnim = nullptr;
		}
		if constexpr (Library::Points) {
			Library::Delta3::Forget_Ring(unit);
		}
		CoordStruct const where = unit->Location; // +0x9C
		int const sound = unit->GetTechnoType()->MindClearedSound; // +0x5B0
		// LIBRARY Beta4 fix 70 (NPatch Extended): for the two houses only.
		if (Library::Points && !Library::Beta4::Hears_Mind_Cleared(Owner, unit, node->OriginalOwner)) {
		} else if (Library::Points && Library::Delta6::Mind_Clear_Hushed()) {
			// LIBRARY Delta6 RemoveMindControl.Silent=,
			// MindControl.Permanent.ReplaceSilent= (Phobos 0.5): none.
		} else if (sound != -1) {
			VocClass::PlayAt(sound, where, nullptr);
		} else if (RulesClass::Instance->MindClearedSound != -1) { // +0x264
			VocClass::PlayAt(RulesClass::Instance->MindClearedSound, where, nullptr);
		}
		unit->SetOwningHouse(node->OriginalOwner, true); // slot 245
		DecideUnitFate(unit);
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (Ares 0.2): a freed building on guard.
			Library::Gamma2::Free_Building(unit);
		}
		unit->MindControlledBy = nullptr; // +0x2C0
		// The node is read again at its index, deleted (operator delete,
		// no destructor) and its entry removed (DynamicVectorClass::
		// RemoveItem, inlined).
		::operator delete(ControlNodes.Items[i]);
		ControlNodes.RemoveItem(i);
	}
	return true;
}

// gamemd 0x471F90 CaptureManagerClass::ForgetUnit(TechnoClass *) (?)
bool CaptureManagerClass::ForgetUnit(TechnoClass * unit)
{
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		ControlNode * const node = ControlNodes.Items[i];
		if (node->Unit == unit) {
			::operator delete(node);
			ControlNodes.RemoveItem(i);
		}
	}
	return true;
}

// gamemd 0x472330 CaptureManagerClass::SetOriginalOwnerToCivilian(TechnoClass *) (?)
bool CaptureManagerClass::SetOriginalOwnerToCivilian(TechnoClass * unit)
{
	int const side = SideClass::FindIndex("Civilian"); // 0x818164
	HouseClass * civilian = nullptr;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->SideIndex == side) { // +0x34, +0xBC
			civilian = house;
			break;
		}
	}
	if (civilian == nullptr) {
		return false;
	}
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		if (ControlNodes.Items[i]->Unit == unit) {
			ControlNodes.Items[i]->OriginalOwner = civilian;
		}
	}
	return true;
}

// gamemd 0x4723B0 CaptureManagerClass::DecideUnitFate(TechnoClass *)
void CaptureManagerClass::DecideUnitFate(TechnoClass * unit)
{
	if (unit == nullptr) {
		return;
	}
	bool const isFoot = (unit->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14 bit 4
	if (isFoot && static_cast<FootClass *>(unit)->Team != nullptr) { // +0x5D4
		static_cast<FootClass *>(unit)->Team->LiberateMember(static_cast<FootClass *>(unit), -1, false); // 0x6EA870
	}
	if (unit->TemporalImUsing != nullptr && unit->TemporalImUsing->Target != nullptr) { // +0x274; +0x28
		unit->TemporalImUsing->LetGo(); // 0x71ABC0
	}
	if (unit->GetTechnoType()->OpenTopped) { // slot 33; +0x5E4
		unit->SetTargetForPassengers(nullptr); // 0x710550
	}
	HouseClass * const house = Owner->Owner; // +0x48; +0x21C
	// The original keeps this in the argument's own stack slot.
	bool const otherHouse = unit->Owner != house;
	if (unit->Owner->IsHumanPlayer) { // +0x1EC
		return;
	}
	RulesClass const * const rules = RulesClass::Instance;
	// The table of chances (team, grinder, bio reactor, hunt, nothing, in
	// that order of the choices 1 to 5) by what the controller's house
	// lacks; `kind` only names the case in the debug line.
	int kind;
	DynamicVectorClass<int> const * table;
	if (house->Available_Money() < rules->AICaptureLowMoneyMark) { // IHouse slot 6; +0xEBC
		kind = 0; // "Low on Money"
		table = &rules->AICaptureLowMoney; // +0xEA0
	} else if (!(house->GetPowerPercentage() >= 1.0)) { // 0x4FCE30; fcomp with 1.0 (0x7E1718), C0: a NaN counts as low
		kind = 1; // "Low on Power"
		table = &rules->AICaptureLowPower; // +0xE84
	} else {
		// The health stored as a float, divided on the x87 by the type's
		// Strength, against the mark (a float); C0 again for a NaN.
		float const health = FPU::Chop_To_Float(static_cast<double>(unit->Health)); // +0x6C
		double const share = FPU::Chop_Divide(static_cast<double>(health),
			static_cast<double>(unit->GetTechnoType()->Strength)); // slot 33; +0xA0
		if (!(share >= static_cast<double>(rules->AICaptureWoundedMark))) { // +0xEC0
			kind = 2; // "Unit is Wounded"
			table = &rules->AICaptureWounded; // +0xE68
		} else {
			kind = 3; // "Nothing Special"
			table = &rules->AICaptureNormal; // +0xE4C
		}
	}
	(void)kind;
	int const roll = ScenarioClass::Instance->Random.RandomRanged(1, 100); // +0x218; 0x65C7E0
	// The entries are summed until the sum reaches the roll; the choice is
	// the number of entries taken. Running out of entries, or reaching a
	// sixth one, ends the whole decision.
	int choice = 0;
	int sum = 0;
	for (int index = 0; sum < roll; ++index) {
		if (choice == 6 || index == table->Count) { // +0x10
			return;
		}
		++choice;
		sum += table->GetItem(index); // slot 6
	}
	// "AICapture: I think (%s) so I roll a %d and decide (%s) with a %s."
	// (0x81B748, the type's ID at +0x64): the debug print 0x4068E0, empty
	// in the executable.
	TechnoClass * const controller = Owner; // +0x48
	TeamClass * const controllerTeam = controller != nullptr
			&& (controller->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		? static_cast<FootClass *>(controller)->Team // +0x5D4
		: nullptr;
	if (controllerTeam != nullptr && controllerTeam->Type->MindControlDecision != 0) { // +0x24; +0xC0
		// "AICapture: Capturer's Team overrides with (%s)." (0x81B714)
		choice = controllerTeam->Type->MindControlDecision;
	}
	bool done;
	switch (choice) {
	case 1: // "Add To Team": into the controller's team, the unit's own house only
		if (otherHouse || controllerTeam == nullptr) {
			done = false;
			break;
		}
		done = controllerTeam->AddMemberForced(isFoot ? static_cast<FootClass *>(unit) : nullptr); // 0x6EA4F0
		break;
	case 2: // "Put in Grinder"
		done = unit->EnterGrinder(); // slot 207
		break;
	case 3: // "Put in Bio Reactor"
		done = unit->EnterBioReactor(); // slot 208
		break;
	case 5: // "Do Nothing"
		return;
	default: // "Go to Hunt" and "<Don't care>"
		done = false;
		break;
	}
	if (done) {
		return;
	}
	// "AICapture: Naw, let's put him in hunt." (0x81B6EC)
	unit->QueueMission(Mission::Hunt, false); // slot 122
}

#include "particle/particlesystemclass.h"

// gamemd 0x471A50 CaptureManagerClass::HandleOverload()
void CaptureManagerClass::HandleOverload()
{
	if (!InfiniteMindControl) { // +0x40
		return;
	}
	if (OverloadPipState > 0) { // +0x44
		--OverloadPipState;
	}
	if (OverloadDamageDelay > 0) { // +0x4C
		--OverloadDamageDelay;
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Overload.* (Phobos 0.5): the owner type's own.
		if (Library::Delta6::Overload(this)) {
			return;
		}
	}
	RulesClass const * const rules = RulesClass::Instance;
	// The first step whose count reaches the units held, the last one at
	// most (the table is read unchecked: it must not be empty).
	int step = 0;
	int const held = ControlNodes.Count; // +0x34
	if (rules->OverloadCount.Items[0] < held) { // +0xEEC
		while (step < rules->OverloadCount.Count - 1) { // +0xEF8
			++step;
			if (!(rules->OverloadCount.Items[step] < held)) {
				break;
			}
		}
	}
	OverloadDamageDelay = rules->OverloadFrames.Items[step]; // +0xF24
	int damage = rules->OverloadDamage.Items[step];          // +0xF08
	if (damage <= 0) {
		OverloadDeathSoundPlayed = false; // +0x41
		return;
	}
	OverloadPipState = 10;
	Owner->ReceiveDamage(&damage, 0, rules->C4Warhead, nullptr, false, false, nullptr); // +0x48; slot 91; +0xFA8
	if (!OverloadDeathSoundPlayed) {
		CoordStruct const where = Owner->Location; // +0x9C
		VocClass::PlayAt(rules->MasterMindOverloadDeathSound, where, nullptr); // +0x258; 0x7509E0
		OverloadDeathSoundPlayed = true;
	}
	for (int i = 0; i < 5; ++i) {
		CoordStruct where = Owner->Location;
		int const dy = ScenarioClass::Instance->Random.RandomRanged(-200, 200); // +0x218; 0x65C7E0
		int const dx = ScenarioClass::Instance->Random.RandomRanged(-200, 200);
		where.X += dx;
		where.Y += dy;
		where.Z += 100;
		GameNew<ParticleSystemClass>(rules->DefaultSparkSystem, where, nullptr, nullptr, CoordStruct{0, 0, 0}, nullptr); // +0x1020; 0x62DC50, the zero coords 0x89E138
	}
	if (step > 0 && Owner->IsAlive) { // +0x90
		// 0.015 and 0.03 as floats (0x3C75C28F, 0x3CF5C28F).
		float rocking = step == 1 ? 0.015f : 0.03f;
		if (ScenarioClass::Instance->Random.RandomRanged(0, 100) < 50) {
			rocking = -rocking;
		}
		Owner->RockingSidewaysPerFrame = rocking; // +0x330
	}
}

// gamemd 0x471D40 CaptureManagerClass::CaptureUnit(AbstractClass *)
bool CaptureManagerClass::CaptureUnit(AbstractClass * target)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 MindControl.Permanent= (Ares 0.1): the same, the
		// controlled taken again, no node limit.
		if (Library::Gamma1::Perma_Armed()) {
			return Library::Gamma1::Perma_Capture(this, target);
		}
		// LIBRARY Alpha6 IsPermaControlled (1.08 SE): an armed capture is
		// the Psychic Dominator's kind.
		if (Library::Alpha6::Perma_Armed()) {
			return Library::Alpha6::Perma_Capture(this, target);
		}
	}
	if (target == nullptr) {
		return false;
	}
	TechnoClass * const techno = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
		? static_cast<TechnoClass *>(target)
		: nullptr;
	if (!CanCapture(techno)) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 MultiMindControl.ReleaseVictim= (Phobos 0.2).
		Library::Delta2::Release_First(this);
		// LIBRARY Delta6 MindControlSize= (Phobos 0.5): room by size.
		Library::Delta6::Make_Room(this, techno);
	}
	// LIBRARY Delta2 (Phobos 0.2): InfiniteMindControl= keeps its victims.
	if (MaxControlNodes == 1 && !(Library::Points && Library::Delta2::Keep_Victims(InfiniteMindControl))) { // +0x3C
		// FreeAll, inlined.
		for (int i = ControlNodes.Count - 1; i >= 0; --i) {
			FreeUnit(ControlNodes.Items[i]->Unit);
		}
	}
	HouseClass * const original = techno->GetOwningHouse(); // slot 15
	if (!techno->SetOwningHouse(Owner->GetOwningHouse(), true)) { // slot 245
		return false;
	}

	ControlNode * const node = NewNode();
	node->OriginalOwner = original; // +0x04
	node->Unit = techno;            // +0x00
	ControlNodes.AddItem(node);     // inlined
	techno->MindControlledBy = Owner; // +0x2C0
	// The link timer starts with the rules' frames. (The timer's clock word
	// receives a stale stack value in the executable; it carries no data.)
	node->LinkDrawTimer.StartTime = Unsorted::CurrentFrame;
	node->LinkDrawTimer.TimeLeft = RulesClass::Instance->MindControlAttackLineFrames; // +0x310

	// The unit stops (Guard, slot 244) unless it is a simple deployer
	// deploying (Unload), or it is selling or being built.
	Mission const mission = techno->CurrentMission; // +0xAC
	bool const deploying = techno->WhatAmI() == AbstractType::Unit
		&& static_cast<UnitClass *>(techno)->Type->IsSimpleDeployer // +0x6C4, +0xE13
		&& mission == Mission::Unload;
	if (!deploying && mission != Mission::Selling && mission != Mission::Construction) {
		techno->Guard();
	}
	DecideUnitFate(techno);

	// The ring: over a building by its height in levels (Height times the
	// level height, InitialValues::g_89e178), over anything else by its
	// type's MindControlRingOffset; on a building it is drawn 1024 leptons
	// nearer (ZAdjust).
	BuildingClass * building = nullptr;
	int raise = 0;
	CoordStruct where{};
	if (target->WhatAmI() == AbstractType::Building) {
		building = static_cast<BuildingClass *>(target);
		raise = building->Type->Height * InitialValues::g_89e178; // +0x520, +0xEF4
		techno->GetCoords(&where); // slot 18
	} else {
		raise = techno->GetTechnoType()->MindControlRingOffset; // +0x60C
		if constexpr (Library::Points) {
			// LIBRARY Delta6 [AudioVisual] MindControlRingOffset= (Phobos 0.5).
			raise = Library::Delta6::Ring_Offset(techno->GetTechnoType(), raise);
		}
		techno->GetCoords(&where);
	}
	where.Z += raise;
	// LIBRARY Delta2 MindControl.Anim= (Phobos 0.2).
	AnimClass * const ring = GameNew<AnimClass>(Library::Points
			? Library::Delta2::Control_Anim(RulesClass::Instance->ControlledAnimationType)
			: RulesClass::Instance->ControlledAnimationType,
		where, 0, 1, 0x600u, 0, false); // +0x320
	techno->MindControlRingAnim = ring; // +0x2C8
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): kept for an uncloak.
		Library::Delta3::Note_Ring(techno, ring, raise, building != nullptr);
	}
	if (ring != nullptr) {
		ring->SetOwnerObject(techno);
		if (building != nullptr) {
			ring->ZAdjust = -1024; // +0x100
		}
	}
	return true;
}

// gamemd 0x472160 CaptureManagerClass::DrawLinks()
void CaptureManagerClass::DrawLinks()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): none from a parasite inside a victim.
		if (Library::Gamma1::Hide_Links(this)) {
			return;
		}
	}
	// LIBRARY Beta4 fix 63 (NPatch Extended): or a carrier of it.
	bool const ownerSelected = Owner->IsSelected || (Library::Points && Library::Beta4::Carrier_Selected(Owner)); // +0x48, +0x83
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		ControlNode * const node = ControlNodes.Items[i];
		TechnoClass * const unit = node->Unit;
		// The link timer, inlined: time left.
		bool show = node->LinkDrawTimer.GetTimeLeft() > 0;
		if (unit->IsSelected) {
			show = true;
		}
		if (Owner == nullptr || unit == nullptr || (!ownerSelected && !show)) {
			continue;
		}
		CoordStruct to{unit->Location.X, unit->Location.Y,
			unit->Location.Z + unit->GetTechnoType()->LeptonMindControlOffset}; // +0x9C, +0x3DC
		if constexpr (Library::Points) {
			// LIBRARY Delta6 [AudioVisual] LeptonMindControlOffset= (Phobos 0.5).
			to.Z = unit->Location.Z
				+ Library::Delta6::Lepton_Offset(unit->GetTechnoType(), unit->GetTechnoType()->LeptonMindControlOffset);
		}
		ColorStruct const color = Owner->Owner->Color; // +0x21C, +0x56F9
		CoordStruct from;
		Owner->GetFLH(&from, -1 - i % 5, CoordStruct{0, 0, 0}); // slot 44
		if constexpr (Library::Points) {
			// LIBRARY Beta4 fix 62 (NPatch Extended): from the outermost
			// transport.
			Library::Beta4::Link_From(Owner, &from);
		}
		ObjectClass::DrawALinkTo(from.X, from.Y, from.Z, to.X, to.Y, to.Z, color); // 0x704E40
	}
}

void CaptureManagerClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	Put32(image, 0x28, IdOf(ControlNodes.Items));
	Put32(image, 0x2C, static_cast<unsigned>(ControlNodes.Capacity));
	image[0x30] = ControlNodes.IsInitialized ? 1 : 0;
	image[0x31] = ControlNodes.IsAllocated ? 1 : 0;
	Put32(image, 0x34, static_cast<unsigned>(ControlNodes.Count));
	Put32(image, 0x38, static_cast<unsigned>(ControlNodes.CapacityIncrement));
	Put32(image, 0x3C, static_cast<unsigned>(MaxControlNodes));
	image[0x40] = InfiniteMindControl ? 1 : 0;
	image[0x41] = OverloadDeathSoundPlayed ? 1 : 0;
	Put32(image, 0x44, static_cast<unsigned>(OverloadPipState));
	Put32(image, 0x48, IdOf(Owner));
	Put32(image, 0x4C, static_cast<unsigned>(OverloadDamageDelay));
}

void CaptureManagerClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	// The node list is made anew by Load.
	MaxControlNodes = static_cast<int>(Get32(image, 0x3C));
	InfiniteMindControl = image[0x40] != 0;
	OverloadDeathSoundPlayed = image[0x41] != 0;
	OverloadPipState = static_cast<int>(Get32(image, 0x44));
	Owner = FromId<TechnoClass>(Get32(image, 0x48));
	OverloadDamageDelay = static_cast<int>(Get32(image, 0x4C));
}

// gamemd 0x4728E0 CaptureManagerClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL CaptureManagerClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	unsigned char word[4];
	int const count = ControlNodes.Count; // +0x34
	Put32(word, 0, static_cast<unsigned>(count));
	long written = stream->Write(word, 4, nullptr);
	if (static_cast<int>(written) < 0) {
		return written;
	}
	for (int i = 0; i < count; ++i) {
		ControlNode const * const node = ControlNodes.Items[i];
		// The original owner, then the unit (the node's first word). Quirk
		// kept: only the second write's result is looked at.
		Put32(word, 0, IdOf(node->OriginalOwner));
		stream->Write(word, 4, nullptr);
		Put32(word, 0, IdOf(node->Unit));
		written = stream->Write(word, 4, nullptr);
		if (static_cast<int>(written) < 0) {
			return written;
		}
	}
	return result;
}

// gamemd 0x472720 CaptureManagerClass::Load(IStream *)
long OPENYR_SYSTEM_CALL CaptureManagerClass::Load(IStream * stream)
{
	long result = Internal_Load(stream);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor, in line: the vtables again and an empty
	// node list (the vector constructor with no storage, 0x473140, then
	// the increment and count of DynamicVectorClass). What the image held
	// of the list is not freed.
	ControlNodes.Items = nullptr;
	ControlNodes.Capacity = 0;
	ControlNodes.IsInitialized = true;
	ControlNodes.IsAllocated = false;
	ControlNodes.Count = 0;
	ControlNodes.CapacityIncrement = 10;

	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner)); // +0x48

	unsigned char word[4] = {};
	result = stream->Read(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(Get32(word, 0));
	for (int i = 0; i < count; ++i) {
		ControlNode * const node = NewNode();
		unsigned char owner[4] = {};
		unsigned char unit[4] = {};
		result = stream->Read(owner, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		result = stream->Read(unit, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		node->OriginalOwner = FromId<HouseClass>(Get32(owner, 0));
		node->Unit = FromId<TechnoClass>(Get32(unit, 0));
		// The timer again: started now, nothing left (the clock word takes
		// a stale stack value in the executable).
		node->LinkDrawTimer.StartTime = Unsorted::CurrentFrame;
		node->LinkDrawTimer.TimeLeft = 0;
		ControlNodes.AddItem(node); // inlined
	}
	// The executable walks the count it read; a node AddItem could not
	// take (out of memory) would be read past the list, so the walk also
	// stops at the list's end here.
	for (int i = 0; i < count && i < ControlNodes.Count; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ControlNodes.Items[i]->OriginalOwner));
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ControlNodes.Items[i]->Unit));
	}
	return result;
}
