#include "bullettype/bullettypeclass.h"

#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "map/mapclass.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID

#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "object/pointerexpirednotification.h"
#include "types/weapontypeclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"

DynamicVectorClass<BulletTypeClass *> & BulletTypeClass::Array = InitialValues::g_a83c80; // 0xA83C80

// gamemd 0x46BBC0 BulletTypeClass::BulletTypeClass(char const *)
BulletTypeClass::BulletTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	Airburst = false;           // +0x294
	Floater = false;            // +0x295
	SubjectToCliffs = false;    // +0x296
	SubjectToElevation = false; // +0x297
	SubjectToWalls = false;     // +0x298
	VeryHigh = false;           // +0x299
	Shadow = true;              // +0x29A
	Arcing = false;             // +0x29B
	Dropping = false;           // +0x29C
	Level = false;              // +0x29D
	Inviso = false;             // +0x29E
	Proximity = false;          // +0x29F
	Ranged = false;             // +0x2A0
	NoRotate = true;            // +0x2A1
	Inaccurate = false;         // +0x2A2
	FlakScatter = false;        // +0x2A3
	AA = false;                 // +0x2A4
	AG = true;                  // +0x2A5
	Acceleration = 3;           // +0x2D0
	SpawnDelay = 3;             // +0x2E4
	Degenerates = false;        // +0x2A6
	Bouncy = false;             // +0x2A7
	AnimPalette = false;        // +0x2A8
	FirersPalette = false;      // +0x2A9
	Cluster = 1;                // +0x2AC
	AirburstWeapon = nullptr;   // +0x2B0
	ShrapnelWeapon = nullptr;   // +0x2B4
	ShrapnelCount = 0;          // +0x2B8
	DetonationAltitude = 0;     // +0x2BC
	Vertical = false;           // +0x2C0
	Elasticity = 0.75;          // +0x2C8, the dwords 0 and 0x3FE80000
	Color = 0;                  // +0x2D4
	Trailer = nullptr;          // +0x2D8
	ROT = 0;                    // +0x2DC
	CourseLockDuration = 0;     // +0x2E0
	ScaledSpawnDelay = 0;       // +0x2E8
	Scalable = false;           // +0x2EC
	Arm = 0;                    // +0x2F0
	AnimLow = 0;                // +0x2F4
	AnimHigh = 0;               // +0x2F5
	AnimRate = 0;               // +0x2F6
	Flat = false;               // +0x2F7
	Create_ID(); // 0x410230, through the interface at +0x04
	IsLogic = true;             // +0x234
	RadarInvisible = true;      // +0x22F
	Selectable = false;         // +0x230
	LegalTarget = false;        // +0x231
	Insignificant = true;       // +0x232
	Immune = true;              // +0x233
	AllowCellContent = false;   // +0x235
	// DynamicVectorClass::AddItem inlined twice (growth through slot 2):
	// Array, then the invalid-type notification list (0xB0F670).
	BulletTypeClass * const self = this;
	Array.AddItem(self);
	AbstractClass * const listener = this;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
}

// gamemd 0x46C790 BulletTypeClass::FindOrAllocate(const char*)
BulletTypeClass * BulletTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) { // 0x7C8D20
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83C90
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA83C84; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<BulletTypeClass>(name); // 0x2F8 bytes; 0x46BBC0
}

// gamemd 0x46C440 BulletTypeClass::FindOrAllocateIndex(char const *) (?)
int BulletTypeClass::FindOrAllocateIndex(char const * name)
{
	// Only the string at 0x817474 means no type here.
	if (Platform_Stricmp(name, "<none>") == 0) { // 0x7C8D20
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83C90
		if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // 0xA83C84; +0x24
			return i;
		}
	}
	// The new type is looked for in Array (the count read again); a type
	// that could not be made is looked for as null.
	BulletTypeClass * const made = GameNew<BulletTypeClass>(name); // 0x2F8 bytes; 0x46BBC0
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x46BEE0 BulletTypeClass::LoadFromINI(CCINIClass *)
bool BulletTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0, called directly
		return false;
	}
	char const * const section = ID; // +0x24
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		Arm = ini->ReadInteger(section, "Arm", Arm); // +0x2F0
	}
	ROT = ini->ReadInteger(section, "ROT", ROT);                                // +0x2DC
	CourseLockDuration = ini->ReadInteger(section, "CourseLockDuration", CourseLockDuration); // +0x2E0
	Elasticity = ini->ReadDouble(section, "Elasticity", Elasticity);            // +0x2C8
	Acceleration = ini->ReadInteger(section, "Acceleration", Acceleration);     // +0x2D0
	Color = ini->ReadColorString(section, "Color", Color);                      // +0x2D4; 0x474A90
	Arcing = ini->ReadBool(section, "Arcing", Arcing);                          // +0x29B
	Floater = ini->ReadBool(section, "Floater", Floater);                       // +0x295
	SubjectToCliffs = ini->ReadBool(section, "SubjectToCliffs", SubjectToCliffs);       // +0x296
	SubjectToElevation = ini->ReadBool(section, "SubjectToElevation", SubjectToElevation); // +0x297
	SubjectToWalls = ini->ReadBool(section, "SubjectToWalls", SubjectToWalls);  // +0x298
	VeryHigh = ini->ReadBool(section, "VeryHigh", VeryHigh);                    // +0x299
	Shadow = ini->ReadBool(section, "Shadow", Shadow);                          // +0x29A
	Dropping = ini->ReadBool(section, "Dropping", Dropping);                    // +0x29C
	Level = ini->ReadBool(section, "Level", Level);                             // +0x29D
	Inviso = ini->ReadBool(section, "Inviso", Inviso);                          // +0x29E
	Proximity = ini->ReadBool(section, "Proximity", Proximity);                 // +0x29F
	Ranged = ini->ReadBool(section, "Ranged", Ranged);                          // +0x2A0
	Inaccurate = ini->ReadBool(section, "Inaccurate", Inaccurate);              // +0x2A2
	FlakScatter = ini->ReadBool(section, "FlakScatter", FlakScatter);           // +0x2A3
	AA = ini->ReadBool(section, "AA", AA);                                      // +0x2A4
	AG = ini->ReadBool(section, "AG", AG);                                      // +0x2A5
	Degenerates = ini->ReadBool(section, "Degenerates", Degenerates);           // +0x2A6
	Bouncy = ini->ReadBool(section, "Bouncy", Bouncy);                          // +0x2A7
	Airburst = ini->ReadBool(section, "Airburst", Airburst);                    // +0x294
	Cluster = ini->ReadInteger(section, "Cluster", Cluster);                    // +0x2AC
	Scalable = ini->ReadBool(section, "Scalable", Scalable);                    // +0x2EC
	char buffer[0x80];
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180
	if (ini->ReadString(section, "Image", "", ImageFile, 0x19) > 0) { // +0x1F8; 0x889F64
		AnimTypeClass * trailer = Trailer; // +0x2D8
		if (art.ReadString(ImageFile, "Trailer", "", buffer, 0x80) != 0) {
			trailer = AnimTypeClass::FindOrAllocate(buffer); // 0x428B80
		}
		Trailer = trailer;
		SpawnDelay = art.ReadInteger(ImageFile, "SpawnDelay", SpawnDelay); // +0x2E4
		NoRotate = !art.ReadBool(ImageFile, "Rotates", !NoRotate);        // +0x2A1
		Flat = art.ReadBool(ImageFile, "Flat", Flat);                      // +0x2F7
	}
	WeaponTypeClass * weapon = AirburstWeapon; // +0x2B0
	if (ini->ReadString(section, "AirburstWeapon", "", buffer, 0x80) != 0) {
		weapon = WeaponTypeClass::FindOrAllocate(buffer); // 0x772FA0
	}
	AirburstWeapon = weapon;
	weapon = ShrapnelWeapon; // +0x2B4
	if (ini->ReadString(section, "ShrapnelWeapon", "", buffer, 0x80) != 0) {
		weapon = WeaponTypeClass::FindOrAllocate(buffer);
	}
	ShrapnelWeapon = weapon;
	ShrapnelCount = ini->ReadInteger(section, "ShrapnelCount", ShrapnelCount);           // +0x2B8
	DetonationAltitude = ini->ReadInteger(section, "DetonationAltitude", DetonationAltitude); // +0x2BC
	Vertical = ini->ReadBool(section, "Vertical", Vertical);                             // +0x2C0
	FirersPalette = ini->ReadBool(section, "FirersPalette", FirersPalette);              // +0x2A9
	AnimLow = static_cast<unsigned char>(art.ReadInteger(ImageFile, "AnimLow", AnimLow));    // +0x2F4
	AnimHigh = static_cast<unsigned char>(art.ReadInteger(ImageFile, "AnimHigh", AnimHigh)); // +0x2F5
	AnimRate = static_cast<unsigned char>(art.ReadInteger(ImageFile, "AnimRate", AnimRate)); // +0x2F6
	AnimPalette = art.ReadBool(ImageFile, "AnimPalette", AnimPalette);                       // +0x2A8
	if (!Inviso) { // +0x29E
		LoadTheaterImage(); // 0x5F9070
	}
	if (Voxel) { // +0x236
		LoadVoxel(); // 0x5F8110
	}
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this projectile.
		Library::Read_Bullet_Type(this, ini);
	}
	return true;
}

// gamemd 0x46C820 BulletTypeClass::PointerExpired(AbstractClass *, bool)
void BulletTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == Trailer) {
		Trailer = nullptr;
	}
}

// gamemd 0x46C4D0 BulletTypeClass::NameOf(int) (?)
char const * BulletTypeClass::NameOf(int index)
{
	if (static_cast<unsigned>(index) >= static_cast<unsigned>(Array.Count)) { // 0xA83C90
		return nullptr;
	}
	return Array.Items[index]->ID; // 0xA83C84; +0x24
}

// gamemd 0x46C4F0 BulletTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * BulletTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	// On the global map (0x87F7E8). The floor is asked a second time when
	// the height is not above it.
	CoordStruct coord = *source;
	if (coord.Z <= MapClass::Instance.GetZPos(coord)) {
		coord.Z = MapClass::Instance.GetZPos(coord) + 1;
	}
	*dest = coord;
	return dest;
}

// gamemd 0x46B050 BulletTypeClass::CreateBullet(AbstractClass*, TechnoClass*, int, WarheadTypeClass*, int, bool)
BulletClass * BulletTypeClass::CreateBullet(AbstractClass * target, TechnoClass * owner, int damage,
	WarheadTypeClass * warhead, int speed, bool bright)
{
	// CoCreateInstance(0x7E96E0, null, CLSCTX 7, IID_IUnknown 0x7F7C90):
	// the class id is the one BulletClass::GetClassID answers.
	void * made = nullptr;
	long const result = Platform_CoCreateInstance(ClassIds::Bullet, nullptr, 7, LocomotionClass::IID_IUnknown, &made);
	if (static_cast<int>(result) < 0) {
		return nullptr;
	}
	// The interface pointer is the object itself.
	BulletClass * const bullet = static_cast<BulletClass *>(made);
	bullet->Construct(this, target, owner, damage, warhead, speed, bright);
	return bullet;
}

// gamemd 0x46C840 BulletTypeClass::SetScaledSpawnDelay(int)
void BulletTypeClass::SetScaledSpawnDelay(int delay)
{
	ScaledSpawnDelay = delay;
}

// gamemd 0x46BDE0 BulletTypeClass::BulletTypeClass(noinit_t) (?)
void BulletTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// The four vtable words (0x7E4948 ..) have no counterpart here.
}

// gamemd 0x46BE10 BulletTypeClass::~BulletTypeClass()
// gamemd 0x46C890 BulletTypeClass::~BulletTypeClass() (deleting)
BulletTypeClass::~BulletTypeClass()
{
	// The four vtables again, then the announcement (0x7258D0, `removed`
	// in DL).
	AbstractClass::AnnounceExpiredPointer(this, true);
	// Each list's search (its slot 4, an equality scan from the first) and
	// DynamicVectorClass::RemoveItem inlined: the invalid-type notification
	// list (0xB0F670) first, then Array (0xA83C80).
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const listener = this;
	int index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	BulletTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// Then ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x46C750 BulletTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL BulletTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5AF2CE77, 0x11D20634, 0x6000A4AC, 0xB55B0508.
	*id = ClassIds::BulletType;
	return 0;
}

#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x46C6A0 BulletTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BulletTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The loading constructor in place: ObjectTypeClass's (0x5F7320), then
	// the four vtables of this class (0x7E4948, 0x7E492C, 0x7E4924,
	// 0x7E491C), which the object already has. The placement's null test
	// on `this` always passes.
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	LoadVoxel();                         // 0x5F8110
	LoadTheaterImage();                          // 0x5F9070
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Trailer));        // +0x2D8
	swizzle.Swizzle(reinterpret_cast<void **>(&AirburstWeapon)); // +0x2B0
	swizzle.Swizzle(reinterpret_cast<void **>(&ShrapnelWeapon)); // +0x2B4
	return 0;
}

// gamemd 0x46C730 BulletTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL BulletTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x46C560 BulletTypeClass::ComputeCRC(CRCEngine &) const
void BulletTypeClass::ComputeCRC(CRCEngine & crc) const
{
	// AbstractTypeClass's part: ObjectTypeClass's keys are not summed,
	// nor Floater, SubjectToCliffs, SubjectToElevation, SubjectToWalls
	// and VeryHigh.
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Airburst);     // +0x294
	crc(Shadow);       // +0x29A
	crc(Arcing);       // +0x29B
	crc(Dropping);     // +0x29C
	crc(Level);        // +0x29D
	crc(Inviso);       // +0x29E
	crc(Proximity);    // +0x29F
	crc(Ranged);       // +0x2A0
	crc(NoRotate);     // +0x2A1
	crc(Inaccurate);   // +0x2A2
	crc(FlakScatter);  // +0x2A3
	crc(AA);           // +0x2A4
	crc(AG);           // +0x2A5
	crc(Degenerates);  // +0x2A6
	crc(Bouncy);       // +0x2A7
	crc(Elasticity);   // +0x2C8, the double overload
	crc(Acceleration); // +0x2D0
	crc(ROT);          // +0x2DC
	crc(Arm);          // +0x2F0
	crc(Flat);         // +0x2F7
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BulletTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0A70 VectorClass<BulletTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0AC0 DynamicVectorClass<BulletTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BulletTypeClass *>::~VectorClass();
// gamemd 0x4EE440 VectorClass<BulletTypeClass *>::operator==(VectorClass<BulletTypeClass *> const &) const
template bool VectorClass<BulletTypeClass *>::operator==(VectorClass<BulletTypeClass *> const &) const;
// gamemd 0x4EE480 VectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *)
template bool VectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *);
// gamemd 0x4EE5C0 DynamicVectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *)
template bool DynamicVectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *);
// gamemd 0x4EE530 VectorClass<BulletTypeClass *>::Clear()
template void VectorClass<BulletTypeClass *>::Clear();
// gamemd 0x4E8F60 DynamicVectorClass<BulletTypeClass *>::Clear()
template void DynamicVectorClass<BulletTypeClass *>::Clear();
// gamemd 0x4EE560 VectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const
template int VectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const;
// gamemd 0x4EE670 DynamicVectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const
template int DynamicVectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const;
// gamemd 0x4EE5A0 VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const
// gamemd 0x4E8F90 VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const;
// gamemd 0x4E8FB0 VectorClass<BulletTypeClass *>::GetItem(int) const
template BulletTypeClass * VectorClass<BulletTypeClass *>::GetItem(int) const;

#include "trigger/triggerimage.h"

#include <cstring>

namespace {

// The 22 flags from +0x294 (Airburst) to +0x2A9 (FirersPalette).
constexpr bool BulletTypeClass::* Flags294[22] = {&BulletTypeClass::Airburst, &BulletTypeClass::Floater,
	&BulletTypeClass::SubjectToCliffs, &BulletTypeClass::SubjectToElevation, &BulletTypeClass::SubjectToWalls,
	&BulletTypeClass::VeryHigh, &BulletTypeClass::Shadow, &BulletTypeClass::Arcing, &BulletTypeClass::Dropping,
	&BulletTypeClass::Level, &BulletTypeClass::Inviso, &BulletTypeClass::Proximity, &BulletTypeClass::Ranged,
	&BulletTypeClass::NoRotate, &BulletTypeClass::Inaccurate, &BulletTypeClass::FlakScatter, &BulletTypeClass::AA,
	&BulletTypeClass::AG, &BulletTypeClass::Degenerates, &BulletTypeClass::Bouncy, &BulletTypeClass::AnimPalette,
	&BulletTypeClass::FirersPalette};

} // namespace

void BulletTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	static_assert(sizeof(double) == 8);
	ObjectTypeClass::Pack_Image(image);
	for (int i = 0; i < 22; ++i) {
		image[0x294 + i] = this->*Flags294[i] ? 1 : 0;
	}
	Put32(image, 0x2AC, static_cast<unsigned>(Cluster));
	Put32(image, 0x2B0, IdOf(AirburstWeapon));
	Put32(image, 0x2B4, IdOf(ShrapnelWeapon));
	Put32(image, 0x2B8, static_cast<unsigned>(ShrapnelCount));
	Put32(image, 0x2BC, static_cast<unsigned>(DetonationAltitude));
	image[0x2C0] = Vertical ? 1 : 0;
	std::memcpy(image + 0x2C8, &Elasticity, sizeof Elasticity);
	Put32(image, 0x2D0, static_cast<unsigned>(Acceleration));
	Put32(image, 0x2D4, static_cast<unsigned>(Color));
	Put32(image, 0x2D8, IdOf(Trailer));
	Put32(image, 0x2DC, static_cast<unsigned>(ROT));
	Put32(image, 0x2E0, static_cast<unsigned>(CourseLockDuration));
	Put32(image, 0x2E4, static_cast<unsigned>(SpawnDelay));
	Put32(image, 0x2E8, static_cast<unsigned>(ScaledSpawnDelay));
	image[0x2EC] = Scalable ? 1 : 0;
	Put32(image, 0x2F0, static_cast<unsigned>(Arm));
	image[0x2F4] = AnimLow;
	image[0x2F5] = AnimHigh;
	image[0x2F6] = AnimRate;
	image[0x2F7] = Flat ? 1 : 0;
}

void BulletTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	for (int i = 0; i < 22; ++i) {
		this->*Flags294[i] = image[0x294 + i] != 0;
	}
	Cluster = static_cast<int>(Get32(image, 0x2AC));
	AirburstWeapon = FromId<WeaponTypeClass>(Get32(image, 0x2B0)); // swizzled by Load
	ShrapnelWeapon = FromId<WeaponTypeClass>(Get32(image, 0x2B4)); // swizzled by Load
	ShrapnelCount = static_cast<int>(Get32(image, 0x2B8));
	DetonationAltitude = static_cast<int>(Get32(image, 0x2BC));
	Vertical = image[0x2C0] != 0;
	std::memcpy(&Elasticity, image + 0x2C8, sizeof Elasticity);
	Acceleration = static_cast<int>(Get32(image, 0x2D0));
	Color = static_cast<int>(Get32(image, 0x2D4));
	Trailer = FromId<AnimTypeClass>(Get32(image, 0x2D8)); // swizzled by Load
	ROT = static_cast<int>(Get32(image, 0x2DC));
	CourseLockDuration = static_cast<int>(Get32(image, 0x2E0));
	SpawnDelay = static_cast<int>(Get32(image, 0x2E4));
	ScaledSpawnDelay = static_cast<int>(Get32(image, 0x2E8));
	Scalable = image[0x2EC] != 0;
	Arm = static_cast<int>(Get32(image, 0x2F0));
	AnimLow = image[0x2F4];
	AnimHigh = image[0x2F5];
	AnimRate = image[0x2F6];
	Flat = image[0x2F7] != 0;
}
