#include "object/objectclass.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "alphashape/alphashapeclass.h"
#include "anim/animclass.h"
#include "bomb/bombclass.h"
#include "display/displayclass.h"
#include "graphics/shpstruct.h"
#include "layer/logicclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "linetrail/linetrail.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/destroyedobjects.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

// gamemd 0x5F5C60 ObjectClass::GetHealthPercentage() const (?)
double ObjectClass::GetHealthPercentage() const
{
	// Health is read before the type is fetched through the vtable. A
	// Strength of zero gives the x87's infinity (or NaN for no health).
	int const health = Health;
	return FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(GetType()->Strength));
}

// gamemd 0x5F5C80 ObjectClass::SetHealthPercentage(double)
void ObjectClass::SetHealthPercentage(double percentage)
{
	// The x87 compare against the zero at 0x7E2800: below, equal or
	// unordered all empty the object.
	if (!(percentage > 0.0)) {
		Health = 0;
		return;
	}
	Health = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetType()->Strength), percentage));
	if (Health == 0) {
		Health = 1;
	}
}

// gamemd 0x5F5CD0 ObjectClass::IsRedHP() const
bool ObjectClass::IsRedHP() const
{
	return GetHealthPercentage() <= RulesClass::Instance->ConditionRed && 0 < Health;
}

// gamemd 0x5F5D20 ObjectClass::IsYellowHP() const
bool ObjectClass::IsYellowHP() const
{
	// The quotient is computed afresh for each compare in the original.
	if (RulesClass::Instance->ConditionRed < GetHealthPercentage()) {
		if (GetHealthPercentage() <= RulesClass::Instance->ConditionYellow) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F5D90 ObjectClass::IsGreenHP() const
bool ObjectClass::IsGreenHP() const
{
	return RulesClass::Instance->ConditionYellow < GetHealthPercentage();
}

// gamemd 0x5F5DD0 ObjectClass::GetHealthStatus() const
HealthState ObjectClass::GetHealthStatus() const
{
	RulesClass const & rules = *RulesClass::Instance;
	if (GetHealthPercentage() <= rules.ConditionRed && 0 < Health) {
		return HealthState::Red;
	}
	// Each compare recomputes the quotient, as in the original; a NaN
	// quotient (no health, no strength) falls through to green.
	if (rules.ConditionRed < GetHealthPercentage() && GetHealthPercentage() <= rules.ConditionYellow) {
		return HealthState::Yellow;
	}
	return HealthState::Green;
}

// gamemd 0x5F6B60 ObjectClass::IsOnFloor()
bool ObjectClass::IsOnFloor() const
{
	// Below two cell levels above the ground. The height goes through the
	// vtable (slot 114).
	if (IsOnMap) {
		if (GetHeight() < Unsorted::LevelHeight * 2) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F6B90 ObjectClass::IsInAir()
bool ObjectClass::IsInAir() const
{
	// The complement of IsOnFloor for an object on the map; off the map it
	// is neither.
	if (IsOnMap) {
		if (Unsorted::LevelHeight * 2 <= GetHeight()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F6C10 ObjectClass::IsSurfaced()
bool ObjectClass::IsSurfaced() const
{
	return -20 < GetHeight();
}

// gamemd 0x4263C0 ObjectClass::GetUIName() const
// (`mov eax, 0x8182E0; ret`, the string L"No name")
WideChar const * ObjectClass::GetUIName() const
{
	static WideChar const NoName[] = u"No name";
	return NoName;
}

// gamemd 0x5F65A0 ObjectClass::GetCoords(CoordStruct *) const
CoordStruct * ObjectClass::GetCoords(CoordStruct * result) const
{
	result->X = Location.X;
	result->Y = Location.Y;
	result->Z = Location.Z;
	return result;
}

// gamemd 0x41BE00 ObjectClass::GetRenderCoords(CoordStruct *) const
// (the ObjectClass slot; the class is converted here although the function
// lies in the lower range)
CoordStruct * ObjectClass::GetRenderCoords(CoordStruct * result) const
{
	CoordStruct coords;
	*result = *GetCoords(&coords);
	return result;
}

// gamemd 0x4263D0 ObjectClass::GetFLH(CoordStruct *, int, CoordStruct) const
// GetCoords (slot 18) with 50 added to Z. The weapon index and the base
// coordinates are not read.
CoordStruct * ObjectClass::GetFLH(CoordStruct * result, int, CoordStruct) const
{
	CoordStruct coords;
	GetCoords(&coords);
	result->X = coords.X;
	result->Y = coords.Y;
	result->Z = coords.Z + 50;
	return result;
}

// gamemd 0x5F6BD0 ObjectClass::GetYSort() const
int ObjectClass::GetYSort() const
{
	// Two calls, the first one's Y plus the second one's X.
	CoordStruct first;
	CoordStruct second;
	int const y = GetRenderCoords(&first)->Y;
	return y + GetRenderCoords(&second)->X;
}

// gamemd 0x41BEA0 ObjectClass::GetMapCoords(CellStruct *) const
// (Ghidra's FUN_0041bea0; the name is the slot's in YRpp's ObjectClass.h)
CellStruct * ObjectClass::GetMapCoords(CellStruct * result) const
{
	// Leptons to cells, divided by 256 toward zero: a negative coordinate
	// has 255 added before the arithmetic shift.
	int const x = Location.X;
	int const y = Location.Y;
	result->X = static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8);
	result->Y = static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8);
	return result;
}

// gamemd 0x5F6960 ObjectClass::GetCell() const
CellClass * ObjectClass::GetCell() const
{
	// The original calls MapClass::GetTargetCell on Location twice and
	// keeps the second answer; the calls have the same effect.
	return MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y});
}

// gamemd 0x5F5F00 ObjectClass::GetCellLevel() const
int ObjectClass::GetCellLevel() const
{
	CellClass const * cell = GetCell();
	return (OnBridge ? 4 : 0) + static_cast<int>(cell->Level);
}

// gamemd 0x5F5B50 ObjectClass::AttachTrigger(TagClass*)
bool ObjectClass::AttachTrigger(TagClass * tag)
{
	TagClass * const old = AttachedTag;
	if (old != nullptr) {
		--old->InstanceCount;
		AttachedTag = nullptr;
	}
	if (tag != nullptr) {
		AttachedTag = tag;
		++tag->InstanceCount;
		return true;
	}
	return false;
}

// gamemd 0x5F5B4C ObjectClass::ReplaceTag(TagClass*)
bool ObjectClass::ReplaceTag(TagClass * tag)
{
	// The executable's entry is four bytes before AttachTrigger and runs
	// into its body: the two names share one function.
	return AttachTrigger(tag);
}

// gamemd 0x5F6CD0 ObjectClass::IsCrushable(TechnoClass*)
bool ObjectClass::IsCrushable(TechnoClass const * crusher) const
{
	bool const isTechno = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
	if (crusher != nullptr) {
		// An OmniCrusher runs over any techno that does not resist it, except
		// buildings, allies and iron-curtained objects.
		if (crusher->GetTechnoType()->OmniCrusher && isTechno) {
			if (!GetTechnoType()->OmniCrushResistant) {
				if (WhatAmI() != AbstractType::Building) {
					// The ally test is the crusher's owner's (0x5F6D1A reads
					// [edi+0x21C]), called through whatever it holds.
					HouseClass const * const owner = crusher->Owner;
					bool allied = false;
					if constexpr (Fixes::Enabled) {
						// FIX CrushableNullOwner: the executable asks a
						// null owner of the crusher (IsAlliedWith reads
						// through null for an owned object: a fault); this
						// takes no owner as not allied.
						allied = owner != nullptr && owner->IsAlliedWith(this);
					} else {
						allied = owner->IsAlliedWith(this); // 0x4F9A90
					}
					if (!allied) {
						if (!IsIronCurtained()) {
							return true;
						}
					}
				}
			}
		}
	}
	// The type's Crushable flag is tested first, before `this` is checked
	// for null (as the original does; `this` is never null here).
	if (GetType()->Crushable && isTechno && !static_cast<TechnoClass const *>(this)->Uncrushable) {
		// The crusher's owner again (0x5F6D67 reads [edi+0x21C]), with no
		// test of the crusher.
		bool allied = false;
		if constexpr (Fixes::Enabled) {
			// FIX CrushableNoCrusher: with no crusher the executable reads
			// the owner through the null pointer (and asks a null owner
			// too: a fault); this takes no crusher or owner as not allied.
			HouseClass const * const owner = crusher != nullptr ? crusher->Owner : nullptr;
			allied = owner != nullptr && owner->IsAlliedWith(this);
		} else {
			allied = crusher->Owner->IsAlliedWith(this); // 0x4F9A90
		}
		if (!allied) {
			if (!IsIronCurtained()) {
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x5F3B50 ObjectClass::ObjectClass(NoInit)
ObjectClass::ObjectClass(NoInit tag)
	: AbstractClass(tag) // 0x4101C0
{
	// The four vtable pointers (0x7EF060, 0x7EF044, 0x7EF03C, 0x7EF034),
	// which the compiler sets here. The two AudioControllers are not
	// constructed in the original; here they are (members).
}

// gamemd 0x5F3900 ObjectClass::ObjectClass()
ObjectClass::ObjectClass()
	: AbstractClass()
{
	// The field stores in the order of the original; the two
	// AudioControllers are constructed (0x405BE0) after them. Location is
	// copied from the zero CoordStruct at 0xAC1380 (static initializer
	// 0x5F38A0).
	unknown_24 = 0;
	unknown_28 = 0;
	FallRate = 0;
	Health = 0xFF;
	EstimatedHealth = 0xFF;
	unknown_78 = 1;
	InLimbo = true;
	IsAlive = true;
	IsVisible = true;
	NextObject = nullptr;
	AttachedTag = nullptr;
	AttachedBomb = nullptr;
	CustomSound = -1;
	BombVisible = false;
	IsOnMap = false;
	unknown_7C = 0;
	NeedsRedraw = false;
	InOpenToppedTransport = false;
	IsSelected = false;
	HasParachute = false;
	Parachute = nullptr;
	OnBridge = false;
	IsFallingDown = false;
	WasFallingDown = false;
	IsABomb = false;
	LastLayer = Layer::None;
	IsInLogic = false;
	Location = CoordStruct{0, 0, 0};
	LineTrailer = nullptr;
	AmbientSoundController = AudioController{};
	CustomSoundController = AudioController{};

	// Four DynamicVectorClass::AddItem calls, inlined in the original (the
	// growth through SetCapacity goes through the vector's vtable). The
	// lists are not checked for the object already being there.
	PointerExpiredNotification::NotifyInvalid_A8E360.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidTag.Array.AddItem(this);

	AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Object);
}

// gamemd 0x5F5230 ObjectClass::PointerExpired(AbstractClass *, bool)
void ObjectClass::PointerExpired(AbstractClass * object, bool removed)
{
	TagClass * const tag = AttachedTag;
	if (tag == object && tag != nullptr) {
		--tag->InstanceCount; // +0x2C
		AttachedTag = nullptr;
	}
	if (removed && object == NextObject && object != nullptr) {
		NextObject = NextObject->NextObject;
	}
	if (object == Parachute) {
		Parachute = nullptr;
	}
}

// gamemd 0x5F6690 ObjectClass::IsDead() const
bool ObjectClass::IsDead() const
{
	return !IsAlive;
}

// gamemd 0x5F6DA0 ObjectClass::AnimPointerExpired(AnimClass *)
void ObjectClass::AnimPointerExpired(AnimClass * anim)
{
	if (anim == Parachute) {
		Parachute = nullptr;
	}
}

// gamemd 0x5F4250 ObjectClass::MouseOverCell(CellStruct const *, bool, bool) const
int ObjectClass::MouseOverCell(CellStruct const *, bool, bool) const
{
	return 0; // Action::None
}

// gamemd 0x5F4240 ObjectClass::MouseOverObject(ObjectClass const *, bool) const
int ObjectClass::MouseOverObject(ObjectClass const *, bool) const
{
	return 0; // Action::None
}

// gamemd 0x5F4260 ObjectClass::InWhichLayer() const
Layer ObjectClass::InWhichLayer() const
{
	if (!IsInAir()) { // slot 21
		return Layer::Ground;
	}
	// Top (4) from the jumpjet cruise height up, Air (3) below it.
	if (GetHeight() >= RulesClass::Instance->JumpjetCruiseHeight) {
		return Layer::Top;
	}
	return Layer::Air;
}

// gamemd 0x5F42A0 ObjectClass::GetTypeOwners() const
unsigned ObjectClass::GetTypeOwners() const
{
	return 0x7FFFFFFF;
}

// gamemd 0x5F42C0 ObjectClass::CanBeSold() const
bool ObjectClass::CanBeSold() const
{
	return false;
}

// gamemd 0x5F42D0 ObjectClass::IsActive() const
bool ObjectClass::IsActive() const
{
	return false;
}

// gamemd 0x5F42E0 ObjectClass::IsControllable() const
bool ObjectClass::IsControllable() const
{
	return false;
}

// gamemd 0x5F6C80 ObjectClass::GetDockCoords(CoordStruct *, TechnoClass *) const
CoordStruct * ObjectClass::GetDockCoords(CoordStruct * result, TechnoClass *) const
{
	CoordStruct coords;
	*result = *GetCoords(&coords); // slot 18
	return result;
}

// gamemd 0x426430 ObjectClass::IsDisguisedAs(HouseClass *) const
// (the ObjectClass slot; the function lies in the lower range)
bool ObjectClass::IsDisguisedAs(HouseClass *) const
{
	return false;
}

// gamemd 0x41BE70 ObjectClass::GetDisguiseHouse(bool) const
// (the ObjectClass slot; the function lies in the lower range)
HouseClass * ObjectClass::GetDisguiseHouse(bool) const
{
	return nullptr;
}

// gamemd 0x5F42F0 ObjectClass::RegisterDestruction(TechnoClass *)
void ObjectClass::RegisterDestruction(TechnoClass *)
{
}

// gamemd 0x5F4300 ObjectClass::RegisterKill(HouseClass *)
void ObjectClass::RegisterKill(HouseClass *)
{
}

// gamemd 0x5F4320 ObjectClass::KickOutUnit(TechnoClass *, CellStruct)
int ObjectClass::KickOutUnit(TechnoClass *, CellStruct)
{
	return 0; // KickOutResult::Failed
}

// gamemd 0x5F5B90 ObjectClass::GetFoundationData(bool) const
CellStruct * ObjectClass::GetFoundationData(bool includeBib) const
{
	// A function-level static in the executable (0xAC139C, its guard at
	// 0xAC1398; the exit-time destructor it registers does nothing).
	static CellStruct terminator{0x7FFF, 0x7FFF};
	if (GetType() == nullptr) {
		return &terminator;
	}
	// The type is asked for a second time.
	return GetType()->GetFoundationData(includeBib);
}

// gamemd 0x5B3A50 ObjectClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (slot 69 of both the ObjectClass and the MissionClass vtable)
void ObjectClass::DrawIt(Point2D const *, RectangleStruct const *) const
{
}

// gamemd 0x5F65D0 ObjectClass::DrawAgain(Point2D const &, RectangleStruct const &) const
void ObjectClass::DrawAgain(Point2D const & location, RectangleStruct const & bounds) const
{
	DrawIt(&location, &bounds); // slot 69
}

// gamemd 0x5F4330 ObjectClass::Undiscover()
void ObjectClass::Undiscover()
{
}

// gamemd 0x5F4340 ObjectClass::See(unsigned, unsigned)
void ObjectClass::See(unsigned, unsigned)
{
}

// gamemd 0x5F6C30 ObjectClass::CanBeSelected() const
bool ObjectClass::CanBeSelected() const
{
	// Disguised against the player at this computer (slot 50) with no
	// house to show for it (slot 52): not selectable.
	if (IsDisguisedAs(HouseClass::CurrentPlayer)) {
		if (GetDisguiseHouse(true) == nullptr) {
			return false;
		}
	}
	return GetType()->Selectable; // +0x230
}

// gamemd 0x5F6C70 ObjectClass::CanBeSelectedNow() const
bool ObjectClass::CanBeSelectedNow() const
{
	// A jump through slot 78.
	return CanBeSelected();
}

// gamemd 0x5F4360 ObjectClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
bool ObjectClass::CellClickedAction(int, CellStruct *, CellStruct *, bool)
{
	return false;
}

// gamemd 0x5F4350 ObjectClass::ObjectClickedAction(Action, ObjectClass *, bool)
bool ObjectClass::ObjectClickedAction(int, ObjectClass *, bool)
{
	return false;
}

// gamemd 0x5F4370 ObjectClass::Flash(int)
void ObjectClass::Flash(int)
{
}

// gamemd 0x5F4380 ObjectClass::IsCloseEnough3D(CoordStruct const *, int) const
bool ObjectClass::IsCloseEnough3D(CoordStruct const *, int) const
{
	return false;
}

// gamemd 0x5F4390 ObjectClass::GetWeaponRange(int) const
int ObjectClass::GetWeaponRange(int) const
{
	return 0;
}

// gamemd 0x5F43A0 ObjectClass::Scatter(CoordStruct const &, bool, bool)
void ObjectClass::Scatter(CoordStruct const &, bool, bool)
{
}

// gamemd 0x5F43B0 ObjectClass::Ignite()
bool ObjectClass::Ignite()
{
	return false;
}

// gamemd 0x5F43C0 ObjectClass::Extinguish()
void ObjectClass::Extinguish()
{
}

// gamemd 0x5F43D0 ObjectClass::GetPointsValue() const
unsigned ObjectClass::GetPointsValue() const
{
	return 0;
}

// gamemd 0x5F5930 ObjectClass::DiscoveredBy(HouseClass *)
bool ObjectClass::DiscoveredBy(HouseClass * house)
{
	return house != nullptr;
}

// gamemd 0x5F43F0 ObjectClass::SetRepairState(int)
void ObjectClass::SetRepairState(int)
{
}

// gamemd 0x5F4400 ObjectClass::Sell(int)
void ObjectClass::Sell(int)
{
}

// gamemd 0x5F6B50 ObjectClass::AssignPlanningPath(int, signed char)
void ObjectClass::AssignPlanningPath(int, signed char)
{
}

// gamemd 0x5F6940 ObjectClass::SetLocation(CoordStruct const &)
void ObjectClass::SetLocation(CoordStruct const & coords)
{
	Location.X = coords.X;
	Location.Y = coords.Y;
	Location.Z = coords.Z;
}

// gamemd 0x5F61F0 ObjectClass::SortsBefore(ObjectClass const *) const (?)
bool ObjectClass::SortsBefore(ObjectClass const * other) const
{
	// The other object's key is fetched first (slot 46 on both).
	int const otherKey = other->GetYSort();
	return GetYSort() < otherKey;
}

// gamemd 0x5F6220 ObjectClass::SortsAfter(ObjectClass const *) const (?)
bool ObjectClass::SortsAfter(ObjectClass const * other) const
{
	int const otherKey = other->GetYSort();
	return otherKey < GetYSort();
}

// gamemd 0x5F66A0 ObjectClass::BoundingRect(RectangleStruct *, DynamicVectorClass<ObjectClass *> const &) (?)
RectangleStruct * ObjectClass::BoundingRect(RectangleStruct * result, DynamicVectorClass<ObjectClass *> const & objects)
{
	int left = 0;
	int top = 0;
	int width = 0;
	int height = 0;
	int const count = objects.Count; // +0x10
	if (count > 0) {
		left = objects.Items[0]->Location.X; // +0x9C
		top = objects.Items[0]->Location.Y;  // +0xA0
		for (int i = count - 1; i >= 0; --i) {
			int const x = objects.Items[i]->Location.X;
			int const y = objects.Items[i]->Location.Y;
			if (x < left) {
				width += left - x;
				left = x;
			}
			if (y < top) {
				height += top - y;
				top = y;
			}
			if (x > width + left) {
				width = x - left;
			}
			if (y > height + top) {
				height = y - top;
			}
		}
	}
	result->X = left;
	result->Y = top;
	result->Width = width;
	result->Height = height;
	return result;
}

// gamemd 0x5F6790 ObjectClass::AverageLocation(CoordStruct *, DynamicVectorClass<ObjectClass *> const &) (?)
CoordStruct * ObjectClass::AverageLocation(CoordStruct * result, DynamicVectorClass<ObjectClass *> const & objects)
{
	int const count = objects.Count;
	int x = 0;
	int y = 0;
	int z = 0;
	// Summed from the last object to the first, with truncating division.
	for (int index = count - 1; index >= 0; --index) {
		ObjectClass const * object = objects.Items[index];
		x += object->Location.X;
		y += object->Location.Y;
		z += object->Location.Z;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ObjectAverageNoObjects: the executable divides by a count of
		// 0 for an empty list (an integer divide error); this answers the
		// zero coordinate.
		if (count == 0) {
			*result = CoordStruct{0, 0, 0};
			return result;
		}
	}
	result->X = x / count;
	result->Y = y / count;
	result->Z = z / count;
	return result;
}

// gamemd 0x5F6810 ObjectClass::NearestTo(DynamicVectorClass<ObjectClass *> const &, CoordStruct const &) (?)
ObjectClass * ObjectClass::NearestTo(DynamicVectorClass<ObjectClass *> const & objects, CoordStruct const & location)
{
	ObjectClass * nearest = nullptr;
	int best = 99999999; // 0x5F5E0FF
	for (int index = objects.Count - 1; index >= 0; --index) {
		ObjectClass * const object = objects.Items[index];
		double const dx = static_cast<double>(location.X - object->Location.X); // +0x9C
		double const dy = static_cast<double>(location.Y - object->Location.Y); // +0xA0
		double const dz = static_cast<double>(location.Z - object->Location.Z); // +0xA4
		// The two branches add the squares in different orders (the x87
		// stack as the executable keeps it).
		double sum;
		if (nearest == nullptr) {
			sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dz, dz), FPU::Chop_Multiply(dy, dy)),
				FPU::Chop_Multiply(dx, dx));
		} else {
			sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
				FPU::Chop_Multiply(dy, dy));
		}
		int const distance = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40; 0x7C5F00
		if (nearest == nullptr) {
			nearest = object;
			best = distance;
		} else if (distance < best) {
			nearest = object;
			best = distance;
		}
	}
	return nearest;
}

// gamemd 0x5F5F40 ObjectClass::GetHeight() const
int ObjectClass::GetHeight() const
{
	// The ground is asked for first (on the global map), Location.Z read
	// after it.
	int const ground = MapClass::Instance.GetZPos(Location);
	int height = Location.Z - ground;
	if (OnBridge) {
		height -= Unsorted::BridgeHeight;
	}
	return height;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"

// gamemd 0x5F5850 ObjectClass::Mark(MarkType)
bool ObjectClass::Mark(MarkType mark)
{
	if (InLimbo) {
		return false;
	}
	if (mark == MarkType::Change) {
		if (!NeedsRedraw && IsOnMap) {
			MarkForRedraw(); // slot 77
			return true;
		}
		return false;
	}
	// A building of a type that turns into a tile (ToTile) being taken off
	// the map skips the next block. The type is read unchecked in the
	// original; a building without one counts as having no ToTile here.
	bool skipThreat = false;
	if (WhatAmI() == AbstractType::Building && mark == MarkType::Up) {
		BuildingTypeClass const * type = static_cast<BuildingClass const *>(this)->Type;
		skipThreat = type != nullptr && type->ToTile != nullptr;
	}
	if (!skipThreat) {
		// Quirk kept: the executable asks a techno for its threat value
		// (slot 176), its owner's index (slot 14) and its cell (slot 110)
		// and discards all three answers; the calls are made so their
		// side effects (none in the converted bodies) stay observable.
		TechnoClass * const techno = AbstractClass::AsTechno(this);
		if (techno != nullptr) {
			techno->GetThreatValue();
			techno->GetOwningHouseIndex();
			CellStruct cell;
			GetMapCoords(&cell);
		}
	}
	if ((mark == MarkType::Down || mark == MarkType::ChangeRedraw) && !IsOnMap) {
		IsOnMap = true;
		MarkForRedraw(); // slot 77
		return true;
	}
	if (mark == MarkType::Up && IsOnMap) {
		IsOnMap = false;
		return true;
	}
	return false;
}

// gamemd 0x5F4D10 ObjectClass::MarkForRedraw()
void ObjectClass::MarkForRedraw()
{
	if (!NeedsRedraw) {
		NeedsRedraw = true;
		MapClass::Instance.RedrawSidebar(0);
	}
}

// gamemd 0x5F4410 ObjectClass::MoveToDirection(FacingType)
void ObjectClass::MoveToDirection(FacingType facing)
{
	Mark(MarkType::Up); // slot 73
	// The facing's low three bits pick the lepton offset; the whole word
	// of the argument is handed on to IsCellOccupied.
	Point2D const & step = Unsorted::AdjacentCoord[static_cast<int>(facing) & 7];
	CoordStruct const coords{Location.X + step.X, Location.Y + step.Y, Location.Z};
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	if (IsCellOccupied(cell, facing, -1, nullptr, true) == 0) { // slot 107
		SetLocation(coords); // slot 109
	}
	Mark(MarkType::Down); // slot 73
}

// gamemd 0x5F69C0 ObjectClass::GetMapCoordsAgain(CellStruct *) const
CellStruct * ObjectClass::GetMapCoordsAgain(CellStruct * result) const
{
	CoordStruct coords;
	GetDestination(&coords, nullptr); // slot 19
	// Leptons to cells, divided by 256 toward zero (as GetMapCoords).
	result->X = static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8);
	result->Y = static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8);
	return result;
}

// gamemd 0x5F6A10 ObjectClass::GetCellAgain() const
CellClass * ObjectClass::GetCellAgain() const
{
	CoordStruct coords;
	GetDestination(&coords, nullptr); // slot 19
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	// MapClass::GetCellAt (the 512 x 512 bound), not GetTargetCell as
	// GetCell uses.
	return MapClass::Instance.GetCellAt(cell);
}

// gamemd 0x5F5320 ObjectClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand ObjectClass::ReceiveCommand(TechnoClass *, RadioCommand command, AbstractClass *&)
{
	if (command == RadioCommand::RequestRedraw) {
		Mark(MarkType::Change); // slot 73
		return RadioCommand::AnswerPositive;
	}
	if (command != RadioCommand::QueryNeedRepair) {
		return RadioCommand::AnswerInvalid;
	}
	// Health is read before the type is fetched (slot 34); the x87 compare
	// of the rules' threshold against the quotient: an unordered result
	// (no health and no strength) answers positive, as `<=` does here.
	int const health = Health;
	ObjectTypeClass const * const type = GetType();
	double const fraction = FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(type->Strength));
	if (RulesClass::Instance->unknown_double_16F8 <= fraction) {
		return RadioCommand::AnswerNegative;
	}
	return RadioCommand::AnswerPositive;
}

// gamemd 0x5F6060 ObjectClass::SetZ(int) (?)
void ObjectClass::SetZ(int z)
{
	if (IsOnMap) {
		Mark(MarkType::Up); // slot 73
		Location.Z = z;
		Mark(MarkType::Down);
		return;
	}
	Location.Z = z;
}

// gamemd 0x5F60A0 ObjectClass::MarkAllOccupationBits(CoordStruct const &)
void ObjectClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	// The mirror of UnmarkAllOccupationBits below: the same choice between
	// the bridge's bits and the ground's, the bit set instead of cleared.
	int const ground = MapClass::Instance.GetZPos(coords);
	if (ground + Unsorted::BridgeHeight <= coords.Z) {
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
			cell->AltOccupationFlags |= 0x40u;
			return;
		}
	}
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	cell->OccupationFlags |= 0x40u;
}

// gamemd 0x5F6120 ObjectClass::UnmarkAllOccupationBits(CoordStruct const &)
void ObjectClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	// The ground under the position (on the global map) first; the cell is
	// looked up afresh for each use in the original, with the same answer.
	int const ground = MapClass::Instance.GetZPos(coords);
	if (ground + Unsorted::BridgeHeight <= coords.Z) {
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
			cell->AltOccupationFlags &= ~0x40u;
			return;
		}
	}
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	cell->OccupationFlags &= ~0x40u;
}

// gamemd 0x5F3E30 ObjectClass::GetImage() const
SHPStruct * ObjectClass::GetImage() const
{
	// A tail jump into the type's slot 39; a missing type is not checked.
	return GetType()->GetImage();
}

// gamemd 0x41BDD0 ObjectClass::GetTargetCoords(CoordStruct *) const
CoordStruct * ObjectClass::GetTargetCoords(CoordStruct * result) const
{
	CoordStruct coords;
	*result = *GetCoords(&coords);
	return result;
}

// gamemd 0x41BE30 ObjectClass::GetExitCoords(CoordStruct *, DWORD) const
CoordStruct * ObjectClass::GetExitCoords(CoordStruct * result, int unused) const
{
	(void)unused;
	CoordStruct coords;
	*result = *GetCoords(&coords);
	return result;
}

// gamemd 0x5F6A70 ObjectClass::IsOnBridge(TechnoClass *) const
bool ObjectClass::IsOnBridge(TechnoClass * docker) const
{
	// The answer of last resort is OnBridge as it was on entry; the two
	// tests read the flag again after the destination was asked for.
	bool const wasOnBridge = OnBridge;
	CoordStruct buffer;
	CoordStruct const destination = *GetDestination(&buffer, docker);
	int const groundThere = MapClass::Instance.GetZPos(destination);
	int const groundHere = MapClass::Instance.GetZPos(Location);
	int const threeLevels = Unsorted::LevelHeight * 3;
	if (!OnBridge && groundHere - groundThere > threeLevels) {
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{destination.X, destination.Y});
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
			return true;
		}
	}
	if (OnBridge && groundThere - groundHere > threeLevels) {
		return false;
	}
	return wasOnBridge;
}

// gamemd 0x5F5FA0 ObjectClass::SetHeight(int)
void ObjectClass::SetHeight(int height)
{
	if (OnBridge) {
		height += Unsorted::BridgeHeight;
	}
	if (IsOnMap) {
		// Taken off the cells first: the ground is asked for after that.
		Mark(MarkType::Up);
		Location.Z = MapClass::Instance.GetZPos(Location) + height;
		Mark(MarkType::Down);
		return;
	}
	Location.Z = MapClass::Instance.GetZPos(Location) + height;
}

// gamemd 0x5F6250 ObjectClass::ComputeCRC(CRCEngine &) const
void ObjectClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	// The two ids come through the IRTTITypeInfo interface at +0x04 of the
	// other object (its slot 4), which is Fetch_ID here.
	if (NextObject != nullptr) {
		crc(NextObject->Fetch_ID());
	}
	if (AttachedTag != nullptr) {
		crc(AttachedTag->Fetch_ID());
	}
	crc(Health);
	crc(IsOnMap);
	// What each player sees and selects differs between the machines of a
	// network game, so the two flags count only where there is one machine.
	int const mode = SessionClass::Instance.GameMode;
	if (mode == static_cast<int>(GameMode::Campaign) || mode == static_cast<int>(GameMode::Skirmish)) {
		crc(NeedsRedraw);
		crc(IsSelected);
	}
	crc(InLimbo);
	crc(HasParachute);
	crc(OnBridge);
	crc(IsFallingDown);
	crc(IsABomb);
	crc(IsAlive);
	crc(Location.X);
	crc(Location.Y);
	crc(Location.Z);
}

// gamemd 0x5F5C20 ObjectClass::FindFactory(bool, bool) const
BuildingClass * ObjectClass::FindFactory(bool allowOccupied, bool requirePower) const
{
	// The type first (slot 34), then the owner (slot 15), then the type's
	// slot 37 with a false third argument, as the original. The type is
	// used unchecked.
	ObjectTypeClass const * const type = GetType();
	HouseClass const * const owner = GetOwningHouse();
	return type->FindFactory(allowOccupied, requirePower, false, owner);
}

DynamicVectorClass<ObjectClass *> & ObjectClass::CurrentObjects = InitialValues::ObjectClass_CurrentObjects;

// DynamicVectorClass::Remove, inlined in the original at each use: the
// first entry equal to `item` is taken out (FindItemIndex through the
// vector's vtable), the rest move down.
template<class T, class U>
static void RemoveFrom(DynamicVectorClass<T *> & list, U * item)
{
	int const index = list.FindItemIndex(item);
	if (index != -1) {
		list.RemoveItem(index);
	}
}

// gamemd 0x5F3B80 ObjectClass::~ObjectClass()
// gamemd 0x5F6DC0 ObjectClass::~ObjectClass()
ObjectClass::~ObjectClass()
{
	if (AttachedBomb != nullptr) {
		AttachedBomb->Disarm();
	}
	RemoveFrom(DestroyedObjects, static_cast<AbstractClass *>(this));
	RemoveFrom(PointerExpiredNotification::NotifyInvalid_A8E360.Array, static_cast<AbstractClass *>(this));
	RemoveFrom(PointerExpiredNotification::NotifyInvalidObject.Array, static_cast<AbstractClass *>(this));
	RemoveFrom(PointerExpiredNotification::NotifyInvalidType.Array, static_cast<AbstractClass *>(this));
	RemoveFrom(PointerExpiredNotification::NotifyInvalidTag.Array, static_cast<AbstractClass *>(this));
	NextObject = nullptr;
	IsAlive = false;
	AmbientSoundController.Stop();
	CustomSoundController.Stop();
	// The executable runs the two controllers' destructors (0x405C00) here;
	// C++ runs them after this body. Nothing below touches them, so the
	// result is the same.
	ClearLineTrail(); // the same steps inline (0x556B30)
	if (IsInLogic) {
		LogicClass::Instance.RemoveObject(this);
	}
}

// gamemd 0x5F4D30 ObjectClass::Limbo()
bool ObjectClass::Limbo()
{
	if (!Game::IsActive || InLimbo) {
		return false;
	}
	Deselect();
	Disappear(true);
	Mark(MarkType::Up);
	DisplayClass::Instance.Remove(this);
	AmbientSoundController.Stop();
	CustomSoundController.End();
	// An object of a logic type leaves the logic list, except in a
	// multiplayer game (any mode but Campaign 0 and Skirmish 5) an object
	// whose Fetch_ID is -2. The type is asked for again at every use.
	if (GetType() != nullptr && GetType()->IsLogic) {
		int const mode = SessionClass::Instance.GameMode;
		if (mode == 0 || mode == 5 || Fetch_ID() != -2) {
			LogicClass::Instance.RemoveObject(this);
		}
	}
	if (GetType() != nullptr && GetType()->AlphaImage != nullptr) {
		CoordStruct buffer;
		CoordStruct coords = *GetCoords(&buffer);
		Point2D point;
		TacticalClass::Instance->CoordsToClient(&coords, &point);
		SHPStruct const * const image = GetType()->AlphaImage;
		// Halves round toward zero (cdq / sub / sar).
		RectangleStruct rect;
		rect.X = point.X - image->Width / 2;
		rect.Y = point.Y - image->Height / 2;
		rect.Width = image->Width;
		rect.Height = image->Height;
		TacticalClass::Instance->RegisterDirtyArea(rect, true);
	}
	Undiscover();
	InLimbo = true;
	NeedsRedraw = false;
	return true;
}

// gamemd 0x5F4EC0 ObjectClass::Unlimbo(CoordStruct const &, DirType)
bool ObjectClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	(void)facing;
	// The zero CoordStruct at 0xAC1380 means "nowhere".
	if (coords.X == 0 && coords.Y == 0 && coords.Z == 0) {
		return false;
	}
	if (!Game::IsActive || !InLimbo || IsOnMap) {
		return false;
	}
	if (Unsorted::ScenarioInit == 0) {
		Point2D const leptons{coords.X, coords.Y};
		CellClass * const cell = MapClass::Instance.GetTargetCell(leptons);
		if (IsCellOccupied(cell, static_cast<FacingType>(-1), -1, nullptr, false) != 0) {
			return false;
		}
	}
	InLimbo = false;
	NeedsRedraw = false;
	ObjectTypeClass * const type = GetType();
	CoordStruct place = coords;
	if (type != nullptr) {
		// The type is handed the caller's own position (not a copy).
		CoordStruct buffer;
		place = *type->vt_entry_6C(&buffer, const_cast<CoordStruct *>(&coords));
	}
	SetLocation(place);
	if (!Mark(MarkType::Down)) {
		InLimbo = true;
		return false;
	}
	if (!IsAlive) {
		return true;
	}
	if (InWhichLayer() != Layer::None) {
		DisplayClass::Instance.Submit(this);
	}
	if (type != nullptr) {
		// An object of a logic type joins the logic list: a terrain object
		// only when its type spawns ore (the kind is asked for twice), and
		// in a multiplayer game (any mode but Campaign 0 and Skirmish 5)
		// not an object whose Fetch_ID is -2.
		// LIBRARY Delta3 (Phobos 0.3): an animated terrain object too.
		if (type->IsLogic
			&& (WhatAmI() != AbstractType::Terrain
				|| (WhatAmI() == AbstractType::Terrain && (static_cast<TerrainTypeClass *>(type)->SpawnsTiberium
					|| (Library::Points && Library::Delta3::Animated_Terrain(static_cast<TerrainTypeClass *>(type))))))) {
			int const mode = SessionClass::Instance.GameMode;
			if (mode == 0 || mode == 5 || Fetch_ID() != -2) {
				LogicClass::Instance.AddObject(this, false);
			}
		}
		if (type->AlphaImage != nullptr) {
			CoordStruct buffer;
			CoordStruct where = *GetCoords(&buffer);
			Point2D point;
			TacticalClass::Instance->CoordsToClient(&where, &point);
			// The alpha shape is kept in map pixels: the view's corner is
			// added, and taken off again for the redraw. The type is asked
			// for again; halves round toward zero (cdq / sub / sar).
			point.X += TacticalClass::Instance->TacticalPos.X;
			point.Y += TacticalClass::Instance->TacticalPos.Y;
			SHPStruct const * const image = GetType()->AlphaImage;
			int const x = point.X - image->Width / 2;
			int const y = point.Y - image->Height / 2;
			// The shape registers itself (AlphaShapeClass::Array).
			new AlphaShapeClass(this, x, y);
			if (Unsorted::ScenarioInit == 0) {
				RectangleStruct rect;
				rect.X = x - TacticalClass::Instance->TacticalPos.X;
				rect.Y = y - TacticalClass::Instance->TacticalPos.Y;
				rect.Width = image->Width;
				rect.Height = image->Height;
				TacticalClass::Instance->RegisterDirtyArea(rect, true);
			}
		}
	}
	// The executable asks the type again here without checking it: an
	// object without a type (a BuildingLightClass: the light of a
	// HasSpotlight building, made as the building is put down) reads
	// +0x23A of a null pointer there, which on the original's first page
	// is a fault.
	ObjectTypeClass * const trailType = GetType();
	bool typeless = false;
	if constexpr (Fixes::Enabled) {
		// FIX ObjectUnlimboNoType: the executable reads the missing type's
		// UseLineTrail (a fault); this gives such an object no trail.
		typeless = trailType == nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 HasSpotlight (1.06): spotlights work again (the
		// light gets no trail).
		// LIBRARY Gamma1 (Ares 0.1): spotlights work again too.
		typeless = typeless
			|| (trailType == nullptr && (Library::Alpha_Series() >= 3 || Library::Gamma1::In_Series()));
	}
	if (!typeless && trailType->UseLineTrail) {
		LineTrailer = new LineTrail();
		// [General] LineTrailColorOverride when it is not black, else the
		// type's own color.
		ColorStruct const & forced = RulesClass::Instance->LineTrailColorOverride;
		if (forced.R == 0 && forced.G == 0 && forced.B == 0) {
			LineTrailer->Color = GetType()->LineTrailColor;
		} else {
			LineTrailer->Color = forced;
		}
		LineTrailer->SetDecrement(GetType()->LineTrailColorDecrement);
		LineTrailer->Owner = this;
	}
	return true;
}

// gamemd 0x5F3D90 ObjectClass::ClearLineTrail() (?)
void ObjectClass::ClearLineTrail()
{
	if (LineTrailer != nullptr) { // +0xA8
		// 0x556B30, the trail's destructor, called on a trail that is not
		// freed (it stays in LineTrail::Array until DeleteAll): the trail
		// forgets its owner, the owner its trail. Written out so the trail
		// is not destroyed twice.
		// The trail is held aside: its owner is normally this object, whose
		// LineTrailer the first assignment clears.
		LineTrail * const trail = LineTrailer;
		if (trail->Owner != nullptr) {
			trail->Owner->LineTrailer = nullptr;
			trail->Owner = nullptr;
		}
		LineTrailer = nullptr;
	}
}

// gamemd 0x5F5280 ObjectClass::Disappear(bool)
void ObjectClass::Disappear(bool permanently)
{
	ClearLineTrail(); // the same steps inline (0x556B30)
	HouseClass * const owner = GetOwningHouse();
	bool keepSelected = false;
	if (!permanently) {
		bool sensed = false;
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
			&& static_cast<TechnoClass *>(this)->IsSensorVisibleToPlayer()) {
			sensed = true;
		}
		// The sensed answer only counts for an object with an owner.
		if (owner != nullptr && (owner->IsControlledByCurrentPlayer() || sensed)) {
			keepSelected = true;
		}
	}
	if (!keepSelected) {
		Deselect();
	}
	if (DisplayClass::Instance.GetObjectToFollow() == this) {
		DisplayClass::Instance.SetObjectToFollow(nullptr);
	}
	AbstractClass::AnnounceExpiredPointer(this, permanently);
}

// gamemd 0x5F65F0 ObjectClass::UnInit()
void ObjectClass::UnInit()
{
	if (AttachedBomb != nullptr) {
		AttachedBomb->Disarm();
	}
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		static_cast<TechnoClass *>(this)->KillPassengers(nullptr);
	}
	AbstractClass::AnnounceExpiredPointer(this, true);
	Limbo();
	IsAlive = false;
	DestroyedObjects.AddItem(this); // inlined in the original
}

// gamemd 0x5F44A0 ObjectClass::Deselect()
void ObjectClass::Deselect()
{
	if (!IsSelected) {
		return;
	}
	RemoveFrom(CurrentObjects, this);
	IsSelected = false;
	if (DisplayClass::Instance.GetObjectToFollow() == this) {
		DisplayClass::Instance.SetObjectToFollow(nullptr);
	}
}

// gamemd 0x5F4520 ObjectClass::Select()
bool ObjectClass::Select()
{
	if (!Unsorted::ArmageddonMode && (InLimbo || IsSelected || !CanBeSelected())) { // slot 78 (+0x138)
		return false;
	}
	TechnoClass * const techno = AbstractClass::AsTechno(this);
	// IsControllable (slot 40, +0xA0) is asked of a non-techno too.
	if (!Unsorted::ArmageddonMode && IsControllable() && techno != nullptr && techno->Spawned) { // +0x3D4
		return false;
	}
	if (techno != nullptr && techno->IsBeingWarpedOut()) { // slot 117 (+0x1D4)
		return false;
	}
	if (DisplayClass::Instance.CurrentBuildingType != nullptr) { // 0x880990
		return false;
	}
	DynamicVectorClass<ObjectClass *> & selected = CurrentObjects;
	if (selected.Count > 0) {
		// Order as the original: this object's house (slot 15, +0x3C), then
		// the first selected object's; that one is asked first, and again
		// when both answers agree. Neither house is checked for null.
		HouseClass const * const mine = GetOwningHouse();
		HouseClass const * const first = selected.Items[0]->GetOwningHouse();
		bool const firstIsPlayers = first->IsControlledByCurrentPlayer();
		if (firstIsPlayers != mine->IsControlledByCurrentPlayer() || !first->IsControlledByCurrentPlayer()) {
			MapClass::UnselectAll();
		}
	}
	// Both branches are DynamicVectorClass::AddItem inlined with its answer
	// unused. Quirk kept: a full list that cannot grow still flags the
	// object selected and answers true without listing it (Deselect then
	// finds nothing to remove). The original's null test of `this` ahead
	// of the flag is dropped: a null object faults on every path.
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		&& static_cast<TechnoTypeClass const *>(GetType())->HasPrimary) { // slot 34 (+0x88), not checked for null; +0xC9C
		// To the FRONT of the list: the entries move up one (memmove
		// 0x7CA090 of Count * 4 bytes, skipped for an empty list).
		bool room = selected.Count < selected.Capacity;
		if (!room && (selected.IsAllocated || selected.Capacity == 0) && selected.CapacityIncrement > 0) {
			room = selected.SetCapacity(selected.Capacity + selected.CapacityIncrement, nullptr); // through the vtable
		}
		if (room) {
			for (int i = selected.Count; i > 0; --i) {
				selected.Items[i] = selected.Items[i - 1];
			}
			selected.Items[0] = this;
			++selected.Count;
		}
	} else {
		selected.AddItem(this);
	}
	Game::SetLastSelectionCommand(0);
	IsSelected = true;
	return true;
}

// gamemd 0x5F6CB0 ObjectClass::SetCustomSound(int) (?)
void ObjectClass::SetCustomSound(int sound)
{
	CustomSound = sound; // +0x64
	if (sound == -1) {
		CustomSoundController.End(); // +0x50
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to ObjectClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
class ObjectTypeClass;
// gamemd 0x5F9BC0 VectorClass<ObjectTypeClass *>::SetCapacity(int, ObjectTypeClass * *)
template bool VectorClass<ObjectTypeClass *>::SetCapacity(int, ObjectTypeClass * *);
// gamemd 0x5F9C70 VectorClass<ObjectTypeClass *>::Clear()
template void VectorClass<ObjectTypeClass *>::Clear();
// gamemd 0x5F9D00 DynamicVectorClass<ObjectTypeClass *>::SetCapacity(int, ObjectTypeClass * *)
template bool DynamicVectorClass<ObjectTypeClass *>::SetCapacity(int, ObjectTypeClass * *);
// gamemd 0x5F9B00 DynamicVectorClass<ObjectTypeClass *>::Clear()
template void DynamicVectorClass<ObjectTypeClass *>::Clear();
// gamemd 0x5F9DB0 DynamicVectorClass<ObjectTypeClass *>::FindItemIndex(ObjectTypeClass * const &) const
template int DynamicVectorClass<ObjectTypeClass *>::FindItemIndex(ObjectTypeClass * const &) const;

#include "drawing/drawing.h"
#include "graphics/surface.h"

// gamemd 0x5F4730 ObjectClass::GetDimensions(RectangleStruct *) const
RectangleStruct * ObjectClass::GetDimensions(RectangleStruct * result) const
{
	// The view is read unchecked in the original; without one the screen
	// position stays (0, 0) here.
	Point2D point{0, 0};
	CoordStruct where;
	GetRenderCoords(&where); // slot 43
	if (TacticalClass::Instance != nullptr) { // 0x887324
		TacticalClass::Instance->CoordsToClient(&where, &point);
	}
	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		// The rectangle at 0xAC1350 (initializer 0x5F38E0: all zero).
		*result = RectangleStruct{0, 0, 0, 0};
		return result;
	}
	RectangleStruct bounds;
	image->GetFrameBounds(&bounds, 0);
	// Half the image's size, toward zero (cdq / sub / sar).
	int const x = bounds.X - image->Width / 2 + point.X;
	int const y = bounds.Y - image->Height / 2 + point.Y;
	// Kept only when it reaches into the battlefield's rectangle on the
	// screen (0x886FA0); the rectangle answered is the one in view
	// pixels, not moved by that corner.
	RectangleStruct const & view = DSurface::ViewBounds;
	int const left = view.X + x;
	int const top = view.Y + y;
	if (view.X < left + bounds.Width && view.Y < bounds.Height + top
		&& left < view.Width + view.X && top < view.Y + view.Height) {
		*result = RectangleStruct{x, y, bounds.Width, bounds.Height};
		return result;
	}
	*result = RectangleStruct{0, 0, 0, 0};
	return result;
}

// gamemd 0x5F4870 ObjectClass::GetRenderDimensions(RectangleStruct *)
RectangleStruct * ObjectClass::GetRenderDimensions(RectangleStruct * result)
{
	Point2D point{0, 0};
	CoordStruct where;
	GetRenderCoords(&where); // slot 43
	if (TacticalClass::Instance != nullptr) { // 0x887324, unchecked in the original
		TacticalClass::Instance->CoordsToClient(&where, &point);
	}
	// The type is not checked.
	SHPStruct * const image = GetType()->GetImage(); // slot 34, then the type's slot 39
	if (image == nullptr) {
		*result = RectangleStruct{0, 0, 0, 0}; // 0xAC1350
		return result;
	}
	int first = 0;
	if (WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(this)->Type->FirestormWall) { // +0x520; type +0x16C0
		first = 15;
	}
	RectangleStruct start;
	image->GetFrameBounds(&start, first);
	RectangleStruct middle;
	image->GetFrameBounds(&middle, image->Frames / 2 + first); // +0x06, halved toward zero
	int const width = image->Width;   // +0x02
	int const height = image->Height; // +0x04
	// Drawing::Union inlined twice, with its extra pixel when the second
	// rectangle reaches further right or down.
	RectangleStruct both;
	Drawing::Union(&both, start, middle);
	if (WhatAmI() == AbstractType::Building) {
		SHPStruct * const bib = static_cast<BuildingClass const *>(this)->Type->BibShape; // type +0x1518
		if (bib != nullptr) {
			RectangleStruct bibBounds;
			bib->GetFrameBounds(&bibBounds, 0);
			RectangleStruct const before = both;
			Drawing::Union(&both, before, bibBounds);
		}
	}
	result->X = both.X - width / 2 + point.X;
	result->Y = both.Y - height / 2 + point.Y;
	result->Width = both.Width;
	result->Height = both.Height;
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ObjectClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40CF30 VectorClass<ObjectClass *>::~VectorClass() (deleting)
// gamemd 0x488030 DynamicVectorClass<ObjectClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ObjectClass *>::~VectorClass();
// gamemd 0x40CCD0 VectorClass<ObjectClass *>::operator==(VectorClass<ObjectClass *> const &) const
template bool VectorClass<ObjectClass *>::operator==(VectorClass<ObjectClass *> const &) const;
// gamemd 0x40CD10 VectorClass<ObjectClass *>::SetCapacity(int, ObjectClass * *)
template bool VectorClass<ObjectClass *>::SetCapacity(int, ObjectClass * *);
// gamemd 0x40CE50 DynamicVectorClass<ObjectClass *>::SetCapacity(int, ObjectClass * *)
template bool DynamicVectorClass<ObjectClass *>::SetCapacity(int, ObjectClass * *);
// gamemd 0x40CDC0 VectorClass<ObjectClass *>::Clear()
template void VectorClass<ObjectClass *>::Clear();
// gamemd 0x40CC70 DynamicVectorClass<ObjectClass *>::Clear()
template void DynamicVectorClass<ObjectClass *>::Clear();
// gamemd 0x40CDF0 VectorClass<ObjectClass *>::FindItemIndex(ObjectClass * const &) const
template int VectorClass<ObjectClass *>::FindItemIndex(ObjectClass * const &) const;
// gamemd 0x40CF00 DynamicVectorClass<ObjectClass *>::FindItemIndex(ObjectClass * const &) const
template int DynamicVectorClass<ObjectClass *>::FindItemIndex(ObjectClass * const &) const;
// gamemd 0x40CE30 VectorClass<ObjectClass *>::GetItemIndex(ObjectClass * const *) const
// gamemd 0x40CCA0 VectorClass<ObjectClass *>::GetItemIndex(ObjectClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ObjectClass *>::GetItemIndex(ObjectClass * const *) const;
// gamemd 0x40CCC0 VectorClass<ObjectClass *>::GetItem(int) const
template ObjectClass * VectorClass<ObjectClass *>::GetItem(int) const;

#include "animtype/animtypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/gamenew.h"

// gamemd 0x5F5390 ObjectClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState ObjectClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	(void)preventPassengerEscape; // never read
	int const health = Health; // +0x6C
	if (health <= 0 || *damage == 0) {
		return DamageState::Unaffected;
	}
	if (!ignoreDefenses && GetType()->Immune) { // slot 34; +0x233
		return DamageState::Unaffected;
	}
	int const strength = GetType()->Strength; // +0xA0
	if (!ignoreDefenses) {
		*damage = MapClass::GetTotalDamage(*damage, warhead, GetType()->Armor, distance); // +0x9C
	}
	// A building that cannot be blown up with C4 always takes something.
	if (WhatAmI() == AbstractType::Building && !static_cast<BuildingClass *>(this)->Type->CanC4) { // +0x520; +0x1577
		// LIBRARY Delta4 CanC4.AllowZeroDamage= (Phobos 0.4): not for a
		// heal, nor with the key.
		if (*damage < 1 && !(Library::Points && Library::Delta4::C4_Spared(static_cast<BuildingClass *>(this), *damage))) {
			*damage = 1;
		}
	}
	if (*damage == 0) {
		return DamageState::Unaffected;
	}
	if (*damage < 0) {
		// Healing, up to the type's Strength.
		int const before = Health;
		Health = before - *damage;
		if (Health > strength) {
			Health = strength;
		}
		if (before != Health) {
			Flash(7); // slot 82
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): Display Damage Numbers.
			Library::Delta3::Note_Damage(this, before - Health, false);
		}
		return DamageState::Unaffected;
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta6 CanKill= (Phobos 0.5): no lower than 1.
		*damage = Library::Delta6::Spared_Damage(warhead, health, *damage);
	}
	DamageState result = DamageState::Unchanged;
	if (health <= *damage) {
		*damage = health;
	} else {
		int const half = strength >> 1;
		if (health >= half && health - *damage < half) {
			result = DamageState::NowYellow;
		}
	}
	// fild, fmul QWORD: the red line, chopped; fcomp with C0 / C3 tested.
	double const red = FPU::Chop_Multiply(static_cast<double>(strength), RulesClass::Instance->ConditionRed); // +0x1708
	if (static_cast<double>(health) > red && static_cast<double>(health - *damage) < red) {
		result = DamageState::NowRed;
	}
	Health = health - *damage;
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): Display Damage Numbers.
		Library::Delta3::Note_Damage(this, *damage, false);
	}

	if (Health <= 0 && WhatAmI() == AbstractType::Infantry && !ignoreDefenses) {
		InfantryClass * const infantry = static_cast<InfantryClass *>(this);
		if (infantry->Type->Cyborg && !infantry->Crawling) { // +0x6C0, +0xEAC; +0x6DB
			// A cyborg loses its legs instead of dying.
			CoordStruct const here = Location; // +0x9C
			GameNew<AnimClass>(RulesClass::Instance->InfantryExplode, here, 0, 1, 0x600u, 0, false); // +0x9C
			// A quarter of the type's Strength (the double 0.25 at
			// 0x7EF250), truncated, at least 1.
			int left = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(infantry->Type->Strength), 0.25));
			if (left <= 1) {
				left = 1;
			}
			Health = left;
			infantry->Crawling = true;
			infantry->PlayAnim(Sequence::Crawl, true, false); // slot 342
			result = DamageState::NowRed;
		}
	}

	CellStruct const none{InitialValues::g_ac1360, InitialValues::g_ac1362}; // the zero cell at 0xAC1360
	int const left = Health;
	if (result == DamageState::NowYellow) {
		if (attacker != nullptr && AttachedTag != nullptr) { // +0x34
			AttachedTag->RaiseEvent(0x27, this, none, false, nullptr);
		}
		if (!IsAlive) { // +0x90
			return DamageState::PostMortem;
		}
		if (AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x2A, this, none, false, nullptr);
		}
	}
	if (!IsAlive) {
		return DamageState::PostMortem;
	}
	if (result == DamageState::NowRed) {
		if (attacker != nullptr && AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x28, this, none, false, nullptr);
		}
		if (!IsAlive) {
			return DamageState::PostMortem;
		}
		if (AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x2B, this, none, false, nullptr);
		}
	}
	if (!IsAlive) {
		return DamageState::PostMortem;
	}
	// The first damage to an object at full strength.
	if (Health != health && GetType() != nullptr && health == GetType()->Strength) {
		if (attacker != nullptr && AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x26, this, none, false, nullptr);
		}
		if (AttachedTag != nullptr && IsAlive) {
			AttachedTag->RaiseEvent(0x29, this, none, false, nullptr);
		}
		if (AttachedTag != nullptr) {
			if (!IsAlive) {
				return DamageState::PostMortem;
			}
			if (attacker != nullptr) {
				// Quirk kept: event 0x29 a second time, now naming the
				// attacker.
				AttachedTag->RaiseEvent(0x29, this, none, false, static_cast<TechnoClass *>(attacker));
			}
		}
	}
	if (!IsAlive) {
		return DamageState::PostMortem;
	}
	// An event that took the rest of the health.
	if (left > 0 && Health <= 0) {
		return DamageState::PostMortem;
	}

	if (Health == 0) {
		// The attacker is read as a techno here (its Owner, +0x21C).
		HouseClass * const attackerOwner = attacker != nullptr ? static_cast<TechnoClass *>(attacker)->Owner : nullptr;
		if (attackingHouse == nullptr || (attacker != nullptr && attackingHouse == attackerOwner)) {
			RegisterDestruction(static_cast<TechnoClass *>(attacker)); // slot 56
		} else {
			RegisterKill(attackingHouse); // slot 57
		}
		result = DamageState::NowDead;
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): a team's target killed by its own.
			Library::Delta3::Note_Kill(this, attacker);
		}
		// LIBRARY Delta4 HasCrumblingFrames= (Phobos 0.4): a tree that
		// crumbles stays on the map until it has.
		if (!(Library::Points && Library::Delta4::Terrain_Stays(this))) {
			Disappear(true); // slot 55
		}
	}
	if (!IsAlive) {
		return result;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 trigger events 84 and 83 (Ares 3.0): any hit, with
		// a source or not (a fatal one as the death's).
		if (result != DamageState::NowDead) {
			Library::Gamma12::Raise_Attacked(this, static_cast<TechnoClass *>(attacker), attackingHouse);
		}
		if (!IsAlive) {
			return result;
		}
	}
	// LIBRARY Delta4 Nonprovocative= (Phobos 0.4): neither "attacked" event.
	bool const provoked = !(Library::Points && Library::Delta4::Nonprovocative(warhead));
	if (attacker != nullptr && AttachedTag != nullptr && result != DamageState::NowDead && provoked) {
		AttachedTag->RaiseEvent(6, this, none, false, static_cast<TechnoClass *>(attacker));
	}
	if (!IsAlive) {
		return result;
	}
	if (attacker != nullptr && AttachedTag != nullptr && result != DamageState::NowDead && provoked) {
		AttachedTag->RaiseEvent(0x2C, this, none, false, static_cast<TechnoClass *>(attacker));
	}
	if (!IsAlive) {
		return result;
	}
	// (The answer is also compared with 0, which it never is here.)
	if (IsSelected) { // +0x83
		Mark(MarkType::Change); // slot 73
	}
	return result;
}

// gamemd 0x5F4B10 ObjectClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
// (Ghidra's FUN_005F4B10; slot 65 of ObjectClass's vtable, YRpp's name.)
bool ObjectClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown; // never read
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr) { // 0xA8ED6B, 0xB73550
		if (!force && !NeedsRedraw) { // +0x80
			return false;
		}
		if (InLimbo) { // +0x81
			return false;
		}
	}
	NeedsRedraw = false;
	CoordStruct where;
	Point2D point;
	// A particle system (kind 0x18) is drawn wherever it is.
	if (!TacticalClass::Instance->CoordsToClient(GetRenderCoords(&where), &point) // slot 43
		&& WhatAmI() != AbstractType::ParticleSystem) {
		return false;
	}

	// `*bounds` becomes its overlap with the battlefield's rectangle (the
	// rectangle intersection, inlined): all zero when either is empty or
	// they do not meet.
	RectangleStruct const view = DSurface::ViewBounds; // 0x886FA0
	RectangleStruct cut{0, 0, 0, 0};
	if (bounds->Width > 0 && bounds->Height > 0 && view.Width > 0 && view.Height > 0) {
		int x = view.X;
		int y = view.Y;
		int width = view.Width;
		int height = view.Height;
		if (view.X < bounds->X) {
			width = view.Width + (view.X - bounds->X);
			x = bounds->X;
		}
		if (width >= 1) {
			if (view.Y < bounds->Y) {
				height = view.Height + (view.Y - bounds->Y);
				y = bounds->Y;
			}
			if (height >= 1) {
				if (bounds->X + bounds->Width < width + x) {
					width = (bounds->X - x) + bounds->Width;
				}
				if (width >= 1) {
					if (bounds->Y + bounds->Height < y + height) {
						height = (bounds->Y + bounds->Height) - y;
					}
					if (height >= 1) {
						cut = RectangleStruct{x, y, width, height};
					}
				}
			}
		}
	}
	*bounds = cut;
	// What the cut took off the view's left and top comes off the
	// position.
	if (bounds->X > view.X) {
		point.X += view.X - bounds->X;
	}
	if (bounds->Y > view.Y) {
		point.Y += view.Y - bounds->Y;
	}
	DrawIt(&point, bounds); // slot 69
	return true;
}

#include "foot/footclass.h"
#include "locomotion/locomotionclass.h"

// gamemd 0x5F4160 ObjectClass::DropAsBomb()
void ObjectClass::DropAsBomb()
{
	IsFallingDown = true; // +0x8D
	IsABomb = true;       // +0x8F
	Mark(MarkType::Up);   // slot 73
	DisplayClass::Instance.Remove(this); // the Map object 0x87F7E8
	OnBridge = false;     // +0x8C
	DisplayClass::Instance.Submit(this);
	Mark(MarkType::Down);
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14, bit 2
		return;
	}
	ILocomotion * const locomotor = static_cast<FootClass *>(this)->Locomotor; // +0x674
	// FIX ObjectBombNoLocomotor: the executable raises a COM error
	// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
	// catches) for a foot without a locomotor; this counts such a foot as
	// standing still.
	if ((Fixes::Enabled && locomotor == nullptr) || !locomotor->Is_Moving()) { // ILocomotion slot 4
		CoordStruct const coords = Location; // +0x9C
		UnmarkAllOccupationBits(coords);     // slot 61
		return;
	}
	locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
}

// gamemd 0x5F5940 ObjectClass::SpawnParachuted(CoordStruct const&)
bool ObjectClass::SpawnParachuted(CoordStruct const & coords)
{
	if (!MapClass::Instance.IsWithinUsableArea(coords)) { // 0x5785F0
		return false;
	}
	IsFallingDown = true; // +0x8D
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
	if (cell == nullptr) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2p1): a vehicle's stale OnBridge cleared.
		Library::Gamma2::Drop_Off_Bridge(this);
	}
	// On a bridge head the drop lands on the bridge, which must stand
	// (cell flag 0x200, YRpp: Bridge).
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
		OnBridge = true; // +0x8C
		if ((cell->Flags & 0x200u) == 0) {
			return false;
		}
	}
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
		// The zone of the cell (each coordinate divided by 256 toward
		// zero) for the type's movement zone, on the bridge or not; then
		// whether the type's speed can stand there, as on a bridge at any
		// level, minding infantry and vehicles.
		MovementZone const movementZone = static_cast<MovementZone>(GetTechnoType()->MovementZone); // slot 33; +0x5B4
		CellStruct const at{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		int const zone = MapClass::Instance.GetMovementZoneType(at, movementZone, OnBridge); // 0x56D230
		if (!cell->IsClearToMove(GetTechnoType()->SpeedType, false, false, zone, movementZone, -1, true)) { // +0x67C; 0x4834A0
			return false;
		}
	}
	if (!Unlimbo(coords, DirType::South)) { // slot 54
		return false;
	}
	SetLocation(coords); // slot 109
	AnimClass * chute = nullptr;
	if (WhatAmI() == AbstractType::Bullet) { // slot 11
		// A bomb's parachute is not kept by the bomb.
		chute = GameNew<AnimClass>(RulesClass::Instance->BombParachute, coords, 0, 1, 0x600u, 0, false); // +0xBB8; 0x421EA0
	} else {
		CoordStruct const where{coords.X, coords.Y, coords.Z + 75};
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 Parachute.Anim= (Ares 0.1).
			// LIBRARY Beta4 (NPatch Extended): vehicles under BombParachute=.
			chute = GameNew<AnimClass>(Library::Gamma1::Parachute_Anim(this,
											Library::Beta4::Vehicle_Parachute(this, RulesClass::Instance->Parachute)),
				where, 0, 1, 0x600u, 0, false);
		} else {
			chute = GameNew<AnimClass>(RulesClass::Instance->Parachute, where, 0, 1, 0x600u, 0, false); // +0xBBC
		}
		Parachute = chute; // +0x88
	}
	if (chute != nullptr) {
		chute->SetOwnerObject(this); // 0x424B50
		if (WhatAmI() != AbstractType::Bullet) {
			chute->LightConvert = GetRemapColour(); // slot 121; +0xD4
			chute->TintColor = static_cast<short>(GetCell()->Intensity_Normal); // slot 111; +0x10A read signed; +0xFC
		}
	}
	return true;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <new>

// gamemd 0x5F5E80 ObjectClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ObjectClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&NextObject));   // +0x30
	swizzle.Swizzle(reinterpret_cast<void **>(&AttachedTag));  // +0x34
	swizzle.Swizzle(reinterpret_cast<void **>(&AttachedBomb)); // +0x38
	swizzle.Swizzle(&Unknown18);                               // +0x18
	swizzle.Swizzle(reinterpret_cast<void **>(&Parachute));    // +0x88
	// The constructor 0x405BE0 over each handle, nothing stopped or freed
	// first (the image held the saved game's words there). It does not
	// write the last word; the C++ constructor would, so it is kept.
	unsigned const ambientUnused = AmbientSoundController.Unused;
	unsigned const customUnused = CustomSoundController.Unused;
	new (&AmbientSoundController) AudioController(); // +0x3C
	new (&CustomSoundController) AudioController();  // +0x50
	AmbientSoundController.Unused = ambientUnused;
	CustomSoundController.Unused = customUnused;
	LineTrailer = nullptr; // +0xA8
	return 0;
}

void ObjectClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	if (Size() < 0xAC) {
		return;
	}
	Put32(image, 0x24, static_cast<unsigned>(unknown_24));
	Put32(image, 0x28, static_cast<unsigned>(unknown_28));
	Put32(image, 0x2C, static_cast<unsigned>(FallRate));
	Put32(image, 0x30, IdOf(NextObject));
	Put32(image, 0x34, IdOf(AttachedTag));
	Put32(image, 0x38, IdOf(AttachedBomb));
	Put32(image, 0x64, static_cast<unsigned>(CustomSound));
	image[0x68] = BombVisible ? 1 : 0;
	Put32(image, 0x6C, static_cast<unsigned>(Health));
	Put32(image, 0x70, static_cast<unsigned>(EstimatedHealth));
	image[0x74] = IsOnMap ? 1 : 0;
	Put32(image, 0x78, static_cast<unsigned>(unknown_78));
	Put32(image, 0x7C, static_cast<unsigned>(unknown_7C));
	image[0x80] = NeedsRedraw ? 1 : 0;
	image[0x81] = InLimbo ? 1 : 0;
	image[0x82] = InOpenToppedTransport ? 1 : 0;
	image[0x83] = IsSelected ? 1 : 0;
	image[0x84] = HasParachute ? 1 : 0;
	Put32(image, 0x88, IdOf(Parachute));
	image[0x8C] = OnBridge ? 1 : 0;
	image[0x8D] = IsFallingDown ? 1 : 0;
	image[0x8E] = WasFallingDown ? 1 : 0;
	image[0x8F] = IsABomb ? 1 : 0;
	image[0x90] = IsAlive ? 1 : 0;
	Put32(image, 0x94, static_cast<unsigned>(static_cast<int>(LastLayer)));
	image[0x98] = IsInLogic ? 1 : 0;
	image[0x99] = IsVisible ? 1 : 0;
	Put32(image, 0x9C, static_cast<unsigned>(Location.X));
	Put32(image, 0xA0, static_cast<unsigned>(Location.Y));
	Put32(image, 0xA4, static_cast<unsigned>(Location.Z));
	Put32(image, 0xA8, IdOf(LineTrailer));
}

void ObjectClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	if (Size() < 0xAC) {
		return;
	}
	unknown_24 = static_cast<int>(Get32(image, 0x24));
	unknown_28 = static_cast<int>(Get32(image, 0x28));
	FallRate = static_cast<int>(Get32(image, 0x2C));
	NextObject = FromId<ObjectClass>(Get32(image, 0x30));
	AttachedTag = FromId<TagClass>(Get32(image, 0x34));
	AttachedBomb = FromId<BombClass>(Get32(image, 0x38));
	CustomSound = static_cast<int>(Get32(image, 0x64));
	BombVisible = image[0x68] != 0;
	Health = static_cast<int>(Get32(image, 0x6C));
	EstimatedHealth = static_cast<int>(Get32(image, 0x70));
	IsOnMap = image[0x74] != 0;
	unknown_78 = static_cast<int>(Get32(image, 0x78));
	unknown_7C = static_cast<int>(Get32(image, 0x7C));
	NeedsRedraw = image[0x80] != 0;
	InLimbo = image[0x81] != 0;
	InOpenToppedTransport = image[0x82] != 0;
	IsSelected = image[0x83] != 0;
	HasParachute = image[0x84] != 0;
	Parachute = FromId<AnimClass>(Get32(image, 0x88));
	OnBridge = image[0x8C] != 0;
	IsFallingDown = image[0x8D] != 0;
	WasFallingDown = image[0x8E] != 0;
	IsABomb = image[0x8F] != 0;
	IsAlive = image[0x90] != 0;
	LastLayer = static_cast<Layer>(static_cast<int>(Get32(image, 0x94)));
	IsInLogic = image[0x98] != 0;
	IsVisible = image[0x99] != 0;
	Location.X = static_cast<int>(Get32(image, 0x9C));
	Location.Y = static_cast<int>(Get32(image, 0xA0));
	Location.Z = static_cast<int>(Get32(image, 0xA4));
	LineTrailer = FromId<LineTrail>(Get32(image, 0xA8));
}

#include "color/colorstruct.h"
#include "drawing/clip.h"
#include "platform/time.h"
#include "convert/convertclass.h"
#include "ui/shapebuttonclass.h"

// gamemd 0x704E40 ObjectClass::DrawALinkTo(int, int, int, int, int, int, ColorStruct)
void ObjectClass::DrawALinkTo(int srcX, int srcY, int srcZ, int dstX, int dstY, int dstZ, ColorStruct color)
{
	ColorStruct shade{0, 0, 0};
	ColorStruct const white{0xFF, 0xFF, 0xFF};
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	Surface * const surface = DSurface::Composite;                 // 0x88731C
	RectangleStruct const & view = DSurface::ViewBounds;           // 0x886FA0

	// The two ends on the screen (whether they are near the view is not
	// read), moved down by the view's top.
	CoordStruct const source{srcX, srcY, srcZ};
	CoordStruct const destination{dstX, dstY, dstZ};
	Point2D from;
	Point2D to;
	tactical->CoordsToClient(&source, &from);
	tactical->CoordsToClient(&destination, &to);
	from.Y += view.Y;
	to.Y += view.Y;
	unsigned const pixel = Drawing::RGB_To_Int(color.R, color.G, color.B); // in line

	// A 3 x 3 dot at each end, cut to the view.
	RectangleStruct cut;
	Drawing::Intersect(&cut, RectangleStruct(Point2D{from.X - 2, from.Y - 2}, 3, 3), view, nullptr, nullptr); // 0x45A130, 0x421B60
	surface->FillRect(cut, pixel); // slot 5
	Drawing::Intersect(&cut, RectangleStruct(Point2D{to.X - 2, to.Y - 2}, 3, 3), view, nullptr, nullptr);
	surface->FillRect(cut, pixel);

	// 32 pieces: the k-th ends at (src * (32 - k) + dst * k) / 32, raised
	// by (1 - ((k - 16) / 16)^2) * 512 (x87 constants 16.0 0x7F4E48,
	// 0.0625 0x7F4E40, 1.0 0x7E1718, 512.0 0x7EC050). A piece is brightened
	// towards white by (8k - the clock's phase) & 0x1F8 when that is 8 to
	// 0xF8: half the pieces at any time, the band moving one piece every
	// 16 milliseconds.
	RectangleStruct const bounds = view;
	unsigned const phase = (Platform_TimeGetTime() >> 4) << 3; // timeGetTime
	CoordStruct last = source;
	int along = 1;
	int back = 31;
	for (int step = 8; step <= 0x100; step += 8) {
		CoordStruct next;
		next.X = (srcX * back + dstX * along) / 32;
		next.Y = (srcY * back + dstY * along) / 32;
		int const z = (srcZ * back + dstZ * along) / 32;
		double const t = FPU::Chop_Multiply(FPU::Chop_Subtract(static_cast<double>(along), 16.0), 0.0625);
		double const rise = FPU::Chop_Multiply(FPU::Chop_Add(-FPU::Chop_Multiply(t, t), 1.0), 512.0);
		next.Z = FPU::Ftol(FPU::Chop_Add(static_cast<double>(z), rise)); // 0x7C5F00
		Point2D start;
		Point2D end;
		tactical->CoordsToClient(&last, &start);
		tactical->CoordsToClient(&next, &end);
		start.Y += view.Y;
		end.Y += view.Y;
		if (Line_In_Bounds(&start, &end, &bounds)) { // 0x7BC2B0
			shade = color;
			unsigned const ratio = (static_cast<unsigned>(step) - phase) & 0x1F8;
			if (ratio <= 0xF8 && ratio != 0) {
				AdjustColor(shade, static_cast<int>(ratio), white); // 0x6612C0
			}
			surface->DrawLine(&start, &end, Drawing::RGB_To_Int(shade.R, shade.G, shade.B)); // slot 12; in line
		}
		last = next;
		++along;
		--back;
	}
}

// gamemd 0x705270 ObjectClass::DrawFadingLinkTo(CoordStruct, CoordStruct, ColorStruct, bool) (?)
void ObjectClass::DrawFadingLinkTo(CoordStruct from, CoordStruct to, ColorStruct color, bool shadow)
{
	ColorStruct shade{0, 0, 0};
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	Point2D start;
	Point2D end;
	tactical->CoordsToClient(&from, &start); // 0x6D2140
	tactical->CoordsToClient(&to, &end);
	start.Y += DSurface::ViewBounds.Y; // 0x886FA4; X is not moved
	end.Y += DSurface::ViewBounds.Y;
	ColorStruct const black{InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb}; // 0xA83CD9
	unsigned const pixel = Drawing::RGB_To_Int(color.R, color.G, color.B); // in line; 0x8A0DD0
	unsigned const dark = Drawing::RGB_To_Int(black.R, black.G, black.B);
	Point2D shadowStart{start.X, start.Y + 1};
	Point2D shadowEnd{end.X, end.Y + 1};

	// A 3 x 3 box at `point` less 2 each way, cut to the view (0x45A130,
	// 0x421B60) and filled (slot 5).
	auto const box = [](Point2D const & point, unsigned fill) {
		Point2D const corner = Point2D{-2, -2} + point; // 0x437F10 for the shadow's, in line for the others
		RectangleStruct cut;
		Drawing::Intersect(&cut, DSurface::ViewBounds, RectangleStruct(corner, 3, 3), nullptr, nullptr); // 0x886FA0
		DSurface::Composite->FillRect(cut, fill); // 0x88731C
	};

	if (shadow) {
		// Quirk kept: `color` at the start and black at the end, the
		// reverse of the link's own boxes below.
		box(shadowStart, pixel);
		box(shadowEnd, dark);
	}
	RectangleStruct const bounds = DSurface::ViewBounds; // a copy
	if (shadow && Line_In_Bounds(&shadowStart, &shadowEnd, &bounds)) { // 0x7BC2B0
		ConvertClass const * const palette = ShapeButtonClass::PalettePal; // 0x87F6C4
		unsigned const entry = palette->BytesPerPixel == 1 // +0x04
			? static_cast<unsigned char const *>(palette->PaletteData)[0] // +0x174
			: static_cast<unsigned short const *>(palette->PaletteData)[0];
		DSurface::Composite->DrawLine(&shadowStart, &shadowEnd, entry); // slot 12
	}
	box(start, dark);
	box(end, pixel);

	// 64 pieces; the k-th moved (0x100 - 4k)/256 toward black (the bound
	// at 0xFE is never reached).
	CoordStruct last = from;
	int along = 1;
	int back = 63;
	int ratio = 0xFC;
	do {
		CoordStruct const next{(from.X * back + to.X * along) / 64, (from.Y * back + to.Y * along) / 64,
			(from.Z * back + to.Z * along) / 64};
		Point2D near;
		Point2D far;
		tactical->CoordsToClient(&last, &near);
		tactical->CoordsToClient(&next, &far);
		near.Y += DSurface::ViewBounds.Y;
		far.Y += DSurface::ViewBounds.Y;
		if (Line_In_Bounds(&near, &far, &bounds)) {
			shade = color;
			AdjustColor(shade, ratio < 0xFE ? ratio : 0xFE, black); // 0x6612C0
			DSurface::Composite->DrawLine(&near, &far, Drawing::RGB_To_Int(shade.R, shade.G, shade.B)); // slot 12
		}
		last = next;
		++along;
		--back;
		ratio -= 4;
	} while (along <= 64);
}

// gamemd 0x5F3E50 ObjectClass::IsTypeNamed(char const *) const (?)
bool ObjectClass::IsTypeNamed(char const * name) const
{
	// The executable pushes `name` before the GetType call (which leaves
	// it on the stack) and it becomes IsNamed's argument.
	ObjectTypeClass const * const type = GetType(); // slot 34
	if constexpr (Fixes::Enabled) {
		// FIX ObjectTypeNamedNullType: the executable reads the ID of a
		// null type (an object without one); this answers false.
		if (type == nullptr) {
			return false;
		}
	}
	return type->IsNamed(name); // 0x410A40
}
