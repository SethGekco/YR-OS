// The saved images of TechnoTypeClass and UnitTypeClass (wave 15b, upper
// range; not game functions, no VERIFIES). Expected offsets by hand from
// the fields' offsets (YRpp, the headers' comments); a round trip gives the
// values back, the pointers Load swizzles as their ids, the shapes and the
// lists untouched.
#include "types/technotypeclass.h"

#include "cell/cellclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Word(std::vector<unsigned char> const & image, int at)
{
	return static_cast<unsigned>(image[at]) | static_cast<unsigned>(image[at + 1]) << 8
		| static_cast<unsigned>(image[at + 2]) << 16 | static_cast<unsigned>(image[at + 3]) << 24;
}

template<class T>
T * Id(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

void Forget(UnitTypeClass & type)
{
	type.DeploysInto = nullptr;
	type.Spawns = nullptr;
	type.DeathWeapon = nullptr;
	type.Weapon[1].WeaponType = nullptr;
	type.EliteWeapon[17].WeaponType = nullptr;
	type.AltImage = nullptr;
	type.Cameo = nullptr;
	type.Palette = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	UnitTypeClass from;
	std::strcpy(from.ID, "W15UIMG");
	from.Strength = 300; // ObjectTypeClass's part
	from.WalkRate = 7;
	from.VeteranAbilities.Flags[3] = true;
	from.EliteAbilities.Flags[17] = true;
	from.SpecialThreatValue = 1.25;
	from.Locomotor.Data1 = 0x4A582741u;
	from.BuildTimeMultiplier = 0.5f;
	from.DeploysInto = Id<BuildingTypeClass>(0x1111);
	from.Spawns = Id<AircraftTypeClass>(0x2222);
	from.DeathWeapon = Id<WeaponTypeClass>(0x3333);
	from.Weapon[1].WeaponType = Id<WeaponTypeClass>(0x4444);
	from.Weapon[1].FLH = CoordStruct{1, -2, 3};
	from.Weapon[1].BarrelLength = 9;
	from.Weapon[1].TurretLocked = true;
	from.EliteWeapon[17].WeaponType = Id<WeaponTypeClass>(0x5555);
	from.TurretAnimData = TurretControl{4, 5, 6, 7, false};
	from.GapRadiusInCells = -3;
	std::strcpy(from.CameoFile, "W15UICON");
	std::strcpy(from.PaletteFile, "W15UPAL");
	from.WeaponStage[5] = 66;
	from.ZFudgeBridge = 12;
	from.Harvester = true;
	from.MovementRestrictedTo = LandType::Water;
	from.BurstDelay[3] = 21;
	from.AltImage = Id<SHPStruct>(0x6666);
	std::strcpy(from.AltImageFile, "W15UALT");
	from.Cameo = Id<SHPStruct>(0x7777);
	from.VoiceMove.AddItem(5);

	std::vector<unsigned char> image(static_cast<std::size_t>(from.Size()), 0);
	from.Pack_Image(image.data());
	Check("pack: ObjectTypeClass's part", Word(image, 0xA0) == 300);
	Check("pack: ints", Word(image, 0x294) == 7 && Word(image, 0xDCC) == 12 && Word(image, 0xCDC + 20) == 66);
	Check("pack: abilities", image[0x29C + 3] == 1 && image[0x2AE + 17] == 1 && image[0x29C] == 0);
	double threat = 0;
	std::memcpy(&threat, image.data() + 0x2C0, 8);
	float multiplier = 0;
	std::memcpy(&multiplier, image.data() + 0x608, 4);
	Check("pack: floats", threat == 1.25 && multiplier == 0.5f);
	Check("pack: the class id", Word(image, 0x34C) == 0x4A582741u);
	Check("pack: pointers as ids", Word(image, 0x404) == 0x1111 && Word(image, 0xD58) == 0x2222
		&& Word(image, 0xD18) == 0x3333 && Word(image, 0x6F0) == 0x7777);
	int const second = 0x898 + 0x1C;
	Check("pack: a weapon", Word(image, second) == 0x4444 && Word(image, second + 4) == 1
		&& Word(image, second + 8) == 0xFFFFFFFEu && Word(image, second + 0x10) == 9 && image[second + 0x18] == 1);
	Check("pack: the last elite weapon", Word(image, 0xA94 + 17 * 0x1C) == 0x5555);
	Check("pack: recoil", Word(image, 0xCA4) == 4 && Word(image, 0xCB0) == 7);
	Check("pack: a signed byte", image[0xCD2] == 0xFD);
	Check("pack: names", std::strcmp(reinterpret_cast<char const *>(image.data() + 0x6D6), "W15UICON") == 0
		&& std::strcmp(reinterpret_cast<char const *>(image.data() + 0xDD0), "W15UPAL") == 0
		&& std::strcmp(reinterpret_cast<char const *>(image.data() + 0xE5E), "W15UALT") == 0);
	Check("pack: the lists stay zero", Word(image, 0x468) == 0 && Word(image, 0x468 + 0x10) == 0);
	Check("pack: the unit type's fields", image[0xE0E] == 1 && Word(image, 0xDFC) == static_cast<unsigned>(LandType::Water)
		&& Word(image, 0xE54) == 21 && Word(image, 0xE58) == 0x6666);

	UnitTypeClass to;
	SHPStruct * const cameo = Id<SHPStruct>(0x8888);
	to.Cameo = cameo;
	to.VoiceMove.AddItem(1);
	to.VoiceMove.AddItem(2);
	to.Unpack_Image(image.data());
	Check("unpack: values", to.Strength == 300 && to.WalkRate == 7 && to.VeteranAbilities.Flags[3]
		&& to.EliteAbilities.Flags[17] && to.SpecialThreatValue == 1.25 && to.BuildTimeMultiplier == 0.5f
		&& to.Locomotor.Data1 == 0x4A582741u && to.GapRadiusInCells == -3 && to.WeaponStage[5] == 66
		&& to.ZFudgeBridge == 12);
	Check("unpack: swizzled pointers as ids", IdOf(to.DeploysInto) == 0x1111 && IdOf(to.Spawns) == 0x2222
		&& IdOf(to.DeathWeapon) == 0x3333 && IdOf(to.Weapon[1].WeaponType) == 0x4444
		&& IdOf(to.EliteWeapon[17].WeaponType) == 0x5555);
	Check("unpack: a weapon", to.Weapon[1].FLH.Y == -2 && to.Weapon[1].BarrelLength == 9 && to.Weapon[1].TurretLocked);
	Check("unpack: recoil", to.TurretAnimData.Travel == 4 && to.TurretAnimData.HoldFrames == 7);
	Check("unpack: names", std::strcmp(to.CameoFile, "W15UICON") == 0 && std::strcmp(to.PaletteFile, "W15UPAL") == 0
		&& std::strcmp(to.AltImageFile, "W15UALT") == 0);
	Check("unpack: the cameo is Load's to fetch", to.Cameo == cameo);
	Check("unpack: the lists untouched", to.VoiceMove.Count == 2 && to.VoiceMove.Items[1] == 2);
	Check("unpack: the unit type's fields", to.Harvester && to.MovementRestrictedTo == LandType::Water
		&& to.BurstDelay[3] == 21 && IdOf(to.AltImage) == 0x6666);

	Forget(from);
	Forget(to);
	if (failures == 0) {
		std::printf("w15u_technotypeimage: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
