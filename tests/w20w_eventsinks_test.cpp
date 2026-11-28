// The online service's event sinks (wave 20a, WOL pass): the three ATL
// objects' IUnknown slots (QueryInterface: E_POINTER, IUnknown, the own
// event interface, E_NOINTERFACE; AddRef; Release down to none, which
// frees the object and gives the module lock back) and constructors, the
// chat sink's converted events (server error, message of the day, system
// message, page sent or failed, channel ban, the slots that only answer
// 0), the net-util sink's results sent and age check, the download sink's
// end, error, progress and status. The chat output goes to the stand-in
// list boxes of w20w_chatlist.h (no font: every line fits), the strings to
// a table of w20w_strings.h, the slots not converted to w20w_sinks.h.
// Expected values by hand from the disassembly.
// VERIFIES 0x7A41A0
// VERIFIES 0x7A2FC0
// VERIFIES 0x7AD410
// VERIFIES 0x7AC700
// VERIFIES 0x7AC690
// VERIFIES 0x7AC6B0
// VERIFIES 0x7AC870
// VERIFIES 0x7AC800
// VERIFIES 0x7AC820
// VERIFIES 0x7AD690
// VERIFIES 0x7AD620
// VERIFIES 0x7AD640
// VERIFIES 0x7A5240
// VERIFIES 0x7A55F0
// VERIFIES 0x7AB330
// VERIFIES 0x7AA6A0
// VERIFIES 0x7AB340
// VERIFIES 0x7A9800
// VERIFIES 0x7AB3C0
// VERIFIES 0x7AC4A0
// VERIFIES 0x7AC4B0
// VERIFIES 0x7AC4C0
// VERIFIES 0x7AC4D0
// VERIFIES 0x7AC4E0
// VERIFIES 0x7A30D0
// VERIFIES 0x7A4070
// VERIFIES 0x7AD440
// VERIFIES 0x7AD460
// VERIFIES 0x7AD480
// VERIFIES 0x7AD610
// VERIFIES 0x7AD580
#include "game/gametime.h"
#include "runtime/fixes.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "wol/eventsinks.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <cstdio>
#include <cstring>
#include <ctime>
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

std::vector<std::u16string> Texts(W20wChat::Box const & box)
{
	std::vector<std::u16string> texts;
	for (auto const & item : box.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

// The top dialog and its controls: the chat outputs 0x53F and 0x5B5 (each
// only when asked for), the field 0x540, the progress bar 0x5C6 and the
// status line 0x5C8.
char Dialog = 0;
bool HasOutput = true;
bool HasOutput5B5 = true;
W20wChat::Box Output;
W20wChat::Box Output5B5;
char Field = 0;
char Status = 0;

void * Item(void * dialog, int id)
{
	if (dialog != &Dialog) {
		return nullptr;
	}
	switch (id) {
	case 0x53F:
		return HasOutput ? &Output : nullptr;
	case 0x5B5:
		return HasOutput5B5 ? &Output5B5 : nullptr;
	case 0x540:
		return &Field;
	case 0x5C8:
		return &Status;
	default:
		return nullptr;
	}
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	std::u16string Text; // message 0x4B2's text
};
std::vector<Sent> Messages;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Sent sent{window, message, wParam, lParam, {}};
	if (message == 0x4B2) {
		sent.Text = reinterpret_cast<char16_t const *>(lParam);
	}
	Messages.push_back(sent);
	return 0;
}

void * Focused = nullptr;

void Fresh()
{
	Output.Items.clear();
	Output5B5.Items.clear();
	W20wChat::Log().clear();
	Messages.clear();
	HasOutput = true;
	HasOutput5B5 = true;
	UI::TopDialog = &Dialog;
	WOL::ChatMuted = false;
	SessionClass::Instance.InGameFrameActive = false;
}

void TestUnknown()
{
	int const locks = WOL::SinkModuleLocks;
	auto * const chat = new W20wSinks::ChatSink;
	Check("chat: made", chat->RefCount == 0 && WOL::SinkModuleLocks == locks + 1);
	void * out = &Dialog;
	Check("chat: no out", chat->QueryInterface(WOL::IID_IUnknown, nullptr) == static_cast<long>(0x80004003u));
	Check("chat: IUnknown", chat->QueryInterface(WOL::IID_IUnknown, &out) == 0
		&& out == static_cast<WOL::IChatEvent *>(chat) && chat->RefCount == 1);
	out = &Dialog;
	Check("chat: IChatEvent", chat->QueryInterface(WOL::IID_IChatEvent, &out) == 0 && out == chat
		&& chat->RefCount == 2);
	out = &Dialog;
	Check("chat: another interface", chat->QueryInterface(WOL::IID_INetUtilEvent, &out)
		== static_cast<long>(0x80004002u) && out == nullptr && chat->RefCount == 2);
	Check("chat: AddRef", chat->AddRef() == 3);
	Check("chat: Release", chat->Release() == 2 && chat->Release() == 1 && WOL::SinkModuleLocks == locks + 1);
	Check("chat: the last Release frees", chat->Release() == 0 && WOL::SinkModuleLocks == locks);

	auto * const net = new W20wSinks::NetUtilSink;
	Check("net-util: made", net->RefCount == 0 && WOL::SinkModuleLocks == locks + 1);
	out = &Dialog;
	Check("net-util: INetUtilEvent", net->QueryInterface(WOL::IID_INetUtilEvent, &out) == 0 && out == net
		&& net->RefCount == 1);
	out = &Dialog;
	Check("net-util: IChatEvent is not", net->QueryInterface(WOL::IID_IChatEvent, &out)
		== static_cast<long>(0x80004002u) && out == nullptr);
	Check("net-util: AddRef, Release", net->AddRef() == 2 && net->Release() == 1);
	Check("net-util: freed", net->Release() == 0 && WOL::SinkModuleLocks == locks);

	auto * const download = new WOL::DownloadEventSinkObject;
	Check("download: made", download->RefCount == 0 && WOL::SinkModuleLocks == locks + 1);
	out = &Dialog;
	Check("download: IDownloadEvent", download->QueryInterface(WOL::IID_IDownloadEvent, &out) == 0
		&& out == download && download->RefCount == 1);
	out = nullptr;
	Check("download: IUnknown", download->QueryInterface(WOL::IID_IUnknown, &out) == 0 && out == download
		&& download->RefCount == 2);
	Check("download: no out", download->QueryInterface(WOL::IID_IUnknown, nullptr) == static_cast<long>(0x80004003u));
	Check("download: AddRef", download->AddRef() == 3);
	Check("download: freed", download->Release() == 2 && download->Release() == 1 && download->Release() == 0
		&& WOL::SinkModuleLocks == locks);
	Check("no slot that is not converted", W20wSinks::Unconverted() == 0);
}

void TestChat()
{
	auto * const chat = new W20wSinks::ChatSink;
	chat->AddRef();

	Fresh();
	Check("server error: 0", chat->OnServerError(-5, const_cast<char *>("ignored")) == 0);
	Check("server error: printed, formatted twice", Texts(Output) == std::vector<std::u16string>{u"down 100%"});
	Fresh();
	WOL::ChatMuted = true;
	chat->OnServerError(-5, nullptr);
	Check("server error: muted", Output.Items.empty());

	Fresh();
	char motd[] = "Hello\nWorld\n";
	Check("motd: 0", chat->OnMessageOfTheDay(0, motd) == 0);
	Check("motd: the lines and an empty one", Texts(Output) == std::vector<std::u16string>{u"Hello", u"World", u""}
		&& std::strcmp(motd, "Hello\nWorld\n") == 0);
	Fresh();
	chat->OnMessageOfTheDay(-1, motd);
	Check("motd: a failure prints nothing", Output.Items.empty());

	Fresh();
	Check("system: 0", chat->OnSystemMessage(0, const_cast<char *>("reboot")) == 0);
	chat->OnSystemMessage(-1, const_cast<char *>("lost"));
	WOL::ChatMuted = true;
	chat->OnSystemMessage(0, const_cast<char *>("muted"));
	Check("system: success only, not muted", Texts(Output) == std::vector<std::u16string>{u">>> reboot"});

	// Page sent: to 0x5B5 even with 0x53F there.
	Fresh();
	Check("page: 0", chat->OnPageSend(0) == 0);
	Check("page: sent", Texts(Output5B5) == std::vector<std::u16string>{u"paged"} && Output.Items.empty());
	Fresh();
	chat->OnPageSend(0x40134);
	Check("page: disabled, to 0x53F only", Texts(Output) == std::vector<std::u16string>{u"no pages"}
		&& Output5B5.Items.empty());
	Fresh();
	HasOutput = false;
	chat->OnPageSend(0x40133);
	Check("page: gone, to 0x5B5", Texts(Output5B5) == std::vector<std::u16string>{u"gone"});
	Fresh();
	UI::TopDialog = nullptr;
	chat->OnPageSend(7);
	Check("page: failed, no dialog and no frame: nowhere", W20wChat::Log().empty());
	Fresh();
	HasOutput = false;
	HasOutput5B5 = false;
	chat->OnPageSend(7);
	Check("page: failed, no outputs: nowhere", W20wChat::Log().empty());

	Fresh();
	Check("ban: 0", chat->OnChannelBan(0, const_cast<char *>("bob"), 1) == 0);
	chat->OnChannelBan(0, const_cast<char *>("ann"), 0);
	Check("ban: banned and unbanned", Texts(Output) == std::vector<std::u16string>{u"bob banned", u"ann unbanned"});
	Fresh();
	WOL::ChatMuted = true;
	chat->OnChannelBan(0, const_cast<char *>("cid"), 1);
	Check("ban: muted", Output.Items.empty());

	Fresh();
	Check("the slots that only answer", chat->OnChannelTopic(0, nullptr, nullptr) == 0
		&& chat->OnUserIP(0, nullptr) == 0 && chat->OnBuddyAdd(0, nullptr) == 0
		&& chat->OnBuddyDelete(0, nullptr) == 0 && chat->OnServerTime(0, 5) == 0
		&& chat->OnInsiderStatus(0, nullptr) == 0 && chat->OnSetLocalIP(0, nullptr) == 0
		&& W20wChat::Log().empty() && Messages.empty());
	chat->Release();
	Check("chat: no slot that is not converted", W20wSinks::Unconverted() == 0);
}

void Make_Queue(std::vector<int> const & sizes)
{
	::operator delete(Game::KeptResultsQueue.Items);
	Game::KeptResultsQueue = Game::KeptResultsList{};
	void * const block = ::operator new(10 * sizeof(Game::KeptResults));
	std::memset(block, 0, 10 * sizeof(Game::KeptResults));
	Game::KeptResultsQueue.Items = static_cast<Game::KeptResults *>(block);
	Game::KeptResultsQueue.Capacity = 10;
	for (int size : sizes) {
		Game::KeptResultsQueue.Items[Game::KeptResultsQueue.Count++].Size = size;
	}
}

char Wait = 0;

void TestNetUtil()
{
	auto * const net = new W20wSinks::NetUtilSink;
	net->AddRef();

	// Sent: the first kept results dropped; the next is left to send (no
	// NetUtil object: nothing sent). Not sent: none dropped.
	WOL::NetUtil = nullptr;
	Make_Queue({5, 7});
	Check("results sent: 0", net->OnGameresSent(0) == 0);
	Check("results sent: the first dropped", Game::KeptResultsQueue.Count == 1 && Game::KeptResultsQueue.Items[0].Size == 7);
	net->OnGameresSent(1);
	Check("results not sent: kept", Game::KeptResultsQueue.Count == 1);
	Make_Queue({});

	// Age check: the answer kept; the years and consent only for 0; the
	// wait dialog closed with the last awaited answer; the focus to 0x540.
	Fresh();
	Focused = nullptr;
	UI::DialogStack[0] = UI::DialogStackEntry{&Wait, 0xC4};
	UI::DialogStack[1] = UI::DialogStackEntry{&Dialog, 0x10};
	UI::DialogCount = 2;
	WOL::AwaitedAnswers = 0x300;
	Check("age: 0", net->OnAgeCheck(0, 21, 1) == 0);
	Check("age: kept", WOL::AgeCheckResult == 0 && WOL::AgeCheckYears == 21 && WOL::AgeCheckConsent == 1);
	Check("age: another answer awaited, the dialog stays", WOL::AwaitedAnswers == 0x200 && UI::DialogCount == 2);
	Check("age: the focus", Focused == &Field);
	net->OnAgeCheck(-3, 99, 0);
	Check("age: a failure keeps the years", WOL::AgeCheckResult == -3 && WOL::AgeCheckYears == 21
		&& WOL::AgeCheckConsent == 1);
	WOL::AwaitedAnswers = 0x100;
	UI::DialogCount = 1;
	UI::TopDialog = &Wait;
	Focused = nullptr;
	net->OnAgeCheck(0, 30, 0);
	Check("age: the last answer closes the dialog", WOL::AwaitedAnswers == 0 && UI::DialogCount == 0
		&& UI::TopDialog == nullptr);
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::DialogStack[1] = UI::DialogStackEntry{};
	WOL::AwaitedAnswers = 0;
	net->Release();
	Check("net-util: no slot that is not converted", W20wSinks::Unconverted() == 0);
}

void TestDownload()
{
	auto * const download = new WOL::DownloadEventSinkObject;
	download->AddRef();
	Fresh();
	Check("end", download->OnEnd() == 0 && Messages.size() == 1 && Messages[0].Window == &Dialog
		&& Messages[0].Message == 0x5F4 && Messages[0].WParam == 0 && Messages[0].LParam == 0);
	Messages.clear();
	Check("error", download->OnError(12) == 0 && Messages.size() == 1 && Messages[0].Message == 0x5F5
		&& Messages[0].LParam == 12);
	Check("query resume", download->OnQueryResume() == 0);

	// Progress: 250 of 1000 is 25 %; the status line written when the
	// clock moved on from LastProgressTime (0 here), with the time left.
	Messages.clear();
	WOL::LastProgressTime = 0;
	Check("progress: 0", download->OnProgressUpdate(250, 1000, 3, 9) == 0);
	Check("progress: the bar and the line", Messages.size() == 2 && Messages[0].Window == nullptr
		&& Messages[0].Message == 0x402 && Messages[0].WParam == 25 && Messages[1].Window == &Status
		&& Messages[1].Message == 0x4B2 && Messages[1].Text == u"250/1000 9s");
	Check("progress: the clock kept", WOL::LastProgressTime != 0);
	// No time left: the other text; the clock as it was: no line (retried
	// when the second turned over meanwhile).
	for (int tries = 0; tries < 3; ++tries) {
		Messages.clear();
		int const before = static_cast<int>(std::time(nullptr));
		WOL::LastProgressTime = before;
		download->OnProgressUpdate(1, 3, 0, 0);
		if (static_cast<int>(std::time(nullptr)) == before) {
			break;
		}
	}
	Check("progress: the same second, no line", Messages.size() == 1 && Messages[0].WParam == 33);
	Messages.clear();
	WOL::LastProgressTime = 0;
	download->OnProgressUpdate(1, 3, 0, 0);
	Check("progress: no time left", Messages.size() == 2 && Messages[1].Text == u"1/3");
	// No total: the executable divides by 0 (an integer divide fault);
	// under FIX WOLProgressZeroTotal the bar is set to 0.
	if constexpr (Fixes::Enabled) {
		Messages.clear();
		download->OnProgressUpdate(5, 0, 0, 0);
		Check("progress: no total, 0", !Messages.empty() && Messages[0].WParam == 0);
	}

	Messages.clear();
	download->OnStatusUpdate(2);
	download->OnStatusUpdate(4);
	download->OnStatusUpdate(3);
	Check("status", Messages.size() == 3 && Messages[0].Text == u"connecting" && Messages[1].Text == u"patch 50%"
		&& Messages[2].Text.empty() && Messages[2].Window == &Status);
	download->Release();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({
		{"TXT_SERVER_ERROR", u"down 100%%"},
		{"TXT_PAGESENT", u"paged"},
		{"TXT_PAGEDISABLED", u"no pages"},
		{"TXT_PAGEUSERGONE", u"gone"},
		{"TXT_PAGEFAILED", u"failed"},
		{"TXT_CHAN_BAN", u"%s banned"},
		{"TXT_CHAN_UNBAN", u"%s unbanned"},
		{"TXT_BYTES_W_TIME", u"%d/%d %ds"},
		{"TXT_BYTES_WO_TIME", u"%d/%d"},
		{"TXT_CONNECTING", u"connecting"},
		{"TXT_FINDING_PATCH", u"patch 50%%"},
	});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::FocusHandler = [](void * window) -> void * {
		Focused = window;
		return nullptr;
	};
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output, &Output5B5};
		TestUnknown();
		TestChat();
		TestNetUtil();
		TestDownload();
	}
	Platform::DialogItemHandler = savedItems;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	UI::TopDialog = nullptr;
	UI::DialogCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
