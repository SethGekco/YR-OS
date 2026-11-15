#pragma once

class IPXAddressClass;

// (?) The internet game's firewall helper (the object at 0xABFEC8; YRpp
// does not have it): what this computer's firewall or router does to the
// ports of its outgoing packets, found by sending packets to Westwood's
// "mangler" servers (mangler1.westwood.com ..., or the ones the server
// list gives) and reading back the port they saw, and kept in RA2MD.INI
// ([MultiPlayer] FirewallSettings and FirewallDelta). The WOL lobby code
// asks it how good a player's firewall is for hosting and how many times
// to retry the first contact. Its members are 0x5D8FC0 .. 0x5DA4A5. The
// start-up initializer 0x5D8F90 zeroes the first four words (the
// constructor 0x5D8FB0 does the same for an object). Wave 19a (network
// pass); class and field names by behavior.
//
// The behaviour words (Behavior, SavedBehavior, the players' words at
// SessionClass +0x29F4): bit flags the detection sets (0x5D9410, not
// converted: 1 when the user gave a source port, 9 with the
// "Netgear bug" switch as well, else what the manglers showed); 0 is not
// yet detected.
class FirewallHelperClass
{
public:
	// (?) Behavior forgotten (0), so that the next Detect_Once looks again
	// (thiscall; the caller at 0x55FC80). Named by behavior.
	void Reset();

	// (?) The behaviour found once (thiscall): when Behavior is 0 it
	// becomes Detect_Behavior's answer, and when the detection says it
	// changed what it knew, Behavior and Delta are written to the settings
	// INI (CCINIClass::INI_RA2MD, [MultiPlayer] FirewallSettings and
	// FirewallDelta, WriteInteger with format 0) and the INI to RA2MD.INI
	// (a RawFileClass, CCINIClass::WriteCCFile without a digest, the
	// answers dropped). Nothing when Behavior is already set. The WOL code
	// at 0x7A41C0 calls it. Named by behavior.
	void Detect_Once();

	// (?) The settings INI's last findings read (thiscall; the session's
	// settings read 0x6980C0 calls it after PortPool):
	// [MultiPlayer] FirewallSettings (0 when absent) into SavedBehavior
	// and FirewallDelta (1) into SavedDelta (INIClass::ReadInteger on
	// CCINIClass::INI_RA2MD). Behavior and Delta are not touched, so the
	// detection runs again in each session (quirk kept). Named by behavior.
	void Read_Settings();

	// (?) How well a player whose behaviour is `behavior` (its low byte)
	// can be reached, the larger the worse: 1 for bit 0, 2 for bit 1, 3
	// for bit 2, 10 for bit 3, 1 for bit 4 and 2 for bit 5, added. The WOL
	// code at 0x7937B0 orders the lobby's players by it (bubble sort, the
	// smaller first). Thiscall that does not read the object. Named by
	// behavior.
	int Reach_Cost(unsigned char behavior) const;

	// (?) How many times to try the first contact with a player whose
	// behaviour is `behavior` (its low byte): 2, 1 more for bit 0, 1 for
	// bit 1, 1 for bit 2 and 5 for bit 5. The WOL code at 0x7947B0 takes
	// it for the larger of the two players' (Start_Talking_To's retries).
	// Thiscall that does not read the object. Named by behavior.
	int Contact_Retries(unsigned char behavior) const;

	// (?) A query sent to a mangler at `mangler` (thiscall, the object not
	// read; 4 stack words): the interface's spare socket bound to `port`
	// selected for sending (slot 29, UDPInterfaceClass::
	// Select_Spare_Socket), a global packet of 0x38 bytes (command 0x2B,
	// "WW" at +0x04, `port` at +0x35, whether `flag` is 1 at +0x37) sent
	// to the mangler at the port in its address's first word, without an
	// acknowledgement, as packet `id` (IPXManagerClass::
	// Send_Global_Message); then, for at most 180 system clock ticks, the
	// IPX manager serviced and Game::CallBack run while the global
	// channel holds more sends than before the query or the interface
	// still has packets to write (OutBuffers' count); the spare socket
	// deselected (Select_Spare_Socket(0)); true. Every caller passes 0 for
	// `flag`. Named by behavior.
	bool Send_Mangler_Query(IPXAddressClass const * mangler, unsigned short port, int id, unsigned char flag);

	// (?) A mangler's answer to the query `id` waited for (thiscall, the
	// object not read): for at most `timeout` system clock ticks (60 for
	// 0), each round the IPX manager serviced, Game::CallBack run and the
	// global channel's received packet at the round's index looked at (the
	// index back to 0 once it reaches the count received, one more after
	// each packet that is not it): of product 0xAA04, command 0x2C and the
	// id. That packet is marked read and its word at +0x2F, the port the
	// mangler saw, is the answer; 0 when none came. Named by behavior.
	unsigned short Get_Mangler_Answer(int id, int timeout);

	// (?) The detection itself (2,449 bytes, not converted): the
	// behaviour found; `*changed` set when it should be saved. Its own
	// pending call.
	unsigned Detect_Behavior(bool * changed);

	unsigned Behavior = 0;      // +0x00  0xABFEC8  the behaviour found, 0 for none yet
	unsigned SavedBehavior = 0; // +0x04  0xABFECC  FirewallSettings as read from RA2MD.INI
	int Delta = 0;              // +0x08  0xABFED0  the port step found (the detection may set 0); written as FirewallDelta
	int SavedDelta = 0;         // +0x0C  0xABFED4  FirewallDelta as read
	// (?) The next local port the detection and 0x5DA0B0 try (one more
	// each time, back to 0x800 past 0xFFFF); the session's settings read
	// (0x6980C0) sets it from [MultiPlayer] PortPool and 0x52F3F0 writes
	// it back. Not cleared by the initializer.
	int PortPool = 0;           // +0x10  0xABFED8

	// The game's helper.
	static FirewallHelperClass Instance; // 0xABFEC8
};
