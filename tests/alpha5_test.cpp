// Library Alpha 5 (RockPatch 1.08, docs/LIBRARIES.md) as
// src/library/alpha5.cpp models it: the series and its renames,
// [NewInfDeaths] withdrawn, InfDeathAnim= read, DontSayUnitLost= and
// ScreenshotFileName=. The infantry deaths themselves are in
// w20l_inf_damage_test.
#include "w10a_world.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "drawing/drawing.h"
#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "rules/rulesclass.h"
#include "super/lightningstorm.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

void TestSeries()
{
	Library::Clear();
	Check("name and find", std::strcmp(Library::Name(Library::Id::Alpha5), "Alpha5") == 0
		&& Library::Find("ALPHA5") == Library::Id::Alpha5);
	Library::Select(Library::Id::Alpha4);
	Library::Select(Library::Id::Alpha5);
	Check("Alpha5 replaces Alpha4: series 5", Library::Alpha_Series() == 5 && !Library::Active(Library::Id::Alpha4)
		&& Library::Alpha5::Renamed());
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: the old names", !Library::Alpha5::Renamed());
	Library::Clear();
}

// A clone's lighting as Start_Dominator puts it in force.
int Clone_Red(SuperWeaponTypeClass const * type)
{
	Library::Alpha2::Start_Dominator(type);
	LightingStruct const * const light = Library::Alpha2::Dominator_Lighting();
	int const red = light != nullptr ? light->Tint.Red : -1;
	Library::Alpha2::Start_Dominator(nullptr);
	return red;
}

void TestRenames()
{
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("A5DOM"); // never deleted
	CCINIClass ini;
	ini.WriteString("A5DOM", "Type", "NewDominator");
	ini.WriteString("A5DOM", "DomRed", "40");
	ini.WriteString("A5DOM", "LightRed", "70");
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha4: DomRed", Library::Alpha2::Is_Dominator_Clone(type) && Clone_Red(type) == 40);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha5: LightRed", Library::Alpha2::Is_Dominator_Clone(type) && Clone_Red(type) == 70);

	// UseRadColor is IsCustomColor.
	WeaponTypeClass * const old = new WeaponTypeClass; // never deleted
	WeaponTypeClass * const renamed = new WeaponTypeClass;
	std::strcpy(old->ID, "A5OLDCOLOR");
	std::strcpy(renamed->ID, "A5NEWCOLOR");
	ini.WriteString("A5OLDCOLOR", "RadColor", "1,2,3");
	ini.WriteString("A5OLDCOLOR", "UseRadColor", "yes");
	ini.WriteString("A5NEWCOLOR", "RadColor", "4,5,6");
	ini.WriteString("A5NEWCOLOR", "IsCustomColor", "yes");
	Library::Read_Weapon_Type(old, &ini);
	Library::Read_Weapon_Type(renamed, &ini);
	ColorStruct color{};
	Check("alpha5: UseRadColor no longer read", !Library::Alpha4::Rad_Color(old, &color));
	Check("alpha5: IsCustomColor", Library::Alpha4::Rad_Color(renamed, &color) && color.R == 4 && color.G == 5
		&& color.B == 6);
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Weapon_Type(old, &ini);
	Library::Read_Weapon_Type(renamed, &ini);
	Check("alpha4: UseRadColor, not IsCustomColor", Library::Alpha4::Rad_Color(old, &color) && color.R == 1
		&& !Library::Alpha4::Rad_Color(renamed, &color));
	Library::Clear();
}

void TestInfDeathAnim()
{
	static AnimTypeClass own("A5DEATH");
	WarheadTypeClass * const warhead = WarheadTypeClass::FindOrAllocate("A5WH");
	WarheadTypeClass * const plain = WarheadTypeClass::FindOrAllocate("A5PLAINWH");
	warhead->InfDeath = 2;
	plain->InfDeath = 2;
	CCINIClass ini;
	ini.WriteString("A5WH", "InfDeathAnim", "A5DEATH");
	ini.WriteString("NewInfDeaths", "1", "A5DEATH");
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(warhead, &ini);
	Check("alpha4: no InfDeathAnim, the list", Library::Alpha5::Inf_Death_Anim(warhead, 2) == nullptr
		&& Library::Alpha1::New_Infantry_Death(101) == &own);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(warhead, &ini);
	Library::Read_Warhead_Type(plain, &ini);
	Check("alpha5: the list withdrawn", Library::Alpha1::New_Infantry_Death(101) == nullptr
		&& Library::Alpha1::New_Infantry_Mutation(11) == nullptr);
	Check("alpha5: the warhead's own", Library::Alpha5::Inf_Death_Anim(warhead, 2) == &own);
	Check("alpha5: a death changed from InfDeath keeps gamemd's", Library::Alpha5::Inf_Death_Anim(warhead, 3) == nullptr);
	Check("alpha5: none given, none", Library::Alpha5::Inf_Death_Anim(plain, 2) == nullptr
		&& Library::Alpha5::Inf_Death_Anim(nullptr, 2) == nullptr);
	Library::Clear();
	Check("cleared: none", Library::Alpha5::Inf_Death_Anim(warhead, 2) == nullptr);
}

void TestUnitLost()
{
	UnitTypeClass * const quiet = GameNew<UnitTypeClass>("A5QUIET");
	UnitTypeClass * const loud = GameNew<UnitTypeClass>("A5LOUD");
	CCINIClass ini;
	ini.WriteString("A5QUIET", "DontSayUnitLost", "yes");
	ini.WriteString("A5LOUD", "DontSayUnitLost", "no");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Techno_Type(quiet, &ini);
	Library::Read_Techno_Type(loud, &ini);
	Check("alpha5: DontSayUnitLost", Library::Alpha5::Dont_Say_Unit_Lost(quiet)
		&& !Library::Alpha5::Dont_Say_Unit_Lost(loud) && !Library::Alpha5::Dont_Say_Unit_Lost(nullptr));
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Techno_Type(quiet, &ini);
	Check("alpha4: not read", !Library::Alpha5::Dont_Say_Unit_Lost(quiet));
	Library::Clear();
}

bool Named(char const * form, int number, char const * expected)
{
	CCINIClass ini;
	if (form != nullptr) {
		ini.WriteString("General", "ScreenshotFileName", form);
	}
	Library::Alpha5::Reset();
	Library::Alpha5::Read_General(&ini);
	char name[0x80] = "";
	bool const named = Library::Alpha5::Screenshot_Name(name, sizeof(name), number);
	if (expected == nullptr) {
		return !named;
	}
	return named && std::strcmp(name, expected) == 0;
}

void TestScreenshots()
{
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Check("the help's example", Named("test%02d.pcx", 3, "test03.pcx"));
	Check("a subfolder", Named("MyScreenshots\\shot%04d.pcx", 12, "MyScreenshots\\shot0012.pcx"));
	Check("a percent sign and flags", Named("100%%_%-3d.pcx", 7, "100%_7  .pcx"));
	Check("not given: gamemd's", Named(nullptr, 1, nullptr));
	Check("no number: gamemd's", Named("shot.pcx", 1, nullptr));
	Check("two numbers: gamemd's", Named("a%db%d.pcx", 1, nullptr));
	Check("another conversion: gamemd's", Named("%s%d.pcx", 1, nullptr) && Named("%x.pcx", 1, nullptr)
		&& Named("shot%", 1, nullptr));
	Check("longer than the buffer: gamemd's", Named((std::string(120, 'a') + "%04d.pcx").c_str(), 1, nullptr));
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: gamemd's", Named("test%02d.pcx", 3, nullptr));
	Library::Clear();
}

void TestBolts()
{
	WeaponTypeClass * const zap = new WeaponTypeClass; // never deleted
	WeaponTypeClass * const plain = new WeaponTypeClass;
	std::strcpy(zap->ID, "A5ZAP");
	std::strcpy(plain->ID, "A5PLAINZAP");
	CCINIClass ini;
	ini.WriteString("A5ZAP", "IsElectricBolt", "yes");
	ini.WriteString("A5ZAP", "IsCustomColor", "yes");
	ini.WriteString("A5ZAP", "EBoltColor1", "0,0,0");
	ini.WriteString("A5ZAP", "EBoltColor2", "221,0,0");
	ini.WriteString("A5PLAINZAP", "EBoltColor1", "1,2,3");
	alignas(EBolt) unsigned char storage[2][sizeof(EBolt)];
	EBolt const * const bolt = reinterpret_cast<EBolt const *>(storage[0]);
	EBolt const * const other = reinterpret_cast<EBolt const *>(storage[1]);
	unsigned color = 7;
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Weapon_Type(zap, &ini);
	Library::Alpha5::Color_Bolt(bolt, zap);
	Check("alpha4: gamemd's colours", !Library::Alpha5::Bolt_Color(bolt, 0, &color) && color == 7);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Weapon_Type(zap, &ini);
	Library::Read_Weapon_Type(plain, &ini);
	Library::Alpha5::Color_Bolt(bolt, zap);
	Library::Alpha5::Color_Bolt(other, plain);
	Check("alpha5: the first side line black", Library::Alpha5::Bolt_Color(bolt, 0, &color)
		&& color == Drawing::RGB_To_Int(0, 0, 0));
	Check("alpha5: the middle line red", Library::Alpha5::Bolt_Color(bolt, 1, &color)
		&& color == Drawing::RGB_To_Int(221, 0, 0));
	Check("alpha5: a colour not given keeps gamemd's", !Library::Alpha5::Bolt_Color(bolt, 2, &color));
	Check("alpha5: no IsCustomColor, gamemd's", !Library::Alpha5::Bolt_Color(other, 0, &color));
	Library::Alpha5::Forget_Bolt(bolt);
	Check("alpha5: forgotten with the bolt", !Library::Alpha5::Bolt_Color(bolt, 0, &color));
	Check("cloakable: every kind in series 5", Library::Alpha5::Cloakable_Any());
	Library::Clear();
	Check("cloakable: gamemd's kinds otherwise", !Library::Alpha5::Cloakable_Any());
}

void TestMissiles()
{
	RulesClass & rules = *RulesClass::Instance;
	RocketStruct const savedV3 = rules.V3Rocket;
	RocketStruct const savedD = rules.DMisl;
	WarheadTypeClass * const savedWarheads[2] = {rules.DMislWarhead, rules.DMislEliteWarhead};
	AircraftTypeClass * const custom = new AircraftTypeClass("A5MISL"); // never deleted
	AircraftTypeClass * const v3 = new AircraftTypeClass("A5V3");
	AircraftTypeClass * const plain = new AircraftTypeClass("A5PLAINMISL");
	rules.V3Rocket.Type = v3;
	rules.V3Rocket.Altitude = 5000;
	rules.V3Rocket.TurnRate = 0.5f;
	rules.DMisl.Altitude = 2000;
	rules.DMisl.TurnRate = 0.25f;
	rules.DMisl.Damage = 300;
	rules.DMislWarhead = WarheadTypeClass::FindOrAllocate("A5DMISLWH");
	rules.DMislEliteWarhead = WarheadTypeClass::FindOrAllocate("A5DMISLEWH");
	CCINIClass ini;
	ini.WriteString("A5MISL", "IsCustomMissile", "yes");
	ini.WriteString("A5MISL", "MissileAltitude", "3000");
	ini.WriteString("A5MISL", "MissileAcceleration", "1.5");
	ini.WriteString("A5MISL", "MissileWarhead", "A5MISLWH");
	ini.WriteString("A5V3", "IsCustomMissile", "yes");
	ini.WriteString("A5V3", "MissileDamage", "900");
	ini.WriteString("A5PLAINMISL", "MissileAltitude", "3000");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Techno_Type(custom, &ini);
	Library::Read_Techno_Type(v3, &ini);
	Library::Read_Techno_Type(plain, &ini);
	RocketStruct const * const own = Library::Alpha5::Custom_Rocket(custom);
	Check("custom: DMisl's values with its own over them", own != nullptr && own->Altitude == 3000
		&& own->Acceleration == 1.5f && own->TurnRate == 0.25f && own->Damage == 300);
	RocketStruct const * const ownV3 = Library::Alpha5::Custom_Rocket(v3);
	Check("custom V3: V3Rocket's values with its own", ownV3 != nullptr && ownV3->Altitude == 5000
		&& ownV3->TurnRate == 0.5f && ownV3->Damage == 900);
	Check("no IsCustomMissile: gamemd's", Library::Alpha5::Custom_Rocket(plain) == nullptr
		&& Library::Alpha5::Missile_Warhead(plain, false) == nullptr);
	Check("warhead: its own, for an elite spawner too",
		Library::Alpha5::Missile_Warhead(custom, false) == WarheadTypeClass::FindOrAllocate("A5MISLWH")
		&& Library::Alpha5::Missile_Warhead(custom, true) == WarheadTypeClass::FindOrAllocate("A5MISLWH"));
	Check("warhead not given: gamemd's for the type", Library::Alpha5::Missile_Warhead(v3, false) == rules.V3Warhead
		&& Library::Alpha5::Missile_Warhead(v3, true) == rules.V3EliteWarhead);
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Techno_Type(custom, &ini);
	Check("alpha4: gamemd's", Library::Alpha5::Custom_Rocket(custom) == nullptr);
	Library::Clear();
	rules.V3Rocket = savedV3;
	rules.DMisl = savedD;
	rules.DMislWarhead = savedWarheads[0];
	rules.DMislEliteWarhead = savedWarheads[1];
}

void TestStorms()
{
	RulesClass & rules = *RulesClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	int const savedDamage = rules.LightningDamage;
	int const savedDuration = rules.LightningStormDuration;
	int const savedDeferment = rules.LightningDeferment;
	LightingTint const savedTint = scenario.IonLighting.Tint;
	rules.LightningDamage = 200;
	rules.LightningStormDuration = 900;
	rules.LightningDeferment = 250;
	scenario.IonLighting.Tint.Red = 50;
	scenario.IonLighting.Tint.Green = 60;
	int const clouds = rules.WeatherConClouds.Count;
	SuperWeaponTypeClass * const storm = new SuperWeaponTypeClass("A5STORM"); // never deleted
	SuperWeaponTypeClass * const dark = new SuperWeaponTypeClass("A5DARKSTORM");
	CCINIClass ini;
	ini.WriteString("A5STORM", "Type", "NewLightningStorm");
	ini.WriteString("A5STORM", "LightningDamage", "250");
	ini.WriteString("A5STORM", "LightningDeferment", "77");
	ini.WriteString("A5STORM", "LightningStormDuration", "333");
	ini.WriteString("A5STORM", "LightningText", "TXT_A5_STORM");
	ini.WriteString("A5STORM", "WeatherConClouds", "A5CLOUD1, A5CLOUD2");
	ini.WriteString("A5STORM", "LightRed", "100");
	ini.WriteString("A5DARKSTORM", "Type", "NewLightningStorm");
	ini.WriteString("A5DARKSTORM", "Lighting", "no");
	LightningStorm::Clear();
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Check("alpha4: no storm clones", !Library::Alpha5::Is_Storm_Clone(storm));
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Read_Super_Weapon_Type(dark, &ini);
	Check("alpha5: storm clones", Library::Alpha5::Is_Storm_Clone(storm) && Library::Alpha5::Is_Storm_Clone(dark));

	// The launch: booked with the clone's deferment and duration.
	Library::Alpha5::Start_Storm(storm);
	Library::Alpha5::Swap_Storm_Rules(true);
	bool const swapped = rules.LightningDamage == 250 && rules.LightningStormDuration == 333
		&& rules.WeatherConClouds.Count == 2
		&& rules.WeatherConClouds.Items[0] == AnimTypeClass::FindOrAllocate("A5CLOUD1")
		&& rules.WeatherConClouds.Items[1] == AnimTypeClass::FindOrAllocate("A5CLOUD2");
	LightningStorm::Start(rules.LightningStormDuration, rules.LightningDeferment, CellStruct{10, 10}, nullptr);
	Library::Alpha5::Swap_Storm_Rules(false);
	Check("the clone's keys in the rules' place", swapped);
	Check("the rules' own back", rules.LightningDamage == 200 && rules.LightningStormDuration == 900
		&& rules.WeatherConClouds.Count == clouds);
	Check("booked with the clone's values", LightningStorm::Deferment == 77 && LightningStorm::Duration == 333);
	Check("its text while booked", std::strcmp(Library::Alpha5::Storm_Text("TXT_LIGHTNING_STORM"), "TXT_A5_STORM") == 0);
	Library::Alpha5::Start_Storm(dark);
	LightingStruct const * const light = Library::Alpha5::Storm_Lighting();
	Check("a booked storm keeps its values; its lighting over the map's storm lighting",
		light != nullptr && light->Tint.Red == 100 && light->Tint.Green == 60 && Library::Alpha5::Storm_Lit());
	LightningStorm::Clear();
	Library::Alpha5::Swap_Storm_Rules(false);
	Check("the run ends with the storm", Library::Alpha5::Storm_Lighting() == nullptr
		&& std::strcmp(Library::Alpha5::Storm_Text("TXT_LIGHTNING_STORM"), "TXT_LIGHTNING_STORM") == 0);
	Library::Alpha5::Start_Storm(dark);
	Check("Lighting=no: the map's own light", !Library::Alpha5::Storm_Lit()
		&& Library::Alpha5::Storm_Lighting() == &scenario.NormalLighting);
	Library::Alpha5::Swap_Storm_Rules(false);
	Library::Clear();
	Check("cleared: no clones", !Library::Alpha5::Is_Storm_Clone(storm) && Library::Alpha5::Storm_Lit());
	rules.LightningDamage = savedDamage;
	rules.LightningStormDuration = savedDuration;
	rules.LightningDeferment = savedDeferment;
	scenario.IonLighting.Tint = savedTint;
}

// A DLGTEMPLATEEX in the menu's form: no font, the units slider (its
// class by name) and the units label (the static ordinal).
void Put16(std::vector<unsigned char> & out, unsigned value)
{
	out.push_back(static_cast<unsigned char>(value));
	out.push_back(static_cast<unsigned char>(value >> 8));
}

void Put32(std::vector<unsigned char> & out, unsigned value)
{
	Put16(out, value & 0xFFFF);
	Put16(out, value >> 16);
}

void PutText(std::vector<unsigned char> & out, char const * text)
{
	for (; *text != '\0'; ++text) {
		Put16(out, static_cast<unsigned char>(*text));
	}
	Put16(out, 0);
}

void PutItem(std::vector<unsigned char> & out, int id, int y, char const * className, char const * title)
{
	while (out.size() % 4 != 0) {
		out.push_back(0);
	}
	Put32(out, 0);          // helpID
	Put32(out, 0);          // exStyle
	Put32(out, 0x50000000); // style
	Put16(out, 269);
	Put16(out, static_cast<unsigned>(y));
	Put16(out, 85);
	Put16(out, 13);
	Put32(out, static_cast<unsigned>(id));
	if (className == nullptr) {
		Put16(out, 0xFFFF);
		Put16(out, 0x82);
	} else {
		PutText(out, className);
	}
	PutText(out, title);
	Put16(out, 0); // no extra bytes
}

unsigned Get16(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

// The items of a template made as above: id, y and title.
struct Item
{
	unsigned Id;
	unsigned Y;
	std::string Title;
};

std::vector<Item> Items(unsigned char const * source)
{
	std::vector<Item> items;
	unsigned const count = Get16(source + 0x10);
	unsigned at = 0x1A + 6;
	auto skip = [&](unsigned & p) {
		if (Get16(source + p) == 0xFFFF) {
			p += 4;
			return std::string();
		}
		std::string text;
		while (Get16(source + p) != 0) {
			text += static_cast<char>(Get16(source + p));
			p += 2;
		}
		p += 2;
		return text;
	};
	for (unsigned i = 0; i < count; ++i) {
		at = (at + 3) & ~3u;
		Item item{Get16(source + at + 0x14) | Get16(source + at + 0x16) << 16, Get16(source + at + 0x0E), ""};
		unsigned p = at + 0x18;
		skip(p);
		item.Title = skip(p);
		p += 2 + Get16(source + p);
		at = p;
		items.push_back(item);
	}
	return items;
}

void TestSlider()
{
	std::vector<unsigned char> menu;
	Put16(menu, 1);
	Put16(menu, 0xFFFF);
	Put32(menu, 0);
	Put32(menu, 0);
	Put32(menu, 0x40000000); // no DS_SETFONT
	Put16(menu, 2);
	for (int i = 0; i < 4; ++i) {
		Put16(menu, 0);
	}
	Put16(menu, 0); // menu
	Put16(menu, 0); // class
	Put16(menu, 0); // title
	PutItem(menu, 0x50C, 210, "msctls_trackbar32", "Slider1");
	PutItem(menu, 0x69C, 210, nullptr, "GUI:UnitCount");
	menu.resize(menu.size() + 64, 0);
	CCINIClass rules;
	rules.WriteString("General", "ShowTechLevelSlider", "yes");
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_General(&rules);
	Check("alpha4: no slider", !Library::Alpha5::Slider_Shown()
		&& Library::Alpha5::Dialog_Template(0x102, menu.data()) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Check("alpha5 without the key: no slider", !Library::Alpha5::Slider_Shown()
		&& Library::Alpha5::Dialog_Template(0x102, menu.data()) == nullptr);
	Library::Read_General(&rules);
	Check("another menu: as it is", Library::Alpha5::Dialog_Template(0x103, menu.data()) == nullptr);
	auto const * const built = static_cast<unsigned char const *>(Library::Alpha5::Dialog_Template(0x102, menu.data()));
	std::vector<Item> const items = built != nullptr ? Items(built) : std::vector<Item>();
	Check("the menu's items, then the label and the slider", items.size() == 4 && items[0].Id == 0x50C
		&& items[1].Id == 0x69C && items[1].Title == "GUI:UnitCount"
		&& items[2].Id == 0x7F1 && items[2].Y == 244 && items[2].Title == "GUI:TechLevel"
		&& items[3].Id == 0x7F0 && items[3].Y == 244 && items[3].Title == "Slider1");
	Check("its tooltip", Library::Alpha5::Tooltip_Label(0x102, 0x7F0) != nullptr
		&& std::strcmp(Library::Alpha5::Tooltip_Label(0x102, 0x7F0), "STT:SkirmishSliderTech") == 0
		&& Library::Alpha5::Tooltip_Label(0x102, 0x50C) == nullptr);

	// The kept position: [Skirmish] only, written while the slider shows.
	CCINIClass settings;
	settings.WriteString("Skirmish", "TechLevel", "4");
	settings.WriteString("MultiPlayer", "TechLevel", "7");
	Library::Alpha5::Read_Tech_Level(&settings, "MultiPlayer");
	Library::Alpha5::Read_Tech_Level(&settings, "Skirmish");
	CCINIClass saved;
	Library::Alpha5::Write_Tech_Level(&saved, "MultiPlayer");
	Library::Alpha5::Write_Tech_Level(&saved, "Skirmish");
	Check("kept in [Skirmish]", saved.ReadInteger("Skirmish", "TechLevel", -1) == 4
		&& saved.ReadInteger("MultiPlayer", "TechLevel", -1) == -1);
	int const level = Unsorted::TechLevel;
	Library::Alpha5::Restore_Tech_Level();
	Check("nothing to put back: the level kept", Unsorted::TechLevel == level);
	Library::Clear();
	CCINIClass none;
	Library::Alpha5::Write_Tech_Level(&none, "Skirmish");
	Check("cleared: no slider, nothing written", !Library::Alpha5::Slider_Shown()
		&& none.ReadInteger("Skirmish", "TechLevel", -1) == -1);
}

} // namespace

int main()
{
	static World world;
	TestSeries();
	TestRenames();
	TestInfDeathAnim();
	TestUnitLost();
	TestScreenshots();
	TestBolts();
	TestMissiles();
	TestStorms();
	TestSlider();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
