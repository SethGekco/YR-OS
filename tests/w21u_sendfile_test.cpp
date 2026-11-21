// Send_Remote_File (wave 21b, upper range) where the preview's upload
// (w20m_sendpreview_test) does not take it: a missing file (false, nothing
// sent or read), and the players the session lists (+0x8D8, +0x8E0: here
// node 3 "cat", then node 1 "ann", of four) instead of every other node -
// the announcement (0x11: "me", the size 200, the name) to "cat" and
// "ann", their answers 0x15 counted (2 expected; a 0x15 beforehand from
// nobody listed counts too: the sender is not looked at), then two chunks
// (0x12; 192 bytes, then 8 with the first chunk's bytes after them) to
// "cat" and "ann" each; true. Without listed players nothing is sent and
// nothing waited for, and the upload still succeeds. The channel is a
// recorder whose sends never queue; the idle work is the callback probe's
// stand-in. Expected values by hand from the disassembly.
// VERIFIES 0x694760
#include "w19l_callbackprobe.h"

#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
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

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host;
};

NodeNameType Nodes[4] = {};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int, unsigned short, int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1});
		return 1;
	}

	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		++Asked;
		if (Answers.empty()) {
			return 0;
		}
		int const command = Answers.front();
		Answers.pop_front();
		std::memset(buf, 0, 0x1C7);
		std::memcpy(buf, &command, sizeof command);
		*buflen = 0x1C7;
		std::memcpy(address, Nodes[1].Address, sizeof *address);
		*productid = 0xAA04;
		return 1;
	}

	std::vector<Sent> Sends;
	std::deque<int> Answers;
	int Asked = 0;
};

Channel * channel = nullptr;

void Lobby()
{
	char16_t const * const names[4] = {u"me", u"ann", u"bob", u"cat"};
	NodeNameType::Array.Clear();
	for (int i = 0; i < 4; ++i) {
		std::memset(&Nodes[i], 0, sizeof Nodes[i]);
		for (int c = 0; names[i][c] != 0; ++c) {
			Nodes[i].Name[c] = names[i][c];
		}
		IPXAddressClass address;
		std::memset(&address, 0, sizeof address);
		address.NodeAddress[0] = 10;
		address.NodeAddress[3] = static_cast<unsigned char>(i + 1);
		std::memcpy(Nodes[i].Address, &address, sizeof address);
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	channel->Sends.clear();
	channel->Answers.clear();
	channel->Asked = 0;
}

std::vector<unsigned char> Contents()
{
	std::vector<unsigned char> bytes(200);
	for (std::size_t i = 0; i < bytes.size(); ++i) {
		bytes[i] = static_cast<unsigned char>(i * 7 + 3);
	}
	return bytes;
}

std::vector<unsigned char> Info()
{
	std::vector<unsigned char> info(0x1C7, 0);
	info[0] = 0x11;
	std::memcpy(info.data() + 4, "me", 3);
	int const size = 200;
	std::memcpy(info.data() + 0xAF, &size, 4);
	std::memcpy(info.data() + 0xB3, "w21u.bin", 9);
	return info;
}

std::vector<unsigned char> Chunk(int index, std::vector<unsigned char> const & file)
{
	std::vector<unsigned char> chunk(0xDC, 0);
	chunk[0] = 0x12;
	std::memcpy(chunk.data() + 4, "me", 3);
	chunk[0x18] = static_cast<unsigned char>(index);
	int const length = index == 0 ? 0xC0 : 8;
	chunk[0x1A] = static_cast<unsigned char>(length);
	// The second chunk's buffer keeps the first's bytes past its 8.
	std::memcpy(chunk.data() + 0x1C, file.data(), 0xC0);
	std::memcpy(chunk.data() + 0x1C, file.data() + index * 0xC0, static_cast<std::size_t>(length));
	return chunk;
}

void TestMissing()
{
	Lobby();
	std::filesystem::remove("nothing.bin");
	Check("missing: false", !Send_Remote_File("nothing.bin", 3, true, false));
	Check("missing: nothing sent or read", channel->Sends.empty() && channel->Asked == 0);
}

void TestListed()
{
	std::vector<unsigned char> const file = Contents();
	{
		std::ofstream out("w21u.bin", std::ios::binary);
		out.write(reinterpret_cast<char const *>(file.data()), static_cast<std::streamsize>(file.size()));
	}
	SessionClass & session = SessionClass::Instance;
	Lobby();
	session.unknown_8D8[0] = 3;
	session.unknown_8D8[1] = 1;
	session.unknown_8E0 = 2;
	channel->Answers = {0x33, 0x15, 0x15};
	Check("listed: true", Send_Remote_File("w21u.bin", 3, false, false));
	std::vector<Sent> const & sends = channel->Sends;
	Check("listed: six sends", sends.size() == 6);
	if (sends.size() == 6) {
		Check("listed: the announcement to cat, then ann", sends[0].Bytes == Info() && sends[0].Host == 4
			&& sends[1].Bytes == Info() && sends[1].Host == 2);
		Check("listed: the first chunk", sends[2].Bytes == Chunk(0, file) && sends[2].Host == 4
			&& sends[3].Bytes == Chunk(0, file) && sends[3].Host == 2);
		Check("listed: the second chunk, the first's bytes after its own", sends[4].Bytes == Chunk(1, file)
			&& sends[4].Host == 4 && sends[5].Bytes == Chunk(1, file) && sends[5].Host == 2);
	}
	Check("listed: three answers read", channel->Answers.empty() && channel->Asked == 3);

	// Two answers expected; the first two 0x15 end the wait.
	Lobby();
	channel->Answers = {0x15, 0x15, 0x15};
	Check("listed: true again", Send_Remote_File("w21u.bin", 3, false, false));
	Check("listed: the wait ends at two", channel->Answers.size() == 1 && channel->Asked == 2);

	// Nobody listed: no sends; the answers are asked for once.
	Lobby();
	session.unknown_8E0 = 0;
	Check("nobody: true", Send_Remote_File("w21u.bin", 3, false, false));
	Check("nobody: nothing sent, asked once", channel->Sends.empty() && channel->Asked == 1);
	session.unknown_8D8[0] = 0;
	session.unknown_8D8[1] = 0;
}

} // namespace

int main()
{
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w21u_sendfile.d";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);

	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	SessionClass::Instance.GameMode = 0;
	CallBackProbe::Probe idle{[]() {}};

	TestMissing();
	TestListed();

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	NodeNameType::Array.Clear();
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
