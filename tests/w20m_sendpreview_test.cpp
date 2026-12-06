// VERIFIES 0x5E7EB0
// VERIFIES 0x694760
//
// NetShare::Send_Preview (ledger: PreviewClass::SendPreview), wave 20b,
// middle range. Expected values by hand from the disassembly:
//
// - Nothing without a preview or without another player: no options, no
//   packet, no file.
// - Three players ("me", "ann", "bob") outside the internet, in GameMode
//   0 (in GameMode 3 and 4 the idle work, Game::CallBack, services the
//   global channel itself and would take the answers first): the
//   options "W80,88,2,5,2" (Width, Height, StartX, StartY,
//   NumberStartingPoints) and per start ",tile X,tile Y,cell X,cell Y"
//   (the two generator starts (10, 11) and (20, 21), the rest (0, 0);
//   waypoint 0 at (30, 31), the others not set: (0, 0)) reach the chat
//   object (Send_Public_Game_Options with one); "ann" and "bob" are each
//   sent command 0x19 with the handle "me" (0x1C7 bytes, acknowledged);
//   the ready answers (0x1A) counted once a player (a stray command 0x33
//   and a second answer of "ann" are not counted); Preview.bin holds the
//   picture's size and its LZO packing, which unpacks to what
//   CreatePalettedPreview(64) makes; the manager's timing ends at 0x1E,
//   -1, 600.
// - The upload (Send_Remote_File, 0x694760, wave 21b: "Preview.bin", mode
//   3, to every other node, no progress screen), scripted on the channel:
//   the announcement (command 0x11, 0x1C7 bytes: "me" at +4, the file's
//   size at +0xAF, its name at +0xB3) to "ann" and "bob" (acknowledged);
//   their answers 0x15 read (a stray 0x33 not counted); then each chunk of
//   0xC0 bytes (command 0x12, 0xDC bytes: "me", the chunk's index and
//   length words at +0x18 and +0x1A, the bytes at +0x1C; the last chunk's
//   unread tail keeps the chunk before's bytes, the buffer being reused)
//   to "ann", then to "bob". The channel sends nothing it queues, so every
//   wait ends at once.
// - On the internet (GameMode 4), "Z3" goes to the chat object after the
//   options and nothing else is sent when this machine's firewall
//   behaviour is known without bit 0, when a player's row reports such a
//   behaviour, or when a player's address is not the session's for its
//   row. (With none of these the upload runs as above, the idle work
//   then servicing the channel: not run here.)
//
// The countdowns run out only after 1,200 and 1,800 ticks of 16 ms (19
// and 29 seconds of wall clock), so their running out is not tested.
#include "runtime/fixes.h"
#include "w13s_ddraw.h"
#include "w19l_callbackprobe.h"
#include "w19n_fakechat.h"

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mapseed/rmgcells.h"
#include "runtime/bufferpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/pending.h"
#include "rules/rulesclass.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "winsock/firewallhelperclass.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// ---- the picture -----------------------------------------------------------

struct StretchSurface : FakeDDSurface
{
	using FakeDDSurface::FakeDDSurface;

	int Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
		unsigned flags, Platform::DDBltFX * fx) override
	{
		if (source == nullptr || sourceRect == nullptr || destRect == nullptr) {
			return FakeDDSurface::Blt(destRect, source, sourceRect, flags, fx);
		}
		auto * const from = static_cast<FakeDDSurface *>(source);
		int const dw = destRect->Right - destRect->Left;
		int const dh = destRect->Bottom - destRect->Top;
		int const sw = sourceRect->Right - sourceRect->Left;
		int const sh = sourceRect->Bottom - sourceRect->Top;
		for (int y = 0; y < dh; ++y) {
			for (int x = 0; x < dw; ++x) {
				Word(destRect->Left + x, destRect->Top + y)
					= from->Word(sourceRect->Left + x * sw / dw, sourceRect->Top + y * sh / dh);
			}
		}
		return Platform::DD_OK;
	}
};

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<StretchSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<StretchSurface>> Made;
};

MakingDirectDraw directDraw;

// A 20 x 10 picture of a few colours.
DSurface * Picture()
{
	DSurface * const surface = new DSurface(20, 10, true, false);
	auto & fake = *static_cast<StretchSurface *>(surface->VideoSurfacePtr);
	for (int y = 0; y < 10; ++y) {
		for (int x = 0; x < 20; ++x) {
			fake.Word(x, y) = static_cast<unsigned short>((x < 10 ? 0xF800 : 0x07E0) + (y < 5 ? 0 : 0x001F));
		}
	}
	return surface;
}

// ---- the network -----------------------------------------------------------

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host;
	int Ack;
};

// An answer waiting on the global channel: its command and the node it
// comes from.
struct Answer
{
	int Command;
	int Node;
};

NodeNameType Nodes[3] = {};

IPXAddressClass Address_Of(int node)
{
	IPXAddressClass address;
	std::memcpy(&address, Nodes[node].Address, sizeof address);
	return address;
}

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1, ack_req});
		return 1;
	}

	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		if (Answers.empty()) {
			return 0;
		}
		Answer const answer = Answers.front();
		Answers.pop_front();
		Asked.push_back(*buflen);
		// Send_Remote_File takes the answers into a 0x1B8-byte buffer
		// while offering 0x1C7 (FIX SendFileAckBuffer): a whole packet
		// overwrites the registers saved above it in the executable, so
		// the answers fill only that buffer unless Fixes is on.
		int const size = Fixes::Enabled ? 0x1C7 : 0x1B8;
		std::memset(buf, 0, size);
		std::memcpy(buf, &answer.Command, sizeof answer.Command);
		*buflen = size;
		*address = Address_Of(answer.Node);
		*productid = 0xAA04;
		return 1;
	}

	std::vector<Sent> Sends;
	std::deque<Answer> Answers;
	std::vector<int> Asked;
};

Channel * channel = nullptr;

struct Chat : W19nFakeChat
{
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Options.push_back(options);
		return 0;
	}
	std::vector<std::string> Options;
};

void Copy(WideChar * to, char16_t const * from)
{
	int i = 0;
	for (; from[i] != 0; ++i) {
		to[i] = from[i];
	}
	to[i] = 0;
}

// "me", "ann" and "bob" at 10.0.0.1, .2 and .3, the rows 0, 1 and 2 theirs
// and the session's addresses for the rows theirs; no firewall known.
void Fresh_Lobby(int count)
{
	char16_t const * const names[3] = {u"me", u"ann", u"bob"};
	NodeNameType::Array.Clear();
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < 8; ++i) {
		session.PlayerRowNodes[i] = nullptr;
		session.PlayerFirewall[i] = 0;
	}
	for (int i = 0; i < count; ++i) {
		std::memset(&Nodes[i], 0, sizeof Nodes[i]);
		Copy(Nodes[i].Name, names[i]);
		IPXAddressClass address;
		std::memset(&address, 0, sizeof address);
		address.NetworkNumber[0] = 0x34;
		address.NetworkNumber[1] = 0x12;
		address.NodeAddress[0] = 10;
		address.NodeAddress[3] = static_cast<unsigned char>(i + 1);
		std::memcpy(Nodes[i].Address, &address, sizeof address);
		NodeNameType::Array.AddItem(&Nodes[i]);
		session.PlayerRowNodes[i] = &Nodes[i];
		session.unknown_2994[i] = address;
	}
	std::strcpy(session.Handle, "me");
	FirewallHelperClass::Instance.Behavior = 0;
	channel->Sends.clear();
	channel->Answers.clear();
	channel->Asked.clear();
}

// The settings, then each start: ten fields with values, six starts of
// four zeros.
std::string const Options = std::string("W80,88,2,5,2,10,11,30,31,20,21,0,0") + ",0,0,0,0,0,0,0,0,0,0,0,0"
	+ ",0,0,0,0,0,0,0,0,0,0,0,0";

// The request every other player is sent: command 0x19 and "me".
bool Requests(std::vector<Sent> const & sends)
{
	if (sends.size() < 2) {
		return false;
	}
	std::vector<unsigned char> expected(0x1C7, 0);
	expected[0] = 0x19;
	std::memcpy(expected.data() + 4, "me", 3);
	return sends[0].Bytes == expected && sends[1].Bytes == expected && sends[0].Host == 2 && sends[1].Host == 3
		&& sends[0].Ack == 1 && sends[1].Ack == 1;
}

std::vector<unsigned char> Read_File(char const * name)
{
	std::ifstream file(name, std::ios::binary);
	return std::vector<unsigned char>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// What CreatePalettedPreview(64) makes of `preview`, as bytes.
std::vector<unsigned char> Paletted(PreviewClass & preview)
{
	int bytes = 0;
	void * const block = preview.CreatePalettedPreview(0x40, bytes);
	unsigned char const * const data = static_cast<unsigned char const *>(block);
	std::vector<unsigned char> copy(data, data + bytes);
	::operator delete(block);
	return copy;
}

// The colours of Picture(): the paletted preview's first four palette
// entries. The executable leaves the 60 entries past them as the heap had
// them (FIX PreviewPaletteUnset zeroes them), so the default build compares
// every byte but those; each pixel is an exact match among the first four,
// so the indices do not depend on them.
int const PictureColours = 4;

// Preview.bin's size word and its packed bytes unpacked.
bool File_Holds(std::vector<unsigned char> const & file, std::vector<unsigned char> const & picture)
{
	if (file.size() < 4) {
		return false;
	}
	int size = 0;
	std::memcpy(&size, file.data(), 4);
	if (size != static_cast<int>(picture.size())) {
		return false;
	}
	std::vector<unsigned char> out(picture.size() + 64, 0);
	BufferPipe sink(out.data(), static_cast<int>(out.size()));
	LZOPipe unpacker(1, 0x2000);
	unpacker.Put_To(&sink);
	unpacker.Put(file.data() + 4, static_cast<int>(file.size()) - 4);
	unpacker.Flush();
	if (sink.Index != size) {
		return false;
	}
	std::size_t const unsetFrom = 0xC + PictureColours * 2;
	std::size_t const unsetTo = 0xC + 0x40 * 2;
	for (std::size_t i = 0; i < picture.size(); ++i) {
		if (!Fixes::Enabled && i >= unsetFrom && i < unsetTo) {
			continue;
		}
		if (out[i] != picture[i]) {
			return false;
		}
	}
	return true;
}

// The upload after the two requests: the announcement to "ann" and "bob",
// then each chunk to "ann" and "bob" in turn, as Send_Remote_File builds
// them from `file` (its chunk buffer reused: a short last chunk keeps the
// earlier chunk's bytes past its length).
bool Uploaded(std::vector<Sent> const & sends, std::vector<unsigned char> const & file)
{
	std::size_t const chunks = (file.size() + 0xBF) / 0xC0;
	if (sends.size() != 2 + 2 + chunks * 2) {
		std::printf("  %zu sends, expected %zu\n", sends.size(), 4 + chunks * 2);
		return false;
	}
	// Send_Remote_File's stack packets: the bytes it never writes hold
	// whatever its stack held (FIX SendFilePacketsZeroed zeroes them), so
	// the default build compares only the bytes written (-1 marks the
	// others).
	auto const put = [](std::vector<int> & packet, std::size_t at, void const * bytes, std::size_t count) {
		for (std::size_t i = 0; i < count; ++i) {
			packet[at + i] = static_cast<unsigned char const *>(bytes)[i];
		}
	};
	auto const same = [](std::vector<unsigned char> const & sent, std::vector<int> const & expected) {
		if (sent.size() != expected.size()) {
			return false;
		}
		for (std::size_t i = 0; i < sent.size(); ++i) {
			int const want = expected[i] < 0 ? (Fixes::Enabled ? 0 : -1) : expected[i];
			if (want >= 0 && sent[i] != want) {
				return false;
			}
		}
		return true;
	};
	std::vector<int> info(0x1C7, -1);
	int const announce = 0x11;
	put(info, 0, &announce, 4);
	put(info, 4, "me", 3);
	int const size = static_cast<int>(file.size());
	put(info, 0xAF, &size, 4);
	put(info, 0xB3, "Preview.bin", 12);
	for (int k = 0; k < 2; ++k) {
		if (!same(sends[2 + k].Bytes, info) || sends[2 + k].Host != 2 + k || sends[2 + k].Ack != 1) {
			std::printf("  announcement %d differs\n", k);
			return false;
		}
	}
	std::vector<int> chunk(0xDC, -1);
	int const command = 0x12;
	put(chunk, 0, &command, 4);
	put(chunk, 4, "me", 3);
	for (std::size_t c = 0; c < chunks; ++c) {
		std::size_t const offset = c * 0xC0;
		std::size_t const length = std::min<std::size_t>(0xC0, file.size() - offset);
		unsigned short const words[2] = {static_cast<unsigned short>(c), static_cast<unsigned short>(length)};
		put(chunk, 0x18, words, 4);
		put(chunk, 0x1C, file.data() + offset, length);
		for (int k = 0; k < 2; ++k) {
			Sent const & sent = sends[4 + c * 2 + static_cast<std::size_t>(k)];
			if (!same(sent.Bytes, chunk) || sent.Host != 2 + k || sent.Ack != 1) {
				std::printf("  chunk %zu to %d differs\n", c, k);
				return false;
			}
		}
	}
	return true;
}

void TestNothing(PreviewClass & preview, Chat & chat)
{
	Fresh_Lobby(3);
	SessionClass::Instance.GameMode = 3;
	NetShare::Send_Preview(nullptr);
	Check("no preview: nothing", chat.Options.empty() && channel->Sends.empty());
	Fresh_Lobby(1);
	NetShare::Send_Preview(&preview);
	Check("alone: nothing", chat.Options.empty() && channel->Sends.empty());
}

void TestLan(PreviewClass & preview, Chat & chat)
{
	Fresh_Lobby(3);
	SessionClass::Instance.GameMode = 0;
	channel->Answers = {{0x33, 1}, {0x1A, 1}, {0x1A, 1}, {0x1A, 2}, {0x33, 2}, {0x15, 1}, {0x15, 2}};
	std::filesystem::remove("Preview.bin");
	chat.Options.clear();
	NetShare::Send_Preview(&preview);
	Check("players: the options", chat.Options == std::vector<std::string>{Options});
	Check("players: the requests", Requests(channel->Sends));
	Check("players: every answer read", channel->Answers.empty() && channel->Asked.size() == 7
		&& channel->Asked[0] == 0x1C7 && channel->Asked[6] == 0x1C7);
	std::vector<unsigned char> const file = Read_File("Preview.bin");
	Check("players: the file", File_Holds(file, Paletted(preview)));
	Check("players: the file sent", Uploaded(channel->Sends, file));
	IPXManagerClass const & manager = IPXManagerClass::Instance;
	Check("players: the timing", manager.RetryDelta == 0x1E && manager.MaxRetries == -1 && manager.Timeout == 600);

	// Only "ann" answers: the wait goes on until "bob" does too, then the
	// upload's acknowledgements.
	Fresh_Lobby(3);
	channel->Answers = {{0x1A, 1}, {0x1A, 1}, {0x1A, 2}, {0x15, 2}, {0x15, 1}};
	chat.Options.clear();
	NetShare::Send_Preview(&preview);
	// The file written again (the same bytes but the palette's unset
	// entries in the default build).
	std::vector<unsigned char> const again = Read_File("Preview.bin");
	Check("players: the second answer waited for", File_Holds(again, Paletted(preview))
		&& Uploaded(channel->Sends, again) && channel->Answers.empty());
}

void TestInternet(PreviewClass & preview, Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	struct Case
	{
		char const * Name;
		unsigned Own;
		unsigned Bob;
		bool BobElsewhere;
	};
	Case const cases[] = {
		{"internet: own firewall", 2, 0, false},
		{"internet: a player's NAT", 1, 4, false},
		{"internet: a player's other address", 0, 1, true},
	};
	for (Case const & c : cases) {
		Fresh_Lobby(3);
		session.GameMode = 4;
		FirewallHelperClass::Instance.Behavior = c.Own;
		session.PlayerFirewall[2] = c.Bob;
		if (c.BobElsewhere) {
			session.unknown_2994[2].NodeAddress[3] = 9;
		}
		channel->Answers = {{0x1A, 1}, {0x1A, 2}};
		chat.Options.clear();
		NetShare::Send_Preview(&preview);
		Check(c.Name, chat.Options == std::vector<std::string>{Options, "Z3"} && channel->Sends.empty()
			&& channel->Answers.size() == 2);
	}
	FirewallHelperClass::Instance.Behavior = 0;
	session.GameMode = 0;
}

} // namespace

int main()
{
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w20m_sendpreview.d";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);

	RulesClass::Instance = new RulesClass;
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	CallBackProbe::Probe idle{[]() {}};

	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Width = 80;
	scenario.Height = 88;
	scenario.StartX = 2;
	scenario.StartY = 5;
	scenario.NumberStartingPoints = 2;
	scenario.SetWaypoint(0, CellStruct{30, 31});
	RMG::StartCount = 2;
	RMG::StartTiles[0][0] = 10;
	RMG::StartTiles[0][1] = 11;
	RMG::StartTiles[1][0] = 20;
	RMG::StartTiles[1][1] = 21;
	Chat chat;
	WOL::Chat = &chat;
	PreviewClass preview;
	preview.ImageSurface = Picture();

	TestNothing(preview, chat);
	TestLan(preview, chat);
	TestInternet(preview, chat);

	delete preview.ImageSurface;
	preview.ImageSurface = nullptr;
	WOL::Chat = nullptr;
	RMG::StartCount = 0;
	scenario.ClearWaypoints();
	ScenarioClass::Instance = savedScenario;
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	NodeNameType::Array.Clear();
	SessionClass::Instance.Handle[0] = 0;
	DSurface::WindowedMode = false;
	Platform::DirectDraw = nullptr;
	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
