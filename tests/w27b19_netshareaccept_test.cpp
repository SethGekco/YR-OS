// NetShare::Ask_For_Accept_LAN and Clear_Own_Accept (wave 27, w27b19).
// Expected values by hand from the disassembly.
// Ask_For_Accept_LAN (0x5E35A0): a 0x1C7-byte packet zeroed, command 0x28
// in its first word, SessionClass::Handle (0xA8B380) strcpy'd after it;
// for each node from 1 below NodeNameType::Array.Count (read once,
// 0xA8DA84) IPXManagerClass::Send_Global_Message (0x5410F0, on 0xA8E9C0)
// of the packet, 0x1C7 bytes, ack 1, to the node's address (+0x28), port
// 0, id 0, then Game::CallBack (0x48D080).
// Clear_Own_Accept (0x5E3700): SessionClass +0x2878 (0xA8DAB0) cleared,
// then a tail jump to WOL::Clear_Accept_Button (0x7A27D0) with a chat
// object (0xAC116C) or NetShare::Clear_Accept_Button (0x5E23A0) without;
// both send 0x4DC (0, 0) to the top dialog's (0xB72F44) control 0x59F.
#include "w19n_fakechat.h"

#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "platform/window.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

// Game::CallBack asks the first in-game movie whether it waits: each call
// noted with the packets queued by then.
std::vector<int> CallBacks;
IPXGlobalConnClass * Watched = nullptr;

class CallBackWatch : public MovieHandle
{
public:
	bool AdvanceFrame() override { return true; }
	bool Waiting() override
	{
		CallBacks.push_back(Watched != nullptr ? Watched->Queue->SendQueued : -1);
		return false;
	}
	void Pause(int) override {}
	void Stop() override {}
	bool FramesLeft() override { return false; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}
};

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const Nodes[3][6] = {{10, 11, 12, 13, 14, 15}, {20, 21, 22, 23, 24, 25}, {30, 31, 32, 33, 34, 35}};
NodeNameType nodes[3]{};

int Read_Int(char const * data)
{
	int value;
	std::memcpy(&value, data, sizeof value);
	return value;
}

// VERIFIES 0x5E35A0
void TestAskForAcceptLAN()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	session.GameMode = 0; // CallBack serves no channel
	char savedHandle[sizeof session.Handle];
	std::memcpy(savedHandle, session.Handle, sizeof savedHandle);
	std::memset(session.Handle, 'Z', sizeof session.Handle);
	std::strcpy(session.Handle, "Host");

	CallBackWatch watch;
	Game::InGameMovies.AddItem(&watch);

	for (int count = 0; count <= 3; ++count) {
		IPXGlobalConnClass global{8, 4, 0x300, 0x1234, 0x5555};
		global.Init();
		Watched = &global;
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		NodeNameType::Array.Clear();
		for (int i = 0; i < count; ++i) {
			IPXAddressClass const address(Net, Nodes[i], 0);
			std::memcpy(nodes[i].Address, &address, 12);
			NodeNameType::Array.AddItem(&nodes[i]);
		}
		CallBacks.clear();
		NetShare::Ask_For_Accept_LAN();
		int const sends = count > 1 ? count - 1 : 0;
		char what[96];
		std::snprintf(what, sizeof what, "%d nodes: a packet to each node but the first", count);
		Check(what, global.Queue->SendQueued == sends);
		std::snprintf(what, sizeof what, "%d nodes: CallBack after each packet", count);
		std::vector<int> expected;
		for (int i = 1; i <= sends; ++i) {
			expected.push_back(i);
		}
		Check(what, CallBacks == expected);
		for (int i = 0; i < sends; ++i) {
			CommBufferClass::SendEntry const * const sent = global.Queue->Get_Send(i);
			std::snprintf(what, sizeof what, "%d nodes, packet %d: 0x1C7 bytes after the header", count, i);
			Check(what, sent != nullptr && sent->BufLen == 0x10 + 0x1C7);
			if (sent == nullptr) {
				continue;
			}
			char const * const data = sent->Buffer + 0x10;
			std::snprintf(what, sizeof what, "%d nodes, packet %d: command 0x28 and the handle", count, i);
			Check(what, Read_Int(data) == 0x28 && std::strcmp(data + 4, "Host") == 0);
			bool zeros = true;
			for (int at = 4 + 5; at < 0x1C7; ++at) {
				zeros = zeros && data[at] == 0;
			}
			std::snprintf(what, sizeof what, "%d nodes, packet %d: zeros after the handle", count, i);
			Check(what, zeros);
			std::snprintf(what, sizeof what, "%d nodes, packet %d: to node %d's address, acknowledged, port 0", count,
				i, i + 1);
			Check(what, sent->ExtraLen == 12 && std::memcmp(sent->ExtraBuffer, nodes[i + 1].Address, 12) == 0
				&& static_cast<unsigned char>(sent->Buffer[2]) == CommHeaderType::PACKET_DATA_ACK && sent->Port == 0);
		}
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
		Watched = nullptr;
	}
	NodeNameType::Array.Clear();
	Game::InGameMovies.RemoveItem(Game::InGameMovies.Count - 1);
	std::memcpy(session.Handle, savedHandle, sizeof savedHandle);
	session.GameMode = savedMode;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

std::vector<std::pair<void *, int>> ItemAsks;
std::vector<Sent> Messages;
char Button = 0;

// VERIFIES 0x5E3700
void TestClearOwnAccept()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemAsks.emplace_back(dialog, id);
		return &Button;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam) -> std::intptr_t {
		Messages.push_back(Sent{window, message, wParam, lParam});
		return 5;
	};
	void * const savedTop = UI::TopDialog;
	char top = 0;
	UI::TopDialog = &top;
	WOL::IChat * const savedChat = WOL::Chat;
	W19nFakeChat chat;
	for (int online = 0; online < 2; ++online) {
		WOL::Chat = online != 0 ? &chat : nullptr;
		SessionClass::Instance.unknown_2878 = true;
		ItemAsks.clear();
		Messages.clear();
		NetShare::Clear_Own_Accept();
		char const * const kind = online != 0 ? "with a chat object" : "without a chat object";
		char what[96];
		std::snprintf(what, sizeof what, "%s: own accept cleared", kind);
		Check(what, !SessionClass::Instance.unknown_2878);
		std::snprintf(what, sizeof what, "%s: the top dialog's control 0x59F", kind);
		Check(what, ItemAsks.size() == 1 && ItemAsks[0].first == &top && ItemAsks[0].second == 0x59F);
		std::snprintf(what, sizeof what, "%s: 0x4DC (0, 0) sent to it", kind);
		Check(what, Messages.size() == 1 && Messages[0].Window == &Button && Messages[0].Message == 0x4DC
			&& Messages[0].WParam == 0 && Messages[0].LParam == 0);
	}
	SessionClass::Instance.unknown_2878 = false;
	ItemAsks.clear();
	NetShare::Clear_Own_Accept();
	Check("already clear: stays clear, the button still sent to", !SessionClass::Instance.unknown_2878
		&& ItemAsks.size() == 1);
	WOL::Chat = savedChat;
	UI::TopDialog = savedTop;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

} // namespace

int main()
{
	TestAskForAcceptLAN();
	TestClearOwnAccept();
	if (failures == 0) {
		std::printf("w27b19_netshareaccept: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
