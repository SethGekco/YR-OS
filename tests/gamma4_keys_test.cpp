// Library Gamma 4 (Ares 0.4), part B (gamma4keys.cpp, gamma1bombs.cpp):
// the rulesmd.ini defaults of series 1 to 3 against 0.4's last read ones,
// gate sounds, EVA.SelectTarget, Type=UnitDelivery's SW.ActivationSound,
// IvanBomb.CanDetonateTimeBomb, -LOG-CSF, the release note, aircraft
// Crashable=, VeteranBuildings=, SpyEffect.KeepRadar=, the greyed cameo and
// owned animations' damage. The hooks into gamemd's code (the gate mission,
// the cursor, the cameo click and draw, the string lookup, the death of an
// aircraft, the radar recounts, the damage) are checked by the code review.
#include "w10a_world.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

std::string Logged;

void Capture(char const * text)
{
	Logged += text;
}

// Sound names resolve once the audio system is marked started (as
// gamma1_weapons_test).
int SavedStarted = 0;

void Start_Audio()
{
	SavedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
}

RulesClass & Rules()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	return rules;
}

void TestFirstRead()
{
	RulesClass * const savedRules = RulesClass::Instance;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	RulesClass & rules = Rules();
	CCINIClass rulesmd;
	CCINIClass map;
	CCINIClass::INI_Rules = &rulesmd;
	rules.BombAttachSound = 3;
	rules.BombTickingSound = 4;
	rules.LightningSounds.Clear();
	rules.LightningSounds.AddItem(5);

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: before a read, the live value", Library::Gamma4::Bomb_Sound_Default(true, 9) == 9);
	Library::Gamma4::Rules_Read(&rules, &rulesmd);
	rules.BombAttachSound = 7; // the game mode's or the map's
	rules.BombTickingSound = 8;
	rules.LightningSounds.AddItem(6);
	Library::Gamma4::Rules_Read(&rules, &map); // not the rules INI: not kept
	Check("gamma3: rulesmd.ini's attach sound", Library::Gamma4::Bomb_Sound_Default(true, 7) == 3);
	Check("gamma3: rulesmd.ini's ticking sound", Library::Gamma4::Bomb_Sound_Default(false, 8) == 4);
	TypeList<int> const & sounds = Library::Gamma4::Lightning_Sounds_Default(rules.LightningSounds);
	Check("gamma3: rulesmd.ini's lightning sounds", sounds.Count == 1 && sounds.Items[0] == 5);

	// Gamma 1's bombs: a weapon without the key takes rulesmd.ini's sounds.
	WeaponTypeClass & weapon = *new WeaponTypeClass; // kept
	std::strcpy(weapon.ID, "G4FIRSTBOMB");
	CCINIClass ini;
	ini.WriteString("G4FIRSTBOMB", "Name", "bomb");
	Library::Read_Weapon_Type(&weapon, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&weapon);
	BombClass * const bomb = new BombClass; // kept
	Library::Gamma1::Arm_Bomb(bomb);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	Check("gamma3: the bomb ticks rulesmd.ini's sound", bomb->TickSound == 4);
	Check("gamma3: the bomb attaches with rulesmd.ini's sound", Library::Gamma1::Bomb_Attach_Sound(bomb, 7) == 3);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	rules.BombAttachSound = 3;
	Library::Gamma4::Rules_Read(&rules, &rulesmd);
	rules.BombAttachSound = 7;
	rules.BombTickingSound = 12;
	Check("gamma4: the last read value", Library::Gamma4::Bomb_Sound_Default(true, 7) == 7);
	Check("gamma4: the live lightning sounds",
		&Library::Gamma4::Lightning_Sounds_Default(rules.LightningSounds) == &rules.LightningSounds);
	Library::Read_Weapon_Type(&weapon, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&weapon);
	BombClass * const later = new BombClass; // kept
	Library::Gamma1::Arm_Bomb(later);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	Check("gamma4: the bomb ticks the live sound", later->TickSound == 12);

	Library::Clear();
	Library::Gamma4::Rules_Read(&rules, &rulesmd);
	Check("not chosen: the live value", Library::Gamma4::Bomb_Sound_Default(true, 11) == 11);
	Library::Clear();
	rules.LightningSounds.Clear();
	RulesClass::Instance = savedRules;
	CCINIClass::INI_Rules = savedIni;
}

void TestTimeBombs()
{
	RulesClass * const savedRules = RulesClass::Instance;
	Rules();
	WeaponTypeClass & held = *new WeaponTypeClass; // kept
	std::strcpy(held.ID, "G4HELDBOMB");
	WeaponTypeClass & plain = *new WeaponTypeClass; // kept
	std::strcpy(plain.ID, "G4PLAINBOMB");
	CCINIClass ini;
	ini.WriteString("G4HELDBOMB", "IvanBomb.CanDetonateTimeBomb", "no");
	ini.WriteString("G4PLAINBOMB", "Name", "plain");
	auto const plant = [&](WeaponTypeClass & weapon) {
		Library::Read_Weapon_Type(&held, &ini);
		Library::Read_Weapon_Type(&plain, &ini);
		Library::Gamma1::Note_Bomb_Weapon(&weapon);
		BombClass * const bomb = new BombClass; // kept
		Library::Gamma1::Arm_Bomb(bomb);
		Library::Gamma1::Note_Bomb_Weapon(nullptr);
		return bomb;
	};
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	BombClass * const old = plant(held);
	Check("gamma3: the rule (0.3 had it global only)", Library::Gamma1::Bomb_Can_Detonate(old, true));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	BombClass * const kept = plant(held);
	BombClass * const loose = plant(plain);
	Check("gamma4: the weapon's no", !Library::Gamma1::Bomb_Can_Detonate(kept, true));
	Check("gamma4: not given, the rule", Library::Gamma1::Bomb_Can_Detonate(loose, true)
		&& !Library::Gamma1::Bomb_Can_Detonate(loose, false));
	Library::Clear();
	Check("not chosen: the rule", Library::Gamma1::Bomb_Can_Detonate(kept, true));
	RulesClass::Instance = savedRules;
}

void TestGates()
{
	Start_Audio();
	VocClass * const open = new VocClass("G4GATEOPEN"); // never deleted
	int const opening = VocClass::FindIndex("G4GATEOPEN");
	BuildingTypeClass & gate = *new BuildingTypeClass("G4GATE"); // kept
	BuildingTypeClass & stock = *new BuildingTypeClass("G4STOCKGATE"); // kept
	CCINIClass ini;
	ini.WriteString("G4GATE", "GateDownSound", "G4GATEOPEN");
	ini.WriteString("G4GATE", "GateUpSound", "G4NOSUCH");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(&gate, &ini);
	Check("gamma3: the global", Library::Gamma4::Gate_Sound(&gate, true, 2) == 2);
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Techno_Type(&gate, &ini);
	Library::Read_Techno_Type(&stock, &ini);
	Check("gamma4: the opening sound", open != nullptr && opening >= 0
		&& Library::Gamma4::Gate_Sound(&gate, true, 2) == opening);
	Check("gamma4: a name that is no sound, none", Library::Gamma4::Gate_Sound(&gate, false, 2) == -1);
	Check("gamma4: not given, the global", Library::Gamma4::Gate_Sound(&stock, true, 2) == 2
		&& Library::Gamma4::Gate_Sound(&stock, false, 1) == 1);
	Library::Clear();
	AudioController::SystemStarted = SavedStarted;
}

void TestSuperWeapons()
{
	Start_Audio();
	VocClass * const landed = new VocClass("G4LANDED"); // never deleted
	int const sound = VocClass::FindIndex("G4LANDED");
	SuperWeaponTypeClass * const drop = new SuperWeaponTypeClass("G4DROP"); // never deleted
	SuperWeaponTypeClass * const quiet = new SuperWeaponTypeClass("G4QUIET"); // never deleted
	SuperWeaponTypeClass * const plain = new SuperWeaponTypeClass("G4PLAINSW"); // never deleted
	CCINIClass ini;
	ini.WriteString("G4DROP", "EVA.SelectTarget", "EVA_G4Pick");
	ini.WriteString("G4DROP", "SW.ActivationSound", "G4LANDED");
	ini.WriteString("G4QUIET", "EVA.SelectTarget", "none");
	ini.WriteString("G4PLAINSW", "Name", "plain");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Super_Weapon_Type(drop, &ini);
	char const * const line = Library::Gamma4::Select_Target_Line(drop, "EVA_SelectTarget");
	Check("gamma3: gamemd's line", line != nullptr && std::strcmp(line, "EVA_SelectTarget") == 0);
	Check("gamma3: no delivery sound", Library::Gamma4::Delivery_Sound("G4DROP") == -1);
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Super_Weapon_Type(drop, &ini);
	Library::Read_Super_Weapon_Type(quiet, &ini);
	Library::Read_Super_Weapon_Type(plain, &ini);
	char const * const own = Library::Gamma4::Select_Target_Line(drop, "EVA_SelectTarget");
	Check("gamma4: the weapon's line", own != nullptr && std::strcmp(own, "EVA_G4Pick") == 0);
	Check("gamma4: none says nothing", Library::Gamma4::Select_Target_Line(quiet, "EVA_SelectTarget") == nullptr);
	char const * const stock = Library::Gamma4::Select_Target_Line(plain, "EVA_SelectTarget");
	Check("gamma4: not given, gamemd's", stock != nullptr && std::strcmp(stock, "EVA_SelectTarget") == 0);
	Check("gamma4: the delivery sound", landed != nullptr && sound >= 0
		&& Library::Gamma4::Delivery_Sound("g4drop") == sound);
	Check("gamma4: not given, none", Library::Gamma4::Delivery_Sound("G4PLAINSW") == -1);
	Library::Clear();
	AudioController::SystemStarted = SavedStarted;
}

void TestStrings()
{
	CSFLabel * const savedLabels = StringTable::Labels;
	WideChar ** const savedValues = StringTable::Values;
	char ** const savedExtra = StringTable::ExtraValues;
	int const savedLabelCount = StringTable::LabelCount;
	int const savedValueCount = StringTable::ValueCount;
	bool const savedLoaded = StringTable::IsLoaded;
	void (*const sink)(char const *) = Debug::LogSink;
	Debug::LogSink = Capture;

	CSFLabel label{};
	std::strcpy(label.Name, "GUI:OK");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	WideChar ok[] = u"OK";
	WideChar * values[1] = {ok};
	char * extra[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::Values = values;
	StringTable::ExtraValues = extra;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
	char const * const argv[] = {"gamemd.exe", "-log-csf"};

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Start_Up(2, argv);
	Logged.clear();
	StringTable::LoadString("G4:NOSUCH", nullptr, nullptr, 0);
	Check("gamma3: the switch does nothing", Logged.find("[CSFLoader]") == std::string::npos);
	Check("gamma3: no release note", Library::Gamma4::Release_Note() == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: ares.mix's empty note, none shown", Library::Gamma4::Release_Note() == nullptr);
	Library::Start_Up(2, argv);
	Check("gamma4: the switch", Library::Gamma4::Logs_Csf());
	Logged.clear();
	StringTable::LoadString("G4:NOSUCH", nullptr, nullptr, 0);
	StringTable::LoadString("g4:nosuch", nullptr, nullptr, 0);
	StringTable::LoadString("GUI:OK", nullptr, nullptr, 0);
	StringTable::LoadString("GUI:UrbanAreas", nullptr, nullptr, 0);
	Check("gamma4: a missing label once", Logged == "[CSFLoader] G4:NOSUCH\n");
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	char const * const plain[] = {"gamemd.exe"};
	Library::Start_Up(1, plain);
	Logged.clear();
	StringTable::LoadString("G4:OTHER", nullptr, nullptr, 0);
	Check("gamma4: without the switch, nothing", Logged.empty());

	CSFLabel note{};
	std::strcpy(note.Name, "TXT_RELEASE_NOTE");
	note.NumValues = 1;
	note.FirstValueIndex = 0;
	WideChar text[] = u"Beta 3";
	WideChar * noteValues[1] = {text};
	StringTable::Labels = &note;
	StringTable::Values = noteValues;
	char16_t const * const shown = Library::Gamma4::Release_Note();
	Check("gamma4: the table's note", shown != nullptr && std::u16string(shown) == u"Beta 3");
	Library::Clear();
	Check("not chosen: none", Library::Gamma4::Release_Note() == nullptr);

	Debug::LogSink = sink;
	StringTable::Labels = savedLabels;
	StringTable::Values = savedValues;
	StringTable::ExtraValues = savedExtra;
	StringTable::LabelCount = savedLabelCount;
	StringTable::ValueCount = savedValueCount;
	StringTable::IsLoaded = savedLoaded;
}

void TestCrashable()
{
	AircraftTypeClass * const jet = new AircraftTypeClass("G4JET"); // never deleted
	AircraftTypeClass * const plane = new AircraftTypeClass("G4PLANE"); // never deleted
	AircraftTypeClass * const stock = new AircraftTypeClass("G4STOCKJET"); // never deleted
	CCINIClass ini;
	ini.WriteString("G4JET", "Crashable", "no");
	ini.WriteString("G4PLANE", "Crashable", "yes");
	ini.WriteString("G4STOCKJET", "Name", "stock");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(jet, &ini);
	Check("gamma3: it crashes", !Library::Gamma4::Explodes_In_Air(jet));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	for (AircraftTypeClass * type : {jet, plane, stock}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma4: Crashable=no, in the air", Library::Gamma4::Explodes_In_Air(jet));
	Check("gamma4: yes and not given, a crash", !Library::Gamma4::Explodes_In_Air(plane)
		&& !Library::Gamma4::Explodes_In_Air(stock));
	CCINIClass map;
	map.WriteString("G4JET", "Crashable", "yes");
	Library::Read_Techno_Type(jet, &map);
	Check("gamma4: a map's yes", !Library::Gamma4::Explodes_In_Air(jet));
	Library::Clear();
}

void TestVeteranBuildings()
{
	HouseTypeClass & land = *new HouseTypeClass("G4VETLAND"); // kept
	HouseTypeClass & plain = *new HouseTypeClass("G4PLAINLAND"); // kept
	BuildingTypeClass & power = *new BuildingTypeClass("G4VETPOWER"); // kept
	BuildingTypeClass & other = *new BuildingTypeClass("G4VETOTHER"); // kept
	CCINIClass ini;
	ini.WriteString("G4VETLAND", "VeteranBuildings", "g4vetpower , G4NOSUCH");
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Gamma4::Read_Country(&land, &ini);
	Check("gamma3: none", !Library::Gamma4::Veteran_Building(&land, &power));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Gamma4::Read_Country(&land, &ini);
	Library::Gamma4::Read_Country(&plain, &ini);
	Check("gamma4: the listed building, any letter case", Library::Gamma4::Veteran_Building(&land, &power));
	Check("gamma4: not the others", !Library::Gamma4::Veteran_Building(&land, &other)
		&& !Library::Gamma4::Veteran_Building(&plain, &power));
	Library::Clear();
}

void TestKeptRadar()
{
	BuildingTypeClass & radar = *new BuildingTypeClass("G4KEEPRADAR"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G4PLAINRADAR"); // kept
	CCINIClass ini;
	ini.WriteString("G4KEEPRADAR", "SpyEffect.KeepRadar", "yes");
	ini.WriteString("G4PLAINRADAR", "Name", "plain");
	HouseClass & owner = *new HouseClass; // kept
	owner.ArrayIndex = 5;
	HouseClass & other = *new HouseClass; // kept
	other.ArrayIndex = 6;
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(&radar, &ini);
	Library::Gamma4::Radar_Spied(&radar, &owner, 4);
	Check("gamma3: nothing kept", Library::Gamma4::Kept_Radar(&owner) == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Techno_Type(&radar, &ini);
	Library::Read_Techno_Type(&plain, &ini);
	Library::Gamma4::Radar_Spied(&plain, &owner, 2);
	Check("gamma4: a radar without the key, nothing kept", Library::Gamma4::Kept_Radar(&owner) == 0);
	Library::Gamma4::Radar_Spied(&radar, &owner, 4);
	Library::Gamma4::Radar_Spied(&radar, &owner, 8);
	Check("gamma4: both spies kept", Library::Gamma4::Kept_Radar(&owner) == 12);
	Check("gamma4: the owner's only", Library::Gamma4::Kept_Radar(&other) == 0);
	Library::Gamma4::Scenario_Cleared();
	Check("gamma4: gone with the scenario", Library::Gamma4::Kept_Radar(&owner) == 0);
	Library::Clear();
}

void TestUnaffordable()
{
	SuperWeaponTypeClass * const dear = new SuperWeaponTypeClass("G4DEAR"); // never deleted
	SuperWeaponTypeClass * const paid = new SuperWeaponTypeClass("G4PAID"); // never deleted
	CCINIClass ini;
	ini.WriteString("G4DEAR", "Money.Amount", "-500");
	ini.WriteString("G4PAID", "Money.Amount", "300");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G4PAYER");
	house.ArrayIndex = 7;
	SuperClass super{};
	super.Owner = &house;
	super.Type = dear;
	house.Balance = 100;
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Super_Weapon_Type(dear, &ini);
	Check("gamma3: not greyed", !Library::Gamma4::Cameo_Unaffordable(&super));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Super_Weapon_Type(dear, &ini);
	Library::Read_Super_Weapon_Type(paid, &ini);
	house.Balance = 499;
	Check("gamma4: 499 of 500, greyed", Library::Gamma4::Cameo_Unaffordable(&super));
	house.Balance = 500;
	Check("gamma4: 500, not", !Library::Gamma4::Cameo_Unaffordable(&super));
	house.Balance = 0;
	super.Type = paid;
	Check("gamma4: money given, never", !Library::Gamma4::Cameo_Unaffordable(&super));
	super.Owner = nullptr;
	super.Type = nullptr;
	Library::Clear();
}

void TestOwnedAnims()
{
	AnimTypeClass & type = *new AnimTypeClass; // kept
	std::strcpy(type.ID, "G4OWNEDANIM");
	CoordStruct const where{5 * 256, 5 * 256, 0};
	AnimClass * const anim = new AnimClass(&type, where, 0, 1, 0x600u, 0, false); // kept
	HouseClass & owner = *new HouseClass; // kept
	owner.ArrayIndex = 8;
	HouseClass & enemy = *new HouseClass; // kept
	enemy.ArrayIndex = 9;
	anim->Owner = &owner;
	WarheadTypeClass & gentle = *new WarheadTypeClass; // kept
	std::strcpy(gentle.ID, "G4GENTLE");
	gentle.AffectsAllies = false;
	WarheadTypeClass & rough = *new WarheadTypeClass; // kept
	std::strcpy(rough.ID, "G4ROUGH");
	rough.AffectsAllies = true;

	Library::Clear();
	Library::Gamma4::Anim_Damage(anim);
	Check("not chosen: no house", Library::Gamma4::Anim_Damage_House() == nullptr);
	Library::Select(Library::Id::Gamma3);
	Library::Gamma4::Anim_Damage(anim);
	Check("gamma3: the owner (for AffectsEnemies=)", Library::Gamma4::Anim_Damage_House() == &owner);
	Check("gamma3: AffectsAllies= not", !Library::Gamma4::Spares_Ally(&gentle, nullptr, &owner, &owner));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Gamma4::Anim_Damage(anim);
	Check("gamma4: its own spared", Library::Gamma4::Spares_Ally(&gentle, nullptr, &owner, &owner));
	Check("gamma4: an enemy hurt", !Library::Gamma4::Spares_Ally(&gentle, nullptr, &owner, &enemy));
	Check("gamma4: AffectsAllies=yes hurts", !Library::Gamma4::Spares_Ally(&rough, nullptr, &owner, &owner));
	Library::Gamma4::Anim_Damage(nullptr);
	Check("gamma4: outside an animation's damage, gamemd's", Library::Gamma4::Anim_Damage_House() == nullptr
		&& !Library::Gamma4::Spares_Ally(&gentle, nullptr, &owner, &owner));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestFirstRead();
	TestTimeBombs();
	TestGates();
	TestSuperWeapons();
	TestStrings();
	TestCrashable();
	TestVeteranBuildings();
	TestKeptRadar();
	TestUnaffordable();
	TestOwnedAnims();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
