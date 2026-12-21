#include "library/library.h"

#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/alpha6.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/beta4.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/liverules.h"
#include "library/performance.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma12a.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/gamma9.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Not game functions: the community libraries' selection (library.h).

namespace Library {

namespace {

// The chosen libraries in the order chosen; Count marks an empty slot.
Id Chosen[static_cast<int>(Id::Count)];
int ChosenCount = 0;

// What the choice answers, worked out again whenever it changes (Select,
// Clear): a game asks Active and the series millions of times a second,
// once at every hook.
struct Answers
{
	bool Active[static_cast<int>(Id::Count)] = {};
	int Alpha = 0;
	int Beta = 0;
	int Gamma = 0;
	int Delta = 0;
};
Answers Known;

bool Has(Id id)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Chosen[index] == id) {
			return true;
		}
	}
	return false;
}

int Compute_Beta()
{
	if (Has(Id::Beta6)) {
		return 6;
	}
	if (Has(Id::Beta5)) {
		return 5;
	}
	if (Has(Id::Beta4)) {
		return 4;
	}
	if (Has(Id::Beta3)) {
		return 3;
	}
	if (Has(Id::Beta2)) {
		return 2;
	}
	return Has(Id::Beta1) ? 1 : 0;
}

int Compute_Alpha()
{
	if (Has(Id::Alpha8) || Compute_Beta() > 0) {
		return 8;
	}
	if (Has(Id::Alpha7)) {
		return 7;
	}
	if (Has(Id::Alpha6)) {
		return 6;
	}
	if (Has(Id::Alpha5)) {
		return 5;
	}
	if (Has(Id::Alpha4)) {
		return 4;
	}
	if (Has(Id::Alpha3)) {
		return 3;
	}
	if (Has(Id::Alpha2)) {
		return 2;
	}
	return Has(Id::Alpha1) ? 1 : 0;
}

int Compute_Gamma()
{
	if (Has(Id::Gamma12) || Has(Id::Gamma12A)) {
		return 12;
	}
	if (Has(Id::Gamma11)) {
		return 11;
	}
	if (Has(Id::Gamma10)) {
		return 10;
	}
	if (Has(Id::Gamma9)) {
		return 9;
	}
	if (Has(Id::Gamma8)) {
		return 8;
	}
	if (Has(Id::Gamma7)) {
		return 7;
	}
	if (Has(Id::Gamma6)) {
		return 6;
	}
	if (Has(Id::Gamma5)) {
		return 5;
	}
	if (Has(Id::Gamma4)) {
		return 4;
	}
	if (Has(Id::Gamma3)) {
		return 3;
	}
	if (Has(Id::Gamma2)) {
		return 2;
	}
	return Has(Id::Gamma1) ? 1 : 0;
}

int Compute_Delta()
{
	if (Has(Id::Delta6)) {
		return 6;
	}
	if (Has(Id::Delta5)) {
		return 5;
	}
	if (Has(Id::Delta4)) {
		return 4;
	}
	if (Has(Id::Delta3)) {
		return 3;
	}
	if (Has(Id::Delta2)) {
		return 2;
	}
	return Has(Id::Delta1) ? 1 : 0;
}

void Work_Out()
{
	Known = Answers{};
	for (int index = 0; index < ChosenCount; ++index) {
		int const id = static_cast<int>(Chosen[index]);
		if (id >= 0 && id < static_cast<int>(Id::Count)) {
			Known.Active[id] = true;
		}
	}
	Known.Beta = Compute_Beta();
	Known.Alpha = Compute_Alpha();
	Known.Gamma = Compute_Gamma();
	Known.Delta = Compute_Delta();
}

char const * const Names[] = {
	"Alpha1",
	"Alpha2",
	"Alpha3",
	"Alpha4",
	"Alpha5",
	"Alpha6",
	"Alpha7",
	"Alpha8",
	"Beta1",
	"Beta2",
	"Beta3",
	"Beta4",
	"Beta5",
	"Beta6",
	"Gamma1",
	"Gamma2",
	"Gamma3",
	"Gamma4",
	"Gamma5",
	"Gamma6",
	"Gamma7",
	"Gamma8",
	"Gamma9",
	"Gamma10",
	"Gamma11",
	"Gamma12",
	"Gamma12A",
	"Delta1",
	"Delta2",
	"Delta3",
	"Delta4",
	"Delta5",
	"Delta6",
	"LiveRules",
	"Performance",
};

// The family of a library (its Greek letter): one series each at a time.
int Family(Id id)
{
	switch (id) {
	case Id::Alpha1:
	case Id::Alpha2:
	case Id::Alpha3:
	case Id::Alpha4:
	case Id::Alpha5:
	case Id::Alpha6:
	case Id::Alpha7:
	case Id::Alpha8:
		return 0;
	case Id::Beta1:
	case Id::Beta2:
	case Id::Beta3:
	case Id::Beta4:
	case Id::Beta5:
	case Id::Beta6:
		return 1;
	case Id::Gamma1:
	case Id::Gamma2:
	case Id::Gamma3:
	case Id::Gamma4:
	case Id::Gamma5:
	case Id::Gamma6:
	case Id::Gamma7:
	case Id::Gamma8:
	case Id::Gamma9:
	case Id::Gamma10:
	case Id::Gamma11:
	case Id::Gamma12:
	case Id::Gamma12A:
		return 2;
	case Id::Delta1:
	case Id::Delta2:
	case Id::Delta3:
	case Id::Delta4:
	case Id::Delta5:
	case Id::Delta6:
		return 3;
	case Id::LiveRules:
		return 10;
	case Id::Performance:
		return 11;
	case Id::Count:
		break;
	}
	return -1;
}
static_assert(sizeof(Names) / sizeof(Names[0]) == static_cast<int>(Id::Count));

// A line with its ends trimmed of blanks.
char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
		--end;
	}
	*end = '\0';
	return text;
}

// The Alpha library a chosen one reads as: a Beta series as Alpha 8
// (NPatch carried RockPatch 1.10 on); an Alpha series chosen with a Beta
// one gives way to it (Count: nothing).
Id As_Alpha(Id id)
{
	if (Family(id) == 1) {
		return Id::Alpha8;
	}
	if (Family(id) == 0 && Beta_Series() > 0) {
		return Id::Count;
	}
	return id;
}

} // namespace

bool Active(Id id)
{
	int const index = static_cast<int>(id);
	return index >= 0 && index < static_cast<int>(Id::Count) && Known.Active[index];
}

bool Any()
{
	return ChosenCount > 0;
}

void Select(Id id)
{
	if (id == Id::Count || Active(id)) {
		return;
	}
	bool replaced = false;
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == Family(id)) {
			Chosen[index] = id;
			replaced = true;
			break;
		}
	}
	if (!replaced) {
		Chosen[ChosenCount++] = id;
	}
	Work_Out();
}

int Alpha_Series()
{
	return Known.Alpha;
}

int Beta_Series()
{
	return Known.Beta;
}

int Gamma_Series()
{
	return Known.Gamma;
}

double Delta_Number(char const * text, char ** end)
{
	char * stop = nullptr;
	double const wide = std::strtod(text, &stop);
	if (end != nullptr) {
		*end = stop;
	}
	if (Delta_Series() < 3) {
		return wide;
	}
	float single = 0.0f;
	{
		FPU::Nearest const nearest; // the C runtime's text to float, as ReadDouble's
		std::sscanf(text, "%f", &single);
	}
	return static_cast<double>(single);
}

int Delta_Series()
{
	return Known.Delta;
}

bool Out_List_Full(void const * queue)
{
	return Performance::Out_List_Full(queue) || Delta6::Out_List_Full(queue);
}

void Clear()
{
	ChosenCount = 0;
	Work_Out();
	Alpha1::Reset();
	Alpha2::Reset();
	Alpha3::Reset();
	Alpha4::Reset();
	Alpha5::Reset();
	Alpha6::Reset();
	Alpha7::Reset();
	Alpha8::Reset();
	Beta1::Reset();
	Beta2::Reset();
	Beta3::Reset();
	Beta4::Reset();
	LiveRules::Reset();
	Performance::Reset();
	Gamma1::Reset();
	Gamma2::Reset();
	Gamma3::Reset();
	Gamma4::Reset();
	Gamma5::Reset();
	Gamma6::Reset();
	Gamma7::Reset();
	Gamma8::Reset();
	Gamma9::Reset();
	Gamma10::Reset();
	Gamma11::Reset();
	Gamma12::Reset();
	Gamma12A::Reset();
	Delta1::Reset();
	Delta2::Reset();
	Delta3::Reset();
	Delta4::Reset();
	Delta6::Reset();
	Delta2::Reset_Types();
	Delta2::Reset_Shields();
	Delta2::Reset_Radiation();
	Delta2::Reset_Controls();
	Delta2::Reset_Ore();
	Delta2::Reset_Interception();
	Delta2::Reset_UI();
	Delta2::Reset_Scripts();
	Delta2::Clear_Far_Waypoints();
}

Id Find(char const * name)
{
	for (int index = 0; index < static_cast<int>(Id::Count); ++index) {
		if (Platform_Stricmp(name, Names[index]) == 0) {
			return static_cast<Id>(index);
		}
	}
	return Id::Count;
}

char const * Name(Id id)
{
	return id == Id::Count ? "" : Names[static_cast<int>(id)];
}

void Select_From_Command_Line(int argc, char const * const * argv)
{
	static char const Switch[] = "-LIBRARY=";
	std::size_t const length = sizeof(Switch) - 1;
	for (int index = 1; index < argc; ++index) {
		char const * const arg = argv[index];
		if (arg == nullptr || std::strlen(arg) < length) {
			continue;
		}
		char head[sizeof(Switch)];
		std::memcpy(head, arg, length);
		head[length] = '\0';
		if (Platform_Stricmp(head, Switch) == 0) {
			Select(Find(arg + length));
		}
	}
	// Delta 4's -Include and -Inheritance.
	Delta4::Read_Switches(argc, argv);
}

bool Select_From_Manifest(char const * path)
{
	std::FILE * const file = std::fopen(path, "r");
	if (file == nullptr) {
		return false;
	}
	// `[Libraries]` lines `N=<name>`, chosen by N (1 first); other sections
	// and keys are ignored.
	Id byOrder[64];
	for (Id & slot : byOrder) {
		slot = Id::Count;
	}
	bool inSection = false;
	char line[256];
	while (std::fgets(line, sizeof(line), file) != nullptr) {
		char * text = Trim(line);
		if (char * const comment = std::strchr(text, ';')) {
			*comment = '\0';
			text = Trim(text);
		}
		if (*text == '[') {
			char * const close = std::strchr(text, ']');
			if (close != nullptr) {
				*close = '\0';
			}
			inSection = Platform_Stricmp(Trim(text + 1), "Libraries") == 0;
			continue;
		}
		char * const equals = std::strchr(text, '=');
		if (!inSection || equals == nullptr) {
			continue;
		}
		*equals = '\0';
		int const order = std::atoi(Trim(text));
		if (order >= 1 && order <= 64) {
			byOrder[order - 1] = Find(Trim(equals + 1));
		}
	}
	std::fclose(file);
	for (Id const id : byOrder) {
		Select(id);
	}
	return true;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta1::Read_Super_Weapon_Type(type, ini);
			Delta2::Read_Super_Keys(type, ini);
			Delta3::Read_Limbo_Keys(type, ini);
			Delta4::Read_Super_Keys(type, ini);
			Delta4::Read_Super_Launch_Keys(type, ini);
			Delta4::Read_Super_Converts(type, ini);
			Delta4::Read_Designator_Shown(type, ini);
			Delta4::Read_Super_Tab(type, ini);
			Delta4::Read_Weed_Super_Keys(type, ini);
			Delta6::Read_Looks_Super(type, ini);
		}
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha1:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			break;
		case Id::Alpha2:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			break;
		case Id::Alpha3:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			Alpha3::Read_Super_Weapon_Type(type, ini);
			break;
		case Id::Alpha4:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			Alpha3::Read_Super_Weapon_Type(type, ini);
			Alpha4::Read_Super_Weapon_Type(type, ini);
			break;
		case Id::Alpha5:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			Alpha3::Read_Super_Weapon_Type(type, ini);
			Alpha4::Read_Super_Weapon_Type(type, ini);
			Alpha5::Read_Storm_Type(type, ini);
			break;
		case Id::Alpha6:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			Alpha3::Read_Super_Weapon_Type(type, ini);
			Alpha4::Read_Super_Weapon_Type(type, ini);
			Alpha5::Read_Storm_Type(type, ini);
			Alpha6::Read_Super_Weapon_Type(type, ini);
			break;
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha1::Read_Super_Weapon_Type(type, ini);
			Alpha2::Read_Super_Weapon_Type(type, ini);
			Alpha3::Read_Super_Weapon_Type(type, ini);
			Alpha4::Read_Super_Weapon_Type(type, ini);
			Alpha5::Read_Storm_Type(type, ini);
			Alpha6::Read_Super_Weapon_Type(type, ini);
			Alpha7::Read_Super_Weapon_Type(type, ini);
			if (id == Id::Alpha8) {
				Alpha8::Read_Super_Weapon_Type(type, ini);
			}
			break;
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 1) {
			Beta1::Read_Super_Weapon_Type(type, ini);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Super_Weapon_Type(type, ini);
			Gamma4::Read_Super_Weapon_Type(type, ini);
			Gamma6::Read_Range_Keys(type, ini);
			Gamma6::Read_Drop_Pod_Super(type, ini);
			Gamma6::Read_Hunter_Super(type, ini);
			Gamma6::Read_Pulse_Super(type, ini);
			Gamma7::Read_Super_Keys(type, ini);
			Gamma7::Read_AI_Keys(type, ini);
			Gamma7::Read_Hunter_Count(type, ini);
			Gamma7::Reveal_Action(type);
			Gamma9::Read_Super_Cursors(type, ini);
			Gamma11::Read_Super_Keys(type, ini);
			Gamma12::Read_Super_Keys(type, ini);
			Gamma12::Read_AI_Keys(type, ini);
			Gamma12::Read_Battery_Keys(type, ini);
			Gamma12::Read_Kind_Keys(type, ini);
		}
	}
}

void Read_Bullet_Type(BulletTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta2::Read_Interceptable(type, ini);
			Delta3::Read_Projectile(type, ini);
			Delta3::Read_Projectile_Trails(type);
			Delta4::Read_Projectile(type, ini);
			Delta4::Read_Shrapnel_Keys(type, ini);
			Delta4::Read_Burst_Keys(type, ini);
			Delta4::Read_Surface_Keys(type, ini);
			Delta6::Read_Projectile(type, ini);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Bullet_Type(type, ini);
		}
		if (Family(Chosen[index]) == 1 && Beta4::Line()) {
			Beta4::Read_Projectile(type, ini);
		}
		if (Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma6::Read_Bullet_Keys(type, ini);
			Gamma7::Read_Projectile_Keys(type, ini);
			Gamma7::Read_Solid_Projectile(type, ini);
		}
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_Projectile_System(type, ini);
		}
	}
}

void Read_Terrain_Type(TerrainTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta2::Read_Terrain_Keys(type, ini);
			Delta3::Read_Terrain_Keys(type, ini);
			Delta4::Read_Terrain_Keys(type, ini);
		}
	}
}

void Read_Particle_Type(ParticleTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_Particle_Type(type, ini);
		}
		if (Family(Chosen[index]) == 3) {
			Delta4::Read_Particle_Keys(type, ini);
		}
	}
}

void Read_Particle_System_Type(ParticleSystemTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta4::Read_Particle_System_Keys(type, ini);
		}
	}
}

void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta1::Read_Weapon_Type(weapon, ini);
			Delta2::Read_Weapon_Rad(weapon, ini);
			Delta2::Read_Weapon_Keys(weapon, ini);
			Delta3::Read_Weapon(weapon, ini);
			Delta4::Read_Weapon(weapon, ini);
			Delta6::Read_Targeting_Weapon(weapon, ini);
			Delta6::Read_Combat_Weapon(weapon, ini);
			Delta6::Read_Range_Weapon(weapon, ini);
			Delta6::Read_Burst_Weapon(weapon, ini);
			Delta6::Read_Recoil_Weapon(weapon, ini);
			Delta6::Read_Firing_Anim_Weapon(weapon, ini);
			Delta6::Read_Extra_Range_Weapon(weapon, ini);
			Delta6::Read_Friendlies_Weapon(weapon, ini);
			Delta6::Read_No_Threat_Weapon(weapon, ini);
		}
		if (Family(Chosen[index]) == 1 && Beta4::Line()) {
			Beta4::Read_Weapon_Type(weapon, ini);
		}
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha1:
		case Id::Alpha2:
		case Id::Alpha3:
			Alpha1::Read_Weapon_Type(weapon, ini);
			break;
		case Id::Alpha4: // UseSpecialColor removed (1.07)
			Alpha4::Read_Weapon_Type(weapon, ini);
			break;
		case Id::Alpha5:
		case Id::Alpha6:
			Alpha4::Read_Weapon_Type(weapon, ini);
			Alpha5::Read_Weapon_Type(weapon, ini);
			break;
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha4::Read_Weapon_Type(weapon, ini);
			Alpha5::Read_Weapon_Type(weapon, ini);
			Alpha7::Read_Weapon_Type(weapon, ini);
			if (id == Id::Alpha8) {
				Alpha8::Read_Weapon_Type(weapon, ini);
			}
			break;
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 1 && Beta2::In_Series()) {
			Beta2::Read_Weapon_Type(weapon, ini);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Weapon_Type(weapon, ini);
			Gamma9::Read_Weapon_Cursors(weapon, ini);
			Gamma11::Read_Weapon_Type(weapon, ini);
			Gamma12::Read_Weapon_Type(weapon, ini);
		}
		if (Chosen[index] == Id::Gamma2 || Chosen[index] == Id::Gamma3
			|| Chosen[index] == Id::Gamma4
			|| Chosen[index] == Id::Gamma5
			|| Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma2::Read_Weapon_Type(weapon, ini);
		}
		if (Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma6::Read_Weapon_Keys(weapon, ini);
			Gamma6::Read_Damage_Keys(weapon, ini);
		}
		if (Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma7::Read_Weapon_Type(weapon, ini);
		}
	}
}

void Read_Infantry_Type(InfantryTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Alpha4:
		case Id::Alpha5:
		case Id::Alpha6:
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha2::Read_Infantry_Type(type, ini);
			break;
		case Id::Alpha1:
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
	}
}

void Read_Unit_Type(UnitTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Alpha4:
		case Id::Alpha5:
		case Id::Alpha6:
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha2::Read_Unit_Type(type, ini);
			break;
		case Id::Alpha1:
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
	}
}

void Read_Anim_Type(AnimTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha4:
		case Id::Alpha5:
		case Id::Alpha6:
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha4::Read_Anim_Type(type, ini);
			break;
		case Id::Alpha1:
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Anim_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma2 || Chosen[index] == Id::Gamma3
			|| Chosen[index] == Id::Gamma4
			|| Chosen[index] == Id::Gamma5
			|| Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma2::Read_Anim_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_Spawn_Range(type, ini);
		}
		if (Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma11::Read_Anim_Type(type, ini);
		}
		if (Family(Chosen[index]) == 3) {
			Delta3::Read_Anim_Type(type, ini);
			Delta4::Read_Anim_Type(type, ini);
			Delta6::Read_Keys_Anim(type, ini);
		}
	}
}

void Read_Warhead_Type(WarheadTypeClass * warhead, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta1::Read_Warhead_Type(warhead, ini);
			Delta2::Read_Warhead_Keys(warhead, ini);
			Delta2::Read_Shield_Warhead(warhead, ini);
			Delta3::Read_Warhead(warhead, ini);
			Delta4::Read_Warhead(warhead, ini);
			Delta6::Read_Airstrike_Warhead(warhead, ini);
			Delta6::Read_Keys_Warhead(warhead, ini);
			Delta6::Read_Targeting_Warhead(warhead, ini);
			Delta6::Read_Control_Warhead(warhead, ini);
			Delta6::Read_Escape_Warhead(warhead, ini);
			Delta6::Read_Anim_ZAdjust_Warhead(warhead, ini);
			Delta6::Read_Temporal_Warhead(warhead, ini);
			Delta6::Read_Spread_Warhead(warhead, ini);
			Delta6::Read_Invoker_Warhead(warhead, ini);
			Delta6::Read_Berzerk_Warhead(warhead, ini);
			Delta6::Read_Gap_Warhead(warhead, ini);
			Delta6::Read_Taunt_Warhead(warhead, ini);
			Delta6::Read_Lift_Warhead(warhead, ini);
			Delta6::Read_Reverse_Warhead(warhead, ini);
			Delta6::Read_Unlimbo_Warhead(warhead, ini);
			Delta6::Read_Penetrate_Warhead(warhead, ini);
			Delta6::Read_Per_Target_Warhead(warhead, ini);
			Delta6::Read_Parasite_Warhead(warhead, ini);
			Delta6::Read_Kill_Warhead(warhead, ini);
			Delta6::Read_Sell_Warhead(warhead, ini);
			Delta6::Read_Damage_Warhead(warhead, ini);
			Delta6::Read_Alert_Warhead(warhead, ini);
			Delta6::Read_Return_Warhead(warhead, ini);
		}
		if (Family(Chosen[index]) == 1 && Beta4::Line()) {
			Beta4::Read_Warhead_Type(warhead, ini);
		}
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha5:
			Alpha5::Read_Warhead_Type(warhead, ini);
			break;
		case Id::Alpha6:
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha5::Read_Warhead_Type(warhead, ini);
			Alpha6::Read_Warhead_Type(warhead, ini);
			if (id == Id::Alpha8) {
				Alpha8::Read_Warhead_Type(warhead, ini);
			}
			break;
		case Id::Alpha1:
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Alpha4:
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma2 || Chosen[index] == Id::Gamma3
			|| Chosen[index] == Id::Gamma4
			|| Chosen[index] == Id::Gamma5
			|| Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma2::Read_Warhead_Type(warhead, ini);
			Gamma4::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma6::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma7::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma9::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma10::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma11::Read_Warhead_Type(warhead, ini);
		}
		if (Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma12::Read_Warhead_Type(warhead, ini);
		}
	}
}

void Read_Techno_Type(TechnoTypeClass * type, INIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta1::Read_Techno_Type(type, ini);
			Delta6::Read_Airstrike_Techno(type, ini);
			Delta6::Read_Paradrop_Techno(type, ini);
			Delta6::Read_Speed_Techno(type, ini);
			Delta6::Read_Keys_Techno(type, ini);
			Delta6::Read_Targeting_Techno(type, ini);
			Delta6::Read_Sink_Techno(type, ini);
			Delta6::Read_Kill_Techno(type, ini);
			Delta6::Read_Control_Techno(type, ini);
			Delta6::Read_Owner_Death_Techno(type, ini);
			Delta6::Read_Open_Techno(type, ini);
			Delta6::Read_Parasite_Techno(type, ini);
			Delta6::Read_Reveal_Techno(type, ini);
			Delta6::Read_Reload_Techno(type, ini);
			Delta6::Read_Start_Facing_Techno(type, ini);
			Delta6::Read_Rebuild_Techno(type, ini);
			Delta6::Read_Loaner_Techno(type, ini);
			Delta6::Read_Crash_Spin_Techno(type, ini);
			Delta6::Read_Guard_Retry_Techno(type, ini);
			Delta6::Read_Cloning_Techno(type, ini);
			Delta6::Read_Combat_Techno(type, ini);
			Delta6::Read_Anims_Techno(type, ini);
			Delta6::Read_Overload_Techno(type, ini);
			Delta6::Read_Looks_Techno(type, ini);
			Delta6::Read_Drain_Techno(type, ini);
			Delta6::Read_Alert_Techno(type, ini);
			Delta6::Read_Harvest_Techno(type, ini);
			Delta6::Read_Fall_Techno(type, ini);
			Delta6::Read_Threat_Techno(type, ini);
			Delta6::Read_Aircraft_Techno(type, ini);
			Delta6::Read_Force_Techno(type, ini);
			Delta6::Read_Deploy_Techno(type, ini);
			Delta6::Read_Climb_Techno(type, ini);
			Delta6::Read_Wake_Techno(type, ini);
			Delta6::Read_Recruit_Techno(type, ini);
			Delta6::Read_Low_Deploy_Techno(type, ini);
			Delta6::Read_Vehicle_Deploy_Techno(type, ini);
			Delta6::Read_Miner_Guard_Techno(type, ini);
			Delta6::Read_Scan_Delay_Techno(type, ini);
			Delta6::Read_Turret_Response_Techno(type, ini);
			Delta6::Read_Health_Bar_Techno(type, ini);
			Delta6::Read_Crush_Techno(type, ini);
			Delta6::Read_Debris_Techno(type, ini);
			Delta6::Read_Voices_Techno(type, ini);
			Delta6::Read_Penetrate_Techno(type, ini);
			Delta2::Read_Techno_Keys(type, ini);
			Delta2::Read_Techno_Changes(type, ini);
			Delta2::Read_Shield_Keys(type, ini);
			Delta2::Read_Control_Keys(type, ini);
			Delta2::Read_Gathering_Keys(type, ini);
			Delta2::Read_Interceptor_Keys(type, ini);
			Delta2::Read_UI_Techno_Keys(type, ini);
			Delta2::Read_Stationary(type, ini);
			Delta3::Read_Deploy_Weapon(type, ini);
			Delta3::Read_Deploying_Anim(type, ini);
			Delta3::Read_Curtain_Type(type, ini);
			Delta3::Read_Jumpjet_Type(type, ini);
			Delta3::Read_Jumpjet_Keys(type, ini);
			Delta3::Read_Techno(type, ini);
			Delta3::Read_Transport(type, ini);
			Delta3::Read_Warp(type, ini);
			Delta3::Read_Infantry(type, ini);
			Delta3::Read_Techno_Trails(type);
			Delta3::Read_Destroy_Anim(type, ini);
			Delta3::Read_Building_Keys(type, ini);
			Delta3::Read_Grinder_Keys(type, ini);
			Delta3::Read_Heal_Keys(type, ini);
			Delta3::Read_Preview_Keys(type, ini);
			Delta3::Read_Target_Keys(type, ini);
			Delta4::Read_Techno_Type(type, ini);
		}
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha5:
			Alpha5::Read_Techno_Type(type, ini);
			break;
		case Id::Alpha6:
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha5::Read_Techno_Type(type, ini);
			Alpha6::Read_Techno_Type(type, ini);
			if (id == Id::Alpha8) {
				Alpha8::Read_Techno_Type(type, ini);
			}
			break;
		case Id::Alpha1:
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Alpha4:
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 1 && Beta2::In_Series()) {
			Beta2::Read_Techno_Type(type, ini);
		}
		if (Family(Chosen[index]) == 1 && Beta4::Line()) {
			Beta4::Read_Techno_Type(type, ini);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_Techno_Type(type, ini);
			Gamma1::Read_Firestorm_Wall(type, ini);
		}
		if (Chosen[index] == Id::Gamma2 || Chosen[index] == Id::Gamma3
			|| Chosen[index] == Id::Gamma4
			|| Chosen[index] == Id::Gamma5
			|| Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma2::Read_Techno_Type(type, ini);
			Gamma3::Read_Techno_Type(type, ini);
			Gamma4::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma5 || Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma5::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma6::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma7::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma9::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma10::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma11::Read_Techno_Type(type, ini);
		}
		if (Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma12::Read_Techno_Type(type, ini);
		}
	}
}

void Start_Up(int argc, char const * const * argv)
{
	for (int index = 0; index < ChosenCount; ++index) {
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha1:
		case Id::Alpha2:
		case Id::Alpha3:
		case Id::Alpha4:
		case Id::Alpha5:
		case Id::Alpha6:
			Alpha1::Start_Up(argc, argv);
			break;
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha1::Start_Up(argc, argv);
			Alpha7::Start_Tools(argc, argv);
			break;
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 1 && Beta3::In_Series()) {
			Beta3::Start_Up(argc, argv);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Start_Up(argc, argv);
			Gamma4::Start_Up(argc, argv);
			Gamma11::Start_Up(argc, argv);
		}
		if (Family(Chosen[index]) == 3) {
			Delta1::Start_Up(argc, argv);
		}
	}
}

void Read_General(CCINIClass * ini)
{
	for (int index = 0; index < ChosenCount; ++index) {
		if (Family(Chosen[index]) == 3) {
			Delta1::Read_General(ini);
			Delta2::Read_Shield_Types(ini);
			Delta4::Read_Shield_Crit(ini);
			Delta4::Read_Combat(ini);
			Delta4::Read_Toggles(ini);
			Delta4::Read_Curtain_Rules(ini);
			Delta4::Read_Looks_Rules(ini);
			Delta4::Read_Income_Rules(ini);
			Delta4::Read_Designator_Rules(ini);
			Delta4::Read_Digit_Rules(ini);
			Delta4::Read_Pip_Rules(ini);
			Delta4::Read_Shadow_Rules(ini);
			Delta4::Read_Color_Rules(ini);
			Delta4::Read_Landing_Rules(ini);
			Delta6::Read_Paradrop_Rules(ini);
			Delta6::Read_Scatter_Rules(ini);
			Delta6::Read_Speed_Rules(ini);
			Delta6::Read_Keys_Rules(ini);
			Delta6::Read_Targeting_Rules(ini);
			Delta6::Read_Sink_Rules(ini);
			Delta6::Read_Parasite_Rules(ini);
			Delta6::Read_Combat_Rules(ini);
			Delta6::Read_Anims_Rules(ini);
			Delta6::Read_Overload_Rules(ini);
			Delta6::Read_Looks_Rules(ini);
			Delta6::Read_Drain_Rules(ini);
			Delta6::Read_Damage_Rules(ini);
			Delta6::Read_Alert_Rules(ini);
			Delta6::Read_Return_Rules(ini);
			Delta6::Read_Select_Rules(ini);
			Delta6::Read_Climb_Rules(ini);
			Delta6::Read_Wake_Rules(ini);
			Delta6::Read_Penetrate_Rules(ini);
			Delta6::Read_Per_Target_Rules(ini);
			Delta6::Read_Low_Deploy_Rules(ini);
			Delta6::Read_Wall_Rules(ini);
			Delta6::Read_Scan_Delay_Rules(ini);
			Delta6::Read_Crush_Rules(ini);
			Delta6::Read_Guard_Retry_Rules(ini);
			Delta6::Read_Fly_Rules(ini);
			Delta6::Read_Anim_ZAdjust_Rules(ini);
			Delta6::Read_Projectile_Rules(ini);
			Delta6::Read_Temporal_Rules(ini);
			Delta6::Read_Owner_Death_Rules(ini);
			Delta6::Read_Open_Rules(ini);
			Delta6::Read_Invoker_Rules(ini);
			Delta6::Read_Parasite_Exit_Rules(ini);
			Delta6::Read_Hide_Options();
			Delta6::Read_Reload_Rules(ini);
			Delta6::Read_Berzerk_Rules(ini);
			Delta6::Read_Terrain_Default_Rules(ini);
			Delta6::Read_Start_Facing_Rules(ini);
			Delta6::Read_Beacon_Rules(ini);
			Delta6::Read_Liberate_Rules(ini);
			Delta6::Read_Single_Player_Rules(ini);
			Delta6::Read_AI_Base_Rules(ini);
			Delta6::Read_Rebuild_Rules(ini);
			Delta6::Read_Crate_Rules(ini);
			Delta6::Read_Firing_Anim_Rules(ini);
			Delta6::Read_Extra_Range_Rules(ini);
			Delta6::Read_No_Threat_Rules(ini);
			Delta6::Read_Harvest_Rules(ini);
			Delta6::Read_Fall_Rules(ini);
			Delta6::Read_Range_Rules(ini);
			Delta6::Read_Threat_Rules(ini);
			Delta6::Read_Force_Rules(ini);
			Delta6::Read_Control_Rules(ini);
			Delta4::Read_Weed_Rules(ini);
			Delta4::Read_Effect_Types(ini);
			Delta4::Read_Variable_Rules(ini);
			Delta4::Read_Terrain_Rules(ini);
			Delta4::Read_Insignia_Rules(ini);
			Delta4::Read_Disguise_Rules(ini);
			Delta4::Read_Sparkle_Rules(ini);
			Delta4::Read_Light_Rules(ini);
			Delta4::Read_Speed_Rules(ini);
			Delta4::Read_Promote_Rules(ini);
			Delta4::Read_Skirmish_Rules(ini);
			Delta4::Read_Base_Node_Rules(ini);
			Delta4::Read_Tunnel_Rules(ini);
			Delta4::Read_AI_Chrono_Rules(ini);
			Delta2::Read_Radiation_Types(ini);
			Delta2::Read_UI_Rules(ini);
			Delta3::Read_General(ini);
			Delta3::Read_AI_Rules(ini);
			Delta3::Read_Jumpjet_Rules(ini);
			Delta3::Read_Art_Rules(ini);
			Delta3::Read_UI_Rules(ini);
			Delta3::Read_Preview_Rules(ini);
			Delta3::Read_Debug_Rules(ini);
			Delta3::Read_Script_Rules(ini);
		}
		Id const id = As_Alpha(Chosen[index]);
		switch (id) {
		case Id::Alpha1:
			Alpha1::Read_General(ini);
			break;
		case Id::Alpha2:
			Alpha1::Read_General(ini);
			Alpha2::Read_General(ini);
			break;
		case Id::Alpha3:
			Alpha1::Read_General(ini);
			Alpha2::Read_General(ini);
			Alpha3::Read_General(ini);
			break;
		case Id::Alpha4:
			Alpha1::Read_General(ini);
			Alpha2::Read_General(ini);
			Alpha3::Read_General(ini);
			Alpha4::Read_General(ini);
			break;
		case Id::Alpha5:
		case Id::Alpha6:
			Alpha1::Read_General(ini);
			Alpha2::Read_General(ini);
			Alpha3::Read_General(ini);
			Alpha4::Read_General(ini);
			Alpha5::Read_General(ini);
			break;
		case Id::Alpha7:
		case Id::Alpha8:
			Alpha1::Read_General(ini);
			Alpha2::Read_General(ini);
			Alpha3::Read_General(ini);
			Alpha4::Read_General(ini);
			Alpha5::Read_General(ini);
			Alpha7::Read_General(ini);
			if (id == Id::Alpha8) {
				Alpha8::Read_General(ini);
			}
			break;
		case Id::Beta1:
		case Id::Beta2:
		case Id::Beta3:
		case Id::Beta4:
		case Id::Beta5:
		case Id::Beta6:
		case Id::Gamma1:
		case Id::Gamma2:
		case Id::Gamma3:
		case Id::Gamma4:
		case Id::Gamma5:
		case Id::Gamma6:
		case Id::Gamma7:
		case Id::Gamma8:
		case Id::Gamma9:
		case Id::Gamma10:
		case Id::Gamma11:
		case Id::Gamma12:
		case Id::Gamma12A:
		case Id::Delta1:
		case Id::Delta2:
		case Id::Delta3:
		case Id::Delta4:
		case Id::Delta5:
		case Id::Delta6:
		case Id::LiveRules:
		case Id::Performance:
		case Id::Count:
			break;
		}
		if (Family(Chosen[index]) == 1) {
			Beta1::Read_General(ini);
		}
		if (Family(Chosen[index]) == 1 && Beta2::In_Series()) {
			Beta2::Read_General(ini);
		}
		if (Family(Chosen[index]) == 1 && Beta3::In_Series()) {
			Beta3::Read_General(ini);
		}
		if (Family(Chosen[index]) == 1 && Beta4::Line()) {
			Beta4::Read_General(ini);
		}
		if (Family(Chosen[index]) == 2) {
			Gamma1::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma5 || Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma5::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma6 || Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma6::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma7 || Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma7::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma8 || Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma8::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma9 || Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma9::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma10 || Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma10::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma11 || Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma11::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma12 || Chosen[index] == Id::Gamma12A) {
			Gamma12::Read_General(ini);
		}
		if (Chosen[index] == Id::Gamma12A) {
			Gamma12A::Read_General(ini);
		}
	}
}

} // namespace Library
