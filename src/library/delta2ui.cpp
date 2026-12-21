// Library Delta 2 (Phobos 0.2 to 0.2.2.2): the harvester counter
// (uimd.ini [Sidebar] HarvesterCounter.*, [TechnoType]
// Harvester.Counted=, [Side] Sidebar.HarvesterCounter.*), producing
// progress (uimd.ini [Sidebar] ProducingProgress.Show=, [Side]
// Sidebar.ProducingProgress.Offset=, TAB0xPP.SHP) and the hotkeys Next
// Idle Harvester and Dump Object Info; delta2.h.
// Delta 6 (Phobos 0.5): [Side] Sidebar.HarvesterCounter.ColorGreen= (the
// counter's colour above ConditionYellow; the text's own when not given),
// Sidebar.HarvesterCounter.HideMaxValue= (only the working count) and
// .OnlyMaxValue= (only the total, when the first is no).

#include "library/delta2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "factory/factoryclass.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mission/missionclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "side/sideclass.h"
#include "sidebar/sidebarclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta2 {

namespace {

struct SideUI
{
	Point2D CounterOffset{0, 0};
	ColorStruct Yellow{255, 255, 0};
	ColorStruct Red{255, 0, 0};
	Point2D ProgressOffset{0, 0};
	// Delta 6 (Phobos 0.5).
	bool GreenGiven = false;
	ColorStruct Green{0, 0, 0}; // ColorGreen=
	bool HideMax = false;       // HideMaxValue=
	bool OnlyMax = false;       // OnlyMaxValue=
};

std::unordered_map<std::string, SideUI> Sides;              // by the side's ID, upper case
std::unordered_map<TechnoTypeClass const *, bool> Counted; // Harvester.Counted=

// uimd.ini [Sidebar]: read once (Read_UI_Keys), kept across games.
bool UIRead = false;
bool CounterShow = false;
std::string CounterLabel; // a CSF label, empty for the pick
double CounterYellow = 0.99;
double CounterRed = 0.5;
bool ProgressShow = false;

bool DebugKeysEnabled = true; // [GlobalControls] DebugKeysEnabled=

SHPStruct * ProgressShapes[4] = {};
bool ProgressOwned[4] = {};
bool ProgressLoaded = false;

// The count of the frame it was taken in (one walk a frame).
int CountFrame = -1;
int CountActive = 0;
int CountTotal = 0;
int ShownActive = -1;
int ShownTotal = -1;
int ShownStages[4] = {-1, -1, -1, -1};

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

// "99%" or 0.99: a share.
double Read_Share(INIClass * ini, char const * section, char const * key, double current)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

void Read_Pair(INIClass * ini, char const * section, char const * key, Point2D & pair)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	pair.X = static_cast<int>(std::strtol(value, nullptr, 10));
	char const * const comma = std::strchr(value, ',');
	pair.Y = comma != nullptr ? static_cast<int>(std::strtol(comma + 1, nullptr, 10)) : 0;
}

void Read_Color(INIClass * ini, char const * section, char const * key, ColorStruct & color)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	int red = 0;
	int green = 0;
	int blue = 0;
	std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
	color = ColorStruct{static_cast<unsigned char>(red), static_cast<unsigned char>(green),
		static_cast<unsigned char>(blue)};
}

// uimd.ini read once, when first asked for (as Delta 1's keys).
void Ensure_UI()
{
	if (UIRead) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_UI_Keys(&ui);
}

SideUI const * Player_Side()
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr || player->Type == nullptr || Sides.empty()) {
		return nullptr;
	}
	int const side = player->Type->SideIndex;
	if (side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	auto const found = Sides.find(Upper(SideClass::Array.Items[side]->ID));
	return found != Sides.end() ? &found->second : nullptr;
}

bool Is_Counted(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	auto const found = Counted.find(type);
	if (found != Counted.end()) {
		return found->second;
	}
	if (type->Enslaves != nullptr) {
		return true;
	}
	return techno->WhatAmI() == AbstractType::Unit && static_cast<UnitTypeClass const *>(type)->Harvester;
}

// Delta 3 (0.3): a chrono miner on its way (its locomotor moving; its
// mission may be Guard for the frames between) is at work, not idle.
bool Teleporting(TechnoClass const * techno)
{
	if (Delta_Series() < 3 || techno->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	UnitClass const * const unit = static_cast<UnitClass const *>(techno);
	return unit->Type->Teleporter && unit->Locomotor != nullptr && unit->Locomotor->Is_Moving();
}

// Modelled: a counted building while it works (not EMP'd or deactivated,
// powered when Powered=); another while harvesting or unloading.
bool Is_Active(TechnoClass const * techno)
{
	if (Teleporting(techno)) {
		return true;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		if (techno->IsUnderEMP() || techno->Deactivated) {
			return false;
		}
		BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
		return !building->Type->Powered || building->HasPower;
	}
	return techno->CurrentMission == Mission::Harvest || techno->CurrentMission == Mission::Unload;
}

// Modelled: guarding, sleeping or without a mission; a building never.
bool Is_Idle(TechnoClass const * techno)
{
	if (techno->WhatAmI() == AbstractType::Building || Teleporting(techno)) {
		return false;
	}
	Mission const mission = techno->CurrentMission;
	return mission == Mission::Guard || mission == Mission::Sleep || mission == Mission::Area_Guard
		|| mission == Mission::None;
}

bool Is_Players(TechnoClass const * techno)
{
	return techno != nullptr && techno->IsAlive && !techno->InLimbo && techno->Owner == HouseClass::CurrentPlayer
		&& HouseClass::CurrentPlayer != nullptr && Is_Counted(techno);
}

void Count()
{
	if (CountFrame == Unsorted::CurrentFrame) {
		return;
	}
	CountFrame = Unsorted::CurrentFrame;
	CountActive = 0;
	CountTotal = 0;
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass const * const techno = TechnoClass::Array.Items[index];
		if (Is_Players(techno)) {
			++CountTotal;
			CountActive += Is_Active(techno) ? 1 : 0;
		}
	}
}

// Text for the counter's format: a '%' doubled.
void Put(std::u16string & text, WideChar const * piece)
{
	for (WideChar const * c = piece; c != nullptr && *c != 0; ++c) {
		if (*c == u'%') {
			text.push_back(u'%');
		}
		text.push_back(static_cast<char16_t>(*c));
	}
}

void Put_Number(std::u16string & text, int value)
{
	char digits[16];
	std::snprintf(digits, sizeof(digits), "%d", value);
	for (char const * c = digits; *c != '\0'; ++c) {
		text.push_back(static_cast<char16_t>(*c));
	}
}

// The highest stage among the tab's primary factories (0 buildings, 1
// defenses, 2 infantry, 3 vehicles, ships and aircraft); -1 for none
// producing.
int Tab_Stage(int tab)
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr) {
		return -1;
	}
	FactoryClass const * factories[3] = {};
	switch (tab) {
	case 0:
		factories[0] = player->GetPrimaryFactory(AbstractType::Building, false, 0);
		break;
	case 1:
		factories[0] = player->GetPrimaryFactory(AbstractType::Building, false, 5);
		break;
	case 2:
		factories[0] = player->GetPrimaryFactory(AbstractType::Infantry, false, 0);
		break;
	default:
		factories[0] = player->GetPrimaryFactory(AbstractType::Unit, false, 0);
		factories[1] = player->GetPrimaryFactory(AbstractType::Unit, true, 0);
		factories[2] = player->GetPrimaryFactory(AbstractType::Aircraft, false, 0);
		break;
	}
	int stage = -1;
	for (FactoryClass const * factory : factories) {
		if (factory != nullptr && factory->Object != nullptr) {
			int const progress = factory->GetProgress();
			stage = progress > stage ? progress : stage;
		}
	}
	return stage;
}

void Ensure_Progress_Shapes()
{
	if (ProgressLoaded) {
		return;
	}
	ProgressLoaded = true;
	for (int tab = 0; tab < 4; ++tab) {
		char name[0x20];
		std::snprintf(name, sizeof(name), "TAB%02dPP.SHP", tab);
		ProgressShapes[tab] = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, ProgressOwned[tab]));
	}
}

// The CSF value of `label`; `fallback` for a missing one.
WideChar const * Text_Or(char const * label, WideChar const * fallback)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, "delta2ui.cpp", 0);
	if (text == nullptr) {
		return fallback;
	}
	static char16_t const missing[] = u"MISSING:";
	for (int i = 0; missing[i] != 0; ++i) {
		if (text[i] != missing[i]) {
			return text;
		}
	}
	return fallback;
}

class UICommand : public CommandClass
{
public:
	UICommand(char const * name, char const * label, WideChar const * labelText, char const * description,
		WideChar const * descriptionText, void (*run)())
		: Name(name), Label(label), LabelText(labelText), Description(description), DescriptionText(descriptionText),
		  Run(run)
	{
	}
	virtual ~UICommand() {}

	virtual char const * GetName() const
	{
		return Name;
	}
	virtual WideChar const * GetUIName() const
	{
		return Text_Or(Label, LabelText);
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "delta2ui.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return Text_Or(Description, DescriptionText);
	}
	virtual void Execute(unsigned) const
	{
		Run();
	}

private:
	char const * Name;
	char const * Label;
	WideChar const * LabelText;
	char const * Description;
	WideChar const * DescriptionText;
	void (*Run)();
};

void Add(char const * name, char const * label, WideChar const * labelText, char const * description,
	WideChar const * descriptionText, void (*run)())
{
	CommandClass * const command = new (std::nothrow) UICommand(name, label, labelText, description, descriptionText, run);
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

ObjectClass * Last_Selected()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	return selected.Count == 0 ? nullptr : selected.Items[selected.Count - 1];
}

void Run_Next_Idle_Harvester()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	TechnoClass * const next = Next_Idle_Harvester(selected.Count == 0 ? nullptr : selected.Items[0]);
	if (next == nullptr) {
		return;
	}
	MapClass::UnselectAll();
	next->Select();
	MapClass::Instance.CenterMap();
	MapClass::Instance.RedrawSidebar(1);
}

void Run_Dump_Object_Info()
{
	if (!DebugKeysEnabled) {
		return;
	}
	ObjectClass const * const object = Dump_Target();
	char line[0x100];
	if (!Dump_Object_Info(object, line, sizeof(line))) {
		return;
	}
	WideChar text[0x100];
	int length = 0;
	for (char const * c = line; *c != '\0' && length < 0xFF; ++c) {
		text[length++] = static_cast<WideChar>(static_cast<unsigned char>(*c));
	}
	text[length] = 0;
	int scheme = ColorScheme::FindIndex("White", 0x35);
	if (scheme < 0) {
		scheme = 0;
	}
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
}

} // namespace

void Read_UI_Keys(INIClass * ui)
{
	UIRead = true;
	if (ui == nullptr) {
		return;
	}
	CounterShow = ui->ReadBool("Sidebar", "HarvesterCounter.Show", CounterShow);
	char value[0x80];
	if (ui->ReadString("Sidebar", "HarvesterCounter.Label", "", value, sizeof(value)) > 0) {
		CounterLabel = Platform_Stricmp(value, "<none>") == 0 ? std::string() : std::string(value);
	}
	CounterYellow = Read_Share(ui, "Sidebar", "HarvesterCounter.ConditionYellow", CounterYellow);
	CounterRed = Read_Share(ui, "Sidebar", "HarvesterCounter.ConditionRed", CounterRed);
	ProgressShow = ui->ReadBool("Sidebar", "ProducingProgress.Show", ProgressShow);
}

void Read_UI_Techno_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Harvester.Counted")) {
		return;
	}
	Counted[type] = ini->ReadBool(type->ID, "Harvester.Counted", false);
}

void Read_UI_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		DebugKeysEnabled = ini->ReadBool("GlobalControls", "DebugKeysEnabled", DebugKeysEnabled);
	}
	static char const * const names[] = {"Sidebar.HarvesterCounter.Offset", "Sidebar.HarvesterCounter.ColorYellow",
		"Sidebar.HarvesterCounter.ColorRed", "Sidebar.ProducingProgress.Offset", "Sidebar.HarvesterCounter.ColorGreen",
		"Sidebar.HarvesterCounter.HideMaxValue", "Sidebar.HarvesterCounter.OnlyMaxValue"};
	bool const sixth = Delta6::In_Series();
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		char const * const section = SideClass::Array.Items[i]->ID;
		std::string const id = Upper(section);
		if (ini == CCINIClass::INI_Rules) {
			Sides.erase(id);
		}
		bool any = false;
		for (int k = 0; k < (sixth ? 7 : 4); ++k) {
			any = any || ini->Exists(section, names[k]);
		}
		if (!any) {
			continue;
		}
		SideUI & side = Sides[id];
		Read_Pair(ini, section, names[0], side.CounterOffset);
		Read_Color(ini, section, names[1], side.Yellow);
		Read_Color(ini, section, names[2], side.Red);
		Read_Pair(ini, section, names[3], side.ProgressOffset);
		if (sixth) {
			char given[0x40];
			if (ini->ReadString(section, names[4], "", given, sizeof(given)) > 0) {
				Read_Color(ini, section, names[4], side.Green);
				side.GreenGiven = true;
			}
			side.HideMax = ini->ReadBool(section, names[5], side.HideMax);
			side.OnlyMax = ini->ReadBool(section, names[6], side.OnlyMax);
		}
	}
}

bool Harvesters(int * active, int * total)
{
	if (!In_Series()) {
		return false;
	}
	Ensure_UI();
	if (!CounterShow || !Delta4::Show_Harvester_Counter()) {
		return false;
	}
	Count();
	*active = CountActive;
	*total = CountTotal;
	return true;
}

bool Counter_Changed()
{
	int active = 0;
	int total = 0;
	return Harvesters(&active, &total) && (active != ShownActive || total != ShownTotal);
}

unsigned Counter_Color(unsigned normalColor)
{
	int active = 0;
	int total = 0;
	if (!Harvesters(&active, &total)) {
		return normalColor;
	}
	double const share = total > 0 ? static_cast<double>(active) / total : 1.0;
	SideUI const * const side = Player_Side();
	SideUI const defaults;
	SideUI const & keys = side != nullptr ? *side : defaults;
	if (share <= CounterRed) {
		return Drawing::RGB_To_Int(keys.Red.R, keys.Red.G, keys.Red.B);
	}
	if (share <= CounterYellow) {
		return Drawing::RGB_To_Int(keys.Yellow.R, keys.Yellow.G, keys.Yellow.B);
	}
	if (keys.GreenGiven) {
		return Drawing::RGB_To_Int(keys.Green.R, keys.Green.G, keys.Green.B);
	}
	return normalColor;
}

int Counter_Numbers()
{
	SideUI const * const side = Player_Side();
	if (side != nullptr && side->HideMax) {
		return 1;
	}
	return side != nullptr && side->OnlyMax ? 2 : 0;
}

void Draw_Harvester_Counter(unsigned normalColor)
{
	int active = 0;
	int total = 0;
	if (!Harvesters(&active, &total)) {
		return;
	}
	ShownActive = active;
	ShownTotal = total;
	std::u16string text;
	WideChar const pick[] = {static_cast<WideChar>(0x26CF), 0};
	Put(text, CounterLabel.empty() ? pick : Text_Or(CounterLabel.c_str(), pick));
	int const numbers = Counter_Numbers();
	if (numbers == 1) {
		Put_Number(text, active);
	} else if (numbers == 2) {
		Put_Number(text, total);
	} else {
		Put_Number(text, active);
		text.push_back(u'/');
		Put_Number(text, total);
	}
	SideUI const * const side = Player_Side();
	Point2D const offset = side != nullptr ? side->CounterOffset : Point2D{0, 0};
	// Modelled: 50 pixels right of the credits' centre, on their line.
	Point2D const position{DSurface::Sidebar->GetWidth() / 2 + 50 + offset.X, 2 + offset.Y};
	Point2D where;
	RectangleStruct bounds;
	Fancy_Text_Print_Wide(&where, reinterpret_cast<WideChar const *>(text.c_str()), DSurface::Sidebar,
		DSurface::Sidebar->GetRect(&bounds), &position, Counter_Color(normalColor), 0, 0x4108);
}

int Tab_Progress_Frame(int tab, int frames)
{
	if (!In_Series() || tab < 0 || tab > 3 || frames < 1) {
		return -1;
	}
	Ensure_UI();
	if (!ProgressShow) {
		return -1;
	}
	int const stage = Tab_Stage(tab);
	ShownStages[tab] = stage;
	// Modelled: the stage's share (of 54) of the shape's frames.
	return stage < 0 ? -1 : stage * (frames - 1) / 54;
}

void Draw_Tab_Progress(ShapeButtonClass const * button, Surface * surface, Point2D const & where,
	RectangleStruct const & bounds)
{
	if (!In_Series() || button == nullptr) {
		return;
	}
	int tab = -1;
	for (int i = 0; i < 4; ++i) {
		if (button == &SidebarClass::TabButtons[i]) {
			tab = i;
		}
	}
	if (tab < 0) {
		return;
	}
	Ensure_UI();
	if (!ProgressShow) {
		return;
	}
	Ensure_Progress_Shapes();
	SHPStruct * const shape = ProgressShapes[tab];
	int const frame = Tab_Progress_Frame(tab, shape != nullptr ? shape->Frames : 0);
	if (frame < 0) {
		return;
	}
	SideUI const * const side = Player_Side();
	Point2D const offset = side != nullptr ? side->ProgressOffset : Point2D{0, 0};
	Point2D const at{where.X + offset.X, where.Y + offset.Y};
	CC_Draw_Shape(surface, button->Drawer, shape, frame, &at, &bounds, 0u, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

bool Progress_Changed()
{
	if (!In_Series()) {
		return false;
	}
	Ensure_UI();
	if (!ProgressShow) {
		return false;
	}
	bool changed = false;
	for (int tab = 0; tab < 4; ++tab) {
		if (Tab_Stage(tab) != ShownStages[tab]) {
			SidebarClass::TabButtons[tab].MarkRedraw();
			changed = true;
		}
	}
	return changed;
}

TechnoClass * Next_Idle_Harvester(ObjectClass const * after)
{
	if (!In_Series()) {
		return nullptr;
	}
	int const count = TechnoClass::Array.Count;
	int start = 0;
	for (int index = 0; index < count; ++index) {
		if (TechnoClass::Array.Items[index] == after) {
			start = index + 1;
			break;
		}
	}
	for (int step = 0; step < count; ++step) {
		TechnoClass * const techno = TechnoClass::Array.Items[(start + step) % count];
		if (Is_Players(techno) && Is_Idle(techno)) {
			return techno;
		}
	}
	return nullptr;
}

ObjectClass const * Dump_Target()
{
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass const * const techno = TechnoClass::Array.Items[index];
		if (techno != nullptr && techno->IsMouseHovering) {
			return techno;
		}
	}
	return Last_Selected();
}

bool Dump_Object_Info(ObjectClass const * object, char * line, unsigned size)
{
	if (!In_Series() || object == nullptr) {
		return false;
	}
	ObjectTypeClass const * const type = object->GetType();
	CoordStruct buffer;
	CoordStruct const * const at = object->GetCoords(&buffer);
	std::snprintf(line, size, "%s: health %d of %d, cell %d,%d", type != nullptr ? type->ID : "(no type)",
		object->Health, type != nullptr ? type->Strength : 0, at->X / 256, at->Y / 256);
	Debug::Log("[Phobos] Dump Object Info: %s at %d,%d,%d\n", line, at->X, at->Y, at->Z);
	if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		TechnoClass const * const techno = static_cast<TechnoClass const *>(object);
		HouseClass const * const owner = techno->Owner;
		Debug::Log("  owner %s, mission %d, veterancy %.2f, ammo %d, target %p, shield %d\n",
			owner != nullptr && owner->Type != nullptr ? owner->Type->ID : "(none)",
			static_cast<int>(techno->CurrentMission), static_cast<double>(techno->Veterancy.Veterancy), techno->Ammo,
			static_cast<void const *>(techno->Target), Shield_Strength(techno));
		// Delta 3 (0.3) adds the target, the team, production and money.
		Delta3::Dump_More(techno, nullptr, 0);
	}
	return true;
}

bool Debug_Keys_Enabled()
{
	return In_Series() && DebugKeysEnabled;
}

void Add_Command(char const * name, char const * label, WideChar const * labelText, char const * description,
	WideChar const * descriptionText, void (*run)())
{
	Add(name, label, labelText, description, descriptionText, run);
}

void Add_UI_Commands()
{
	if (!In_Series()) {
		return;
	}
	Add("NextIdleHarvester", "TXT_NEXT_IDLE_HARVESTER", u"Next Idle Harvester", "TXT_NEXT_IDLE_HARVESTER_DESC",
		u"Selects and centers the view on the next idle harvester.", Run_Next_Idle_Harvester);
	Add("DumpObjectInfo", "TXT_DUMP_OBJECT_INFO", u"Dump Object Info", "TXT_DUMP_OBJECT_INFO_DESC",
		u"Writes the hovered or last selected object's info to the log.", Run_Dump_Object_Info);
}

void Reset_UI()
{
	Sides.clear();
	Counted.clear();
	DebugKeysEnabled = true;
	CountFrame = -1;
	ShownActive = -1;
	ShownTotal = -1;
	for (int & stage : ShownStages) {
		stage = -1;
	}
}

} // namespace Delta2
} // namespace Library
