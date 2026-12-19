#include "bullet/bulletclass.h"

#include "bullet/bulletmath.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "saveload/classids.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"  // ClassID
#include "types/warheadtypeclass.h"

#include <bit>
#include <cstdint>

// gamemd 0x468430 BulletClass::LoseTarget()
void BulletClass::LoseTarget()
{
	// GetCoords (slot 18) and IsInAir (slot 21) through the target's vtable.
	CoordStruct coords;
	Target->GetCoords(&coords);
	if (Unsorted::ScenarioInit == 0 && !Target->IsInAir()) {
		// Leptons to cells: a signed division by 256 (the shift with the
		// sign fix-up), kept as 16-bit cell coordinates. The zero cell is
		// the CellStruct at 0x89DDF0, storage nothing initializes.
		CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		if (cell.X != 0 || cell.Y != 0) {
			Target = MapClass::Instance.GetCellAt(cell);
			return;
		}
	}
	Target = nullptr;
}

// The static constructor builds the empty vector (no items, capacity 0,
// IsInitialized set, growth 10); its atexit destructor is 0x466320.
// gamemd 0x4662E0 BulletClass::ScalableBullets initializer (?)
// gamemd 0x466320 BulletClass::ScalableBullets exit routine (?)
DynamicVectorClass<BulletClass *> BulletClass::ScalableBullets;

// The same, at 0xA8ED40 (atexit destructor 0x4E68A0).
// gamemd 0x4E6860 BulletClass::Array initializer (?)
// gamemd 0x4E68A0 BulletClass::Array exit routine (?)
DynamicVectorClass<BulletClass *> BulletClass::Array;

// gamemd 0x4E1100 BulletData::BulletData()
BulletData::BulletData()
{
	UnknownTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	UnknownTimer.TimeLeft = 0;
	ArmTimer.StartTime = Unsorted::CurrentFrame;
	ArmTimer.TimeLeft = 0;
	Location = CoordStruct{0, 0, 0};
	Distance = 0;
}

// gamemd 0x4E11F0 BulletData::Approach(CoordStruct const &) (?)
int BulletData::Approach(CoordStruct const & where)
{
	// ArmTimer's time left, inline.
	if (ArmTimer.GetTimeLeft() != 0) { // +0x0C
		return 0;
	}
	// (dx)^2 + (dy)^2, then + (dz)^2; the halving rounds toward zero.
	int const half = BulletMath::Distance(where.X - Location.X, where.Y - Location.Y, where.Z - Location.Z) / 2; // +0x18
	if (half < 0x20) {
		return 1;
	}
	if (half < 0x100 && half > Distance) { // +0x24
		return 2;
	}
	Distance = half;
	return 0;
}

// The fields in the order of the original; ObjectClass's part (0x5F3900)
// first, the vtables and the unique id (0x410230, through the interface at
// +0x04) before the two coordinates. Range (+0x15C) and unknown_E4 are
// not written (0 here).
// gamemd 0x466380 BulletClass::BulletClass()
BulletClass::BulletClass()
	: ObjectClass()
{
	Type = nullptr;      // +0xAC
	Owner = nullptr;     // +0xB0
	unknown_B4 = false;  // +0xB4
	// Data: BulletData's constructor (0x4E1100), a member here.
	unknown_120 = 0.0;   // +0x120, two dwords
	unknown_104 = true;  // +0x104
	CourseLock = true;   // +0x105
	Bright = false;      // +0xE0
	unknown_100 = 0;     // +0x100
	CourseLockCounter = 0; // +0x108
	Target = nullptr;    // +0x10C
	Speed = 0;           // +0x110
	InheritedColor = -1; // +0x114
	unknown_118 = 0;     // +0x118
	WH = nullptr;        // +0x128
	AnimFrame = 0;       // +0x12C
	AnimRateCounter = 0; // +0x12D
	WeaponType = nullptr; // +0x130
	LastMapCoords = CellStruct{-1, -1}; // +0x14C
	NextAnim = nullptr;  // +0x154
	SpawnNextAnim = false; // +0x158
	Create_ID();         // 0x410230
	SourceCoords = CoordStruct{0, 0, 0}; // +0x134
	TargetCoords = CoordStruct{0, 0, 0}; // +0x140
	Array.AddItem(this); // inline on 0xA8ED40
}

// The removals are DynamicVectorClass::RemoveItem inlined after the search
// (slot 4).
// gamemd 0x466560 BulletClass::~BulletClass()
// gamemd 0x46B5C0 BulletClass::~BulletClass() (deleting)
BulletClass::~BulletClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 NewNuke (1.05b): a clone's missile is forgotten.
		Library::Alpha2::Untag_Nuke(this);
		// LIBRARY Gamma8 AttachedSystem= (Ares 0.C): the trail ends.
		Library::Gamma8::Bullet_Gone(this);
		// LIBRARY Delta2 Interceptable= (Phobos 0.2).
		Library::Delta2::Forget_Bullet(this);
		// LIBRARY Delta3 (Phobos 0.3): the firer's house.
		Library::Delta3::Forget_Bullet(this);
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	BulletClass * const self = this;
	if (SpawnNextAnim) { // +0x158
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidAnim.Array; // 0xB0F5B8
		int const index = listeners.FindItemIndex(self);
		if (index != -1 && index < listeners.Count) {
			listeners.RemoveItem(index);
		}
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // 0x5F4D30, called directly
	}
	Type = nullptr;     // +0xAC
	Owner = nullptr;    // +0xB0
	NextAnim = nullptr; // +0x154
	int const index = Array.FindItemIndex(self); // 0xA8ED40
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x46AE70 BulletClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BulletClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The loading constructor: ObjectClass's (0x5F3B50, nothing to do
	// here), then the two timers of the flight data constructed again
	// (CDTimerClass::Start(0), 0x46B640: started now with nothing left,
	// the clock words kept), then the vtables.
	Data.UnknownTimer.Start(0); // +0xB8
	Data.ArmTimer.Start(0);     // +0xC4
	if (NextAnim != nullptr) { // +0x154
		// DynamicVectorClass::AddItem inlined on 0xB0F5B8.
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this);
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));       // +0xAC
	swizzle.Swizzle(reinterpret_cast<void **>(&Owner));      // +0xB0
	swizzle.Swizzle(reinterpret_cast<void **>(&WH));         // +0x128
	swizzle.Swizzle(reinterpret_cast<void **>(&Target));     // +0x10C
	swizzle.Swizzle(reinterpret_cast<void **>(&WeaponType)); // +0x130
	swizzle.Swizzle(reinterpret_cast<void **>(&NextAnim));   // +0x154
	return result;
}

void BulletClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	auto const putDouble = [image](int offset, double value) {
		std::uint64_t const bits = std::bit_cast<std::uint64_t>(value);
		Put32(image, offset, static_cast<unsigned>(bits));
		Put32(image, offset + 4, static_cast<unsigned>(bits >> 32));
	};
	auto const putCoord = [image](int offset, CoordStruct const & coord) {
		Put32(image, offset, static_cast<unsigned>(coord.X));
		Put32(image, offset + 4, static_cast<unsigned>(coord.Y));
		Put32(image, offset + 8, static_cast<unsigned>(coord.Z));
	};
	auto const putTimer = [image](int offset, CDTimerClass const & timer) {
		Put32(image, offset, static_cast<unsigned>(timer.StartTime));
		Put32(image, offset + 4, static_cast<unsigned>(timer.Clock));
		Put32(image, offset + 8, static_cast<unsigned>(timer.TimeLeft));
	};
	Put32(image, 0xAC, IdOf(Type));
	Put32(image, 0xB0, IdOf(Owner));
	image[0xB4] = unknown_B4 ? 1 : 0;
	putTimer(0xB8, Data.UnknownTimer);
	putTimer(0xC4, Data.ArmTimer);
	putCoord(0xD0, Data.Location);
	Put32(image, 0xDC, static_cast<unsigned>(Data.Distance));
	image[0xE0] = Bright ? 1 : 0;
	Put32(image, 0xE4, static_cast<unsigned>(unknown_E4));
	putDouble(0xE8, Velocity.X);
	putDouble(0xF0, Velocity.Y);
	putDouble(0xF8, Velocity.Z);
	Put32(image, 0x100, static_cast<unsigned>(unknown_100));
	image[0x104] = unknown_104 ? 1 : 0;
	image[0x105] = CourseLock ? 1 : 0;
	Put32(image, 0x108, static_cast<unsigned>(CourseLockCounter));
	Put32(image, 0x10C, IdOf(Target));
	Put32(image, 0x110, static_cast<unsigned>(Speed));
	Put32(image, 0x114, static_cast<unsigned>(InheritedColor));
	Put32(image, 0x118, static_cast<unsigned>(unknown_118));
	Put32(image, 0x11C, static_cast<unsigned>(unknown_11C));
	putDouble(0x120, unknown_120);
	Put32(image, 0x128, IdOf(WH));
	image[0x12C] = AnimFrame;
	image[0x12D] = AnimRateCounter;
	Put32(image, 0x130, IdOf(WeaponType));
	putCoord(0x134, SourceCoords);
	putCoord(0x140, TargetCoords);
	Put16(image, 0x14C, static_cast<unsigned short>(LastMapCoords.X));
	Put16(image, 0x14E, static_cast<unsigned short>(LastMapCoords.Y));
	Put32(image, 0x150, static_cast<unsigned>(DamageMultiplier));
	Put32(image, 0x154, IdOf(NextAnim));
	image[0x158] = SpawnNextAnim ? 1 : 0;
	Put32(image, 0x15C, static_cast<unsigned>(Range));
}

void BulletClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	auto const getDouble = [image](int offset) {
		return std::bit_cast<double>(static_cast<std::uint64_t>(Get32(image, offset))
			| static_cast<std::uint64_t>(Get32(image, offset + 4)) << 32);
	};
	auto const getCoord = [image](int offset) {
		return CoordStruct{static_cast<int>(Get32(image, offset)), static_cast<int>(Get32(image, offset + 4)),
			static_cast<int>(Get32(image, offset + 8))};
	};
	auto const getTimer = [image](int offset, CDTimerClass & timer) {
		timer.StartTime = static_cast<int>(Get32(image, offset));
		timer.Clock = static_cast<int>(Get32(image, offset + 4));
		timer.TimeLeft = static_cast<int>(Get32(image, offset + 8));
	};
	Type = FromId<BulletTypeClass>(Get32(image, 0xAC));
	Owner = FromId<TechnoClass>(Get32(image, 0xB0));
	unknown_B4 = image[0xB4] != 0;
	getTimer(0xB8, Data.UnknownTimer);
	getTimer(0xC4, Data.ArmTimer);
	Data.Location = getCoord(0xD0);
	Data.Distance = static_cast<int>(Get32(image, 0xDC));
	Bright = image[0xE0] != 0;
	unknown_E4 = static_cast<int>(Get32(image, 0xE4));
	Velocity.X = getDouble(0xE8);
	Velocity.Y = getDouble(0xF0);
	Velocity.Z = getDouble(0xF8);
	unknown_100 = static_cast<int>(Get32(image, 0x100));
	unknown_104 = image[0x104] != 0;
	CourseLock = image[0x105] != 0;
	CourseLockCounter = static_cast<int>(Get32(image, 0x108));
	Target = FromId<AbstractClass>(Get32(image, 0x10C));
	Speed = static_cast<int>(Get32(image, 0x110));
	InheritedColor = static_cast<int>(Get32(image, 0x114));
	unknown_118 = static_cast<int>(Get32(image, 0x118));
	unknown_11C = static_cast<int>(Get32(image, 0x11C));
	unknown_120 = getDouble(0x120);
	WH = FromId<WarheadTypeClass>(Get32(image, 0x128));
	AnimFrame = image[0x12C];
	AnimRateCounter = image[0x12D];
	WeaponType = FromId<WeaponTypeClass>(Get32(image, 0x130));
	SourceCoords = getCoord(0x134);
	TargetCoords = getCoord(0x140);
	LastMapCoords = CellStruct{static_cast<short>(Get16(image, 0x14C)), static_cast<short>(Get16(image, 0x14E))};
	DamageMultiplier = static_cast<int>(Get32(image, 0x150));
	NextAnim = FromId<AnimClass>(Get32(image, 0x154));
	SpawnNextAnim = image[0x158] != 0;
	Range = static_cast<int>(Get32(image, 0x15C));
}

// gamemd 0x468B90 BulletClass::InWhichLayer() const
Layer BulletClass::InWhichLayer() const
{
	return Type->Flat ? Layer::Surface : Layer::Air;
}

// gamemd 0x466660 BulletClass::GetFoundationData(bool) const
CellStruct * BulletClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0x89DDF4, set to the
	// terminator on the first call.
	// gamemd 0x4666B0 BulletClass::GetFoundationData terminator exit routine (?)
	// (the destructor the static registers with atexit is a lone `ret`)
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

// gamemd 0x46B280 BulletClass::InitScalable()
void BulletClass::InitScalable()
{
	ScalableBullets.AddItem(this); // inlined in the original
	int extra = ScalableBullets.Count - 5;
	if (extra < 0) {
		extra = 0;
	}
	Type->SetScaledSpawnDelay(Type->SpawnDelay + extra / 3);
}

// gamemd 0x4666C0 BulletClass::Mark(MarkType)
bool BulletClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark);
}

// gamemd 0x46B560 BulletClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL BulletClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC9, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Bullet;
	return 0;
}

// The +0x04 interface's entries (0x46B990, 0x46B9A0) move `this` back by
// four bytes and jump here.
// gamemd 0x46AFD0 BulletClass::AddRef()
// gamemd 0x46B990 BulletClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL BulletClass::AddRef()
{
	// InterlockedIncrement in the executable; the game calls it from one
	// thread.
	++LocomotionClass::LocomotorCount;
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x46AFF0 BulletClass::Release()
// gamemd 0x46B9A0 BulletClass::Release()
unsigned long OPENYR_SYSTEM_CALL BulletClass::Release()
{
	--LocomotionClass::LocomotorCount;
	int const count = --RefCount;
	if (count == 0) {
		delete this; // slot 8 with 1: the deleting destructor
	}
	return static_cast<unsigned long>(count);
}

// gamemd 0x4664C0 BulletClass::Construct(BulletTypeClass*, AbstractClass*, TechnoClass*, int, WarheadTypeClass*, int, bool)
void BulletClass::Construct(BulletTypeClass * type, AbstractClass * target, TechnoClass * owner, int damage,
	WarheadTypeClass * warhead, int speed, bool bright)
{
	Target = target;
	Speed = speed;
	WH = warhead;
	Bright = bright;
	Health = damage;
	Type = type;
	Owner = owner;
	AnimFrame = 0;
	AnimRateCounter = type->AnimRate;
	if (type->FirersPalette && owner != nullptr) {
		InheritedColor = owner->Owner->ColorSchemeIndex;
	} else {
		InheritedColor = -1;
	}
	DamageMultiplier = 0x100;
	NextAnim = nullptr;
	SpawnNextAnim = false;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BulletClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x46B8C0 VectorClass<BulletClass *>::~VectorClass() (deleting)
// gamemd 0x46B910 DynamicVectorClass<BulletClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BulletClass *>::~VectorClass();
// gamemd 0x46B660 VectorClass<BulletClass *>::operator==(VectorClass<BulletClass *> const &) const
template bool VectorClass<BulletClass *>::operator==(VectorClass<BulletClass *> const &) const;
// gamemd 0x46B6A0 VectorClass<BulletClass *>::SetCapacity(int, BulletClass * *)
template bool VectorClass<BulletClass *>::SetCapacity(int, BulletClass * *);
// gamemd 0x46B7E0 DynamicVectorClass<BulletClass *>::SetCapacity(int, BulletClass * *)
template bool DynamicVectorClass<BulletClass *>::SetCapacity(int, BulletClass * *);
// gamemd 0x46B750 VectorClass<BulletClass *>::Clear()
template void VectorClass<BulletClass *>::Clear();
// gamemd 0x46B5E0 DynamicVectorClass<BulletClass *>::Clear()
template void DynamicVectorClass<BulletClass *>::Clear();
// gamemd 0x46B780 VectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const
template int VectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const;
// gamemd 0x46B890 DynamicVectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const
template int DynamicVectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const;
// gamemd 0x46B7C0 VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const
// gamemd 0x46B610 VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const;
// gamemd 0x46B630 VectorClass<BulletClass *>::GetItem(int) const
template BulletClass * VectorClass<BulletClass *>::GetItem(int) const;

// gamemd 0x46AFB0 BulletClass::Save(IStream *, int)
// (Ghidra's FUN_0046AFB0; slot 6 of BulletClass's vtable.)
long OPENYR_SYSTEM_CALL BulletClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty);
}

// gamemd 0x46B260 BulletClass::SetWeaponType(WeaponTypeClass *)
void BulletClass::SetWeaponType(WeaponTypeClass * weapon)
{
	WeaponType = weapon;
}

// gamemd 0x46B270 BulletClass::GetWeaponType() const
WeaponTypeClass * BulletClass::GetWeaponType() const
{
	return WeaponType;
}

#include "anim/animclass.h"
#include "bullettype/bullettypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/weapontypeclass.h"

namespace {

// The turret frame of each of the 32 facings (the table at 0x7F4890).
int const FacingFrames[32] = {
	28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13,
	12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 31, 30, 29,
};

} // namespace

// gamemd 0x468000 BulletClass::GetAnimFrame() const
int BulletClass::GetAnimFrame() const
{
	int frame = 0;
	if (!Type->NoRotate) { // +0xAC, +0x2A1
		double const angle = Math::atan2(-Velocity.Y, Velocity.X); // +0xF0, +0xE8; 0x4CAE30
		double const quarterTurn = 0x1.921fb54442d18p+0;        // pi / 2 (0x7E2820)
		double const unitsPerRadian = -0x1.45f07af68ecefp+13;   // -32768 / pi (0x7E2818)
		unsigned const raw = static_cast<unsigned short>(
			FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian))); // 0x7C5F00
		frame = FacingFrames[((raw >> 10) + 1) >> 1 & 0x1F];
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 [Projectile] AnimLength= (Ares 0.9).
			frame = Library::Gamma7::Rotating_Frame(this, frame);
		}
	}
	if (Type->AnimLow != 0 || Type->AnimHigh != 0) { // +0x2F4, +0x2F5
		frame = AnimFrame; // +0x12C
	}
	return frame;
}

// gamemd 0x4684E0 BulletClass::PointerExpired(AbstractClass *, bool)
void BulletClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	// LIBRARY Delta4 (Phobos 0.4): a firer that cloaks or boards stays it.
	if (Owner == object && !(Library::Points && Library::Delta4::Keeps_Firer(object, removed))) { // +0xB0
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the firer's house kept.
			Library::Delta3::Firer_Gone(this);
		}
		Owner = nullptr;
	}
	if (Target == object) { // +0x10C
		LoseTarget(); // the body of 0x468430, inline here in the executable
	}
	if (Type == object) { // +0xAC
		Type = nullptr;
	}
	if (WeaponType == object) { // +0x130
		WeaponType = nullptr;
	}
	if (NextAnim == object) { // +0x154
		NextAnim = nullptr;
	}
	if (removed && object->WhatAmI() == AbstractType::Bullet) { // slot 11
		BulletClass * const bullet = static_cast<BulletClass *>(object);
		if (bullet->Type->Scalable) { // +0x2EC
			// A presence check, then FindItemIndex (vtable slot 4) and the
			// removal, all inline.
			for (int i = 0; i < ScalableBullets.Count; ++i) {
				if (ScalableBullets.Items[i] == bullet) {
					ScalableBullets.RemoveItem(ScalableBullets.FindItemIndex(bullet));
					break;
				}
			}
		}
	}
}

// gamemd 0x46B030 BulletClass::IsHoming() const (?)
bool BulletClass::IsHoming() const
{
	return Type->ROT > 0; // +0xAC, +0x2DC
}
