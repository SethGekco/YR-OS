// Wave 26 (w26a13, middle range): the objects' box (ObjectClass::
// BoundingRect), a type found by its ID (ObjectTypeClass::Find), the two
// vectors' exit routines, the overlay classes' plain destructors and the
// overlay type's loading constructor, the game options' hot key words and
// volume scale, and the serial modem's small helpers (the 0x18 stub, the
// number check, the receive count, the abort function set and cleared
// and the modem command forwarded). Expected values by hand from the
// disassembly.
// VERIFIES 0x5F66A0
// VERIFIES 0x5F9990
// VERIFIES 0x5F7030
// VERIFIES 0x5FF210
// VERIFIES 0x5FC4D0
// VERIFIES 0x5FE3F0
// VERIFIES 0x5FE3C0
// VERIFIES 0x5FA2E0
// VERIFIES 0x5FA310
// VERIFIES 0x5FB310
// VERIFIES 0x5EF270
// VERIFIES 0x5F34D0
// VERIFIES 0x5F1EC0
// VERIFIES 0x5F3400
// VERIFIES 0x5F3420
// VERIFIES 0x5F34A0
#include "fakes.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "ipx/nullmodemdialogs.h"
#include "object/objectclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "serial/winmodemclass.h"
#include "spotlight/spotlightclass.h"
#include "text/stringtable.h"
#include "types/objecttypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>

// The exit routines run the vectors' destructors.
static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<ObjectTypeClass *>>,
	"ObjectTypeClass::Array has a destructor for its exit routine");
static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<SpotlightClass *>>,
	"SpotlightClass::Array has a destructor for its exit routine");

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// An object (ObjectClass's only pure slot is WhatAmI).
struct Thing : ObjectClass
{
	Thing(int x, int y)
	{
		Location = CoordStruct{x, y, 99};
	}
	AbstractType WhatAmI() const override
	{
		return AbstractType::None;
	}
};

void Test_Bounding_Rect()
{
	DynamicVectorClass<ObjectClass *> objects;
	RectangleStruct box{-1, -1, -1, -1};
	Check("box: none, all zero", ObjectClass::BoundingRect(&box, objects) == &box
		&& box.X == 0 && box.Y == 0 && box.Width == 0 && box.Height == 0);
	// Never deleted (objects start in limbo; nothing else is needed).
	objects.AddItem(new Thing(10, 20));
	objects.AddItem(new Thing(5, 30));
	objects.AddItem(new Thing(15, 10));
	ObjectClass::BoundingRect(&box, objects);
	Check("box: three points", box.X == 5 && box.Y == 10 && box.Width == 10 && box.Height == 20);
	DynamicVectorClass<ObjectClass *> one;
	one.AddItem(objects.Items[1]);
	ObjectClass::BoundingRect(&box, one);
	Check("box: one point, no size", box.X == 5 && box.Y == 30 && box.Width == 0 && box.Height == 0);
}

void Test_Types()
{
	static RulesClass rules; // type destructors need it
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const overlays = OverlayTypeClass::Array.Count;
	int const objects = ObjectTypeClass::Array.Count;
	OverlayTypeClass * const first = new OverlayTypeClass("W26AFIND");
	OverlayTypeClass * const second = new OverlayTypeClass("W26ASECOND");
	Check("find: by ID without case", ObjectTypeClass::Find("w26afind") == first
		&& ObjectTypeClass::Find("W26ASecond") == second);
	Check("find: none, null", ObjectTypeClass::Find("W26ANONE") == nullptr);

	// The loading constructor's body clears Image.
	second->Image = reinterpret_cast<decltype(second->Image)>(&rules);
	second->ConstructNoInit();
	Check("noinit: Image cleared", second->Image == nullptr);

	// The plain destructor (with the deleting one's body): out of both
	// lists.
	delete first;
	Check("dtor: out of the lists", OverlayTypeClass::Array.Count == overlays + 1
		&& ObjectTypeClass::Array.Count == objects + 1 && ObjectTypeClass::Find("W26AFIND") == nullptr
		&& OverlayTypeClass::Array.Items[overlays] == second);
	delete second;
	Check("dtor: all gone", OverlayTypeClass::Array.Count == overlays && ObjectTypeClass::Array.Count == objects);

	bool const savedActive = Game::IsActive;
	Game::IsActive = false; // no Limbo
	int const before = OverlayClass::Array.Count;
	OverlayClass * const overlay = new OverlayClass;
	OverlayClass * const other = new OverlayClass;
	OverlayClass::Array.AddItem(overlay);
	OverlayClass::Array.AddItem(other);
	delete overlay;
	Check("overlay dtor: out of Array, the other moved down", OverlayClass::Array.Count == before + 1
		&& OverlayClass::Array.Items[before] == other);
	delete other;
	Check("overlay dtor: all gone", OverlayClass::Array.Count == before);
	Game::IsActive = savedActive;
	RulesClass::Instance = savedRules;
}

void Test_Hotkeys()
{
	struct Case
	{
		unsigned short Word;
		unsigned short Key;
	};
	Case const toKey[] = {
		{0x0041, 0x041}, {0x0441, 0x441}, {0x0241, 0x241}, {0x0141, 0x141}, {0x0741, 0x741},
		{0x0841, 0x000}, {0x0F41, 0x000}, {0xF041, 0x041},
	};
	for (Case const & c : toKey) {
		Check(("game key of " + std::to_string(c.Word)).c_str(), GameOptionsClass::Game_Key(c.Word) == c.Key);
	}
	Case const toWord[] = {
		{0x041, 0x041}, {0x441, 0x441}, {0x241, 0x241}, {0x141, 0x141}, {0x1041, 0x841}, {0x1741, 0xF41},
		{0x841, 0x041}, {0x2041, 0x041},
	};
	for (Case const & c : toWord) {
		Check(("hot key word of " + std::to_string(c.Word)).c_str(), GameOptionsClass::Hotkey_Word(c.Word) == c.Key);
	}

	GameOptionsClass options;
	options.SoundVolume = 0.5f;
	Check("volume: half of 100", options.Scale_By_Sound_Volume(100) == 50);
	options.SoundVolume = 0.7f; // 0.699999988...: truncated
	Check("volume: 0.7 of 10 truncated", options.Scale_By_Sound_Volume(10) == 6);
	options.SoundVolume = 0.3f; // 0.300000011...
	Check("volume: 0.3 of 10", options.Scale_By_Sound_Volume(10) == 3);
	Check("volume: negative, toward zero", options.Scale_By_Sound_Volume(-10) == -3);
}

// The serial port object: slot 7 and slot 9 recorded.
struct Port : WinModemClass
{
	int Send_Command_To_Modem(char const * command, char terminator, char * buffer, int length, int delay,
		int retries, int lineDelay) override
	{
		Command = command;
		Terminator = terminator;
		Buffer = buffer;
		Length = length;
		Delay = delay;
		Retries = retries;
		LineDelay = lineDelay;
		return 77;
	}
	void Set_Abort_Function(int (*abort)()) override
	{
		++AbortSets;
		Abort = abort;
	}
	std::string Command;
	char Terminator = 0;
	char * Buffer = nullptr;
	int Length = 0;
	int Delay = 0;
	int Retries = 0;
	int LineDelay = 0;
	int AbortSets = 0;
	int (*Abort)() = nullptr;
};

void Test_Modem()
{
	Check("stub: 0x18", NullModemConnClass::Always_0x18() == 0x18);

	struct Number
	{
		char const * Text;
		int Value;
	};
	Number const numbers[] = {
		{"123", 123}, {"", 0}, {"007", 7}, {"12a", -1}, {"-5", -1}, {" 5", -1}, {"\x7F", -1},
	};
	for (Number const & n : numbers) {
		Check((std::string("number ") + n.Text).c_str(), NullModemClass::Verify_And_Convert_To_Int(n.Text) == n.Value);
	}

	{
		NullModemClass modem;
		Check("receive: no connection, 0", modem.Num_Receive() == 0);
		NullModemConnClass * const connection = new NullModemConnClass(4, 4, 0x40, 0x1234);
		connection->Queue->ReceiveQueued = 3;
		modem.Connection = connection;
		Check("receive: the queue's count", modem.Num_Receive() == 3);
		modem.Connection = nullptr;
		delete connection;
	}

	Port port;
	WinModemClass::Instance = &port;
	NullModemDialogs::Cancelled = true;
	NullModemDialogs::Set_Abort();
	Check("abort set", port.AbortSets == 1 && port.Abort == &NullModemDialogs::Abort && !NullModemDialogs::Cancelled);
	NullModemDialogs::Cancelled = true;
	NullModemDialogs::Clear_Abort();
	Check("abort cleared", port.AbortSets == 2 && port.Abort == nullptr && !NullModemDialogs::Cancelled);

	char buffer[16] = {};
	int const answer = NullModemClass::Send_Modem_Command("ATZ", '\r', buffer, 16, 300, 2);
	Check("command: forwarded with -1", answer == 77 && port.Command == "ATZ" && port.Terminator == '\r'
		&& port.Buffer == buffer && port.Length == 16 && port.Delay == 300 && port.Retries == 2
		&& port.LineDelay == -1);
	WinModemClass::Instance = nullptr;
}

} // namespace

int main()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Test_Bounding_Rect();
	Test_Types();
	Test_Hotkeys();
	Test_Modem();
	if (failures == 0) {
		std::printf("w26a13_objects: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
