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

// gamemd 0x772AC0 WeaponTypeClass::IsWallDestroyer() const (?)
bool WeaponTypeClass::IsWallDestroyer() const
{
	return Warhead != nullptr && Warhead->Wall; // +0xAC; +0x144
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

#include "swizzle/swizzlemanagerclass.h"
#include "types/savedlists.h"

#include <cstring>

// gamemd 0x772CD0 WeaponTypeClass::Load(IStream *)
long WeaponTypeClass::Load(IStream * stream)
{
	Report.Clear();     // +0xBC, through the vtable (+0x0C)
	DownReport.Clear(); // +0xD8
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x771F00): AbstractTypeClass's
	// (0x410960), then the three lists' vtables and the four vtable words.
	ConstructNoInit();
	SavedLists::Reader reader(stream);
	SavedLists::Reset(Anim);       // +0xF4; 0x525250 with 0 and null, TypeList's vtable
	reader.Read(Anim);             // AddItem 0x5253B0
	SavedLists::Reset(Report);     // 0x477DB0 with 0 and null, TypeList<int>'s vtable
	reader.Read(Report);           // AddItem 0x477EC0
	SavedLists::Reset(DownReport); // 0x67A4F0, TypeList<int>()
	reader.Read(DownReport);       // AddItem 0x477EC0
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Warhead));                // +0xAC
	swizzle.Swizzle(reinterpret_cast<void **>(&Projectile));             // +0xA0
	swizzle.Swizzle(reinterpret_cast<void **>(&AttachedParticleSystem)); // +0x11C
	swizzle.Swizzle(reinterpret_cast<void **>(&AssaultAnim));            // +0x114
	swizzle.Swizzle(reinterpret_cast<void **>(&OccupantAnim));           // +0x110
	swizzle.Swizzle(reinterpret_cast<void **>(&OpenToppedAnim));         // +0x118
	for (int i = 0; i < Anim.Count; ++i) { // +0x104
		swizzle.Swizzle(reinterpret_cast<void **>(&Anim.Items[i])); // +0xF8
	}
	return 0;
}

// gamemd 0x772EB0 WeaponTypeClass::Save(IStream *, BOOL)
long WeaponTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SavedLists::Write(stream, Anim);       // +0xF4
	SavedLists::Write(stream, Report);     // +0xBC
	SavedLists::Write(stream, DownReport); // +0xD8
	return 0;
}

namespace {

// The flag bytes of the image, by offset.
struct WeaponFlag
{
	int Offset;
	bool WeaponTypeClass::* Field;
};

WeaponFlag const WeaponFlags[] = {
	{0x129, &WeaponTypeClass::UseFireParticles},
	{0x12A, &WeaponTypeClass::UseSparkParticles},
	{0x12B, &WeaponTypeClass::OmniFire},
	{0x12C, &WeaponTypeClass::DistributedWeaponFire},
	{0x12D, &WeaponTypeClass::IsRailgun},
	{0x12E, &WeaponTypeClass::Lobber},
	{0x12F, &WeaponTypeClass::Bright},
	{0x130, &WeaponTypeClass::IsSonic},
	{0x131, &WeaponTypeClass::Spawner},
	{0x132, &WeaponTypeClass::LimboLaunch},
	{0x133, &WeaponTypeClass::DecloakToFire},
	{0x134, &WeaponTypeClass::CellRangefinding},
	{0x135, &WeaponTypeClass::FireOnce},
	{0x136, &WeaponTypeClass::NeverUse},
	{0x137, &WeaponTypeClass::RevealOnFire},
	{0x138, &WeaponTypeClass::TerrainFire},
	{0x139, &WeaponTypeClass::SabotageCursor},
	{0x13A, &WeaponTypeClass::MigAttackCursor},
	{0x13B, &WeaponTypeClass::DisguiseFireOnly},
	{0x140, &WeaponTypeClass::InfiniteMindControl},
	{0x141, &WeaponTypeClass::FireWhileMoving},
	{0x142, &WeaponTypeClass::DrainWeapon},
	{0x143, &WeaponTypeClass::FireInTransport},
	{0x144, &WeaponTypeClass::Suicide},
	{0x145, &WeaponTypeClass::TurboBoost},
	{0x146, &WeaponTypeClass::Supress},
	{0x147, &WeaponTypeClass::Camera},
	{0x148, &WeaponTypeClass::Charges},
	{0x149, &WeaponTypeClass::IsLaser},
	{0x14A, &WeaponTypeClass::DiskLaser},
	{0x14B, &WeaponTypeClass::IsLine},
	{0x14C, &WeaponTypeClass::IsBigLaser},
	{0x14D, &WeaponTypeClass::IsHouseColor},
	{0x14F, &WeaponTypeClass::IonSensitive},
	{0x150, &WeaponTypeClass::AreaFire},
	{0x151, &WeaponTypeClass::IsElectricBolt},
	{0x152, &WeaponTypeClass::DrawBoltAsLaser},
	{0x153, &WeaponTypeClass::IsAlternateColor},
	{0x154, &WeaponTypeClass::IsRadBeam},
	{0x155, &WeaponTypeClass::IsRadEruption},
	{0x15C, &WeaponTypeClass::IsMagBeam},
};

void PutColor(unsigned char * image, int offset, ColorStruct const & color)
{
	image[offset] = color.R;
	image[offset + 1] = color.G;
	image[offset + 2] = color.B;
}

ColorStruct GetColor(unsigned char const * image, int offset)
{
	return ColorStruct{image[offset], image[offset + 1], image[offset + 2]};
}

} // namespace

void WeaponTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(AmbientDamage));
	Put32(image, 0x9C, static_cast<unsigned>(Burst));
	Put32(image, 0xA0, IdOf(Projectile));
	Put32(image, 0xA4, static_cast<unsigned>(Damage));
	Put32(image, 0xA8, static_cast<unsigned>(Speed));
	Put32(image, 0xAC, IdOf(Warhead));
	Put32(image, 0xB0, static_cast<unsigned>(ROF));
	Put32(image, 0xB4, static_cast<unsigned>(Range));
	Put32(image, 0xB8, static_cast<unsigned>(MinimumRange));
	Put32(image, 0x110, IdOf(OccupantAnim));
	Put32(image, 0x114, IdOf(AssaultAnim));
	Put32(image, 0x118, IdOf(OpenToppedAnim));
	Put32(image, 0x11C, IdOf(AttachedParticleSystem));
	PutColor(image, 0x120, LaserInnerColor);
	PutColor(image, 0x123, LaserOuterColor);
	PutColor(image, 0x126, LaserOuterSpread);
	Put32(image, 0x13C, static_cast<unsigned>(DisguiseFakeBlinkTime));
	image[0x14E] = static_cast<unsigned char>(LaserDuration);
	Put32(image, 0x158, static_cast<unsigned>(RadLevel));
	for (WeaponFlag const & flag : WeaponFlags) {
		image[flag.Offset] = this->*flag.Field ? 1 : 0;
	}
}

void WeaponTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	AmbientDamage = static_cast<int>(Get32(image, 0x98));
	Burst = static_cast<int>(Get32(image, 0x9C));
	Projectile = FromId<BulletTypeClass>(Get32(image, 0xA0));
	Damage = static_cast<int>(Get32(image, 0xA4));
	Speed = static_cast<int>(Get32(image, 0xA8));
	Warhead = FromId<WarheadTypeClass>(Get32(image, 0xAC));
	ROF = static_cast<int>(Get32(image, 0xB0));
	Range = static_cast<int>(Get32(image, 0xB4));
	MinimumRange = static_cast<int>(Get32(image, 0xB8));
	OccupantAnim = FromId<AnimTypeClass>(Get32(image, 0x110));
	AssaultAnim = FromId<AnimTypeClass>(Get32(image, 0x114));
	OpenToppedAnim = FromId<AnimTypeClass>(Get32(image, 0x118));
	AttachedParticleSystem = FromId<ParticleSystemTypeClass>(Get32(image, 0x11C));
	LaserInnerColor = GetColor(image, 0x120);
	LaserOuterColor = GetColor(image, 0x123);
	LaserOuterSpread = GetColor(image, 0x126);
	DisguiseFakeBlinkTime = static_cast<int>(Get32(image, 0x13C));
	LaserDuration = static_cast<char>(image[0x14E]);
	RadLevel = static_cast<int>(Get32(image, 0x158));
	for (WeaponFlag const & flag : WeaponFlags) {
		this->*flag.Field = image[flag.Offset] != 0;
	}
}
