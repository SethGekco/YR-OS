// HouseClass::AcceptDefeat (wave 18b, middle range) on the wave 10a world
// in a multiplayer game (mode 3): three houses of one country in
// HouseClass::Array, "alpha" (ArrayIndex 0, the human player at this
// computer), "beta" and "gamma" (1 and 2, computer houses), not allied
// unless a case says so. Expected values by hand from the disassembly.
// The diplomacy dialog's refresh (0x658640, converted in wave 18b) is
// seen by the controls it asks the dialog for.
//
// Not covered: the thumb bar (closed and reopened through TabClass, whose
// buttons need the sidebar's art), the vehicles that go with the
// scenario's 0x800 flag, and the radar (already available here), the
// beacons and the planning mode, which have nothing to undo.
// VERIFIES 0x4FC0B0
#include "w10a_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "color/colorscheme.h"
#include "housetype/housetypeclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "ui/ui.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseTypeClass * Country = nullptr;
HouseTypeClass * Passive = nullptr;
HouseClass * houses[3] = {};
#define alpha (houses[0])
#define beta (houses[1])
#define gamma (houses[2])

// A surface that records its fills (DSurface::Hidden).
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	std::vector<unsigned> Fills;
};

Recorder hidden;

// The controls asked of a dialog (Platform::Get_Dialog_Item).
struct DialogAsk
{
	void * Dialog;
	int Id;
};
std::vector<DialogAsk> DialogAsks;

// A game mode whose slots 1 and 2 answer as told.
struct Mode : MPGameModeClass
{
	Mode(bool first, bool second) : First(first), Second(second) {}
	bool vt_entry_04() override { return First; }
	bool vt_entry_08() override { return Second; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool First;
	bool Second;
};

// A font with a glyph for a .. z and the space, as tests/w18a_houseupdate_test.cpp.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {4, 0, 0, 0, 3, 0, 0, 0};
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// The string table: "TXT_PLAYER_DEFEATED" = "%s lost".
void Load_Strings()
{
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::Values = new WideChar *[1];
	StringTable::ExtraValues = new char *[1];
	std::strcpy(StringTable::Labels[0].Name, "TXT_PLAYER_DEFEATED");
	StringTable::Labels[0].NumValues = 1;
	StringTable::Labels[0].FirstValueIndex = 0;
	char16_t const text[] = u"%s lost";
	StringTable::Values[0] = new WideChar[sizeof text / sizeof text[0]];
	for (std::size_t c = 0; c < sizeof text / sizeof text[0]; ++c) {
		StringTable::Values[0][c] = text[c];
	}
	StringTable::ExtraValues[0] = nullptr;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
}

void Name(HouseClass & house, char16_t const * name)
{
	for (int i = 0;; ++i) {
		house.UIName[i] = name[i];
		if (name[i] == 0) {
			break;
		}
	}
}

int Lines()
{
	int count = 0;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		++count;
	}
	return count;
}

// The only line of the message list is `text` in colour scheme `color`.
bool OnlyLineIs(char16_t const * text, int color)
{
	if (Lines() != 1) {
		return false;
	}
	TextLabelClass const * const label = static_cast<TextLabelClass *>(MessageListClass::Instance.MessageList);
	for (int i = 0;; ++i) {
		if (label->Text[i] != text[i]) {
			return false;
		}
		if (text[i] == 0) {
			break;
		}
	}
	return label->ColorSchemeIndex == color;
}

void Clear_Messages()
{
	MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
}

// Every house alive, none allied, none won or lost; no observer; the
// scenario without flags; a plain mode-3 game.
void Fresh()
{
	for (HouseClass * house : houses) {
		house->Type = Country;
		house->Defeated = false;
		house->MapIsClear = false;
		house->IsWinner = house->IsLoser = house->IsGameOver = false;
		house->IsHumanPlayer = house == alpha;
		house->IsInPlayerControl = false;
		house->IsParanoid = false;
		house->Allies = 0;
		house->IQLevel2 = 0;
		house->OurFlagCarrier = nullptr;
		house->OurFlagCoords = CellStruct{0, 0};
		house->BorrowedTime.StartTime = -1;
		house->BorrowedTime.TimeLeft = 0;
	}
	alpha->Visionary = 1; // the shroud is not walked again
	HouseClass::Observer = nullptr;
	HouseClass::DefeatClosedThumb = false;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	session.MPGameMode = nullptr;
	session.SawCompletion = false;
	session.MultiplayerObserver = 0;
	session.PlayerColor = 3;
	for (bool & recipient : session.ChatRecipients) {
		recipient = false;
	}
	ScenarioClass::Instance->SpecialFlags = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	hidden.Fills.clear();
	Clear_Messages();
}

bool Ended()
{
	return SessionClass::Instance.SawCompletion;
}

void TestOpponent()
{
	// Beta gives up; alpha and gamma are enemies: the game goes on.
	Fresh();
	beta->AcceptDefeat();
	Check("opponent: defeated", beta->Defeated);
	Check("opponent: MapIsClear set", beta->MapIsClear);
	Check("opponent: the message in its colour scheme", OnlyLineIs(u"beta lost", 6));
	Check("opponent: the game goes on", !Ended() && !alpha->IsWinner && !alpha->IsLoser);
	Check("opponent: the player is no observer", SessionClass::Instance.MultiplayerObserver == 0 && hidden.Fills.empty());

	// The observer's house: no message.
	Fresh();
	HouseClass::Observer = beta;
	beta->AcceptDefeat();
	Check("opponent observer: MapIsClear, no message", beta->MapIsClear && Lines() == 0);

	// A passive country: neither, and it is not counted (gamma alone
	// against alpha keeps the game going either way).
	Fresh();
	beta->Type = Passive;
	beta->AcceptDefeat();
	Check("passive: defeated, no MapIsClear, no message", beta->Defeated && !beta->MapIsClear && Lines() == 0);

	// Gamma gone already: alpha is alone and wins.
	Fresh();
	gamma->Defeated = true;
	beta->AcceptDefeat();
	Check("last opponent: the game ends", Ended());
	Check("last opponent: the player wins", alpha->IsWinner && !alpha->IsLoser);

	// Alpha and gamma allied both ways: all remaining are allied.
	Fresh();
	alpha->Allies = 1u << 2;
	gamma->Allies = 1u << 0;
	beta->AcceptDefeat();
	Check("allied rest: the game ends, the player wins", Ended() && alpha->IsWinner);

	// One way only: the game goes on.
	Fresh();
	alpha->Allies = 1u << 2;
	beta->AcceptDefeat();
	Check("allied one way: the game goes on", !Ended() && !alpha->IsWinner);

	// The allied bit is taken modulo 32 (an index of 34 is bit 2).
	Fresh();
	gamma->ArrayIndex = 34;
	alpha->Allies = 1u << 2;
	gamma->Allies = 1u << 0;
	beta->AcceptDefeat();
	Check("index 34: bit 2, allied, the game ends", Ended() && alpha->IsWinner);
	gamma->ArrayIndex = 2;

	// Only computer houses left alive against each other: no human, so the
	// end is decided now; the player (defeated) loses.
	Fresh();
	alpha->Defeated = true;
	HouseClass * const extra = new HouseClass;
	extra->Type = Country;
	extra->ArrayIndex = 3;
	HouseClass * four[4] = {alpha, beta, gamma, extra};
	HouseClass::ArrayItems = four;
	HouseClass::ArrayCount = 4;
	beta->AcceptDefeat();
	Check("computers only: not complete, the player loses", !Ended() && alpha->IsLoser && !alpha->IsWinner);
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	delete extra;
}

void TestPlayer()
{
	// Alpha gives up against beta and gamma (enemies, no human left): the
	// player becomes an observer and loses.
	Fresh();
	alpha->AcceptDefeat();
	SessionClass const & session = SessionClass::Instance;
	Check("player: defeated, the shroud cleared", alpha->Defeated && alpha->MapIsClear);
	Check("player: an observer", session.MultiplayerObserver == 1 && HouseClass::MuteSWLaunches == 1);
	bool all = true;
	for (bool const recipient : session.ChatRecipients) {
		all = all && recipient;
	}
	Check("player: the chat to everyone", all);
	Check("player: the hidden surface filled with 0", hidden.Fills.size() == 1 && hidden.Fills[0] == 0);
	Check("player: the message in the player colour's scheme",
		OnlyLineIs(u"alpha lost", PlayerColorToColorScheme(3)));
	Check("player: the thumb bar was not open", !HouseClass::DefeatClosedThumb);
	Check("player: loses", alpha->IsLoser && !alpha->IsWinner && !Ended());

	// The observer: no message.
	Fresh();
	HouseClass::Observer = alpha;
	alpha->AcceptDefeat();
	Check("player observer: no message", Lines() == 0 && alpha->IsLoser);

	// The diplomacy dialog on top is refreshed (RadarClass::
	// Refresh_Diplomacy_Dialog, converted in wave 18b): seen by the
	// controls it asks the dialog for. The country is no multiplayer one,
	// so each row's name and kills (0x411 + row, 0x419 + row) are emptied:
	// rows 0, 1 and 2, then row 0 twice for the player's swap (alpha is
	// house 0).
	Fresh();
	int dialog = 0;
	UI::TopDialog = &dialog;
	UI::TopDialogValue = 0x73;
	DialogAsks.clear();
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = [](void * window, int id) -> void * {
		DialogAsks.push_back(DialogAsk{window, id});
		return nullptr;
	};
	alpha->AcceptDefeat();
	bool rows = DialogAsks.size() == 10;
	int const expected[10] = {0x411, 0x419, 0x412, 0x41A, 0x413, 0x41B, 0x411, 0x419, 0x411, 0x419};
	for (std::size_t i = 0; rows && i < 10; ++i) {
		rows = DialogAsks[i].Dialog == &dialog && DialogAsks[i].Id == expected[i];
	}
	Check("dialog 0x73: every row refreshed, the player's moved to row 0", rows);
	Fresh();
	UI::TopDialog = &dialog;
	UI::TopDialogValue = 0x72;
	DialogAsks.clear();
	alpha->AcceptDefeat();
	Check("dialog 0x72: not refreshed", alpha->Defeated && DialogAsks.empty());
	Platform::DialogItemHandler = savedItems;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
}

void TestCooperative()
{
	static Mode both(true, true);
	static Mode first(true, false);
	// Alpha gives up; beta (human) and gamma (computer) allied with each
	// other. All remaining are allied: the count of the living is taken
	// as 1 (two are alive) and in a cooperative mode a human left wins.
	Fresh();
	SessionClass::Instance.MPGameMode = &both;
	beta->IsHumanPlayer = true;
	beta->Allies = 1u << 2;
	gamma->Allies = 1u << 1;
	alpha->AcceptDefeat();
	Check("cooperative: complete, a human left, the player wins", Ended() && alpha->IsWinner && !alpha->IsLoser);

	// No human left: the allies lost.
	Fresh();
	SessionClass::Instance.MPGameMode = &both;
	beta->Allies = 1u << 2;
	gamma->Allies = 1u << 1;
	alpha->AcceptDefeat();
	Check("cooperative: no human left, the player loses", Ended() && alpha->IsLoser);

	// The passive countries count as human houses here.
	Fresh();
	SessionClass::Instance.MPGameMode = &both;
	gamma->Defeated = true;
	beta->Type = Passive;
	beta->IsHumanPlayer = true;
	alpha->AcceptDefeat();
	Check("cooperative: a passive human, the player wins", Ended() && alpha->IsWinner);

	// Slot 2 not answering: not cooperative.
	Fresh();
	SessionClass::Instance.MPGameMode = &first;
	beta->IsHumanPlayer = true;
	beta->Allies = 1u << 2;
	gamma->Allies = 1u << 1;
	alpha->AcceptDefeat();
	Check("not cooperative: the player loses", alpha->IsLoser);

	// Mode 4 is cooperative too; mode 5 is not.
	Fresh();
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.MPGameMode = &both;
	beta->IsHumanPlayer = true;
	beta->Allies = 1u << 2;
	gamma->Allies = 1u << 1;
	alpha->AcceptDefeat();
	Check("mode 4: the player wins", alpha->IsWinner);
	Fresh();
	SessionClass::Instance.GameMode = 5;
	SessionClass::Instance.MPGameMode = &both;
	beta->IsHumanPlayer = true;
	beta->Allies = 1u << 2;
	gamma->Allies = 1u << 1;
	alpha->AcceptDefeat();
	Check("mode 5: the player loses", alpha->IsLoser);
	Fresh();
}

void TestParanoid()
{
	// A computer house of the top IQ: the computer houses ally against the
	// humans (AllyAIHouses: the rules allow alliances).
	bool const savedAllies = world.Rules.AlliesAllowed;
	bool const savedParanoid = world.Rules.Paranoid;
	world.Rules.AlliesAllowed = true;
	world.Rules.Paranoid = true;
	Fresh();
	beta->IQLevel2 = world.Rules.MaxIQLevels;
	beta->AcceptDefeat();
	Check("top IQ: gamma paranoid", gamma->IsParanoid && !beta->IsParanoid && !alpha->IsParanoid);
	// Below the top IQ, without Paranoid, or in a campaign: nothing.
	Fresh();
	beta->IQLevel2 = world.Rules.MaxIQLevels - 1;
	beta->AcceptDefeat();
	Check("lower IQ: nobody paranoid", !gamma->IsParanoid);
	Fresh();
	world.Rules.Paranoid = false;
	beta->IQLevel2 = world.Rules.MaxIQLevels;
	beta->AcceptDefeat();
	Check("not Paranoid: nobody paranoid", !gamma->IsParanoid);
	world.Rules.Paranoid = true;
	// A human house of the top IQ: nothing.
	Fresh();
	alpha->IQLevel2 = world.Rules.MaxIQLevels;
	gamma->IQLevel2 = 0;
	HouseClass::CurrentPlayer = gamma; // alpha is not the player at this computer here
	alpha->AcceptDefeat();
	Check("human top IQ: nobody paranoid", !gamma->IsParanoid && !beta->IsParanoid);
	HouseClass::CurrentPlayer = alpha;
	world.Rules.AlliesAllowed = savedAllies;
	world.Rules.Paranoid = savedParanoid;
	Fresh();
}

void TestFlag()
{
	// Capture the flag: the flag's home cell (no unit holds it) loses its
	// overlay and is unset.
	Fresh();
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::CTFMode);
	CellClass & home = world.At(5, 5);
	unsigned const present = static_cast<unsigned>(CellFlag::FlagPresent);
	home.OverlayTypeIndex = 3;
	home.Flags |= present;
	beta->OurFlagCoords = CellStruct{5, 5};
	beta->AcceptDefeat();
	Check("flag: the home cell cleared", home.OverlayTypeIndex == -1 && beta->OurFlagCoords.X == 0
		&& beta->OurFlagCoords.Y == 0);
	Check("flag: taken off the cell", (home.Flags & present) == 0);
	// Without the flag bit: kept.
	Fresh();
	home.OverlayTypeIndex = 3;
	beta->OurFlagCoords = CellStruct{5, 5};
	home.Flags |= present;
	beta->AcceptDefeat();
	Check("no capture the flag: the home cell kept", home.OverlayTypeIndex == 3 && beta->OurFlagCoords.X == 5
		&& (home.Flags & present) != 0);
	home.OverlayTypeIndex = -1;
	home.Flags &= ~present;
	Fresh();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	Load_Strings();
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	RadarClass::Instance.IsAvailableNow = true;
	TabClass::Instance.ThumbActive = false;

	Country = new HouseTypeClass; // kept: the destructor would need the rules' lists
	Passive = new HouseTypeClass;
	Passive->MultiplayPassive = true;
	for (int i = 0; i < 3; ++i) {
		houses[i] = new HouseClass; // kept
		houses[i]->ArrayIndex = i;
		houses[i]->ColorSchemeIndex = 5 + i;
	}
	Name(*alpha, u"alpha");
	Name(*beta, u"beta");
	Name(*gamma, u"gamma");
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = alpha;

	TestOpponent();
	TestPlayer();
	TestCooperative();
	TestParanoid();
	TestFlag();

	Clear_Messages();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MultiplayerObserver = 0;
	DSurface::Hidden = savedHidden;
	BitFont::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
