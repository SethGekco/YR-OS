#include "capture/capturemanagerclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "pending/seams_lower.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <new>

namespace {

// MERGE: [AudioVisual] MindClearedSound (RulesClass +0x264, YRpp's name) is
// not declared in src/rules/rulesclass.h yet; until it is, a unit whose type
// has no sound of its own is freed silently.
template<class Rules>
int MindClearedSoundOf(Rules const * rules)
{
	if constexpr (requires { rules->MindClearedSound; }) {
		return rules->MindClearedSound;
	} else {
		return -1;
	}
}

// MERGE: [General] MindControlAttackLineFrames (RulesClass +0x310, YRpp's
// name) is not declared yet; until it is, a new link is not drawn for any
// frames of its own.
template<class Rules>
int MindControlAttackLineFramesOf(Rules const * rules)
{
	if constexpr (requires { rules->MindControlAttackLineFrames; }) {
		return rules->MindControlAttackLineFrames;
	} else {
		return 0;
	}
}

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
// 0). Deliberate change: a failed allocation is not written through.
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
		CoordStruct const where = unit->Location; // +0x9C
		int const sound = unit->GetTechnoType()->MindClearedSound; // +0x5B0
		if (sound != -1) {
			VocClass::PlayAt(sound, where, nullptr);
		} else if (MindClearedSoundOf(RulesClass::Instance) != -1) { // +0x264
			VocClass::PlayAt(MindClearedSoundOf(RulesClass::Instance), where, nullptr);
		}
		unit->SetOwningHouse(node->OriginalOwner, true); // slot 245
		DecideUnitFate(unit);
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

// pending 0x4723B0 CaptureManagerClass::DecideUnitFate(TechnoClass *)
void CaptureManagerClass::DecideUnitFate(TechnoClass * unit)
{
	Pending::Call<void>(0x4723B0, this, unit);
}

// gamemd 0x471D40 CaptureManagerClass::CaptureUnit(AbstractClass *)
bool CaptureManagerClass::CaptureUnit(AbstractClass * target)
{
	if (target == nullptr) {
		return false;
	}
	TechnoClass * const techno = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
		? static_cast<TechnoClass *>(target)
		: nullptr;
	if (!CanCapture(techno)) {
		return false;
	}
	if (MaxControlNodes == 1) { // +0x3C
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
	node->LinkDrawTimer.TimeLeft = MindControlAttackLineFramesOf(RulesClass::Instance); // +0x310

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
		techno->GetCoords(&where);
	}
	where.Z += raise;
	AnimClass * const ring = GameNew<AnimClass>(RulesClass::Instance->ControlledAnimationType, where, 0, 1, 0x600u, 0, false); // +0x320
	techno->MindControlRingAnim = ring; // +0x2C8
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
	bool const ownerSelected = Owner->IsSelected; // +0x48, +0x83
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
		CoordStruct const to{unit->Location.X, unit->Location.Y,
			unit->Location.Z + unit->GetTechnoType()->LeptonMindControlOffset}; // +0x9C, +0x3DC
		ColorStruct const color = Owner->Owner->Color; // +0x21C, +0x56F9
		CoordStruct from;
		Owner->GetFLH(&from, -1 - i % 5, CoordStruct{0, 0, 0}); // slot 44
		Seam::ObjectClass_DrawALinkTo(Owner, from.X, from.Y, from.Z, to.X, to.Y, to.Z, color);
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
long CaptureManagerClass::Save(IStream * stream, int clearDirty)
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
long CaptureManagerClass::Load(IStream * stream)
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
