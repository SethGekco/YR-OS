#include "disklaser/disklaserclass.h"

#include "library/delta1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "saveload/classids.h"
#include "trigger/destroyedobjects.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4A6C70 DiskLaserClass::Array initializer (?)
// gamemd 0x4A6CB0 DiskLaserClass::Array exit routine (?)
// gamemd 0x4A6CE0 DiskLaserClass::Array exit routine (?) (no function starts there: part of 0x4A6CB0)
DynamicVectorClass<DiskLaserClass *> DiskLaserClass::Array;

// gamemd 0x4A7A30 DiskLaserClass::DiskLaserClass()
DiskLaserClass::DiskLaserClass()
	: AbstractClass()
	, Owner(nullptr)
	, Target(nullptr)
	, Weapon(nullptr)
	, Progress(0)
	, Facing(0)
	, unknown_38(0)
	, Damage(0)
{
	// The vtable pointers are stored, then DynamicVectorClass::AddItem
	// inlined.
	Array.AddItem(this);
}

// gamemd 0x4A7900 DiskLaserClass::PointerGotInvalid(AbstractClass*)
void DiskLaserClass::PointerGotInvalid(AbstractClass * object)
{
	// The firer and the target are TechnoClass pointers; the comparison is
	// by address (MERGE: TechnoClass is not an AbstractClass here yet).
	void const * const address = object;
	if (address == Owner) {
		Progress = -1;
		DestroyedObjects.AddItem(this); // inlined; a failure to grow is ignored
	}
	if (address == Target) {
		Progress = -1;
		DestroyedObjects.AddItem(this);
	}
}

// gamemd 0x4A71A0 DiskLaserClass::Fire(TechnoClass *, AbstractClass *, WeaponTypeClass *, int)
void DiskLaserClass::Fire(TechnoClass * owner, AbstractClass * target, WeaponTypeClass * weapon, int damage)
{
	if (owner == nullptr || target == nullptr || weapon == nullptr) {
		Progress = -1; // +0x30
		DestroyedObjects.AddItem(this); // inlined; a failure to grow is ignored
		return;
	}
	Owner = owner;   // +0x24
	Damage = damage; // +0x3C
	Target = target; // +0x28
	Weapon = weapon; // +0x2C
	CoordStruct to;
	target->GetCoords(&to); // slot 18
	CoordStruct from;
	owner->GetCoords(&from);
	// The facing from the firer to the target (AbstractClass::
	// GetTargetDirection's sum): atan2(firer Y - target Y, target X - firer
	// X), less a quarter turn, in 1/65536 turns (the doubles at 0x7E2820,
	// 0x7E2818); the differences are exact.
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X));
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	unsigned const raw = static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
	// The 16-direction facing (rounded), turned half round; the remainder
	// by 16 is never negative here.
	Facing = static_cast<int>(((((raw >> 11) + 1) >> 1) & 0xF) + 8) % 16; // +0x34
	Progress = 0;    // +0x30
	unknown_38 = 0;  // +0x38
}

// gamemd 0x4A7C30 DiskLaserClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL DiskLaserClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5230C9A8, 0x47EC846A, 0x957EA2BD, 0x491D5E44.
	*id = ClassIds::DiskLaser;
	return 0;
}

// gamemd 0x4A7B80 DiskLaserClass::ComputeCRC(CRCEngine &) const
void DiskLaserClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x4A7AD0 DiskLaserClass::DiskLaserClass(noinit_t) (?)
void DiskLaserClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7E5FB8 ..): nothing a field holds changes.
}

// gamemd 0x4A7B00 DiskLaserClass::~DiskLaserClass()
// gamemd 0x4A7C90 DiskLaserClass::~DiskLaserClass() (deleting)
DiskLaserClass::~DiskLaserClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	DiskLaserClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0x8A0208
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractClass's destructor body (0x4101F0) follows.
}

// gamemd 0x4A7B90 DiskLaserClass::Load(IStream *)
long OPENYR_SYSTEM_CALL DiskLaserClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) sets the vtables only.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));  // 0x6CF240, +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Weapon)); // +0x2C
	return result;
}

// gamemd 0x4A7C10 DiskLaserClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL DiskLaserClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

void DiskLaserClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(Target));
	Put32(image, 0x2C, IdOf(Weapon));
	Put32(image, 0x30, static_cast<unsigned>(Progress));
	Put32(image, 0x34, static_cast<unsigned>(Facing));
	Put32(image, 0x38, static_cast<unsigned>(unknown_38));
	Put32(image, 0x3C, static_cast<unsigned>(Damage));
}

void DiskLaserClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Owner = FromId<TechnoClass>(Get32(image, 0x24));
	Target = FromId<AbstractClass>(Get32(image, 0x28));
	Weapon = FromId<WeaponTypeClass>(Get32(image, 0x2C));
	Progress = static_cast<int>(Get32(image, 0x30));
	Facing = static_cast<int>(Get32(image, 0x34));
	unknown_38 = static_cast<int>(Get32(image, 0x38));
	Damage = static_cast<int>(Get32(image, 0x3C));
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for DiskLaserClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4A8030 VectorClass<DiskLaserClass *>::~VectorClass() (deleting)
// gamemd 0x4A8080 DynamicVectorClass<DiskLaserClass *>::~DynamicVectorClass() (deleting)
template VectorClass<DiskLaserClass *>::~VectorClass();
// gamemd 0x4A7D80 VectorClass<DiskLaserClass *>::operator==(VectorClass<DiskLaserClass *> const &) const
template bool VectorClass<DiskLaserClass *>::operator==(VectorClass<DiskLaserClass *> const &) const;
// gamemd 0x4A7DC0 VectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *)
template bool VectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *);
// gamemd 0x4A7F00 DynamicVectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *)
template bool DynamicVectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *);
// gamemd 0x4A7E70 VectorClass<DiskLaserClass *>::Clear()
template void VectorClass<DiskLaserClass *>::Clear();
// gamemd 0x4A7D20 DynamicVectorClass<DiskLaserClass *>::Clear()
template void DynamicVectorClass<DiskLaserClass *>::Clear();
// gamemd 0x4A7EA0 VectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const
template int VectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const;
// gamemd 0x4A7FB0 DynamicVectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const
template int DynamicVectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const;
// gamemd 0x4A7EE0 VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const
// gamemd 0x4A7D50 VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const;
// gamemd 0x4A7D70 VectorClass<DiskLaserClass *>::GetItem(int) const
template DiskLaserClass * VectorClass<DiskLaserClass *>::GetItem(int) const;

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "laserdraw/laserdrawclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

namespace {

// DiskLaserClass::DrawCoords (0x8A0180): sixteen (X, Y) pairs, the points
// of a circle of 240 leptons. The generated initializers keep each word
// as a global of its own; read here by index.
CoordStruct DrawCoord(int index)
{
	using namespace InitialValues;
	static int const * const words[32] = {
		&DiskLaserClass_DrawCoords, &g_8a0184, &g_8a0188, &g_8a018c, &g_8a0190, &g_8a0194, &g_8a0198, &g_8a019c,
		&g_8a01a0, &g_8a01a4, &g_8a01a8, &g_8a01ac, &g_8a01b0, &g_8a01b4, &g_8a01b8, &g_8a01bc,
		&g_8a01c0, &g_8a01c4, &g_8a01c8, &g_8a01cc, &g_8a01d0, &g_8a01d4, &g_8a01d8, &g_8a01dc,
		&g_8a01e0, &g_8a01e4, &g_8a01e8, &g_8a01ec, &g_8a01f0, &g_8a01f4, &g_8a01f8, &g_8a01fc,
	};
	return CoordStruct{*words[index * 2], *words[index * 2 + 1], 0};
}

} // namespace

// gamemd 0x4A7340 DiskLaserClass::Update()
void DiskLaserClass::Update()
{
	if (Progress < 0) { // +0x30
		Progress = -1;
		DestroyedObjects.AddItem(this); // 0x4A7FE0 on 0xB0F698
		return;
	}
	if (Progress > 0) {
		--Progress;
		return;
	}

	CoordStruct buffer;
	CoordStruct const from = *Owner->GetCoords(&buffer); // +0x24; slot 18
	int fromZ = from.Z;
	if (Owner->IsInAir()) { // slot 21
		fromZ = Target->GetCoords(&buffer)->Z; // +0x28
	}
	CoordStruct const to = *Target->GetCoords(&buffer);
	Vector3D<int> const delta(from.X - to.X, from.Y - to.Y, fromZ - to.Z); // 0x41C230
	int distance = Math::Length(delta); // 0x41C380
	// The target is tested for null after its kind was asked.
	if (Target->WhatAmI() == AbstractType::Building && Target != nullptr) { // slot 11
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(Target)->Type; // +0x520
		int const height = type->GetFoundationHeight(false); // 0x45ECA0
		int const width = type->GetFoundationWidth();        // 0x45EC90
		distance += -(height + width) << 6;
		if (distance < 0) {
			distance = 0;
		}
	}
	if (distance > Weapon->Range || Owner->IsCrashing) { // +0x2C, +0xB4; +0x425
		Progress = -1;
		DestroyedObjects.AddItem(this); // 0x4A7FE0
		return;
	}

	CoordStruct flh;
	Owner->GetFLH(&flh, 0, CoordStruct{0, 0, 0}); // slot 44
	int const step = unknown_38; // +0x38
	// Each remainder in the executable's signed form (and; dec; or; inc).
	int const ahead = (Facing + step) % 16;           // +0x34
	int const behind = (Facing - step + 16) % 16;
	int const aheadNext = (Facing + step + 1) % 16;
	int const behindNext = (Facing - step + 15) % 16;

	// The colours: the weapon's two, or the owner house's LaserColor
	// inside and each byte of it halved outside.
	ColorStruct halved{0, 0, 0};
	ColorStruct const * inner;
	ColorStruct const * outer;
	if (Weapon->IsHouseColor) { // +0x14D
		ColorStruct const & laser = Owner->Owner->LaserColor; // +0x21C; +0x56FC
		inner = &laser;
		halved.R = static_cast<unsigned char>(laser.R >> 1);
		halved.G = static_cast<unsigned char>(laser.G >> 1);
		halved.B = static_cast<unsigned char>(laser.B >> 1);
		outer = &halved;
	} else {
		inner = &Weapon->LaserInnerColor; // +0x120
		outer = &Weapon->LaserOuterColor; // +0x123
	}
	ColorStruct const & spread = Weapon->LaserOuterSpread; // +0x126

	if (ahead == behind && step != 0) {
		// The arcs have met: the strike.
		// LIBRARY Delta1 DiskLaser.Radius= (Phobos 0.1), here and below.
		CoordStruct const point = Library::Points ? Library::Delta1::Disk_Point(Weapon, DrawCoord(ahead)) : DrawCoord(ahead);
		CoordStruct const source{flh.X + point.X, flh.Y + point.Y, flh.Z};
		CoordStruct aim;
		if (Target != nullptr && (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14
			static_cast<ObjectClass *>(Target)->GetTargetCoords(&aim); // slot 41
		} else {
			Target->GetCenterCoords(&aim); // slot 22
		}
		// Not kept: the beam joins LaserDrawClass::Array, which deletes it.
		new LaserDrawClass(source, aim, 0, 1, *inner, *outer, spread, Weapon->LaserDuration, false, true, 1.0f,
			0.0f); // 0x5C bytes; 0x54FE60; +0x14E sign-extended
		MapClass::DamageArea(aim, Damage, Owner, Weapon->Warhead, true, nullptr); // +0x3C; +0xAC; 0x489280
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 DiskLaserAnimEnabled=, the weapon's Bright= (Ares 0.A).
			Library::Gamma7::Disk_Laser_Struck(Weapon, Damage, aim);
		}
		int const reports = Weapon->Report.Count; // +0xCC
		if (reports > 0) {
			unsigned const pick = static_cast<unsigned>(static_cast<unsigned short>(Owner->unknown_short_3C8))
				% static_cast<unsigned>(reports); // +0x3C8
			VocClass::PlayAt(Weapon->Report.Items[pick], source, nullptr); // +0xC0; 0x7509E0
		}
		Progress = -1;
		return;
	}

	int const duration = 8 - step;
	CoordStruct const first = Library::Points ? Library::Delta1::Disk_Point(Weapon, DrawCoord(ahead)) : DrawCoord(ahead);
	CoordStruct const firstNext = Library::Points ? Library::Delta1::Disk_Point(Weapon, DrawCoord(aheadNext)) : DrawCoord(aheadNext);
	CoordStruct const one{flh.X + first.X, flh.Y + first.Y, flh.Z};
	CoordStruct const oneTo{flh.X + firstNext.X, flh.Y + firstNext.Y, flh.Z};
	if (step == 0 && RulesClass::Instance->DiskLaserChargeUp != -1) { // 0x8871E0, +0x28C
		VocClass::PlayAt(RulesClass::Instance->DiskLaserChargeUp, one, nullptr); // 0x7509E0
	}
	new LaserDrawClass(one, oneTo, 0, 1, *inner, *outer, spread, duration, false, true, 1.0f, 0.5f); // 0x54FE60
	CoordStruct const second = Library::Points ? Library::Delta1::Disk_Point(Weapon, DrawCoord(behind)) : DrawCoord(behind);
	CoordStruct const secondNext = Library::Points ? Library::Delta1::Disk_Point(Weapon, DrawCoord(behindNext)) : DrawCoord(behindNext);
	CoordStruct const two{flh.X + second.X, flh.Y + second.Y, flh.Z};
	CoordStruct const twoTo{flh.X + secondNext.X, flh.Y + secondNext.Y, flh.Z};
	new LaserDrawClass(two, twoTo, 0, 1, *inner, *outer, spread, duration, false, true, 1.0f, 0.5f);
	Progress = 1;
	++unknown_38;
}

// gamemd 0x4A79D0 DiskLaserClass::Finish() (?)
void DiskLaserClass::Finish()
{
	Progress = -1; // +0x30
	DestroyedObjects.AddItem(this); // inlined; a failure to grow is ignored
}
