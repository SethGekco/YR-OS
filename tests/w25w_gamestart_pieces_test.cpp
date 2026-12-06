// The game start's out-of-line pieces no caller reaches (wave 25b,
// wol/gamestart.cpp): whether a user is the channel's host (0x793120), the
// connections dialog opened (0x793250) and closed (0x793440), a node's
// connect result lowered (0x793460), the port sent to a user (0x793A70), a
// result text sent (0x793B30), a keepalive added (0x793CD0) and the port
// blitz port (0x793710); the developer start's three test nodes (0x796DE0,
// 0x796ED0, 0x796FC0). On the stage of tests/w23d_stage.h with W21w's
// chat object. Expected values by hand from the disassembly of each.
// VERIFIES 0x793120
// VERIFIES 0x793250
// VERIFIES 0x793440
// VERIFIES 0x793460
// VERIFIES 0x793A70
// VERIFIES 0x793B30
// VERIFIES 0x793CD0
// VERIFIES 0x793710
// VERIFIES 0x796DE0
// VERIFIES 0x796ED0
// VERIFIES 0x796FC0
#include "w24u_b_standins.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "ipx/ipxaddressclass.h"

#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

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

// The chat object: the private game options kept with the user's name.
struct Chat : W21w::Chat
{
	std::vector<std::pair<std::string, std::string>> Privates;
	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser * user, char * options) override
	{
		Privates.emplace_back(user->name, options);
		return 0;
	}
};

WOL::TUser User(char const * name, unsigned flags = 0)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
	user.flags = flags;
	return user;
}

void Clear_Users()
{
	WOL::Users.Clear();
}

void TestChannelHost()
{
	Clear_Users();
	Check("channel host: no users", !WOL::Is_User_Channel_Host(Wstring("bob")));
	WOL::Users.Insert(User("al"), 0);
	WOL::Users.Insert(User("Bob", 1), 1);
	WOL::Users.Insert(User("cy", 1), 2);
	Check("channel host: the first operator (no case)", WOL::Is_User_Channel_Host(Wstring("bob")));
	Check("channel host: the second operator is not", !WOL::Is_User_Channel_Host(Wstring("cy")));
	Check("channel host: a user without the flag is not", !WOL::Is_User_Channel_Host(Wstring("al")));
	Check("channel host: the flagged user kept", std::string(WOL::FlaggedUser.name) == "Bob");
	Clear_Users();
	WOL::Users.Insert(User("al"), 0);
	Check("channel host: no operator", !WOL::Is_User_Channel_Host(Wstring("al")));
	Clear_Users();
}

void TestVerifyDialog()
{
	W23dStage::Opened.clear();
	WOL::Open_Verify_Dialog();
	Check("verify dialog: 0x130 with its procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x130 && W23dStage::Opened[0].Proc == &WOL::Verify_Dialog_Proc);
	void * const dialog = UI::FindDialog(0x130);
	Check("verify dialog: registered", dialog != nullptr);
	UI::DialogResult = 7;
	WOL::Close_Verify_Dialog();
	Check("close verify: ended with 0, gone", UI::DialogResult == 0 && UI::FindDialog(0x130) == nullptr);
	UI::DialogResult = 7;
	WOL::Close_Verify_Dialog();
	Check("close verify: none open, nothing", UI::DialogResult == 7);
	W23dStage::Missing = {0x130};
	W23dStage::Opened.clear();
	WOL::Open_Verify_Dialog();
	Check("verify dialog: no template, nothing registered", W23dStage::Opened.empty() && UI::FindDialog(0x130) == nullptr);
	W23dStage::Missing.clear();
}

void TestConnectResult()
{
	NodeNameType::Array.Count = 3;
	for (int & result : WOL::ConnectResults) {
		result = 0;
	}
	// The limits of nodes 0 to 3 are 1, 2, 0, 1 (0x84A1E0).
	WOL::Lower_Node_Connect_Result(0, 9);
	Check("connect result: node 0 below its limit 1, set", WOL::ConnectResults[0] == 9);
	WOL::Lower_Node_Connect_Result(0, 4);
	Check("connect result: node 0 at 9, not below 1, kept", WOL::ConnectResults[0] == 9);
	WOL::Lower_Node_Connect_Result(2, 5);
	Check("connect result: node 2 at 0, not below 0, kept", WOL::ConnectResults[2] == 0);
	WOL::ConnectResults[1] = 1;
	WOL::Lower_Node_Connect_Result(1, 3);
	Check("connect result: node 1 at 1 below 2, set", WOL::ConnectResults[1] == 3);
	WOL::ConnectResults[1] = -1;
	WOL::Lower_Node_Connect_Result(3, 6);
	Check("connect result: node 3 past the nodes, nothing", WOL::ConnectResults[3] == 0);
	WOL::Lower_Node_Connect_Result(1, 8);
	Check("connect result: -1 below 2, set", WOL::ConnectResults[1] == 8);
	NodeNameType::Array.Count = 0;
	for (int & result : WOL::ConnectResults) {
		result = 0;
	}
}

void TestSendPort(Chat & chat)
{
	Clear_Users();
	WOL::Users.Insert(User("al"), 0);
	WOL::Users.Insert(User("Bob"), 1);
	WOL::Users.Insert(User("bob"), 2);
	chat.Privates.clear();
	WOL::Send_Port_To_User("BOB", 1234);
	Check("send port: each match (no case) sent Z4 and the port", chat.Privates
		== std::vector<std::pair<std::string, std::string>>({{"Bob", "Z41234"}, {"bob", "Z41234"}}));
	chat.Privates.clear();
	WOL::Send_Port_To_User("dan", 5);
	Check("send port: no match, nothing", chat.Privates.empty());
	WOL::Send_Port_To_User("al", 65535);
	Check("send port: the port unsigned", chat.Privates.size() == 1 && chat.Privates[0].second == "Z465535");
	Clear_Users();
	chat.Privates.clear();
	WOL::Send_Port_To_User("al", 1);
	Check("send port: no users, nothing", chat.Privates.empty());
}

void TestResultText(Chat & chat)
{
	chat.PublicOptions.clear();
	WOL::Send_Result_Text(2, "bob");
	Check("result text: Z1, the digit, the name", chat.PublicOptions == std::vector<std::string>{"Z12bob"});
	WOL::Send_Result_Text(0, nullptr);
	Check("result text: no name, Z10", chat.PublicOptions.size() == 2 && chat.PublicOptions[1] == "Z10");
	WOL::Send_Result_Text(17, "x");
	Check("result text: the digit '0' + 17 (A)", chat.PublicOptions.size() == 3 && chat.PublicOptions[2] == "Z1Ax");
	chat.PublicOptions.clear();
}

void TestKeepalive()
{
	SessionClass & session = SessionClass::Instance;
	WOL::Keepalive_Count() = 0;
	session.unknown_2F8C[0].TimeLeft = 0;
	session.unknown_2F8C[1].TimeLeft = 0;
	WOL::Add_Keepalive(5);
	WOL::Add_Keepalive(2);
	Check("keepalive: the rows in order, two", WOL::Keepalive_Count() == 2 && WOL::Keepalive_Rows()[0] == 5
		&& WOL::Keepalive_Rows()[1] == 2);
	Check("keepalive: each countdown at 1,200", session.unknown_2F8C[0].TimeLeft == 0x4B0
		&& session.unknown_2F8C[1].TimeLeft == 0x4B0);
	WOL::Keepalive_Count() = 0;
	WOL::Keepalive_Rows()[0] = 0;
	WOL::Keepalive_Rows()[1] = 0;
}

void TestBlitzPort()
{
	// Hand-computed from 0x793710: spread 1 the sum; 2 mangled + 2 send;
	// above 1 mangled + (send / 2) * spread + send % 2; 0 the sum; -100
	// mangled + 100 send; below 0 send % 2 - (send / 2) * spread + mangled.
	Check("blitz: spread 1", WOL::Get_Port_Blitz_Port_Number(1000, 3000, 0, 1) == 4000);
	Check("blitz: spread 2", WOL::Get_Port_Blitz_Port_Number(1000, 3000, 0, 2) == 5000);
	Check("blitz: spread 3, even", WOL::Get_Port_Blitz_Port_Number(1000, 3000, 0, 3) == 4500);
	Check("blitz: spread 3, odd", WOL::Get_Port_Blitz_Port_Number(1001, 3000, 0, 3) == 4501);
	Check("blitz: spread 0, the sum", WOL::Get_Port_Blitz_Port_Number(1000, 3000, 0, 0) == 4000);
	Check("blitz: spread -100", WOL::Get_Port_Blitz_Port_Number(100, 3000, 0, -100) == 13000);
	Check("blitz: spread -2, odd", WOL::Get_Port_Blitz_Port_Number(1001, 3000, 0, -2) == 4001);
	Check("blitz: spread -3, even", WOL::Get_Port_Blitz_Port_Number(10, 3000, 0, -3) == 3015);
	Check("blitz: below 0x400, 0x400", WOL::Get_Port_Blitz_Port_Number(10, 20, 0, 1) == 0x400);
	Check("blitz: the low 16 bits", WOL::Get_Port_Blitz_Port_Number(0x10000, 0x500, 0, 1) == 0x500);
	Check("blitz: the low 16 bits below 0x400", WOL::Get_Port_Blitz_Port_Number(0x10000, 0x10, 0, 1) == 0x400);
	Check("blitz: the first stack word unread", WOL::Get_Port_Blitz_Port_Number(1000, 3000, 12345, 1) == 4000);
	Check("blitz: a negative send port, spread 3", WOL::Get_Port_Blitz_Port_Number(-3, 2000, 0, 3) == 1996);
}

std::u16string Name_Of(NodeNameType const * node)
{
	std::u16string out;
	for (WideChar const * at = node->Name; *at != 0; ++at) {
		out.push_back(static_cast<char16_t>(*at));
	}
	return out;
}

bool Node_At(NodeNameType const * node, unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
	unsigned char network[4] = {9, 9, 9, 9};
	unsigned char address[6] = {};
	reinterpret_cast<IPXAddressClass const *>(node->Address)->Get(network, address);
	unsigned char const want[6] = {a, b, c, d, 0, 0};
	return network[0] == 0 && network[1] == 0 && network[2] == 0 && network[3] == 0
		&& std::memcmp(address, want, 6) == 0;
}

void TestTestNodes()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.Clear();
	session.MPlayerCount = 0;
	for (int & ping : WOL::PingTimes) {
		ping = 0;
	}
	WOL::Add_Ol_Cruddy_Node();
	WOL::Add_Potato_Node();
	WOL::Add_PotatoToo_Node();
	Check("test nodes: three appended, three players", NodeNameType::Array.Count == 3 && session.MPlayerCount == 3);
	if (NodeNameType::Array.Count == 3) {
		NodeNameType const * const cruddy = NodeNameType::Array.Items[0];
		NodeNameType const * const potato = NodeNameType::Array.Items[1];
		NodeNameType const * const too = NodeNameType::Array.Items[2];
		Check("test nodes: the names", Name_Of(cruddy) == u"Ol Cruddy" && Name_Of(potato) == u"Potato"
			&& Name_Of(too) == u"PotatoToo");
		Check("test nodes: country, colour, clan", cruddy->Country == 0 && cruddy->Color == 3 && cruddy->Clan == -1
			&& potato->Country == 0 && potato->Color == 0 && potato->Clan == -1 && too->Country == 1 && too->Color == 2
			&& too->Clan == -1);
		Check("test nodes: the addresses", Node_At(cruddy, 10, 2, 0x51, 0x52) && Node_At(potato, 10, 2, 0x14, 0x61)
			&& Node_At(too, 10, 2, 0x50, 0xFA));
		Check("test nodes: PotatoToo the router", std::memcmp(&session.RouterAddress, too->Address, 12) == 0);
	}
	Check("test nodes: a ping of 100 each", WOL::PingTimes[0] == 100 && WOL::PingTimes[1] == 100 && WOL::PingTimes[2] == 100
		&& WOL::PingTimes[3] == 0);
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		::operator delete(static_cast<void *>(NodeNameType::Array.Items[i]));
	}
	NodeNameType::Array.Clear();
	session.MPlayerCount = 0;
	for (int & ping : WOL::PingTimes) {
		ping = 0;
	}
}

} // namespace

int main()
{
	W23dStage::Install();
	Chat chat;
	WOL::IChat * const saved = WOL::Chat;
	WOL::Chat = &chat;
	TestChannelHost();
	TestVerifyDialog();
	TestConnectResult();
	TestSendPort(chat);
	TestResultText(chat);
	TestKeepalive();
	TestBlitzPort();
	TestTestNodes();
	WOL::Chat = saved;
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w25w_gamestart_pieces: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
