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

// gamemd 0x771C70 WeaponTypeClass::WeaponTypeClass(char const *)
// The stores in the executable's order; the three lists are built in place
// (Report and DownReport through VectorClass<int>'s constructor 0x477BE0,
// Anim through 0x525680, all with no items).
WeaponTypeClass::WeaponTypeClass(char const * id)
	: AbstractTypeClass(id) // 0x410800
{
	AmbientDamage = 0;        // +0x98
	Burst = 1;                // +0x9C
	Projectile = nullptr;     // +0xA0
	Damage = 0;               // +0xA4
	Speed = 0;                // +0xA8
	Warhead = nullptr;        // +0xAC
	ROF = 0;                  // +0xB0
	Range = 0;                // +0xB4
	MinimumRange = 0;         // +0xB8
	OccupantAnim = nullptr;   // +0x110
	AssaultAnim = nullptr;    // +0x114
	OpenToppedAnim = nullptr; // +0x118
	AttachedParticleSystem = nullptr; // +0x11C
	LaserInnerColor = ColorStruct{0, 0, 0};  // +0x120
	LaserOuterColor = ColorStruct{0, 0, 0};  // +0x123
	LaserOuterSpread = ColorStruct{0, 0, 0}; // +0x126
	UseFireParticles = false;      // +0x129
	UseSparkParticles = false;     // +0x12A
	OmniFire = false;              // +0x12B
	DistributedWeaponFire = false; // +0x12C
	IsRailgun = false;             // +0x12D
	Lobber = false;                // +0x12E
	Bright = false;                // +0x12F
	IsSonic = false;               // +0x130
	Spawner = false;               // +0x131
	LimboLaunch = false;           // +0x132
	DecloakToFire = true;          // +0x133
	CellRangefinding = false;      // +0x134
	FireOnce = false;              // +0x135
	NeverUse = false;              // +0x136
	RevealOnFire = true;           // +0x137
	TerrainFire = false;           // +0x138
	SabotageCursor = false;        // +0x139
	MigAttackCursor = false;       // +0x13A
	DisguiseFireOnly = false;      // +0x13B
	DisguiseFakeBlinkTime = 0;     // +0x13C
	InfiniteMindControl = false;   // +0x140
	FireWhileMoving = true;        // +0x141
	DrainWeapon = false;           // +0x142
	FireInTransport = true;        // +0x143
	Suicide = false;               // +0x144
	TurboBoost = false;            // +0x145
	Supress = false;               // +0x146
	Camera = false;                // +0x147
	Charges = false;               // +0x148
	IsLaser = false;               // +0x149
	DiskLaser = false;             // +0x14A
	IsLine = false;                // +0x14B
	IsBigLaser = false;            // +0x14C
	IsHouseColor = false;          // +0x14D
	LaserDuration = 10;            // +0x14E
	IonSensitive = false;          // +0x14F
	AreaFire = false;              // +0x150
	IsElectricBolt = false;        // +0x151
	DrawBoltAsLaser = false;       // +0x152
	IsAlternateColor = false;      // +0x153
	IsRadBeam = false;             // +0x154
	IsRadEruption = false;         // +0x155
	RadLevel = 0;                  // +0x158
	IsMagBeam = false;             // +0x15C
	Create_ID(); // 0x410230, through the interface at +0x04
	// DynamicVectorClass::AddItem inlined (growth through slot 2).
	WeaponTypeClass * const self = this;
	Array.AddItem(self);
}

#include "runtime/gamenew.h"

// gamemd 0x772FA0 WeaponTypeClass::FindOrAllocate(char const *)
WeaponTypeClass * WeaponTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0x887568
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<WeaponTypeClass>(name); // 0x160 bytes; 0x771C70
}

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
