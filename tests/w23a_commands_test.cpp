// VERIFIES 0x532150
// VERIFIES 0x533D20
// VERIFIES 0x538780
// VERIFIES 0x5387D0
// VERIFIES 0x538B80
// VERIFIES 0x536290
// VERIFIES 0x536580
// VERIFIES 0x5362B0
// VERIFIES 0x5362D0
// VERIFIES 0x536300
// VERIFIES 0x536320
// VERIFIES 0x536350
// VERIFIES 0x537B40
// VERIFIES 0x538440
// VERIFIES 0x537B50
// VERIFIES 0x537B60
// VERIFIES 0x537B80
// VERIFIES 0x537BA0
// VERIFIES 0x537BC0
//
// Wave 23a (foundation): the command list made at start-up and its hot
// keys (Game::Init_Commands, Load_Keyboard_Settings, with the list's and
// the key table's own copies of AddItem, Add_Index and
// Increase_Table_Size), and the two commands converted with it, the taunts
// and the screen capture. Expected values by hand from the disassembly.
//
// KEYBOARDMD.INI and the SCRN files are written into this test's own
// directory (w23a_commands.d). The taunt goes out through the world of the
// chat test (tests/w18a_chat_test.cpp): three houses of a multiplayer
// country (me, you, them), the first node this computer's, a global
// channel recording what it is asked to send and two connections named
// like the other houses. The screen capture copies between two counted
// DSurfaces; its picture writer (Write_PCX_File 0x7B05C0, converted in
// wave 23b) writes the file, whose header is read back.
#include "command/commands.h"
#include "convert/bytepalette.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/wwmouseclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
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

void WriteText(char const * name, char const * text)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

// ---- the command list -------------------------------------------------

void Forget_Commands()
{
	for (int i = 0; i < CommandClass::Array.Count; ++i) {
		delete CommandClass::Array.Items[i];
	}
	CommandClass::Array.Clear();
	CommandClass::Hotkeys.Clear();
}

template<class T>
bool Is(int index)
{
	return index < CommandClass::Array.Count && dynamic_cast<T *>(CommandClass::Array.Items[index]) != nullptr;
}

template<class T>
bool Bound(int key)
{
	return CommandClass::Hotkeys.Is_Present(key) && dynamic_cast<T *>(CommandClass::Hotkeys[key]) != nullptr;
}

void TestList()
{
	// Without KEYBOARDMD.INI: the commands, then the three fixed keys.
	std::remove("KEYBOARDMD.INI");
	Unsorted::EnableMPDebug = false;
	Game::Init_Commands();
	Check("list: 35 + 40 + 8 + 4 commands", CommandClass::Array.Count == 87);
	Check("list: the first ones", Is<FollowCommandClass>(0) && Is<View1CommandClass>(1) && Is<View4CommandClass>(4)
		&& Is<SetView1CommandClass>(5) && Is<SetView4CommandClass>(8) && Is<OptionsCommandClass>(9)
		&& Is<SidebarUpCommandClass>(10) && Is<SidebarDownCommandClass>(11) && Is<CenterREventCommandClass>(12)
		&& Is<BeaconPlacementCommandClass>(13) && Is<ToggleSellCommandClass>(14) && Is<ToggleRepairCommandClass>(15)
		&& Is<AllianceCommandClass>(16) && Is<CenterBaseCommandClass>(17) && Is<CenterViewCommandClass>(18)
		&& Is<ScatterCommandClass>(19) && Is<GuardCommandClass>(20) && Is<StopCommandClass>(21)
		&& Is<AllToCheerCommandClass>(22) && Is<DeployCommandClass>(23) && Is<PrevObjectCommandClass>(24)
		&& Is<NextObjectCommandClass>(25) && Is<PlanningModeCommandClass>(26) && Is<CombatantSelectCommandClass>(27)
		&& Is<TypeSelectCommandClass>(28) && Is<HealthNavCommandClass>(29) && Is<VeterancyNavCommandClass>(30)
		&& Is<SetStructureTabCommandClass>(31) && Is<SetDefenseTabCommandClass>(32)
		&& Is<SetUnitTabCommandClass>(33) && Is<SetInfantryTabCommandClass>(34));
	bool teams = true;
	for (int team = 1; team <= 10; ++team) {
		auto const * const create = dynamic_cast<CreateTeamCommandClass *>(CommandClass::Array.Items[34 + team]);
		auto const * const select = dynamic_cast<SelectTeamCommandClass *>(CommandClass::Array.Items[44 + team]);
		auto const * const add = dynamic_cast<AddTeamCommandClass *>(CommandClass::Array.Items[54 + team]);
		auto const * const center = dynamic_cast<CenterTeamCommandClass *>(CommandClass::Array.Items[64 + team]);
		teams = teams && create != nullptr && create->Number == team && select != nullptr && select->Number == team
			&& add != nullptr && add->Number == team && center != nullptr && center->Number == team;
	}
	Check("list: the teams 1 to 10, four kinds", teams);
	bool taunts = true;
	for (int taunt = 1; taunt <= 8; ++taunt) {
		auto const * const command = dynamic_cast<TauntCommandClass *>(CommandClass::Array.Items[74 + taunt]);
		taunts = taunts && command != nullptr && command->Number == taunt;
	}
	Check("list: the taunts 1 to 8", taunts);
	Check("list: the last four", Is<ScreenCaptureCommandClass>(83) && Is<PageUserCommandClass>(84)
		&& Is<CursorPositionCommandClass>(85) && Is<DeleteCommandClass>(86));
	Check("keys: only the three fixed ones", CommandClass::Hotkeys.Count() == 3 && Bound<DeleteCommandClass>(0x2E)
		&& Bound<OptionsCommandClass>(0x1B) && Bound<CenterREventCommandClass>(0x20));
	Check("keys: no file, false, the table kept", !Game::Load_Keyboard_Settings()
		&& CommandClass::Hotkeys.Count() == 3);
	Forget_Commands();

	// The debug commands first.
	Unsorted::EnableMPDebug = true;
	Game::Init_Commands();
	Check("debug: two more, first", CommandClass::Array.Count == 89 && Is<MultiplayerDebugCommandClass>(0)
		&& Is<MultiplayerSyncCommandClass>(1) && Is<FollowCommandClass>(2) && Is<DeleteCommandClass>(88));
	Forget_Commands();
	Unsorted::EnableMPDebug = false;

	// The file's keys: by INI name with case, 0 and unknown names bind
	// nothing; Space's binding (StopObject) gives way to the radar event; the
	// Delete command keeps its own key besides 0x2E.
	WriteText("KEYBOARDMD.INI",
		"[Hotkey]\nFollow=70\nTaunt_3=4147\nStopObject=32\nTeamCreate_1=0\nNobody=5\ndeployobject=72\nDelete=68\n");
	Game::Init_Commands();
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys;
	Check("file: six keys", keys.Count() == 6);
	Check("file: the file's", Bound<FollowCommandClass>(70) && Bound<TauntCommandClass>(4147)
		&& dynamic_cast<TauntCommandClass *>(keys[4147])->Number == 3 && Bound<DeleteCommandClass>(68));
	Check("file: the fixed ones", Bound<DeleteCommandClass>(0x2E) && Bound<OptionsCommandClass>(0x1B)
		&& Bound<CenterREventCommandClass>(0x20));
	Check("file: nothing for 0, unknown names or another case", !keys.Is_Present(0) && !keys.Is_Present(5)
		&& !keys.Is_Present(72));

	// Read again: the table starts over (the fixed keys go, the file's
	// come back).
	Check("file: read again, true", Game::Load_Keyboard_Settings() && keys.Count() == 4
		&& Bound<StopCommandClass>(32) && !keys.Is_Present(0x1B));

	// The table's growth: from 10 pairs by its own size.
	keys.Clear();
	CommandClass * const some = CommandClass::Array.Items[0];
	bool added = true;
	for (int key = 1; key <= 21; ++key) {
		added = added && keys.Add_Index(key, some);
	}
	Check("table: 10, 20, 40 pairs", added && keys.Count() == 21 && keys.IndexSize == 40 && !keys.IsSorted);
	Forget_Commands();
	std::remove("KEYBOARDMD.INI");

	// The list's growth: full storage of its own grows by the increment;
	// borrowed storage does not.
	DynamicVectorClass<CommandClass *> list(0, nullptr);
	CommandClass * held[2] = {};
	list.Items = held;
	list.Capacity = 2;
	list.IsAllocated = false;
	list.CapacityIncrement = 10;
	Check("vector: into borrowed room", list.AddItem(some) && list.AddItem(some) && list.Count == 2);
	Check("vector: borrowed and full, refused", !list.AddItem(some) && list.Count == 2);
	list.Items = nullptr;
	list.Capacity = 0;
	list.Count = 0;
	Check("vector: none yet, grows by 10", list.AddItem(nullptr) && list.Capacity == 10 && list.Count == 1
		&& list.Items[0] == nullptr);
}

// ---- the names --------------------------------------------------------

void Load_Strings()
{
	// Sorted as the table's search wants.
	static char const * const labels[2] = {"TXT_TAUNT_DESC", "TXT_TAUNT_NUMBER"};
	static char16_t const * const texts[2] = {u"Play taunt %d", u"Taunt %d"};
	StringTable::Labels = new CSFLabel[2]{};
	StringTable::Values = new WideChar *[2];
	StringTable::ExtraValues = new char *[2];
	for (int i = 0; i < 2; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::IsLoaded = true;
}

bool Equal(WideChar const * text, char16_t const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

// The text the table gives `label` (a "missing" text for the labels not
// loaded).
bool Same(WideChar const * text, char const * label)
{
	WideChar const * const expected = StringTable::LoadString(label, nullptr, "", 0);
	return expected != nullptr && Equal(text, expected);
}

bool BaseSlots(CommandClass const & command)
{
	return !command.PreventCombinationOverride(0) && command.ExtraTriggerCondition(0)
		&& !command.ExtraTriggerCondition(0x800) && !command.CheckLoop55E020(0);
}

void TestNames()
{
	Load_Strings();
	TauntCommandClass taunt(3);
	CommandClass const & base = taunt;
	Check("taunt: the number", taunt.Number == 3);
	Check("taunt: name", std::strcmp(base.GetName(), "Taunt_3") == 0);
	Check("taunt: UI name", Equal(base.GetUIName(), u"Taunt 3"));
	Check("taunt: category", Same(base.GetUICategory(), "TXT_TAUNT"));
	Check("taunt: description", Equal(base.GetUIDescription(), u"Play taunt 3"));
	Check("taunt: CommandClass's slots", BaseSlots(base));
	// The team commands' buffers.
	CreateTeamCommandClass team(4);
	char const * const tauntName = base.GetName();
	Check("taunt: the shared name buffer", tauntName == team.GetName() && std::strcmp(tauntName, "TeamCreate_4") == 0);
	WideChar const * const tauntText = base.GetUIName();
	Check("taunt: the shared text buffer", tauntText == team.GetUIName());
	CommandClass * const made = new TauntCommandClass(1);
	delete made;

	ScreenCaptureCommandClass capture;
	CommandClass const & captureBase = capture;
	Check("capture: name", std::strcmp(captureBase.GetName(), "ScreenCapture") == 0);
	Check("capture: texts", Same(captureBase.GetUIName(), "TXT_SCRNCAP")
		&& Same(captureBase.GetUICategory(), "TXT_INTERFACE") && Same(captureBase.GetUIDescription(), "TXT_SCRNCAP_DESC"));
	Check("capture: CommandClass's slots", BaseSlots(captureBase));
	CommandClass * const another = new ScreenCaptureCommandClass;
	delete another;
}

// ---- the taunt --------------------------------------------------------

struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass const * Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), address, ack_req});
		return 1;
	}
	std::vector<Sent> Packets;
};

HouseTypeClass * Country = nullptr;
HouseClass * Houses[3] = {};
NodeNameType Nodes[3]{};
IPXAddressClass Addresses[2];
Channel * Global = nullptr;

void Name(WideChar * to, char16_t const * text)
{
	for (int c = 0;; ++c) {
		to[c] = static_cast<WideChar>(text[c]);
		if (text[c] == 0) {
			break;
		}
	}
}

void Make_World()
{
	Country = new HouseTypeClass; // kept: its destructor would need the rules' lists
	Country->Multiplay = true;
	char16_t const * const names[3] = {u"me", u"you", u"them"};
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // kept, as the executable's houses
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = Country;
		Name(Houses[i]->UIName, names[i]);
		Name(Nodes[i].Name, names[i]);
		Nodes[i].HouseIndex = i;
		Nodes[i].Address[4] = static_cast<unsigned char>(0x10 + i);
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	Nodes[0].Country = 0x12; // only its low four bits travel
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];
	SessionClass::Instance.PlayerColor = 3;

	IPXManagerClass & ipx = IPXManagerClass::Instance;
	Global = new Channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = Global;
	for (int i = 0; i < 2; ++i) {
		unsigned char net[4] = {0, 0, 0, static_cast<unsigned char>(i + 1)};
		unsigned char node[6] = {1, 2, 3, 4, 5, static_cast<unsigned char>(0x20 + i)};
		Addresses[i].Set(net, node, 0);
		ipx.Connection[i] = new IPXConnClass(1, 1, 8, 1, &Addresses[i], i + 1, names[i + 1], 0);
	}
	ipx.NumConnections = 2;
	Name(Game::NetworkText, u"ab");
}

unsigned clockNow = 0;
unsigned Clock() { return clockNow; }

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

void TestTaunt()
{
	Make_World();
	SessionClass & session = SessionClass::Instance;
	TimeGetTimeHandler = Clock;
	TauntCommandClass const taunt(3);
	TauntCommandClass::LastTime = 0xFFFFFFFFu;
	session.ChatRecipients[1] = true;
	session.ChatRecipients[2] = false;

	// Not a network game; a LAN game without taunts: nothing.
	session.GameMode = 1;
	session.LANTaunts = true;
	clockNow = 10000;
	taunt.Execute(0);
	Check("taunt: not a network game", Global->Packets.empty() && TauntCommandClass::LastTime == 0xFFFFFFFFu);
	session.GameMode = 3;
	session.LANTaunts = false;
	session.WOLTaunts = true;
	taunt.Execute(0);
	Check("taunt: LAN taunts off", Global->Packets.empty() && TauntCommandClass::LastTime == 0xFFFFFFFFu);
	session.MultiplayerObserver = 1;
	session.LANTaunts = true;
	taunt.Execute(0);
	Check("taunt: an observer", Global->Packets.empty());
	session.MultiplayerObserver = 0;

	// Sent to "you" (the chosen recipient) only.
	taunt.Execute(0);
	Check("taunt: one packet to you, acknowledged", Global->Packets.size() == 1
		&& Global->Packets[0].Address == &IPXManagerClass::Instance.Connection[0]->Address
		&& Global->Packets[0].Ack == 1 && TauntCommandClass::LastTime == 10000);
	if (Global->Packets.size() == 1) {
		std::vector<unsigned char> const & bytes = Global->Packets[0].Bytes;
		unsigned crc = 0;
		std::memcpy(&crc, bytes.data() + 0x35, 4);
		// The bytes past the fields are the stack's in the executable; FIX
		// TauntPacketZeroed zeroes them.
		bool rest = true;
		if constexpr (Fixes::Enabled) {
			for (std::size_t i = 0x39; i < bytes.size(); ++i) {
				rest = rest && bytes[i] == 0;
			}
		}
		Check("taunt: the packet", bytes.size() == 0x1C7 && Word(bytes, 0) == 0x1D
			&& std::strcmp(reinterpret_cast<char const *>(bytes.data() + 4), "me") == 0 && bytes[0x2F] == 0
			&& bytes[0x30] == 0x23 && Word(bytes, 0x31) == 3 && crc == Game::Name_CRC(Game::NetworkText) && rest);
	}

	// At most once in 5,000 ms.
	Global->Packets.clear();
	clockNow = 15000;
	taunt.Execute(0);
	Check("taunt: 5,000 ms later, too soon", Global->Packets.empty() && TauntCommandClass::LastTime == 10000);
	clockNow = 15001;
	taunt.Execute(0);
	Check("taunt: 5,001 ms later", Global->Packets.size() == 1 && TauntCommandClass::LastTime == 15001);

	// An Internet game through the route server: no channel known (-1,
	// all bits), one packet to the first node.
	Global->Packets.clear();
	session.GameMode = 4;
	session.WOLTaunts = true;
	session.ChatRecipients[2] = true;
	Game::Network::UseRouteServer = true;
	clockNow = 30000;
	taunt.Execute(0);
	Check("taunt: route server, one packet to the first node", Global->Packets.size() == 1
		&& Global->Packets[0].Address == reinterpret_cast<IPXAddressClass const *>(Nodes[0].Address)
		&& Global->Packets[0].Bytes[0x2F] == 0xFF);
	Game::Network::UseRouteServer = false;

	// Without the route server: one to each chosen house's connection.
	Global->Packets.clear();
	clockNow = 40000;
	taunt.Execute(0);
	Check("taunt: to you and them", Global->Packets.size() == 2
		&& Global->Packets[0].Address == &IPXManagerClass::Instance.Connection[0]->Address
		&& Global->Packets[1].Address == &IPXManagerClass::Instance.Connection[1]->Address);

	TimeGetTimeHandler = nullptr;
	session.GameMode = 0;
}

// ---- the screen capture -----------------------------------------------

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool Transparent;
};

struct CountedSurface : DSurface
{
	CountedSurface(int width, int height)
		: Pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 2)
	{
		Width = width;
		Height = height;
	}
	// The picture's lines (Write_PCX_File locks each one and reads it
	// unchecked, as the executable does; a DSurface with no DirectDraw
	// surface has no lines): a zeroed block of two bytes a pixel.
	void * Lock(int x, int y) override
	{
		int const bytes = GetBytesPerPixel() == 2 ? 2 : 1;
		return Pixels.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(Width) + static_cast<std::size_t>(x)) * bytes;
	}
	bool Unlock() override { return true; }
	std::vector<unsigned char> Pixels;
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override
	{
		(void)unknown2;
		Copies.push_back(Copy{*toRect, source, *fromRect, transparent});
		return true;
	}
	std::vector<Copy> Copies;
};

struct CountingMouse : WWMouseClass
{
	void HideCursor() override { Order += "h"; }
	void ShowCursor() override { Order += "s"; }
	std::string Order;
};

int turns = 0;
int failTurn = 0;

int Client(void * window, LTRBStruct * rect)
{
	(void)window;
	*rect = LTRBStruct{0, 0, 639, 479};
	return 1;
}

int ToScreen(void * window, Point2D * point)
{
	(void)window;
	++turns;
	if (turns == failTurn) {
		return 0;
	}
	point->X += 100;
	point->Y += 50;
	return 1;
}

bool Same_Rect(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

void TestCapture()
{
	for (char const * name : {"SCRN0000.pcx", "SCRN0001.pcx", "SCRN0002.pcx", "SCRN0003.pcx"}) {
		std::remove(name); // a run that stopped half way
	}
	CountedSurface hidden(600, 400);
	CountedSurface primary(800, 600);
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Hidden = &hidden;
	DSurface::Primary = &primary;
	CountingMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	// The pictures written (Write_PCX_File): the files' first bytes.
	auto const written = [](char const * name, int & width, int & height) {
		unsigned char header[0x80] = {};
		FILE * const file = std::fopen(name, "rb");
		if (file == nullptr) {
			return false;
		}
		std::size_t const got = std::fread(header, 1, sizeof header, file);
		std::fclose(file);
		width = (header[8] | header[9] << 8) + 1;
		height = (header[10] | header[11] << 8) + 1;
		return got == sizeof header && header[0] == 10 && header[1] == 5 && header[2] == 1 && header[3] == 8;
	};
	int width = 0;
	int height = 0;
	ScreenCaptureCommandClass const capture;

	// No client rectangle: nothing.
	capture.Execute(0);
	Check("capture: no client rectangle", hidden.Copies.empty() && mouse.Order.empty()
		&& !written("SCRN0000.pcx", width, height));

	// The far corner cannot be turned: nothing.
	Platform::ClientRectHandler = Client;
	Platform::ClientToScreenHandler = ToScreen;
	turns = 0;
	failTurn = 2;
	capture.Execute(0);
	Check("capture: a corner fails", turns == 2 && hidden.Copies.empty() && !written("SCRN0000.pcx", width, height));

	// Two pictures there already: the third name.
	WriteText("SCRN0000.pcx", "x");
	WriteText("SCRN0001.pcx", "x");
	turns = 0;
	failTurn = 0;
	capture.Execute(0);
	Check("capture: the copy into the whole hidden surface", hidden.Copies.size() == 1
		&& Same_Rect(hidden.Copies[0].To, 0, 0, 600, 400) && hidden.Copies[0].Source == &primary
		&& !hidden.Copies[0].Transparent);
	// From the client's corner on the screen, 640 x 480 cut to 600 x 400.
	Check("capture: from the client's corner, cut", hidden.Copies.size() == 1
		&& Same_Rect(hidden.Copies[0].From, 100, 50, 600, 400));
	Check("capture: the cursor hidden around the copy", mouse.Order == "hs");
	Check("capture: SCRN0002.pcx of the hidden surface", written("SCRN0002.pcx", width, height) && width == 600
		&& height == 400 && !written("SCRN0003.pcx", width, height));

	// A hidden surface larger than the client: the client's size plus one.
	CountedSurface large(1024, 768);
	DSurface::Hidden = &large;
	turns = 0;
	capture.Execute(0);
	Check("capture: the client plus one", large.Copies.size() == 1 && Same_Rect(large.Copies[0].From, 100, 50, 640, 480)
		&& Same_Rect(large.Copies[0].To, 0, 0, 1024, 768));
	Check("capture: SCRN0003.pcx of the larger surface", written("SCRN0003.pcx", width, height) && width == 1024
		&& height == 768);

	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	WWMouseClass::Instance = savedMouse;
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	for (char const * name : {"SCRN0000.pcx", "SCRN0001.pcx", "SCRN0002.pcx", "SCRN0003.pcx"}) {
		std::remove(name);
	}
}

} // namespace

int main()
{
	mkdir("w23a_commands.d", 0755);
	if (chdir("w23a_commands.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	TestList();
	TestNames();
	TestTaunt();
	TestCapture();
	if (chdir("..") != 0) {
		++failures;
	}
	if (failures == 0) {
		std::printf("w23a_commands: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
