#include "types/weapontypeclass.h"

#include "types/technotypeclass.h"

#include "bullettype/bullettypeclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "trajectory/ballistics.h"
#include "types/warheadtypeclass.h"

DynamicVectorClass<WeaponTypeClass *> & WeaponTypeClass::Array = InitialValues::g_887568; // 0x887568

// gamemd 0x773030 WeaponTypeClass::FindIndex(char const *) (?)
int WeaponTypeClass::FindIndex(char const * name)
{
	for (int i = 0; i < Array.Count; ++i) { // 0x887578
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0x88756C; +0x24
			return i;
		}
	}
	return -1;
}

// gamemd 0x772A90 WeaponTypeClass::AllowedThreats()
unsigned WeaponTypeClass::AllowedThreats() const
{
	// The projectile is read without a null check, as in the original.
	unsigned threats = 0;
	if (Projectile->AA) {
		threats = 0x4;   // ThreatType::Air
	}
	if (Projectile->AG) {
		threats |= 0xB8; // Infantry | Vehicles | Buildings | Fakes
	}
	return threats;
}

// gamemd 0x772AE0 WeaponTypeClass::ComputeCRC(CRCEngine &) const
void WeaponTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(AmbientDamage);   // +0x98
	crc(IsSonic);         // +0x130
	crc(TurboBoost);      // +0x145
	crc(Supress);         // +0x146
	crc(Camera);          // +0x147
	crc(IsLaser);         // +0x149
	crc(IsHouseColor);    // +0x14D
	crc(Burst);           // +0x9C
	if (Projectile != nullptr) {
		crc(Projectile->Fetch_ID()); // the interface at +0x04, slot 4
	}
	crc(Damage);          // +0xA4
	crc(Speed);           // +0xA8
	if (Warhead != nullptr) {
		crc(Warhead->Fetch_ID());
	}
	crc(ROF);             // +0xB0
	crc(Range);           // +0xB4
	crc(Report.Count);    // +0xCC
	crc(DownReport.Count); // +0xE8
	crc(Anim.Count);      // +0x104
	crc(UseFireParticles); // +0x129
	crc(Lobber);          // +0x12E
	crc(LaserDuration);   // +0x14E  the char overload (0x4A1C10)
	crc(IsBigLaser);      // +0x14C
	crc(IsRailgun);       // +0x12D
	crc(Charges);         // +0x148
	crc(Bright);          // +0x12F
	crc(UseSparkParticles); // +0x12A
	crc(OmniFire);        // +0x12B
	crc(DistributedWeaponFire); // +0x12C
}

// gamemd 0x772C90 WeaponTypeClass::GetClassID(ClassID *) const
long WeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x9FD219CA, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0x9FD219CA, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x7729F0 WeaponTypeClass::CalculateSpeed()
void WeaponTypeClass::CalculateSpeed()
{
	BulletTypeClass const * const projectile = Projectile; // +0xA0
	if (projectile == nullptr || projectile->ROT != 0) { // +0x2DC
		return;
	}
	double gravity = static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
	if (projectile->Floater) { // +0x295
		gravity = Game::GetFloaterGravity(); // 0x48ACF0
	}
	Speed = Ballistics::SpeedForRange(Range, gravity); // +0xB4; 0x48AB90; +0xA8
}

// gamemd 0x773070 WeaponTypeClass::GetSpeed(int) const (?)
int WeaponTypeClass::GetSpeed(int range) const
{
	BulletTypeClass const * const projectile = Projectile; // +0xA0
	if (projectile == nullptr || projectile->ROT != 0) { // +0x2DC
		return Speed; // +0xA8
	}
	// fild Gravity, or the floater's double, stored as a double (exact).
	double const gravity = projectile->Floater // +0x295
		? Game::GetFloaterGravity() // 0x48ACF0
		: static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
	return Ballistics::SpeedForRange(range, gravity); // 0x48AB90
}

// gamemd 0x7730F0 WeaponTypeClass::~WeaponTypeClass() (deleting)
WeaponTypeClass::~WeaponTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	Projectile = nullptr; // +0xA0
	Warhead = nullptr;    // +0xAC
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined.
	WeaponTypeClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0x887568
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// Anim, DownReport and Report go next (their vector destructors
	// inlined), then AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WeaponTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40FE70 VectorClass<WeaponTypeClass *>::~VectorClass() (deleting)
// gamemd 0x40FEC0 DynamicVectorClass<WeaponTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WeaponTypeClass *>::~VectorClass();
// gamemd 0x40FC10 VectorClass<WeaponTypeClass *>::operator==(VectorClass<WeaponTypeClass *> const &) const
template bool VectorClass<WeaponTypeClass *>::operator==(VectorClass<WeaponTypeClass *> const &) const;
// gamemd 0x40FC50 VectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *)
template bool VectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *);
// gamemd 0x40FD90 DynamicVectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *)
template bool DynamicVectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *);
// gamemd 0x40FD00 VectorClass<WeaponTypeClass *>::Clear()
template void VectorClass<WeaponTypeClass *>::Clear();
// gamemd 0x40FBB0 DynamicVectorClass<WeaponTypeClass *>::Clear()
template void DynamicVectorClass<WeaponTypeClass *>::Clear();
// gamemd 0x40FD30 VectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const
template int VectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const;
// gamemd 0x40FE40 DynamicVectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const
template int DynamicVectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const;
// gamemd 0x40FD70 VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const
// gamemd 0x40FBE0 VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const;
// gamemd 0x40FC00 VectorClass<WeaponTypeClass *>::GetItem(int) const
template WeaponTypeClass * VectorClass<WeaponTypeClass *>::GetItem(int) const;
