// The internet game's start (wave 21w, WOL pass): the verification
// dialog's node marks and its procedure (paint, erase, colours, the start
// message, the check boxes kept to the node bytes with the quirk of the
// wrong byte), the users moved into the session (squads onto the nodes,
// the host's address as the route server's, the average pings), the
// host's preview packet (the early outs; the download between two
// timings: the lobby pass's NetShare::Download_Preview run for real over
// the scripted channel, the host's file a one-colour 2 by 1 picture packed
// as the host side packs it), the connection failures told, and Start_Game_Now: the
// timing from the game speed and the worst ping (defaults, a guest, a
// host with a bad ping), the squads (clan and world domination games), the
// events, and the failure path (the message box for mismatched
// scenarios, the reports, EV_EXIT, the away state). The scenario's
// negotiation (0x795CD0, converted in wave 22w) runs for real over a
// scripted global channel (the other players' answers queued, the
// packets sent recorded; the guest's scenario file written in the test's
// directory). The message box (0x5E2CD0) is the lobby pass's real one,
// watched through w22w_box.h. No seam is answered by a handler any more
// (Start_Talking_To, 0x793D20, runs for real since wave 22u); the
// network's set-up (NetShare::Init_Network, 0x52F3F0) and the pregame set-up (NetShare::Pregame_Setup, 0x5E7460),
// converted in wave 21b, run for real and are seen by their effects (the
// session's InLobby and a UDP interface; the scenario's TechLevel, RA2MD.INI
// written in this test's own directory w21w_gamestart.d). The online
// objects are the recorders of
// w21w_fakes.h, the chat output the stand-in list boxes of
// w20w_chatlist.h, the strings a table of w20w_strings.h. Expected values
// by hand from the disassembly. The dialog procedure (0x793280) is not in
// the ledger.
// VERIFIES 0x7931F0
// VERIFIES 0x792F10
// VERIFIES 0x796710
// VERIFIES 0x793490
// VERIFIES 0x794BA0
// VERIFIES 0x5E7920
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "event/eventclass.h"
#include "game/initialvalues.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/bufferpipe.h"
#include "runtime/lzopipe.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w13s_ddraw.h"
#include "w21w_fakes.h"
#include "w24m_g1_standins.h" // a glyphless game font (FIX ChatTextFontNull)
#include "w24u_b_standins.h" // the dialog scale's measure (FIX ScaleControlZeroBase), an input manager
#include "w22w_box.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "ui/ownerdraw.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <sys/stat.h>
#include <unistd.h>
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

// ---- windows ---------------------------------------------------------------

char Top = 0;         // the top dialog with the chat output
char Verify = 0;      // the verification dialog (0x130)
W20wChat::Box Output; // its chat output 0x53F
char Boxes[8] = {};   // the verification dialog's check boxes

void * Item(void * dialog, int id)
{
	if (dialog == &Top && id == 0x53F) {
		return &Output;
	}
	if (dialog == &Verify) {
		for (int i = 0; i < 8; ++i) {
			if (WOL::NodeCheckIds[i] == id) {
				return &Boxes[i];
			}
		}
	}
	return nullptr;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};
std::vector<Sent> Messages;
std::vector<Sent> Posted;
std::vector<void *> Destroyed;
std::vector<std::pair<void *, int>> Shown;
std::intptr_t Checked = 0; // BM_GETCHECK's answer

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (W20wChat::Find(window) != nullptr) {
		return W20wChat::Send(window, message, wParam, lParam);
	}
	if (message == 0xF0) { // BM_GETCHECK: answered, not kept
		return Checked;
	}
	Messages.push_back(Sent{window, message, wParam, lParam});
	return 0;
}

int Post(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Posted.push_back(Sent{window, message, wParam, lParam});
	return 1;
}

std::vector<void *> Events;

bool Event(void * event)
{
	Events.push_back(event);
	return true;
}

// ---- the players -----------------------------------------------------------

NodeNameType Nodes[3]{};
unsigned char const Network[4] = {0, 0, 0, 0};
unsigned char const NodeAddresses[3][6] = {{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}};

IPXAddressClass & AddressOf(NodeNameType & node)
{
	return *reinterpret_cast<IPXAddressClass *>(node.Address);
}

void Name(WideChar * to, char16_t const * text)
{
	for (int i = 0;; ++i) {
		to[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

// Nodes "Me", "Host" and "Guest" (`count` of them), users of the same
// names: `hostUser` gets flags bit 0.
void Players(int count, int hostUser)
{
	NodeNameType::Array.Clear();
	char16_t const * const wide[3] = {u"Me", u"Host", u"Guest"};
	char const * const narrow[3] = {"Me", "Host", "Guest"};
	WOL::Users.Clear();
	for (int i = 0; i < count; ++i) {
		Nodes[i] = NodeNameType{};
		Name(Nodes[i].Name, wide[i]);
		AddressOf(Nodes[i]).Set(Network, NodeAddresses[i], static_cast<unsigned short>(5000 + i));
		NodeNameType::Array.AddItem(&Nodes[i]);
		WOL::Users.Insert(W21w::User(narrow[i], i == hostUser ? 1u : 0u, static_cast<unsigned>(10 + i),
			0x0A000000u + static_cast<unsigned>(i)), i);
	}
	InitialValues::g_b73e40 = "Me";
}

// ---- tests -----------------------------------------------------------------

void TestMarks()
{
	Players(3, 1);
	UI::DialogCount = 0;
	Messages.clear();
	Posted.clear();
	WOL::Mark_Node_Connected(1);
	Check("mark: no dialog", Messages.empty() && WOL::NodeConnected[1] == 0);
	UI::DialogStack[0] = UI::DialogStackEntry{&Verify, 0x130};
	UI::DialogCount = 1;
	WOL::Mark_Node_Connected(3);
	WOL::Mark_Node_Connected(-1);
	Check("mark: out of range", Messages.empty() && Posted.empty());
	WOL::Mark_Node_Connected(1);
	Check("mark: node 1", WOL::NodeConnected[1] == 1 && Messages.size() == 1 && Messages[0].Window == &Boxes[1]
		&& Messages[0].Message == 0xF1 && Messages[0].WParam == 1 && Posted.size() == 1
		&& Posted[0].Window == &Verify && Posted[0].Message == 0xF);
	UI::DialogCount = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{};
}

void TestProc()
{
	Players(2, 1);
	Messages.clear();
	Destroyed.clear();
	Shown.clear();
	// The mark (OwnerDraw::MarkDialog, 0x608440, converted in wave 21b)
	// sets the byte at +0xD4 of the dialog's entry in OwnerDraw::Dialogs:
	// a one-bucket dictionary holds the verification dialog.
	using Dict = Dictionary<void *, OwnerDrawDialogElement>;
	static Dict::Node entry;
	static Dict::Node * buckets[1];
	entry.Key = &Verify;
	entry.Value.SetUnknown0D4(false);
	entry.Next = nullptr;
	buckets[0] = &entry;
	Dict & dialogs = OwnerDraw::Dialogs;
	// The staged fields saved and put back (a dictionary is not copied).
	Dict::Node ** const savedTable = dialogs.Table;
	unsigned const savedSize = dialogs.TableSize;
	unsigned const savedBits = dialogs.TableBits;
	auto const savedHash = dialogs.HashFunction;
	unsigned const savedCount = dialogs.Count;
	dialogs.Table = buckets;
	dialogs.TableSize = 1;
	dialogs.TableBits = 0;
	dialogs.HashFunction = [](void * const &) -> unsigned { return 0; };
	dialogs.Count = 1;
	WOL::NodeConnected[0] = 1;
	WOL::NodeConnected[5] = 1;
	Check("proc: erase", WOL::Verify_Dialog_Proc(&Verify, 0x14, 0, 0) == 1);
	Check("proc: colours", WOL::Verify_Dialog_Proc(&Verify, 0x135, 0, 0)
		== reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(4)));
	Check("proc: start", WOL::Verify_Dialog_Proc(&Verify, 0x497, 0, 0) == 0);
	Check("proc: start: bytes cleared", WOL::NodeConnected[0] == 0 && WOL::NodeConnected[5] == 0);
	std::vector<void *> const destroyed{&Boxes[2], &Boxes[3], &Boxes[4], &Boxes[5], &Boxes[6], &Boxes[7]};
	Check("proc: start: missing nodes' boxes destroyed", Destroyed == destroyed);
	Check("proc: start: names and unchecked", Messages.size() == 5 && Messages[0].Window == &Boxes[0]
		&& Messages[0].Message == 0x4B2 && Messages[0].LParam == reinterpret_cast<std::intptr_t>(&Nodes[0])
		&& Messages[1].Window == &Boxes[0] && Messages[1].Message == 0xF1 && Messages[1].WParam == 0
		&& Messages[2].Window == &Boxes[1] && Messages[2].LParam == reinterpret_cast<std::intptr_t>(&Nodes[1])
		&& Messages[4].Window == &Verify && Messages[4].Message == 0x4A9 && Messages[4].LParam == 1);
	Check("proc: start: marked and shown", entry.Value.Unknown0D4() && Shown.size() == 1
		&& Shown[0].first == &Verify && Shown[0].second == 5);

	// WM_COMMAND: the box keeps the state of its byte (SendDlgItemMessage:
	// the control, then SendMessage).
	Messages.clear();
	WOL::NodeConnected[0] = 1;
	Checked = 0;
	WOL::Verify_Dialog_Proc(&Verify, 0x111, 0x769, 0);
	Check("proc: node 0 reached: checked", Messages.size() == 1 && Messages[0].Window == &Boxes[0]
		&& Messages[0].Message == 0xF1 && Messages[0].WParam == 1);
	Messages.clear();
	Checked = 1;
	WOL::Verify_Dialog_Proc(&Verify, 0x111, 0x769, 0);
	Check("proc: node 0 already checked", Messages.empty());
	WOL::NodeConnected[1] = 1;
	WOL::Verify_Dialog_Proc(&Verify, 0x111, 0x761, 0);
	Check("proc: node 1's box reads another byte (quirk): unchecked", Messages.size() == 1
		&& Messages[0].Window == &Boxes[1] && Messages[0].Message == 0xF1 && Messages[0].WParam == 0);
	Messages.clear();
	WOL::Verify_Dialog_Proc(&Verify, 0x111, 0x763, 0);
	WOL::Verify_Dialog_Proc(&Verify, 0x111, 0x770, 0);
	Check("proc: other ids", Messages.empty());
	Checked = 0;
	std::memset(WOL::NodeConnected, 0, sizeof(WOL::NodeConnected));
	dialogs.Table = savedTable;
	dialogs.TableSize = savedSize;
	dialogs.TableBits = savedBits;
	dialogs.HashFunction = savedHash;
	dialogs.Count = savedCount;
}

// An interface counting the broadcast addresses forgotten (slot 12) and
// added (slot 11): the executable calls them unchecked (FIX
// WOLSessionPlayersNullInterface).
struct Broadcasts : WinsockInterfaceClass
{
	int Forgets = 0;
	int Adds = 0;
	void Slot_11(char const *, unsigned short) override { ++Adds; }
	void Slot_12() override { ++Forgets; }
};

void TestUsersToSession()
{
	Players(3, 1);
	auto * const broadcasts = new Broadcasts; // 0x3F000-odd bytes: not on the stack
	WinsockInterfaceClass * const savedInterface = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = broadcasts;
	W21w::NetUtil net;
	net.Averages[0x0A000001u] = 120;
	net.Averages[0x0A000002u] = -5;
	SessionClass & session = SessionClass::Instance;
	session.MPlayerCount = 7;
	WOL::PingTimes[0] = 99;
	WOL::User_List_To_Session_Players();
	WinsockInterfaceClass::Instance = savedInterface;
	Check("users: the broadcast addresses forgotten, then one per other node", broadcasts->Forgets == 1
		&& broadcasts->Adds == NodeNameType::Array.Count - 1);
	delete broadcasts;
	Check("users: three players", session.MPlayerCount == 3);
	Check("users: pings (negative 0, [0] kept)", WOL::PingTimes[0] == 99 && WOL::PingTimes[1] == 120
		&& WOL::PingTimes[2] == 0 && net.AverageAsks == std::vector<unsigned long>{0x0A000001ul, 0x0A000002ul});
	Check("users: squads on the nodes", Nodes[0].Clan == 10 && Nodes[1].Clan == 11 && Nodes[2].Clan == 12);
	unsigned char network[4] = {9, 9, 9, 9};
	unsigned char node[6] = {};
	unsigned short port = 7;
	session.RouterAddress.Get(network, node, &port);
	// Protocol 1 (the data's): the network bytes copied both ways, the port
	// left as it was.
	Check("users: the host's address", std::memcmp(node, NodeAddresses[1], 6) == 0 && port == 7
		&& std::memcmp(network, Network, 4) == 0);
	WOL::PingTimes[0] = 0;
	WOL::PingTimes[1] = 0;
}

// What the global channels sent: the packet's command and the node it went
// to (by the first byte of its address, 1 for "Me" to 3 for "Guest").
// Kept outside the channel, which the failure path deletes. Nothing is
// queued, so a channel's send count stays 0.
std::vector<std::pair<int, int>> Sends;
std::vector<bool> SentDownloading; // WOL::PreviewDownloading at each send

// A global channel with packets to peek and take.
struct Global : IPXGlobalConnClass
{
	struct Packet
	{
		GlobalPacketType Bytes;
		IPXAddressClass From;
		unsigned short Product;
	};
	std::vector<Packet> Packets;

	Global()
	{
		Queue = new CommBufferClass();
		Queue->ReceiveQueued = 1;
	}
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int, unsigned short, int) override
	{
		GlobalPacketType packet{};
		std::memcpy(&packet, buf, static_cast<std::size_t>(buflen) < sizeof packet ? buflen : sizeof packet);
		Sends.emplace_back(packet.Command, address != nullptr ? address->NodeAddress[0] : -1);
		SentDownloading.push_back(WOL::PreviewDownloading);
		return 1;
	}
	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		if (Packets.empty()) {
			return 0;
		}
		Packet const packet = Packets.front();
		Packets.erase(Packets.begin());
		std::memcpy(buf, &packet.Bytes, sizeof(packet.Bytes));
		*buflen = static_cast<int>(sizeof(packet.Bytes));
		*address = packet.From;
		*productid = packet.Product;
		return 1;
	}
	int Get_Packet(int index, void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid,
		int *) override
	{
		if (index != 0 || Packets.empty()) {
			return 0;
		}
		std::memcpy(buf, &Packets.front().Bytes, sizeof(GlobalPacketType));
		*buflen = static_cast<int>(sizeof(GlobalPacketType));
		*address = Packets.front().From;
		*productid = Packets.front().Product;
		return 1;
	}
	// The packet peeked at index 0 read (Start_Talking_To marks the probe
	// it takes): taken out.
	void Mark_Read(int index) override
	{
		if (index == 0 && !Packets.empty()) {
			Packets.erase(Packets.begin());
		}
	}
};

void TestPreview()
{
	Players(2, 1);
	Global global;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &global;
	WOL::Channel.type = 0x29;
	Sends.clear();
	SentDownloading.clear();
	// The downloads (NetShare::Download_Preview, the lobby pass's, run for
	// real): each asks the host first (0x1A).
	auto downloads = [] {
		return static_cast<int>(std::count_if(Sends.begin(), Sends.end(),
			[](std::pair<int, int> const & sent) { return sent.first == 0x1A; }));
	};
	auto packet = [&](int command, char const * name, int node, unsigned short product) {
		Global::Packet p{};
		p.Bytes.Command = command;
		std::strcpy(p.Bytes.Name, name);
		p.From.Set(Network, NodeAddresses[node], 1234);
		p.Product = product;
		global.Packets.push_back(p);
	};
	// Raw bytes from the host's node.
	auto raw = [&](std::vector<unsigned char> const & bytes) {
		Global::Packet p{};
		std::memcpy(&p.Bytes, bytes.data(), bytes.size() < sizeof(p.Bytes) ? bytes.size() : sizeof(p.Bytes));
		p.From.Set(Network, NodeAddresses[1], 1234);
		p.Product = 0xAA04;
		global.Packets.push_back(p);
	};
	// The host's preview file as NetShare's host side writes it (the
	// picture's size, then its LZO packing): a 2 by 1 picture of one
	// colour.
	std::vector<unsigned char> picture(16, 0);
	int const sizes[3] = {2, 1, 1};
	std::memcpy(picture.data(), sizes, sizeof sizes);
	picture[12] = 0x00;
	picture[13] = 0x0F;
	std::vector<unsigned char> block(256, 0);
	BufferPipe sink(block.data(), static_cast<int>(block.size()));
	LZOPipe packer(0, 0x2000);
	packer.Put_To(&sink);
	int packed = packer.Put(picture.data(), static_cast<int>(picture.size()));
	packed += packer.Flush();
	std::vector<unsigned char> file(4 + static_cast<std::size_t>(packed), 0);
	int const pictureSize = static_cast<int>(picture.size());
	std::memcpy(file.data(), &pictureSize, 4);
	std::memcpy(file.data() + 4, block.data(), static_cast<std::size_t>(packed));
	// Its announcement (0x11: "Host" at +4, the size at +0xAF, the name at
	// +0xB3) and its one chunk (0x12: index and length at +0x18 and +0x1A,
	// the bytes at +0x1C).
	auto send_file = [&] {
		std::vector<unsigned char> info(0x1C7, 0);
		int const command = 0x11;
		std::memcpy(info.data(), &command, 4);
		std::strcpy(reinterpret_cast<char *>(info.data() + 4), "Host");
		int const size = static_cast<int>(file.size());
		std::memcpy(info.data() + 0xAF, &size, 4);
		std::strcpy(reinterpret_cast<char *>(info.data() + 0xB3), "W21WPREV.BIN");
		raw(info);
		std::vector<unsigned char> chunk(0x1C7, 0);
		int const chunkCommand = 0x12;
		std::memcpy(chunk.data(), &chunkCommand, 4);
		std::strcpy(reinterpret_cast<char *>(chunk.data() + 4), "Host");
		unsigned short const index = 0;
		unsigned short const length = static_cast<unsigned short>(file.size());
		std::memcpy(chunk.data() + 0x18, &index, 2);
		std::memcpy(chunk.data() + 0x1A, &length, 2);
		std::memcpy(chunk.data() + 0x1C, file.data(), file.size());
		raw(chunk);
	};
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	Check("preview: no packet", !WOL::Check_Preview_Mode() && downloads() == 0);
	packet(0x19, "Host", 1, 0xAA04);
	WOL::GamePhase = 1;
	Check("preview: phase 1", !WOL::Check_Preview_Mode() && global.Packets.size() == 1);
	WOL::GamePhase = 0;
	InitialValues::g_b73e40 = "host";
	Check("preview: the host is this player", !WOL::Check_Preview_Mode() && global.Packets.size() == 1);
	InitialValues::g_b73e40 = "Me";
	send_file();
	// The download: the ask (0x1A), REQ_SCENARIO (0x10) and the
	// announcement's acknowledgement (0x15) to the host (node 2 2 2 2 2 2),
	// all while PreviewDownloading holds; the picture made the lobby's
	// preview.
	Check("preview: downloaded", WOL::Check_Preview_Mode() && downloads() == 1
		&& Sends == std::vector<std::pair<int, int>>{{0x1A, 2}, {0x10, 2}, {0x15, 2}}
		&& SentDownloading == std::vector<bool>{true, true, true}
		&& !WOL::PreviewDownloading && global.Packets.empty() && ipx.RetryDelta == 0x1E && ipx.Timeout == 600
		&& global.RetryDelta == 0x1E && SessionClass::Instance.MPlayerCount == 2);
	Check("preview: the picture", ModemLobby::Preview != nullptr && ModemLobby::Preview->ImageSurface != nullptr
		&& ModemLobby::Preview->ImageSurface->GetWidth() == 2 && ModemLobby::Preview->ImageSurface->GetHeight() == 1);
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	std::remove("W21WPREV.BIN");
	packet(0x19, "Host", 1, 0xAA05);
	Check("preview: another product, taken", !WOL::Check_Preview_Mode() && downloads() == 1 && global.Packets.empty());
	packet(0x19, "Guest", 1, 0xAA04);
	Check("preview: another name", !WOL::Check_Preview_Mode() && downloads() == 1);
	packet(0x19, "Host", 0, 0xAA04);
	Check("preview: not the host's node", !WOL::Check_Preview_Mode() && downloads() == 1);
	packet(0x18, "Host", 1, 0xAA04);
	Check("preview: another command, left", !WOL::Check_Preview_Mode() && global.Packets.size() == 1);
	global.Packets.clear();
	Players(1, 0);
	packet(0x19, "Host", 1, 0xAA04);
	Check("preview: one user", !WOL::Check_Preview_Mode() && global.Packets.size() == 1);
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	ipx.GlobalChannel = nullptr;
	WOL::Channel = WOL::TChannel{};
}

void TestReports()
{
	Players(3, 1);
	auto report = [](int a, int b, int c) {
		WOL::ConnectResults[0] = a;
		WOL::ConnectResults[1] = b;
		WOL::ConnectResults[2] = c;
		Output.Items.clear();
		WOL::Report_Connection_Failures();
		return Texts(Output);
	};
	Check("reports: the host's forwarder, a local problem",
		report(-1, 2, 1) == std::vector<std::u16string>{u"forwarder", u"no link to Guest"});
	Check("reports: reported, host aborted",
		report(0, -1, 3) == std::vector<std::u16string>{u"Me reported", u"host aborted"});
	Check("reports: a guest's forwarder", report(2, -1, -1) == std::vector<std::u16string>{u"Me no forwarder"});
	Check("reports: nothing: failed to talk", report(-1, 7, -1) == std::vector<std::u16string>{u"failed to talk"});
	Players(3, -1);
	Check("reports: no host: nothing", report(0, 1, 2).empty());
	for (int & result : WOL::ConnectResults) {
		result = 0;
	}
}

// The guest's scenario (GUEST.MAP, ten bytes, no digest asked): listed in
// the session's maps and, with `present`, written in the test's directory.
MultiMission GuestMap;

void Guest_Scenario(bool present)
{
	SessionClass & session = SessionClass::Instance;
	std::strcpy(GuestMap.FileName, "GUEST.MAP");
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&GuestMap);
	std::strcpy(session.ScenarioFilename, "GUEST.MAP");
	session.unknown_8CC = 10;
	session.unknown_8AA[0] = 0;
	session.unknown_8D0 = false;
	std::remove("GUEST.MAP");
	if (present) {
		if (std::FILE * const file = std::fopen("GUEST.MAP", "wb")) {
			std::fputs("0123456789", file);
			std::fclose(file);
		}
	}
}

// The scenario's negotiation (0x795CD0) is converted (wave 22w): it runs
// for real over a global channel whose packets the test queues. The other
// players' answers are queued before Start_Game_Now: the session stays in
// the lobby (as NetShare::Init_Network leaves it), so the idle work
// (Game::CallBack) does not read the global channel and the answers wait
// for the negotiation.
//
// The connection paths' check (0x7947B0) is converted too (wave 22w): one
// pair, rows 0 ("Me") and 1 ("Host"), so this player talks to the host
// through Start_Talking_To (0x793D20, converted in wave 22u), for real:
// the host's NET_PORT_PROBE queued first (taken and marked read by the
// talk) and its side connected (0x0B), so the talk sends one probe (0x29
// to node 2) and holds. Refuse() instead has the host report a try (3)
// past this player's two retries, so the talk fails at once.
struct StartSeams
{
	W22wBox::Scope Box{0, 1}; // the real box, answered 0; its service run once
	// The boxes' texts, each with "?" unless the box was kind 0 (its dialog
	// 0xD0 with the OK button) and its service pumped.
	std::vector<std::u16string> Boxes() const
	{
		std::vector<std::u16string> texts;
		for (W22wBox::Shown const & box : Box.Boxes) {
			bool const plain = box.Dialog == 0xD0 && box.Buttons == std::vector<int>{1} && box.Pumped;
			texts.push_back(box.Text + (plain ? u"" : u"?"));
		}
		return texts;
	}
	// The channel is the manager's once installed: the failure path's
	// NetShare::Init_Network deletes it (IPXManagerClass::Init) and makes
	// its own, so a test that goes on afterwards installs a new one.
	Global * global = nullptr;

	StartSeams()
	{
		Install();
		Guest_Scenario(true);
		Sends.clear();
	}

	~StartSeams()
	{
		IPXManagerClass & ipx = IPXManagerClass::Instance;
		if (ipx.GlobalChannel == global) {
			delete global;
			ipx.GlobalChannel = nullptr;
		}
		ipx.IPXStatus = 0;
		ipx.Listening = 0;
		SessionClass::Instance.unknown_2E14 = 0;
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			row = nullptr;
		}
		SessionClass::Instance.MultiMission.Clear();
		std::remove("GUEST.MAP");
	}

	void Install()
	{
		SessionClass & session = SessionClass::Instance;
		session.unknown_2E14 = 1;
		session.unknown_2A14[0] = 0;
		session.unknown_2A14[1] = 1;
		session.unknown_2C14[0] = 0;
		session.unknown_2C14[1] = 0x0B; // the host's side connected
		session.PlayerRowNodes[0] = &Nodes[0];
		session.PlayerRowNodes[1] = &Nodes[1];
		// The other rows hold the open placeholder: the ports' allocation
		// compares each row's name with a player's, reading an empty row's
		// through null (FIX AllocatePortsEmptyRow).
		for (int row = 2; row < 8; ++row) {
			session.PlayerRowNodes[row] = NetShare::OpenSlot;
		}
		IPXManagerClass & ipx = IPXManagerClass::Instance;
		if (global != nullptr && ipx.GlobalChannel == global) {
			delete global;
		}
		global = new Global();
		ipx.IPXStatus = 1;
		ipx.Listening = 1;
		ipx.GlobalChannel = global;
		Probe();
	}

	// The host's NET_PORT_PROBE, first in the queue.
	void Probe()
	{
		Global::Packet p{};
		p.Bytes.Command = 0x29;
		std::strcpy(p.Bytes.Name, "Host");
		p.From.Set(Network, NodeAddresses[1], 1234);
		p.Product = 0xAA04;
		global->Packets.insert(global->Packets.begin(), p);
	}

	// The talk refused: no probe, and the host at its try 3 (result 4),
	// past this player's two retries (no firewalls).
	void Refuse()
	{
		if (!global->Packets.empty() && global->Packets.front().Bytes.Command == 0x29) {
			global->Packets.erase(global->Packets.begin());
		}
		SessionClass::Instance.unknown_2C14[1] = 4;
	}

	// A packet from node `node` named `name` (this product's).
	void Answer(int command, char const * name, int node)
	{
		Global::Packet p{};
		p.Bytes.Command = command;
		std::strcpy(p.Bytes.Name, name);
		p.From.Set(Network, NodeAddresses[node], 1234);
		p.Product = 0xAA04;
		global->Packets.push_back(p);
	}
};

// The network brought up again (NetShare::Init_Network, wave 21b): the
// session in the lobby, a UDP interface made, the IPX manager's timing
// (every 30 ticks, a 600-tick time-out). The interface is deleted and the
// marks cleared after the look.
bool Networked()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass const & ipx = IPXManagerClass::Instance;
	bool const ok = session.InLobby && dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance) != nullptr
		&& ipx.RetryDelta == 0x1E && ipx.Timeout == 600;
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	session.InLobby = false;
	return ok;
}

// The pregame set-up run (NetShare::Pregame_Setup, wave 21b): the
// scenario's TechLevel the session's ScenarioIndex (6 from FreshStart),
// the players counted, bits 6 and 7 of the special flags set.
bool Pregamed()
{
	SessionClass const & session = SessionClass::Instance;
	return ScenarioClass::Instance->TechLevel == 6 && session.MPlayerCount == NodeNameType::Array.Count
		&& (EventClass::SpecialFlags & 0xC0u) == 0xC0u;
}

// The lobby's interface FreshStart lends: the UDP one Init_Network
// leaves. The start discards its buffers unchecked (FIX
// WOLStartGameNullInterface), and the ports' allocation calls UDP slots on
// whatever interface there is (FIX AllocatePortsUdpSlots).
WinsockInterfaceClass * LobbyInterface = nullptr;

void FreshStart()
{
	SessionClass & session = SessionClass::Instance;
	// In the lobby, as NetShare::Init_Network leaves the session: the idle
	// work then leaves the global channel to the negotiation.
	session.InLobby = true;
	if (WinsockInterfaceClass::Instance == nullptr) {
		WinsockInterfaceClass::Instance = new UDPInterfaceClass;
	}
	LobbyInterface = WinsockInterfaceClass::Instance;
	session.Config.ScenarioIndex = 6;
	session.MPlayerCount = -1;
	ScenarioClass::Instance->TechLevel = -1;
	EventClass::SpecialFlags = 0;
	session.GameMode = 4;
	session.unknown_0C = 0;
	session.UseRouter = false;
	session.idxSide = 3;
	for (unsigned short & port : session.Ports) {
		port = 0;
	}
	for (int & ping : WOL::PingTimes) {
		ping = 0;
	}
	session.MPStats[3].Resends = 5;
	WOL::GameFlags = 0;
	WOL::StartRequested = true;
	WOL::StartingGame = false;
	WOL::ChatMuted = false;
	WOL::ChatHeld = 1;
	WOL::Squad1[0] = 'x';
	WOL::Squad2[0] = 'y';
	Events.clear();
	Output.Items.clear();
	RouteServer::Port = 0;
	Unsorted::CurrentFrame = 77;
}

void TestStartGuest()
{
	Players(2, 1);
	FreshStart();
	SessionClass & session = SessionClass::Instance;
	// The host's port word (protocol 1: the first two network bytes), which
	// the paths' check puts into Ports (SessionClass::Allocate_Ports,
	// 0x69BD60, converted in wave 22u; 1234 for this player's zero word).
	Nodes[1].Address[0] = 0x14;
	Nodes[1].Address[1] = 0x05; // 1300
	session.Config.GameSpeed = 2;
	WOL::PingTimes[1] = 300;
	WOL::GameFlags = 0x100;
	RouteServer::OwnPort = 0x12340000;
	W21w::Chat chat;
	StartSeams seams;
	seams.Answer(0x0B, "Host", 1); // the host's GO
	WOL::Start_Game_Now();
	Check("guest: the probe, READY_TO_GO to the host, its GO taken",
		Sends == std::vector<std::pair<int, int>>{{0x29, 2}, {0x13, 2}} && seams.global->Packets.empty()
		&& std::strcmp(ScenarioClass::Instance->FileName, "GUEST.MAP") == 0);
	Check("guest: ports", session.Ports[0] == 1234 && session.Ports[1] == 1300 && RouteServer::OwnPort == 0x12340514);
	Check("guest: side reset", session.idxSide == 0);
	Check("guest: timing", Game::Network::MaxAhead == 30 && Game::Network::FrameSendRate == 5
		&& session.PrecalcDesiredFrameRate == 0 && session.PrecalcMaxAhead == 0 && Game::Network::LatencyFudge == 1
		&& session.MaxMaxAhead == 30);
	IPXManagerClass const & ipx = IPXManagerClass::Instance;
	Check("guest: the worst ping's timing (18 + 21 frames)", ipx.RetryDelta == 39 && ipx.MaxRetries == 0xFFFFFFFFu
		&& ipx.Timeout == 312);
	Check("guest: statistics cleared, options, frame", session.MPStats[3].Resends == 0 && RouteServer::Port == 1237
		&& GameOptionsClass::Instance.GameSpeed == 2 && Unsorted::CurrentFrame == 0);
	Check("guest: clan squads", std::strcmp(WOL::Squad1, "Me,") == 0 && std::strcmp(WOL::Squad2, "Host,") == 0);
	Check("guest: started, the lobby's interface kept", Pregamed() && WinsockInterfaceClass::Instance == LobbyInterface
		&& chat.Leaves == 1
		&& WOL::ChatMuted && !WOL::StartRequested && !WOL::StartingGame
		&& WOL::ChatHeld == 0); // cleared by the paths' check (0x7947B0)
	Check("guest: EV_STARTGAME", Events == std::vector<void *>{WOL::Events[WOL::EventStartGame]});
	Check("guest: verify results reset", WOL::ConnectResults[0] == -1 && WOL::ConnectResults[7] == -1);
}

void TestStartHost()
{
	Players(3, 0);
	FreshStart();
	SessionClass & session = SessionClass::Instance;
	session.Config.GameSpeed = 0;
	session.unknown_0C = 3;
	WOL::PingTimes[2] = 1200;
	WOL::GameSeats[0].Side = 0;
	WOL::GameSeats[1].Side = 1;
	WOL::GameSeats[2].Side = 0;
	WOL::MatchState = 4;
	W21w::Chat chat;
	StartSeams seams;
	seams.Answer(0x13, "Host", 1); // READY_TO_GO from both
	seams.Answer(0x13, "Guest", 2);
	WOL::Start_Game_Now();
	Check("host: the probe, GO to both", Sends == std::vector<std::pair<int, int>>{{0x29, 2}, {0x0B, 2}, {0x0B, 3}}
		&& seams.global->Packets.empty() && Pregamed());
	Check("host: side kept in a world domination match", session.idxSide == 3);
	Check("host: timing", Game::Network::MaxAhead == 40 && Game::Network::FrameSendRate == 10
		&& session.PrecalcDesiredFrameRate == 60 && Game::Network::LatencyFudge == 2 && session.PrecalcMaxAhead == 60);
	IPXManagerClass const & ipx = IPXManagerClass::Instance;
	Check("host: the worst ping's timing (72 + 86 frames)", ipx.RetryDelta == 158 && ipx.Timeout == 1264);
	Check("host: squads by side", std::strcmp(WOL::Squad1, "Me,Guest,") == 0 && std::strcmp(WOL::Squad2, "Host,") == 0);
	Check("host: match reset", WOL::MatchState == 0xB && WOL::MatchTimeout == -1 && WOL::MatchResult == 0);
	WOL::GameSeats[1].Side = 0;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
}

void TestStartDefaults()
{
	Players(2, 0);
	FreshStart();
	SessionClass & session = SessionClass::Instance;
	session.Config.GameSpeed = 4;
	StartSeams seams;
	W21w::Chat chat;
	seams.Answer(0x13, "Host", 1);
	WOL::Start_Game_Now();
	Check("defaults: speed 4", Game::Network::MaxAhead == 20 && session.PrecalcDesiredFrameRate == 15
		&& session.PrecalcMaxAhead == 20 && Game::Network::LatencyFudge == 1);
	FreshStart();
	session.Config.GameSpeed = 9;
	WOL::PingTimes[1] = 1000;
	seams.Probe();
	seams.Answer(0x13, "Host", 1);
	WOL::Start_Game_Now();
	Check("defaults: other speed, ping 1000", Game::Network::MaxAhead == 10 && session.PrecalcDesiredFrameRate == 10
		&& session.PrecalcMaxAhead == 10);
	Check("defaults: no squads outside the flags", WOL::Squad1[0] == 0 && WOL::Squad2[0] == 0);
	Check("defaults: the probe and GO each time",
		Sends == std::vector<std::pair<int, int>>{{0x29, 2}, {0x0B, 2}, {0x29, 2}, {0x0B, 2}});
	session.Config.GameSpeed = 0;
}

void TestStartFails()
{
	Players(2, 1);
	FreshStart();
	SessionClass & session = SessionClass::Instance;
	WOL::GamePhase = 2;
	WOL::GameStartSent = true;
	W21w::Chat chat;
	StartSeams seams;
	seams.Refuse();
	// The dialog with the output on the stack, so it is the top one again
	// once the real message box is closed.
	UI::DialogStack[0] = UI::DialogStackEntry{&Top, 0};
	UI::DialogCount = 1;
	// No such scenario, and it is not to be fetched (unknown_8D0, not the
	// random map): NO_SCENARIO to the host, 2. The host's GO ends the wait.
	std::strcpy(session.ScenarioFilename, "OTHER.MAP");
	session.unknown_8D0 = true;
	seams.Answer(0x0B, "Host", 1);
	WOL::Start_Game_Now();
	Check("fail: mismatch told", seams.Boxes() == std::vector<std::u16string>{u"no match"}
		&& Sends == std::vector<std::pair<int, int>>{{0x29, 2}, {0x14, 2}});
	Check("fail: reset", WOL::GamePhase == 0 && !WOL::GameStartSent && !WOL::StartRequested && !WOL::StartingGame
		&& WOL::ChatMuted && WOL::ChatHeld == 0 && !Pregamed());
	Check("fail: the network brought up again", Networked());
	Check("fail: reported", Texts(Output) == std::vector<std::u16string>{u"failed to talk"});
	Check("fail: EV_EXIT, channel left", Events == std::vector<void *>{WOL::Events[WOL::EventExit]} && chat.Leaves == 1);
	Check("fail: not away", !WOL::IsAway && WOL::AwayMessage == u"");
	Check("fail: the session untouched", session.idxSide == 3);

	FreshStart();
	session.unknown_0C = 2;
	WOL::MatchState = 3;
	// The scenario found, READY_TO_GO sent; the host's DONT_GO gives 1.
	Guest_Scenario(true);
	seams.Install();
	Sends.clear();
	seams.Answer(0x2A, "Host", 1);
	WOL::Start_Game_Now();
	Check("fail: no box for 1", seams.Boxes().size() == 1
		&& Sends == std::vector<std::pair<int, int>>{{0x29, 2}, {0x13, 2}});
	Check("fail: the host's node marked aborted", WOL::ConnectResults[1] == 3 && WOL::ConnectResults[0] == -1);
	Check("fail: verified, the network brought up again", Networked() && !Pregamed());
	Check("fail: quick match: away, match reset", WOL::IsAway && WOL::AwayMessage == u"in a quick match"
		&& WOL::MatchState == 0xB && WOL::ChatHeld == 0); // the paths' check cleared it
	WOL::IsAway = false;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
	session.unknown_0C = 0;
	UI::DialogCount = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::TopDialog = &Top;
}

// The seven placeholders, named so that no player matches (FindNode
// compares a name with each first; the executable reads their names
// through null without them).
NodeNameType Placeholders[7] = {};

void Set_Placeholders(bool on)
{
	char16_t const * const names[7] = {u"<open>", u"<closed>", u"<easy>", u"<normal>", u"<hard>", u"<waiting>",
		u"<observer>"};
	NodeNameType ** const slots[7] = {&NetShare::OpenSlot, &NetShare::ClosedSlot, &NetShare::EasyAISlot,
		&NetShare::NormalAISlot, &NetShare::HardAISlot, &NetShare::WaitingSlot, &NodeNameType::OpenObserverSlot};
	for (int i = 0; i < 7; ++i) {
		for (int c = 0; names[i][c] != 0; ++c) {
			Placeholders[i].Name[c] = names[i][c];
		}
		*slots[i] = on ? &Placeholders[i] : nullptr;
	}
}

} // namespace

int main()
{
	Set_Placeholders(true);
	W20wStrings::Scope strings({
		{"TXT_TALK_REPORTED_PROBLEM", u"%s reported"},
		{"TXT_TALK_LOCAL_PROBLEM", u"no link to %s"},
		{"TXT_TALK_FORWARDER_PROBLEM_GUES", u"forwarder"},
		{"TXT_TALK_FORWARDER_PROBLEM_HOST", u"%s no forwarder"},
		{"TXT_TALK_HOST_ABORTED", u"host aborted"},
		{"TXT_FAILED_TO_TALK", u"failed to talk"},
		{"TXT_SCENARIOS_DO_NOT_MATCH", u"no match"},
		{"TXT_AWAY_QUICKMATCH", u"in a quick match"},
	});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::PostMessageHandler = &Post;
	Platform::DestroyWindowHandler = [](void * window) {
		Destroyed.push_back(window);
		return 1;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Shown.emplace_back(window, command);
		return 1;
	};
	Platform::SetEventHandler = &Event;
	static char exitEvent = 0;
	static char startEvent = 0;
	WOL::Events[WOL::EventExit] = &exitEvent;
	WOL::Events[WOL::EventStartGame] = &startEvent;
	WOL::PumpHeld = true;
	// Init_Network writes RA2MD.INI where the test runs: a directory of its own.
	mkdir("w21w_gamestart.d", 0755);
	if (chdir("w21w_gamestart.d") != 0) {
		std::printf("FAIL cannot enter w21w_gamestart.d\n");
		return 1;
	}
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario; // Pregame_Setup writes its TechLevel
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		UI::TopDialog = &Top;
		TestMarks();
		TestProc();
		TestUsersToSession();
		{
			// Check_Preview_Mode makes the session's players, calling the
			// interface unchecked (FIX WOLSessionPlayersNullInterface).
			W21w::NetUtil net; // asked each player's ping unchecked (FIX WOLSessionPlayersNullNetUtil)
			// The preview's surface made through DirectDraw unchecked (FIX
			// DSurfaceNoDirectDraw): one that makes none.
			FakeDirectDraw directDraw;
			Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
			Platform::DirectDraw = &directDraw;
			auto * const broadcasts = new Broadcasts;
			WinsockInterfaceClass * const savedInterface = WinsockInterfaceClass::Instance;
			WinsockInterfaceClass::Instance = broadcasts;
			TestPreview();
			WinsockInterfaceClass::Instance = savedInterface;
			delete broadcasts;
			Platform::DirectDraw = savedDirectDraw;
		}
		TestReports();
		TestStartGuest();
		TestStartHost();
		TestStartDefaults();
		TestStartFails();
		delete WinsockInterfaceClass::Instance; // the lobby's (FreshStart)
		WinsockInterfaceClass::Instance = nullptr;
	}
	ScenarioClass::Instance = savedScenario;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w21w_gamestart.d\n");
		return 1;
	}
	WOL::PumpHeld = false;
	WOL::Events[WOL::EventExit] = nullptr;
	WOL::Events[WOL::EventStartGame] = nullptr;
	Platform::DialogItemHandler = savedItems;
	Platform::SendMessageHandler = nullptr;
	Platform::PostMessageHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	UI::TopDialog = nullptr;
	NodeNameType::Array.Clear();
	WOL::Users.Clear();
	InitialValues::g_b73e40 = Wstring();
	Set_Placeholders(false);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
