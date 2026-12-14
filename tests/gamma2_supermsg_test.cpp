// Library Gamma 2 (Ares 0.2): the superweapons' messages (Message.Detected=,
// Message.Launch=, Message.Abort=, Message.Activate=, Message.FirerColor=, Message.Color=),
// SW.AnimationVisibility=.

#include "w10a_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

int Count(MessageListClass const & list)
{
	int count = 0;
	for (TextLabelClass const * line = list.MessageList; line != nullptr;
		 line = static_cast<TextLabelClass const *>(line->GetNext())) {
		++count;
	}
	return count;
}

void TestMessages()
{
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);

	SuperWeaponTypeClass & storm = Super("G2MSTORM", 2);
	SuperWeaponTypeClass & plain = Super("G2MPLAIN", 0);
	SuperWeaponTypeClass & hidden = Super("G2MHIDDEN", 0);
	CCINIClass ini;
	ini.WriteString("G2MSTORM", "Message.Launch", "TXT:G2LAUNCH");
	ini.WriteString("G2MSTORM", "Message.Abort", "TXT:G2ABORT");
	ini.WriteString("G2MSTORM", "Message.Activate", "TXT:G2ACTIVE");
	ini.WriteString("G2MSTORM", "Message.FirerColor", "yes");
	ini.WriteString("G2MSTORM", "Message.Detected", "TXT:G2SEEN");
	ini.WriteString("G2MHIDDEN", "Message.Detected", "TXT:G2SEEN2");
	ini.WriteString("G2MPLAIN", "Message.Launch", "TXT:G2PLAIN");
	ini.WriteString("G2MPLAIN", "Message.Color", "G2NOSUCHSCHEME");
	ini.WriteString("G2MHIDDEN", "SW.AnimationVisibility", "owner,allies");
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & player = *new HouseClass;
	firer.ArrayIndex = 1;
	player.ArrayIndex = 2;
	firer.ColorSchemeIndex = 7;
	player.ColorSchemeIndex = 4;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	SuperClass super{};
	super.Owner = &firer;
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&storm, &plain, &hidden}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	super.Type = &storm;
	Launched(&super, CellStruct{3, 3});
	Check("gamma1: no message, gamemd's abort", Count(list) == 0 && !Abort_Message(&super));

	Library::Select(Library::Id::Gamma2);
	for (SuperWeaponTypeClass * type : {&storm, &plain, &hidden}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	super.Type = &plain;
	Launched(&super, CellStruct{3, 3});
	Check("Message.Launch=; an unknown Message.Color=: the player's colours", Count(list) == 1
		&& list.MessageList->ColorSchemeIndex == 4);
	Check("no Message.Abort=: gamemd's line", !Abort_Message(&super) && Count(list) == 1);
	super.Type = &storm;
	Check("Message.Abort=, the firer's colours", Abort_Message(&super) && Count(list) == 2);
	bool firerColours = true;
	for (TextLabelClass const * line = list.MessageList; line != nullptr;
		 line = static_cast<TextLabelClass const *>(line->GetNext())) {
		if (line->GetNext() == nullptr) {
			firerColours = line->ColorSchemeIndex == 7;
		}
	}
	Check("Message.FirerColor=", firerColours);
	LightningStorm::Deferment = 30;
	LightningStorm::Active = false;
	Launched(&super, CellStruct{3, 3});
	Check("a booked storm: no Message.Activate= yet", Count(list) == 3);
	Storm_Activated();
	Check("when it strikes: Message.Activate=", Count(list) == 4);
	Storm_Activated();
	Check("once", Count(list) == 4);
	LightningStorm::Deferment = 0;

	// Message.Detected=: both of a building's weapons, to everyone.
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	BuildingTypeClass & hut = *new BuildingTypeClass("G2MHUT"); // kept
	hut.SuperWeapon = storm.ArrayIndex;
	hut.SuperWeapon2 = hidden.ArrayIndex;
	Detected_Messages(&hut, &player);
	Check("Message.Detected=, both weapons, the owner's own too", Count(list) == 2);
	hut.SuperWeapon2 = -1;
	Detected_Messages(&hut, &firer);
	Check("SuperWeapon2=-1: one", Count(list) == 3);
	hut.SuperWeapon = plain.ArrayIndex;
	Detected_Messages(&hut, &firer);
	Check("no Message.Detected=: none", Count(list) == 3);

	super.Type = &hidden;
	Check("SW.AnimationVisibility=owner,allies: not an enemy's", !Anim_Visible(&super));
	player.Allies = 1u << 1;
	firer.Allies = 1u << 2;
	Check("an ally's: seen", Anim_Visible(&super));
	super.Type = &plain;
	player.Allies = 0;
	firer.Allies = 0;
	Check("by default: all", Anim_Visible(&super));

	Library::Clear();
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	HouseClass::CurrentPlayer = savedPlayer;
	super.Type = nullptr;
	super.Owner = nullptr;
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;
}

} // namespace

int main()
{
	static World world;
	TestMessages();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
