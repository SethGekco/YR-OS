#include "types/weapontypeclass.h"

#include "library/beta4.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "saveload/classids.h"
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

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "particle/particlesystemtypeclass.h"

#include <cstring>

// gamemd 0x772080 WeaponTypeClass::LoadFromINI(CCINIClass *)
bool WeaponTypeClass::LoadFromINI(INIClass * ini)
{
	// Not AbstractTypeClass's (Name and UIName are not read): the INI's
	// section cache is reset (0x526B00) and the section must exist
	// (0x526810).
	ini->Reset();
	char const * const section = ID; // +0x24
	if (ini->GetSection(section) == nullptr) {
		return false;
	}
	// Each key reads with the field as its default.
	auto const readBool = [&](char const * key, bool & field) {
		field = ini->ReadBool(section, key, field); // 0x5295F0
	};
	auto const readInt = [&](char const * key, int & field) {
		field = ini->ReadInteger(section, key, field); // 0x5276D0
	};
	readInt("AmbientDamage", AmbientDamage);                 // +0x98
	readBool("IsSonic", IsSonic);                             // +0x130
	readBool("Spawner", Spawner);                             // +0x131
	readBool("LimboLaunch", LimboLaunch);                     // +0x132
	readBool("DecloakToFire", DecloakToFire);                 // +0x133
	readBool("CellRangefinding", CellRangefinding);           // +0x134
	readBool("FireOnce", FireOnce);                           // +0x135
	readBool("NeverUse", NeverUse);                           // +0x136
	readBool("RevealOnFire", RevealOnFire);                   // +0x137
	readBool("TerrainFire", TerrainFire);                     // +0x138
	readBool("SabotageCursor", SabotageCursor);               // +0x139
	readBool("MigAttackCursor", MigAttackCursor);             // +0x13A
	readBool("DisguiseFireOnly", DisguiseFireOnly);           // +0x13B
	readBool("InfiniteMindControl", InfiniteMindControl);     // +0x140
	readBool("FireWhileMoving", FireWhileMoving);             // +0x141
	readBool("DrainWeapon", DrainWeapon);                     // +0x142
	readBool("FireInTransport", FireInTransport);             // +0x143
	readInt("DisguiseFakeBlinkTime", DisguiseFakeBlinkTime);  // +0x13C
	readBool("Suicide", Suicide);                             // +0x144
	readBool("Supress", Supress);                             // +0x146 (the executable's spelling)
	readInt("Burst", Burst);                                  // +0x9C
	readInt("Damage", Damage);                                // +0xA4
	// Quirk kept: Speed is read as a percentage in 256ths (0x474810: 0 ..
	// 100 kept, times 256 / 100, at most 255; the field itself the default
	// without a value or for -1).
	Speed = ini->ReadPercent256(section, "Speed", Speed);    // +0xA8
	readInt("ROF", ROF);                                      // +0xB0
	Range = ini->ReadLeptons(section, "Range", Range);        // +0xB4; 0x474620
	MinimumRange = ini->ReadLeptons(section, "MinimumRange", MinimumRange); // +0xB8

	// The sound lists: INIClass::ReadSoundList (0x525430) with a copy of
	// the field (0x477B60, its counts) as the default, assigned back
	// (0x478720 and the counts); the read list is freed.
	{
		TypeList<int> const defaults(Report); // +0xBC
		TypeList<int> list;
		Report = *ini->ReadSoundList(&list, section, "Report", defaults);
	}
	{
		TypeList<int> const defaults(DownReport); // +0xD8
		TypeList<int> list;
		DownReport = *ini->ReadSoundList(&list, section, "DownReport", defaults);
	}

	// The buffer (0x80 bytes) is shared by the keys read as text below.
	// LIBRARY Gamma1 list lengths (0.1): the lists read up to 2,047
	// characters; a single name stays at 127.
	char name[Library::Points ? 0x800 : 0x80];
	int const nameSize = 0x80;
	int listSize = 0x80;
	if constexpr (Library::Points) {
		listSize = Library::Gamma1::List_Size(listSize);
	}
	// Anim: with a value, every comma-separated name (strtok 0x7C9CC2, the
	// delimiters at 0x817F70) that gives an animation type
	// (AnimTypeClass::FindOrAllocate: "none" and "<none>" give none) goes
	// into a new list (0x525250, AddItem 0x5253B0) the field is assigned
	// from (0x5255F0, 0x525060 and the counts), so "none" empties it;
	// without one the field is assigned a copy of itself. An empty piece
	// would end the list (strtok gives none). The TypeList's word at +0x18,
	// copied from the temporary's (never set), stays zero here.
	if (ini->ReadString(section, "Anim", "", name, listSize) != 0) { // 0x889F64; 0x528A10
		DynamicVectorClass<AnimTypeClass *> list(0, nullptr);
		for (char * piece = std::strtok(name, ","); piece != nullptr && *piece != '\0';
			piece = std::strtok(nullptr, ",")) {
			AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(piece); // 0x428B80
			if (type != nullptr) {
				list.AddItem(type);
			}
		}
		Anim = DynamicVectorClass<AnimTypeClass *>(list); // +0xF4
	} else {
		Anim = DynamicVectorClass<AnimTypeClass *>(Anim);
	}

	// A single type: FindOrAllocate on the value; the field kept without
	// one ("none" gives null).
	auto const readAnim = [&](char const * key, AnimTypeClass *& field) {
		if (ini->ReadString(section, key, "", name, nameSize) != 0) {
			field = AnimTypeClass::FindOrAllocate(name); // 0x428B80
		}
	};
	readAnim("AssaultAnim", AssaultAnim);       // +0x114
	readAnim("OccupantAnim", OccupantAnim);     // +0x110
	readAnim("OpenToppedAnim", OpenToppedAnim); // +0x118

	readBool("Camera", Camera);                               // +0x147
	readBool("IsLaser", IsLaser);                             // +0x149
	readBool("DiskLaser", DiskLaser);                         // +0x14A
	readBool("IsLine", IsLine);                               // +0x14B
	readBool("IsHouseColor", IsHouseColor);                   // +0x14D
	readBool("Charges", Charges);                             // +0x148
	readBool("TurboBoost", TurboBoost);                       // +0x145
	readBool("UseFireParticles", UseFireParticles);           // +0x129
	readBool("UseSparkParticles", UseSparkParticles);         // +0x12A
	readBool("OmniFire", OmniFire);                           // +0x12B
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		readBool("DistributedWeaponFire", DistributedWeaponFire); // +0x12C
	}
	readBool("IsRailgun", IsRailgun);                         // +0x12D
	readBool("Lobber", Lobber);                               // +0x12E

	// The laser colours: CCINIClass::Read3Bytes (0x474B50; the slot's
	// argument is a CCINIClass in the executable) into a temporary with the
	// field's bytes as the default, then copied over the field.
	auto const readColor = [&](char const * key, ColorStruct & field) {
		unsigned char const defaults[3] = {field.R, field.G, field.B};
		unsigned char bytes[3];
		static_cast<CCINIClass *>(ini)->Read3Bytes(bytes, section, key, defaults);
		field = ColorStruct{bytes[0], bytes[1], bytes[2]};
	};
	readColor("LaserInnerColor", LaserInnerColor);   // +0x120
	readColor("LaserOuterColor", LaserOuterColor);   // +0x123
	readColor("LaserOuterSpread", LaserOuterSpread); // +0x126
	// An integer (the byte sign-extended the default), kept as its low
	// byte.
	LaserDuration = static_cast<char>(ini->ReadInteger(section, "LaserDuration", static_cast<signed char>(LaserDuration))); // +0x14E

	readBool("IsBigLaser", IsBigLaser);             // +0x14C
	readBool("Bright", Bright);                     // +0x12F
	readBool("IonSensitive", IonSensitive);         // +0x14F
	readBool("AreaFire", AreaFire);                 // +0x150
	readBool("IsElectricBolt", IsElectricBolt);     // +0x151
	readBool("DrawBoltAsLaser", DrawBoltAsLaser);   // +0x152
	readBool("IsAlternateColor", IsAlternateColor); // +0x153
	readBool("IsRadBeam", IsRadBeam);               // +0x154
	readBool("IsRadEruption", IsRadEruption);       // +0x155
	readInt("RadLevel", RadLevel);                  // +0x158
	readBool("IsMagBeam", IsMagBeam);               // +0x15C

	// AttachedParticleSystem in a buffer of its own (20 bytes: 19
	// characters at most). The index of the system of that name, made when
	// there is none (ParticleSystemTypeClass::FindIndexOrAllocate 0x644630:
	// -1 for an empty name or "<none>", which keep the field; "none" makes
	// a type of that name); the field is that entry of
	// ParticleSystemTypeClass::Array (0xA83D6C). The executable empties the
	// buffer and passes it as its own default. Modelling: an empty text is
	// passed here (strncpy of a buffer onto itself is undefined), the same
	// empty buffer without a value.
	char particle[0x14];
	particle[0] = '\0';
	ini->ReadString(section, "AttachedParticleSystem", "", particle, sizeof(particle));
	int const system = ParticleSystemTypeClass::FindIndexOrAllocate(particle);
	if (system != -1) {
		AttachedParticleSystem = ParticleSystemTypeClass::Array.Items[system]; // +0x11C
	}

	if (ini->ReadString(section, "Warhead", "", name, nameSize) != 0) {
		Warhead = WarheadTypeClass::FindOrAllocate(name); // +0xAC; 0x75E3B0
	}
	if (ini->ReadString(section, "Projectile", "", name, nameSize) != 0) {
		Projectile = BulletTypeClass::FindOrAllocate(name); // +0xA0; 0x46C790
	}
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this weapon.
		Library::Read_Weapon_Type(this, ini);
	}
	return true;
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
long OPENYR_SYSTEM_CALL WeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x9FD219CA, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassIds::WeaponType;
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
	if constexpr (Library::Points) {
		// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
		gravity = Library::Delta3::Bullet_Gravity(projectile, gravity);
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
	double const stockGravity = projectile->Floater // +0x295
		? Game::GetFloaterGravity() // 0x48ACF0
		: static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
	// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
	double const gravity = Library::Points ? Library::Delta3::Bullet_Gravity(projectile, stockGravity) : stockGravity;
	return Ballistics::SpeedForRange(range, gravity); // 0x48AB90
}

// gamemd 0x7730F0 WeaponTypeClass::~WeaponTypeClass() (deleting)
// gamemd 0x771F50 WeaponTypeClass::~WeaponTypeClass()
// (0x771F50 is the plain body, which no call in the executable reaches:
// the deleting destructor holds it in line.)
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

// gamemd 0x771F00 WeaponTypeClass::WeaponTypeClass(noinit_t)
void WeaponTypeClass::ConstructNoInit()
{
	AbstractTypeClass::ConstructNoInit(); // 0x410960
	// Report (+0xBC) and DownReport (+0xD8) get TypeList<int>'s vtable,
	// Anim (+0xF4) TypeList<AnimTypeClass *>'s; then the four vtable
	// words. Nothing else changes.
}

// gamemd 0x772CD0 WeaponTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL WeaponTypeClass::Load(IStream * stream)
{
	Report.Clear();     // +0xBC, through the vtable (+0x0C)
	DownReport.Clear(); // +0xD8
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x771F00, in place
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
long OPENYR_SYSTEM_CALL WeaponTypeClass::Save(IStream * stream, int clearDirty)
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
