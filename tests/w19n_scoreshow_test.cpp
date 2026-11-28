// The co-operative campaign's score screens, slot 1 (wave 19a, network
// pass): CampaignScoreClass::Show (the arguments kept, the score table
// made and sorted into the lines, the score art and the dialog frame
// around the dialog 0xBC6, an Internet game's routing turned off and on;
// then the loop: the accept button's answer word (this row marked or
// unmarked, 0x26 or 0x25 to the others, the host's start of the next
// mission: 0x34, the game mode's slot 26, the options), and the global
// channel's packets: ready, waiting, a player leaving (his row opened,
// his node freed, the chat line), the players going on (0x23), the start
// (0x34), the end (0x31), a chat line, the host's and a player's options,
// another product's packet, one the query answer takes) and
// CampaignEndScoreClass::Show (the lines sorted, the art loaded, the
// dialog 0xBC7 run, the art unloaded). The Win32 dialog calls go to
// recorders; the global channel is a stand-in that records what is sent
// and hands out scripted packets (closing the dialog when the script is
// done); the query answer (NetShare::Answer_Query 0x5DFE00) is real since
// wave 20b: it takes a game query (command 0) and answers it with command
// 1 when this computer's handle is its network name; every other command
// is left to the screen. The routing is looked at as the channel hands
// out each packet.
// The chat output (NetShare::Print_To_Chat_Output 0x5E2700, real since
// wave 20a, WOL pass) formats the line and adds it to the top dialog's
// control 0x53F: what that box is given (0x4CD between the redraw
// switches 0x49D, the colour 0x498) is logged as "<colour> <text>". The closing screen's modal run is
// real since wave 19a (UI::RunModalDialog, tests/w19a_modaldialog_test):
// its dialog answers as soon as it is brought to the front. The score art is
// real since wave 19a (OwnerDraw::LoadScoreArt and the rest, verified by
// tests/w19a_scoreart_test.cpp): the six palette files are written here
// with a tag per side (entry 0's red over 4: 10 + side for ?SCORE.PAL,
// 20 + side for MP?SCRN.PAL), and the art's loads and unloads are noted in
// the log as the changes of its state seen at the next step ("art 1",
// "end art 1", "unload end art", "unload art"; two seen at once are noted
// in that order, so the order between them is not checked). The string
// table has no
// labels, so a text reads "MISSING:'label'". Expected values by hand from
// the disassembly.
// VERIFIES 0x46FC00
// VERIFIES 0x471420
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "coopcamp/campscore.h"
#include "coopcamp/coopcampdialog.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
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

using V = std::vector<std::string>;
V Log;    // the steps around the dialog
V Texts;  // message 0x4B2 to the score lines' controls
V Prints; // the chat output
bool InListAdd = false; // between List_Add_Line's two 0x49D messages

// The score art's state as last noted: the side whose palette is loaded,
// -1 when not loaded.
int ScoreSide = -1;
int EndScoreSide = -1;

int SideOf(BytePalette const * palette, int base)
{
	return palette == nullptr ? -2 : palette->Entries[0].R / 4 - base;
}

// The art's changes since the last note, in the log.
void Settle()
{
	int const score = OwnerDraw::ScoreArtLoaded ? SideOf(OwnerDraw::ScorePalette, 10) : -1;
	int const end = OwnerDraw::EndScoreArtLoaded ? SideOf(OwnerDraw::EndScorePalette, 20) : -1;
	if (score != -1 && ScoreSide == -1) {
		Log.push_back("art " + std::to_string(score));
	}
	if (end != -1 && EndScoreSide == -1) {
		Log.push_back("end art " + std::to_string(end));
	}
	if (end == -1 && EndScoreSide != -1) {
		Log.push_back("unload end art");
	}
	if (score == -1 && ScoreSide != -1) {
		Log.push_back("unload art");
	}
	ScoreSide = score;
	EndScoreSide = end;
}

void Note(std::string const & step)
{
	Settle();
	Log.push_back(step);
}

V const & Logged()
{
	Settle();
	return Log;
}

std::string Narrow(WideChar const * text)
{
	if (text == nullptr) {
		return "-";
	}
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "0x%X", value);
	return text;
}

void Name(WideChar * out, char16_t const * text)
{
	int i = 0;
	for (; text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// The hidden surface: logs the dialog frame's clear.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override
	{
		Note("frame");
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

char dialogTemplate = 0;
char dialogWindow = 0;
char gameWindow = 0;
bool templateMissing = false;
bool endDialog = false; // the dialog made is the closing screen's
int MovieStarts = 0;    // message 0x4E3 (UI::StartDialogMovie)
int * Answer = nullptr;
std::vector<std::pair<int, int>> Enabled; // control id, enable

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

// One packet the channel hands out (none when Bytes is empty), with what
// happens first (the dialog procedure's or the button's work).
struct Step
{
	std::vector<unsigned char> Bytes;
	std::function<void()> Before;
	unsigned short Product = 0xAA04;
};

template<typename T>
std::vector<unsigned char> Bytes(T const & packet)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&packet);
	return std::vector<unsigned char>(bytes, bytes + sizeof(packet));
}

std::vector<unsigned char> Packet(int command, char const * name)
{
	GlobalPacketType packet{};
	packet.Command = command;
	std::strcpy(packet.Name, name);
	return Bytes(packet);
}

struct Sent
{
	int Command;
	int Length;
	std::string Name;
	unsigned char Node;
};

bool RouteSeen = true; // the routing as each packet was handed out (and'ed)

// The global channel: records the sends, hands out the script; with the
// script done it closes the dialog (the answer word 7) and has nothing.
struct Channel : IPXGlobalConnClass
{
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int, unsigned short, int) override
	{
		Sent sent{};
		std::memcpy(&sent.Command, buf, 4);
		sent.Length = buflen;
		char const * const name = static_cast<char const *>(buf) + 4;
		sent.Name.assign(name, strnlen(name, 43));
		sent.Node = address->NodeAddress[0];
		Sends.push_back(sent);
		return 1;
	}
	int Get_Packet(void * buf, int * buflen, IPXAddressClass *, unsigned short * productid) override
	{
		++Asks;
		if (Script.empty()) {
			if (Answer != nullptr) {
				*Answer = 7;
			}
			return 0;
		}
		Step const step = Script.front();
		Script.erase(Script.begin());
		if (step.Before) {
			step.Before();
		}
		if (step.Bytes.empty()) {
			return 0;
		}
		RouteSeen = RouteSeen && unknown_C8;
		std::memcpy(buf, step.Bytes.data(), step.Bytes.size());
		*buflen = static_cast<int>(step.Bytes.size());
		*productid = step.Product;
		return 1;
	}
	std::vector<Sent> Sends;
	std::vector<Step> Script;
	int Asks = 0;
};

Channel channel;

std::vector<int> Commands()
{
	std::vector<int> out;
	for (Sent const & sent : channel.Sends) {
		out.push_back(sent.Command);
	}
	return out;
}

// A mode that logs its slot 26 and takes every country.
struct Mode : MPBattleClass
{
	bool vt_entry_68() override
	{
		Note("mode 68");
		return true;
	}
	bool vt_entry_1C(unsigned) override { return true; }
};
Mode mode;

NodeNameType Nodes[4] = {}; // 0 this computer's ("host"), 1 the guest, 2 open, 3 closed
NodeNameType * Guest = nullptr;

HouseClass * House(HouseTypeClass * type, char16_t const * name, int points)
{
	auto * const house = new HouseClass; // kept
	house->Type = type;
	Name(house->UIName, name);
	house->IsHumanPlayer = true;
	house->PointTotal = points;
	return house;
}

HouseClass * Houses[2] = {};
CampaignScoreType Extra[10];

// A fresh session: the game mode, this computer's handle and the game's
// network name; the nodes this computer's and the guest's (a heap node,
// so a leaving guest can be freed), rows 2 to 7 closed; no marks; the
// script empty.
void Fresh(int gameMode, char const * handle, char16_t const * networkName)
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < 4; ++i) {
		std::memset(&Nodes[i], 0, sizeof(Nodes[i]));
		Nodes[i].Country = 10 * i + 1;
		Nodes[i].Color = 10 * i + 2;
		Nodes[i].StartPoint = 10 * i + 3;
	}
	Name(Nodes[0].Name, u"host");
	Name(Nodes[2].Name, u"open");
	Name(Nodes[3].Name, u"closed");
	if (Guest == nullptr) {
		Guest = new NodeNameType;
	}
	std::memset(Guest, 0, sizeof(*Guest));
	Name(Guest->Name, u"guest");
	Guest->Country = 11;
	Guest->Color = 12;
	Guest->StartPoint = 13;
	Guest->Address[4] = 0x42;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(Guest);
	session.PlayerRowNodes[0] = &Nodes[0];
	session.PlayerRowNodes[1] = Guest;
	for (int row = 2; row < 8; ++row) {
		session.PlayerRowNodes[row] = &Nodes[3];
	}
	session.GameMode = gameMode;
	session.OwnRow = 0;
	session.MPGameMode = &mode;
	session.PlayerColor = -1;
	std::strcpy(session.Handle, handle);
	Name(Game::NetworkText, networkName);
	for (bool & accepted : CoopCampaignDialog::Accepted) {
		accepted = true; // Show clears them
	}
	CampaignScoreClass::unknown_89E05C = false;
	CampaignScoreClass::unknown_89E04C = false;
	CampaignScoreClass::unknown_89E058 = -5;
	channel.Sends.clear();
	channel.Script.clear();
	channel.Asks = 0;
	channel.unknown_C8 = true;
	Settle(); // the art's state taken as it is now
	Log.clear();
	Texts.clear();
	Prints.clear();
	Enabled.clear();
	RouteSeen = true;
	templateMissing = false;
	Answer = nullptr;
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	for (int i = 0; i < 10; ++i) {
		Extra[i] = CampaignScoreType{};
		Extra[i].Score[0] = 10 * i;
	}
}

DynamicVectorClass<CampaignScoreType *> List(int count)
{
	DynamicVectorClass<CampaignScoreType *> list;
	for (int i = 0; i < count; ++i) {
		list.AddItem(&Extra[i]);
	}
	return list;
}

bool AllAccepted(bool value)
{
	for (bool const accepted : CoopCampaignDialog::Accepted) {
		if (accepted != value) {
			return false;
		}
	}
	return true;
}

void Accept_Closed_Rows()
{
	for (int row = 2; row < 8; ++row) {
		CoopCampaignDialog::Accepted[row] = true;
	}
}

V const Around{"art 1", "frame", "template 0xBC6", "frame", "destroy", "frame", "unload art"};

// The host: the guest is ready, this player accepts and the next mission
// starts (0x34, the slot, the random assignments, the options); the guest
// goes on and the screen ends.
void TestHostGoesOn()
{
	SessionClass & session = SessionClass::Instance;
	Fresh(3, "host", u"host");
	channel.Script = {
		Step{Packet(0x26, "guest"), Accept_Closed_Rows},
		Step{{}, [] {
			*Answer = 1;
			CampaignScoreClass::unknown_89E05C = true;
		}},
		Step{Packet(0x23, "guest"), nullptr},
	};
	CampaignScoreClass score;
	score.Show(List(3), 5, true, 9, u"Mission");
	Check("host: the steps", Logged() == V{"art 1", "frame", "template 0xBC6", "mode 68", "frame", "destroy", "frame",
		"unload art"});
	Check("host: the arguments kept", CampaignScoreClass::ListCount == 3 && CampaignScoreClass::unknown_89E050 == 5
		&& CampaignScoreClass::unknown_81B1E8 == 9 && CampaignScoreClass::unknown_89E05D
		&& std::u16string(CampaignScoreClass::Text) == u"Mission");
	Check("host: the lines by score", session.ScoreCount == 2 && CampaignScoreClass::Lines[0] == &session.Scores[1]
		&& CampaignScoreClass::Lines[1] == &session.Scores[0] && CampaignScoreClass::Lines[2] == &Extra[2]);
	Check("host: ready shown", Texts == V{"0x70A MISSING:'TXT_READY'"});
	Check("host: the sends", Commands() == std::vector<int>{0x32, 0x26, 0x34, 0x32, 0x31});
	if (channel.Sends.size() == 5) {
		Check("host: short packets with this computer's name", channel.Sends[1].Length == 0x2F
			&& channel.Sends[2].Length == 0x2F && channel.Sends[4].Length == 0x2F && channel.Sends[1].Name == "host"
			&& channel.Sends[4].Name == "host" && channel.Sends[4].Node == 0x42);
	}
	Check("host: every row accepted", AllAccepted(true));
	Check("host: gone on", CampaignScoreClass::unknown_89E058 == 2 && CampaignScoreClass::unknown_89E04C);
	Check("host: random assignments", session.PlayerColor == 2);
	Check("host: three packets asked", channel.Asks == 3);
	Check("host: no route change in a LAN game", channel.unknown_C8);
}

// A player of an Internet game: chat lines, another product's packet, a
// game query the query answer takes and answers (this computer's handle
// made its network name for it), waiting, the start, the host's options
// (then 0x23), the guest leaving, the end.
void TestGuest()
{
	SessionClass & session = SessionClass::Instance;
	Fresh(4, "host", u"game");
	GameOptionsClass::Instance.CampDifficulty = 0;
	GlobalPacketType chat{};
	chat.Command = 0x0C;
	std::strcpy(chat.Name, "guest");
	chat.Color = 6;
	Name(chat.Message, u"hi");
	chat.NameCRC = Game::Name_CRC(u"game");
	GlobalPacketType other = chat;
	other.NameCRC += 1;
	CampaignOptionsPacket options;
	options.Command = 0x32;
	std::strcpy(options.Name, "host");
	options.Difficulty = 2;
	Step foreign{Packet(0x26, "guest"), nullptr};
	foreign.Product = 0x1234;
	channel.Script = {
		Step{Bytes(chat), nullptr},
		Step{Bytes(other), nullptr},
		foreign,
		Step{Packet(0, "guest"), [] { std::strcpy(SessionClass::Instance.Handle, "game"); }},
		Step{Packet(0x25, "guest"), [] {
			std::strcpy(SessionClass::Instance.Handle, "host");
			CoopCampaignDialog::Accepted[1] = true;
		}},
		Step{Packet(0x34, "x"), nullptr},
		Step{Bytes(options), [] {
			CampaignScoreClass::unknown_89E05C = true;
			CoopCampaignDialog::Accepted[0] = true;
			Accept_Closed_Rows();
		}},
		Step{Packet(0x24, "guest"), nullptr},
		Step{Packet(0x31, "x"), nullptr},
	};
	CampaignScoreClass score;
	score.Show(List(2), 0, true, 0, u"Two");
	Check("guest: the steps", Logged() == Around);
	Check("guest: the chat lines", Prints == V{"6 [guest] hi", "-1 MISSING:'GUI:PlayerLeftCoop'"});
	Check("guest: the line texts", Texts == V{"0x70A MISSING:'TXT_WAITING'", "0x70A MISSING:'TXT_ABORTED'"});
	Check("guest: the game query answered: command 1, this computer's name, 0x1C7 bytes", channel.Sends.size() == 2
		&& channel.Sends[0].Command == 1 && channel.Sends[0].Length == 0x1C7 && channel.Sends[0].Name == "game");
	Check("guest: routing off for the dialog, on after", !RouteSeen && channel.unknown_C8);
	Check("guest: the options taken", GameOptionsClass::Instance.CampDifficulty == 2
		&& !CampaignScoreClass::unknown_89E05C && !CoopCampaignDialog::Accepted[0]);
	Check("guest: 0x23 after the start", Commands() == std::vector<int>{1, 0x23});
	bool disabled = false;
	for (std::pair<int, int> const & entry : Enabled) {
		disabled = disabled || entry == std::pair<int, int>{0x5C0, 0};
	}
	Check("guest: 0x5C0 disabled", disabled);
	Check("guest: the leaver's buttons", Enabled.size() >= 2 && Enabled[Enabled.size() - 2] == std::pair<int, int>{0x6D1, 0}
		&& Enabled.back() == std::pair<int, int>{0x5C0, 1});
	Check("guest: the leaver's row opened, his node gone", session.PlayerRowNodes[1] == NetShare::OpenSlot
		&& !CoopCampaignDialog::Accepted[1] && NodeNameType::Array.Count == 1 && NodeNameType::Array.Items[0] == &Nodes[0]);
	Guest = nullptr; // freed by Show
	Check("guest: the end", CampaignScoreClass::unknown_89E04C && CampaignScoreClass::unknown_89E058 == 0
		&& channel.Asks == 9);
}

// Without a next mission (the eighth argument false): the button unmarks
// (0x25) and ends the screen; marking with every row accepted ends it as
// well (0x26 only, no options).
void TestNoNextMission()
{
	Fresh(3, "host", u"host");
	CampaignScoreClass::unknown_89E04C = true;
	channel.Script = {Step{{}, [] {
		*Answer = 1;
		CampaignScoreClass::unknown_89E05C = false;
	}}};
	CampaignScoreClass score;
	score.Show(List(0), 0, false, 0, u"");
	Check("unmark: the steps", Logged() == Around);
	Check("unmark: 0x25, then the end", Commands() == std::vector<int>{0x25} && !CampaignScoreClass::unknown_89E04C
		&& !CoopCampaignDialog::Accepted[0] && channel.Asks == 1);

	Fresh(3, "host", u"host");
	CampaignScoreClass::unknown_89E04C = true;
	channel.Script = {Step{{}, [] {
		*Answer = 1;
		CampaignScoreClass::unknown_89E05C = true;
		for (bool & accepted : CoopCampaignDialog::Accepted) {
			accepted = true;
		}
	}}};
	score.Show(List(0), 0, false, 0, u"");
	Check("mark: 0x26, then the end", Commands() == std::vector<int>{0x26} && !CampaignScoreClass::unknown_89E04C
		&& Logged() == Around);

	// Outside a network game nothing is sent.
	Fresh(0, "host", u"host");
	channel.Script = {Step{{}, [] {
		*Answer = 1;
		CampaignScoreClass::unknown_89E05C = true;
	}}};
	score.Show(List(0), 0, false, 0, u"");
	Check("campaign: nothing sent", channel.Sends.empty() && CoopCampaignDialog::Accepted[0]
		&& !CampaignScoreClass::unknown_89E04C);
}

// The host with every row accepted: a 0x23 that is not the last, then a
// command of no case, ends the screen (0x31).
void TestHostEnds()
{
	Fresh(3, "host", u"host");
	channel.Script = {
		Step{Packet(0x23, "guest"), nullptr},
		Step{Packet(0x99, "guest"), [] {
			for (bool & accepted : CoopCampaignDialog::Accepted) {
				accepted = true;
			}
		}},
	};
	CampaignScoreClass score;
	score.Show(List(0), 0, true, 0, u"");
	Check("ends: 0x31", Commands() == std::vector<int>{0x31} && CampaignScoreClass::unknown_89E04C
		&& CampaignScoreClass::unknown_89E058 == 1 && channel.Asks == 2 && Logged() == Around);

	// Not the host: the same packets end nothing; 0x31 does.
	Fresh(3, "host", u"game");
	channel.Script = {
		Step{Packet(0x99, "guest"), [] {
			for (bool & accepted : CoopCampaignDialog::Accepted) {
				accepted = true;
			}
		}},
		Step{Packet(0x31, "x"), nullptr},
	};
	score.Show(List(0), 0, true, 0, u"");
	Check("ends: not the host", channel.Sends.empty() && CampaignScoreClass::unknown_89E04C && channel.Asks == 2);
}

// A player's options (0x33): taken, the host's options sent, this row
// enabled, the players' marks cleared.
void TestPlayerOptions()
{
	Fresh(3, "host", u"host");
	PlayerOptionsPacket player;
	player.Command = 0x33;
	std::strcpy(player.Name, "guest");
	player.Country = 4;
	player.Color = 12;
	player.Start = 13;
	channel.Script = {
		Step{Bytes(player), [] {
			CampaignScoreClass::unknown_89E05C = true;
			for (bool & accepted : CoopCampaignDialog::Accepted) {
				accepted = true;
			}
		}},
		Step{Packet(0x31, "x"), nullptr},
	};
	CampaignScoreClass score;
	score.Show(List(0), 0, true, 0, u"");
	Check("player: taken", Guest->Country == 4 && Commands() == std::vector<int>{0x32}
		&& !CampaignScoreClass::unknown_89E05C);
	Check("player: the players' marks", !CoopCampaignDialog::Accepted[0] && !CoopCampaignDialog::Accepted[1]
		&& CoopCampaignDialog::Accepted[2] && CoopCampaignDialog::Accepted[7]);
}

// No dialog: the art and the frame around nothing; the list's blocks
// past the score lines kept (eight here), the text cut to 31 characters.
void TestNoDialog()
{
	Fresh(4, "host", u"host");
	templateMissing = true;
	channel.unknown_C8 = false;
	CampaignScoreClass score;
	score.Show(List(10), 0, true, 0, u"0123456789012345678901234567890123456789");
	Check("no dialog: the steps", Logged() == V{"art 1", "frame", "template 0xBC6", "unload art"});
	Check("no dialog: routing back on", channel.unknown_C8);
	Check("no dialog: the lines", CampaignScoreClass::ListCount == 10 && CampaignScoreClass::Lines[2] == &Extra[2]
		&& CampaignScoreClass::Lines[7] == &Extra[7]);
	Check("no dialog: the text cut", std::u16string(CampaignScoreClass::Text) == u"0123456789012345678901234567890");
	Check("no dialog: no packets", channel.Asks == 0 && AllAccepted(false));
}

void TestEndScore()
{
	Fresh(3, "host", u"host");
	Extra[0].Score[0] = 10;
	Extra[1].Score[0] = 30;
	Extra[2].Score[0] = 20;
	CampaignEndScoreClass end;
	MovieStarts = 0;
	end.Show(List(3), 7, 8, 9, u"The end");
	Check("end: the steps", Logged() == V{"art 1", "end art 1", "frame", "template 0xBC7", "destroy", "unload end art",
		"unload art"});
	Check("end: the closing dialog, no movie", endDialog && MovieStarts == 0 && UI::DialogCount == 0);
	Check("end: sorted", CampaignEndScoreClass::ListCount == 3 && CampaignEndScoreClass::Lines[0] == &Extra[1]
		&& CampaignEndScoreClass::Lines[1] == &Extra[2] && CampaignEndScoreClass::Lines[2] == &Extra[0]);
	Check("end: kept", CampaignEndScoreClass::unknown_89DFD4 == 7 && CampaignEndScoreClass::unknown_89E008 == 8
		&& CampaignEndScoreClass::unknown_89DFC0 == 9 && std::u16string(CampaignEndScoreClass::Text) == u"The end");

	// Ten blocks: the first eight kept and sorted; the text cut to 33.
	Fresh(3, "host", u"host");
	end.Show(List(10), 0, 0, 0, u"0123456789012345678901234567890123456789");
	Check("end: eight kept", CampaignEndScoreClass::ListCount == 10 && CampaignEndScoreClass::Lines[0] == &Extra[7]
		&& CampaignEndScoreClass::Lines[7] == &Extra[0]);
	Check("end: the text cut", std::u16string(CampaignEndScoreClass::Text) == u"012345678901234567890123456789012");
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Note("template " + Hex(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF)));
		return templateMissing ? nullptr : &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		// The closing screen's dialog is run by UI::RunModalDialog (real
		// since wave 19a): it answers 1 as soon as it is brought to the
		// front (ForegroundWindowHandler), so the wait never turns.
		endDialog = proc == &CampaignEndScoreClass::Dialog_Proc;
		Check("the score dialog's procedure", proc == &CampaignScoreClass::Dialog_Proc || endDialog);
		return &dialogWindow;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &dialogWindow && index == 8) {
			Answer = reinterpret_cast<int *>(value);
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void *, int) -> std::intptr_t { return 0; };
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x49D) { // List_Add_Line's redraw switch: off (1), then back
			InListAdd = lParam == 1;
			return 0;
		}
		if (InListAdd) {
			if (message == 0x4CD) {
				Prints.push_back((Id(window) == 0x53F ? "-1 " : "? -1 ") + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			} else if (message == 0x498 && !Prints.empty()) {
				std::string & line = Prints.back();
				line = std::to_string(lParam) + line.substr(line.find(' '));
			}
			// An item taller than the box: no whole row (w24m_g1_standins.h).
			return message == 0x1A1 ? 1000 : 0;
		}
		if (message == 0x4E3) {
			++MovieStarts;
		}
		if (message == 0x4B2) {
			Texts.push_back(Hex(static_cast<unsigned>(Id(window))) + " "
				+ Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(Id(window), enable);
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		if (endDialog && window == &dialogWindow && Answer != nullptr) {
			*Answer = 1;
		}
		return 1;
	};
	Platform::DestroyWindowHandler = [](void * gone) {
		Note(gone == &dialogWindow ? "destroy" : "destroy?");
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	// The chat output is 400 pixels wide: every line fits.
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (Id(window) != 0x53F) {
			return 0;
		}
		*rect = LTRBStruct{0, 0, 400, 100};
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	static ScenarioClass scenario;
	scenario.PlayerSideIndex = 1;
	ScenarioClass::Instance = &scenario;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	NetShare::OpenSlot = &Nodes[2];
	NetShare::ClosedSlot = &Nodes[3];
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;
	auto * const country = new HouseTypeClass; // kept
	Houses[0] = House(country, u"host", 100);
	Houses[1] = House(country, u"guest", 300);
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 2;
	Install();

	// The score art's palettes (see the top), in a folder of the test's
	// own (w19a_scoreart_test writes the same names); a convert is made on
	// ScreenSurface::Alternate.
	mkdir("w19n_scoreshow.d", 0755);
	if (chdir("w19n_scoreshow.d") != 0) {
		std::printf("FAIL cannot enter w19n_scoreshow.d\n");
		return 1;
	}
	char const * const palettes[6] = {"ASCORE.PAL", "SSCORE.PAL", "YSCORE.PAL", "MPASCRN.PAL", "MPSSCRN.PAL",
		"MPYSCRN.PAL"};
	for (int i = 0; i < 6; ++i) {
		unsigned char data[768] = {};
		data[0] = static_cast<unsigned char>(i < 3 ? 10 + i : 20 + i - 3);
		std::FILE * const out = std::fopen(palettes[i], "wb");
		Check("a palette written", out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
		if (out != nullptr) {
			std::fclose(out);
		}
	}
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;

	TestHostGoesOn();
	TestGuest();
	TestNoNextMission();
	TestHostEnds();
	TestPlayerOptions();
	TestNoDialog();
	TestEndScore();

	delete Guest;
	Guest = nullptr;
	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	NodeNameType::Array.Clear();
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		row = nullptr;
	}
	SessionClass::Instance.MPGameMode = nullptr;
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	ScenarioClass::Instance = nullptr;
	DSurface::Hidden = savedHidden;
	ScreenSurface::Alternate = savedAlternate;
	for (char const * palette : palettes) {
		std::remove(palette);
	}
	if (chdir("..") == 0) {
		rmdir("w19n_scoreshow.d");
	}
	Game::hWnd = nullptr;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
