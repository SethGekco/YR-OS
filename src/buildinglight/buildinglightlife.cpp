#include "buildinglight/buildinglightclass.h"

#include "game/initialvalues.h"
#include "layer/logicclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

DynamicVectorClass<BuildingLightClass *> & BuildingLightClass::Array = InitialValues::BuildingLightClass_Array; // 0x8B4190

namespace {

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
	Destination = AheadOf(owner, RulesClass::Instance->SpotlightLocationRadius);  // +0xC4; rules +0x78C
	CoordStruct const destination = Destination;
	Origin = AheadOf(owner, -RulesClass::Instance->SpotlightMovementRadius);      // +0xB8; rules +0x788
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

// gamemd 0x435B50 BuildingLightClass::~BuildingLightClass()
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
long OPENYR_SYSTEM_CALL BuildingLightClass::Save(IStream * stream, int clearDirty)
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
	Destination = AheadOf(owner, RulesClass::Instance->SpotlightLocationRadius); // +0xC4; rules +0x78C
	CoordStruct const destination = Destination;
	Origin = AheadOf(owner, -RulesClass::Instance->SpotlightMovementRadius);     // +0xB8; rules +0x788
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
	int const inner = RulesClass::Instance->SpotlightLocationRadius; // +0x78C
	if (distance < inner) {
		return 0;
	}
	int const step = (RulesClass::Instance->SpotlightMovementRadius - inner) / 10; // +0x788
	if constexpr (Fixes::Enabled) {
		// FIX SpotlightStrayStepZero: the executable divides by a step of
		// zero (radii fewer than ten leptons apart: idiv, a division
		// fault); this answers 0 then.
		if (step == 0) {
			return 0;
		}
	}
	return (distance - inner) / step;
}

// gamemd 0x436DA0 BuildingLightClass::GetBeamWidth() const (?)
int BuildingLightClass::GetBeamWidth() const
{
	int const stray = GetStrayStep(); // in line (0x436E80's body)
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(stray), 5.973333333333333)) // 0x7E3A98
		+ RulesClass::Instance->SpotlightRadius; // 0x8871E0, +0x7A8
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x436950 BuildingLightClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BuildingLightClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) >= 0) {
		// ObjectClass's no-init constructor (0x5F3B50) and the vtables:
		// nothing to do here.
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&OwnerObject));     // +0xE4; 0x6CF240
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FollowingObject)); // +0xE0
	}
	return result;
}

void BuildingLightClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	std::memcpy(image + 0xB0, &Speed, sizeof Speed);
	Put32(image, 0xB8, static_cast<unsigned>(Origin.X));
	Put32(image, 0xBC, static_cast<unsigned>(Origin.Y));
	Put32(image, 0xC0, static_cast<unsigned>(Origin.Z));
	Put32(image, 0xC4, static_cast<unsigned>(Destination.X));
	Put32(image, 0xC8, static_cast<unsigned>(Destination.Y));
	Put32(image, 0xCC, static_cast<unsigned>(Destination.Z));
	std::memcpy(image + 0xD0, &Acceleration, sizeof Acceleration);
	image[0xD8] = Direction ? 1 : 0;
	Put32(image, 0xDC, static_cast<unsigned>(BehaviourMode));
	Put32(image, 0xE0, IdOf(FollowingObject));
	Put32(image, 0xE4, IdOf(OwnerObject));
}

void BuildingLightClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	std::memcpy(&Speed, image + 0xB0, sizeof Speed);
	Origin = CoordStruct{static_cast<int>(Get32(image, 0xB8)), static_cast<int>(Get32(image, 0xBC)),
		static_cast<int>(Get32(image, 0xC0))};
	Destination = CoordStruct{static_cast<int>(Get32(image, 0xC4)), static_cast<int>(Get32(image, 0xC8)),
		static_cast<int>(Get32(image, 0xCC))};
	std::memcpy(&Acceleration, image + 0xD0, sizeof Acceleration);
	Direction = image[0xD8] != 0;
	BehaviourMode = static_cast<SpotlightBehaviour>(Get32(image, 0xDC));
	FollowingObject = FromId<ObjectClass>(Get32(image, 0xE0)); // an id until swizzled
	OwnerObject = FromId<TechnoClass>(Get32(image, 0xE4));
}
