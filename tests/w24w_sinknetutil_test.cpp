// The net-util sink's ladder and nick answers (wave 24w): OnLadderList in
// a game frame only sets the sidebar's byte; otherwise each record whose
// points are not -1 is kept in the ladder table of the first record's SKU
// (Ladders, TournamentLadders 0x802100, QuickLadders 0x2300; the table
// emptied first above 2,000 records) under its lowered name, and in a chat
// channel sorted by rung its user listed again by the new rung; the ladder
// dialog's list (0xC1, control 0x57F) is filled only for an answer about a
// rung or a failure (TXT_NOT_IN_LADDER without records): a row per record
// (its rung) and six cells each, the cell keeping the last record's text,
// the selection the key rung less the first rung. OnNewNick keeps the
// result, shows the server's message (or "Unknown Status") and answers bit
// 0x100. The sink is W20wSinks's, its slots called by their qualified
// names. Expected values by hand from the disassembly. Not covered: the
// player's own record and a new nick taken (the profile on disk,
// wolinfoMD.ini).
// VERIFIES 0x7A3100
// VERIFIES 0x7A3D90
#include "w24u_b_standins.h"
#include "game/initialvalues.h"
#include "platform/window.h"
#include "session/wol.h"
#include "sidebar/sidebarclass.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/newnick.h"
#include "wol/sinkjoin.h"
#include "wol/sinknetutil.h"

#include <cstdio>
#include <cstring>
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

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	while (text != nullptr && *text != 0) {
		out.push_back(static_cast<char16_t>(*text++));
	}
	return out;
}

char LadderDialog = 0;
char LadderList = 0;

// What the ladder list was sent.
struct Sent
{
	unsigned Message;
	std::uintptr_t WParam;
	std::u16string Text;
	int Kind;
};
std::vector<Sent> ListLog;
int ListInvalidated = 0;

void * Item(void * dialog, int id)
{
	return dialog == &LadderDialog && id == 0x57F ? &LadderList : nullptr;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window != &LadderList) {
		return 0;
	}
	Sent sent{message, wParam, u"", -1};
	if (message == 0x4CC) {
		sent.Text = Wide(reinterpret_cast<WideChar const *>(lParam));
	} else if (message == 0x4A8) {
		auto const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
		sent.Text = Wide(cell->Label.PeekBuffer());
		sent.Kind = cell->Kind;
	}
	ListLog.push_back(sent);
	return 0;
}

int Invalidate(void * window, void const *, int)
{
	if (window == &LadderList) {
		++ListInvalidated;
	}
	return 1;
}

WOL::TLadder Record(char const * name, unsigned rung, unsigned points, unsigned sku = 0x2100)
{
	WOL::TLadder record;
	std::strcpy(record.login_name, name);
	record.SKU = sku;
	record.rung = rung;
	record.points = points;
	record.wins = rung + 100;
	record.losses = rung + 200;
	record.disconnects = rung + 300;
	return record;
}

std::vector<WOL::TLadder> Linked(std::vector<WOL::TLadder> records)
{
	for (std::size_t i = 0; i + 1 < records.size(); ++i) {
		records[i].next = &records[i + 1];
	}
	return records;
}

unsigned Rung_Of(Dictionary<Wstring, WOL::TLadder> & table, char const * name)
{
	WOL::TLadder * record = nullptr;
	return table.FindValue(Wstring(name), &record) && record != nullptr ? record->rung : 0xDEAD;
}

std::vector<std::string> User_Names()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		names.emplace_back(WOL::Users.Items[i].name);
	}
	return names;
}

void Stack(void * dialog, int value)
{
	UI::DialogCount = dialog != nullptr ? 1 : 0;
	UI::DialogStack[0] = UI::DialogStackEntry{dialog, value};
	UI::TopDialog = dialog;
}

void TestLadders(W20wSinks::NetUtilSink * sink)
{
	InitialValues::g_b73e40 = "nobody";
	WOL::ChatMuted = true;
	TabClass::Instance.unknown_550C = 0;
	std::vector<WOL::TLadder> one = Linked({Record("Alice", 1, 10)});
	Check("muted: 0", sink->WOL::CNetUtilEventSink::OnLadderList(0, one.data(), 1, 0, 3) == 0);
	Check("muted: the sidebar's byte, nothing kept", TabClass::Instance.unknown_550C == 1
		&& Rung_Of(WOL::Ladders, "alice") == 0xDEAD);
	TabClass::Instance.unknown_550C = 0;
	WOL::ChatMuted = false;

	// No ladder dialog: the records kept (not the one without points),
	// alice listed again by her new rung.
	WOL::ActiveLadders = &WOL::Ladders;
	WOL::Ladders.Insert(Wstring("cid"), Record("cid", 3, 30));
	WOL::Users.Clear();
	WOL::Users.Insert(W21w::User("cid"), 0);
	WOL::Users.Insert(W21w::User("Alice"), 1);
	WOL::Users.Insert(W21w::User("zed"), 2);
	WOL::Channel.type = 0;
	WOL::UserSortMode = 2;
	Stack(nullptr, 0);
	std::vector<WOL::TLadder> records = Linked({Record("Alice", 1, 10), Record("Bob", 2, 0xFFFFFFFFu), Record("Dee", 4, 40)});
	Check("no dialog: 0", sink->WOL::CNetUtilEventSink::OnLadderList(0, records.data(), 3, 0, -1) == 0);
	Check("no dialog: kept by the lowered name", Rung_Of(WOL::Ladders, "alice") == 1 && Rung_Of(WOL::Ladders, "dee") == 4
		&& Rung_Of(WOL::Ladders, "bob") == 0xDEAD && Rung_Of(WOL::Ladders, "cid") == 3);
	Check("no dialog: alice relisted by rung", User_Names() == std::vector<std::string>{"Alice", "cid", "zed"});
	Check("no dialog: nothing sent to a list", ListLog.empty());

	// Another SKU's records go to their own table.
	std::vector<WOL::TLadder> tour = Linked({Record("Tia", 6, 60, 0x802100), Record("Quin", 7, 70, 0x2300)});
	sink->WOL::CNetUtilEventSink::OnLadderList(0, tour.data(), 2, 0, -1);
	std::vector<WOL::TLadder> quick = Linked({Record("Quin", 7, 70, 0x2300)});
	sink->WOL::CNetUtilEventSink::OnLadderList(0, quick.data(), 1, 0, -1);
	Check("tournament: the first record's SKU's table for both", Rung_Of(WOL::TournamentLadders, "tia") == 6
		&& Rung_Of(WOL::TournamentLadders, "quin") == 7 && Rung_Of(WOL::Ladders, "tia") == 0xDEAD);
	Check("quick: QuickLadders", Rung_Of(WOL::QuickLadders, "quin") == 7);

	// Above 2,000 records the table is emptied first.
	for (int i = 0; WOL::Ladders.Count <= 2000; ++i) {
		WOL::Ladders.Insert(Wstring(("filler" + std::to_string(i)).c_str()), Record("filler", 9, 9));
	}
	std::vector<WOL::TLadder> last = Linked({Record("Eve", 5, 50)});
	sink->WOL::CNetUtilEventSink::OnLadderList(0, last.data(), 1, 0, -1);
	Check("full: emptied, the new record kept", WOL::Ladders.Count == 1 && Rung_Of(WOL::Ladders, "eve") == 5
		&& WOL::Ladders.TableSize <= static_cast<unsigned>(WOL::Ladders.MinTableSize));

	// The ladder dialog: ignored for a plain answer.
	Stack(&LadderDialog, 0xC1);
	ListLog.clear();
	sink->WOL::CNetUtilEventSink::OnLadderList(0, last.data(), 1, 0, -1);
	Check("dialog, no key rung: the list untouched", ListLog.empty());

	// An answer about a rung: the rows and cells.
	ListLog.clear();
	ListInvalidated = 0;
	WOL::ResetWordB76E38 = 0;
	std::vector<WOL::TLadder> rows = Linked({Record("Ann", 11, 5), Record("Gone", 12, 0xFFFFFFFFu), Record("Ben", 13, 6)});
	Check("rows: 0", sink->WOL::CNetUtilEventSink::OnLadderList(0, rows.data(), 3, 0, 14) == 0);
	std::vector<Sent> const expected = {
		{0x184, 0, u"", -1},
		{0x4CC, static_cast<std::uintptr_t>(-1), u"11", -1},
		{0x4A8, 0x00000, u"", 4},
		{0x4A8, 0x00000, u"Ann", 1},
		{0x4A8, 0x00000, u"5", 1},
		{0x4A8, 0x00000, u"111", 1},
		{0x4A8, 0x00000, u"211", 1},
		{0x4A8, 0x00000, u"311", 1},
		{0x4CC, static_cast<std::uintptr_t>(-1), u"13", -1},
		{0x4A8, 0x10000, u"311", 4},
		{0x4A8, 0x10000, u"Ben", 1},
		{0x4A8, 0x10000, u"6", 1},
		{0x4A8, 0x10000, u"113", 1},
		{0x4A8, 0x10000, u"213", 1},
		{0x4A8, 0x10000, u"313", 1},
		{0x186, 3, u"", -1},
	};
	bool same = ListLog.size() == expected.size();
	for (std::size_t i = 0; same && i < expected.size(); ++i) {
		same = ListLog[i].Message == expected[i].Message && ListLog[i].WParam == expected[i].WParam
			&& ListLog[i].Text == expected[i].Text && ListLog[i].Kind == expected[i].Kind;
	}
	Check("rows: reset, a row and six cells per record, the selection", same);
	Check("rows: redrawn, the first rung kept", ListInvalidated == 1 && WOL::ResetWordB76E38 == 11);
	Check("rows: kept too", Rung_Of(WOL::Ladders, "ann") == 11 && Rung_Of(WOL::Ladders, "ben") == 13);

	// A failure: the list emptied and told.
	ListLog.clear();
	ListInvalidated = 0;
	Check("failure: 0", sink->WOL::CNetUtilEventSink::OnLadderList(-1, rows.data(), 3, 0, -1) == 0);
	Check("failure: not in the ladder", ListLog.size() == 2 && ListLog[0].Message == 0x184 && ListLog[1].Message == 0x4CC
		&& ListLog[1].Text == u"not ranked" && ListInvalidated == 1);
	Stack(nullptr, 0);
	WOL::Users.Clear();
}

void TestNewNick(W20wSinks::NetUtilSink * sink)
{
	char waiting = 0;
	Stack(&waiting, 0xC4);
	WOL::AwaitedAnswers = 0x100 | 0x1;
	char message[] = "nick taken";
	{
		W22wBox::Scope box;
		Check("new nick refused: 0", sink->WOL::CNetUtilEventSink::OnNewNick(5, message, nullptr, nullptr) == 0);
		Check("new nick refused: the result, the message shown", WOL::NewNickResult == 5
			&& box.Texts() == std::vector<std::u16string>{u"nick taken"});
		Check("new nick refused: the answer's bit cleared, one left", WOL::AwaitedAnswers == 0x1 && UI::DialogCount == 1);
	}
	{
		W22wBox::Scope box;
		sink->WOL::CNetUtilEventSink::OnNewNick(7, nullptr, nullptr, nullptr);
		Check("new nick, no message: Unknown Status", WOL::NewNickResult == 7
			&& box.Texts() == std::vector<std::u16string>{u"Unknown Status"});
	}
	Stack(nullptr, 0);
	WOL::AwaitedAnswers = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_NOT_IN_LADDER", u"not ranked"}});
	W21w::NetUtil netUtil;
	WOL::NetUtil = &netUtil;
	auto * const savedItems = Platform::DialogItemHandler;
	auto * const savedSend = Platform::SendMessageHandler;
	auto * const savedInvalidate = Platform::InvalidateRectHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::InvalidateRectHandler = &Invalidate;
	auto * const sink = new W20wSinks::NetUtilSink();
	TestLadders(sink);
	TestNewNick(sink);
	Platform::DialogItemHandler = savedItems;
	Platform::SendMessageHandler = savedSend;
	Platform::InvalidateRectHandler = savedInvalidate;
	WOL::NetUtil = nullptr;
	Check("no unconverted slot reached", W20wSinks::Unconverted() == 0);
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
