#include "buildinglight/buildinglightclass.h"

#include "game/initialvalues.h"
#include "layer/logicclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

DynamicVectorClass<BuildingLightClass *> & BuildingLightClass::Array = InitialValues::BuildingLightClass_Array; // 0x8B4190

namespace {

// MERGE: RulesClass::SpotlightMovementRadius (+0x788) and
// SpotlightLocationRadius (+0x78C), YRpp's names, are not declared in
// src/rules/rulesclass.h yet. Until they are, both read 0, the value an
// unread key leaves there.
template<class Rules>
int MovementRadiusOf(Rules const * rules)
{
	if constexpr (requires { rules->SpotlightMovementRadius; }) {
		return rules->SpotlightMovementRadius;
	} else {
		return 0;
	}
}

template<class Rules>
int LocationRadiusOf(Rules const * rules)
{
	if constexpr (requires { rules->SpotlightLocationRadius; }) {
		return rules->SpotlightLocationRadius;
	} else {
		return 0;
	}
}

// The point `radius` leptons ahead of `owner` along its facing, at its
// height. The x87 work of the executable step by step: the facing word,
// sign-extended, less 0x3FFF, times the double at 0x7E2810 (-2 pi /
// 65534); Y is the owner's Y less sine times radius, X is cosine times
// radius plus the owner's X, both truncated.
CoordStruct AheadOf(TechnoClass const * owner, int radius)
{
	CoordStruct const centre = owner->Location; // +0x9C
	int const turn = static_cast<short>(owner->PrimaryFacing.Current().Raw) - 0x3FFF; // +0x388
	double const angle = FPU::Chop_Multiply(static_cast<double>(turn), -9.587672516830327e-05);
	double const reach = static_cast<double>(radius);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(centre.Y), FPU::Chop_Multiply(Math::sin(angle), reach)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), static_cast<double>(centre.X)));
	return CoordStruct{x, y, centre.Z};
}

} // namespace

// gamemd 0x435820 BuildingLightClass::BuildingLightClass(ObjectClass *)
BuildingLightClass::BuildingLightClass(TechnoClass * owner)
	: OwnerObject(owner) // +0xE4
{
	// Speed and Acceleration 0.0, both positions the zero coordinate
	// (0x89C510), Direction clear, no behaviour, nothing followed: the
	// member initializers.
	Array.AddItem(this); // inlined
	if (owner == nullptr) {
		return;
	}
	// MoveAround in line.
	Destination = AheadOf(owner, LocationRadiusOf(RulesClass::Instance));  // +0xC4; rules +0x78C
	CoordStruct const destination = Destination;
	Origin = AheadOf(owner, -MovementRadiusOf(RulesClass::Instance));      // +0xB8; rules +0x788
	SetLocation(destination); // slot 109
	CoordStruct const where = Location; // +0x9C
	// ObjectClass's body directly, then what BuildingLightClass's own slot
	// 54 adds.
	if (ObjectClass::Unlimbo(where, static_cast<DirType>(0))) {
		LogicClass::Instance.AddObject(this, false);
	}
	SetBehaviour(SpotlightBehaviour::Sweep);
	// The place in Array (-1 when the vector refused the light): odd
	// places, and -1, turn the other way.
	BuildingLightClass * const self = this;
	int index = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == self) {
			index = i;
			break;
		}
	}
	Direction = index % 2 != 0; // +0xD8
}

// gamemd 0x4370C0 BuildingLightClass::~BuildingLightClass() (deleting)
BuildingLightClass::~BuildingLightClass()
{
	if (ObjectClass::Limbo()) { // 0x5F4D30, not slot 53
		LogicClass::Instance.RemoveObject(this);
	}
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	BuildingLightClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x437030 BuildingLightClass::Limbo()
// (Ghidra's FUN_00437030; slot 53 of BuildingLightClass's vtable.)
bool BuildingLightClass::Limbo()
{
	if (ObjectClass::Limbo()) {
		LogicClass::Instance.RemoveObject(this);
		return true;
	}
	return false;
}

// gamemd 0x4369C0 BuildingLightClass::Save(IStream *, BOOL)
// (Ghidra's FUN_004369C0; slot 6 of BuildingLightClass's vtable.)
long BuildingLightClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x436F40 BuildingLightClass::ComputeCRC(CRCEngine &) const
// (Ghidra's FUN_00436F40; slot 13 of BuildingLightClass's vtable.)
void BuildingLightClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc);
	crc(Speed);          // +0xB0
	crc(Origin.X);       // +0xB8
	crc(Origin.Y);
	crc(Origin.Z);
	crc(Destination.X);  // +0xC4
	crc(Destination.Y);
	crc(Destination.Z);
	crc(Acceleration);   // +0xD0
	crc(Direction);      // +0xD8
	crc(static_cast<int>(BehaviourMode)); // +0xDC
	if (FollowingObject != nullptr) { // +0xE0
		crc(FollowingObject->Fetch_ID());
	}
	if (OwnerObject != nullptr) { // +0xE4
		crc(OwnerObject->Fetch_ID());
	}
}

// gamemd 0x436A40 BuildingLightClass::MoveAround(TechnoClass const *) (?)
// (Ghidra's FUN_00436A40. Named by behavior.)
void BuildingLightClass::MoveAround(TechnoClass const * owner)
{
	Destination = AheadOf(owner, LocationRadiusOf(RulesClass::Instance)); // +0xC4; rules +0x78C
	CoordStruct const destination = Destination;
	Origin = AheadOf(owner, -MovementRadiusOf(RulesClass::Instance));     // +0xB8; rules +0x788
	SetLocation(destination); // slot 109
}

// gamemd 0x436E80 BuildingLightClass::GetStrayStep() const (?)
// (Ghidra's FUN_00436E80. Named by behavior.)
int BuildingLightClass::GetStrayStep() const
{
	CoordStruct ownerBuffer;
	CoordStruct const * const home = OwnerObject->GetCoords(&ownerBuffer); // +0xE4, unchecked; slot 18
	CoordStruct lightBuffer;
	CoordStruct const * const here = GetCoords(&lightBuffer); // slot 18
	double const dy = static_cast<double>(here->Y - home->Y);
	double const dz = static_cast<double>(here->Z - home->Z);
	double const dx = static_cast<double>(here->X - home->X);
	double sum = FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), FPU::Chop_Multiply(dz, dz));
	sum = FPU::Chop_Add(sum, FPU::Chop_Multiply(dx, dx));
	int const distance = FPU::Ftol(Math::sqrt(sum));
	int const inner = LocationRadiusOf(RulesClass::Instance); // +0x78C
	if (distance < inner) {
		return 0;
	}
	int const step = (MovementRadiusOf(RulesClass::Instance) - inner) / 10; // +0x788
	// The original divides by a step of zero (radii fewer than ten
	// leptons apart); here that answers 0.
	if (step == 0) {
		return 0;
	}
	return (distance - inner) / step;
}
