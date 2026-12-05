#pragma once

class IPXAddressClass;

// (?) Three values of the internet code that only the firewall helper's
// converted code reads (MERGE: they belong beside WOL::ManglerHosts in
// session/wol.h, which is not this range's header): the router the command
// line named (0x52F620: 1 for -DLINK1, 2 for -NETGEAR; 0 for none), the
// number of mangler servers the server list gave ("Got %d mangler
// servers", 0x7A41C0) and the one of them in use ("CurrentManglerServer",
// a random one of them; 0x780110 sets 0). Defined in
// winsock/firewallhelperclass.cpp. Named by behavior.
namespace WOL {
extern int RouterKind;     // 0xB77E18
extern int ManglerCount;   // 0xB77E1C
extern int CurrentMangler; // 0xB77E20
} // namespace WOL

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
// SessionClass +0x29F4): bit flags the detection sets (Detect_Behavior: 1
// when the user gave a source port or nothing is mangled, 9 with the
// "Netgear bug" switch as well; else 2 or 4 (each mangler sees its own
// port), 0x10 absolute or 0x20 relative port steps, 0x40 different ports
// per destination, 8 a Netgear router); 0 is not yet detected.
class FirewallHelperClass
{
public:
	// The constructor (0x5D8FB0; no caller): the first four words zeroed,
	// PortPool not written. Modelling: PortPool keeps its member
	// initializer here.
	// gamemd 0x5D8FB0 FirewallHelperClass::FirewallHelperClass()
	constexpr FirewallHelperClass() : Behavior(0), SavedBehavior(0), Delta(0), SavedDelta(0) {}

	// (?) The pool's next free port (0x5D9060, a thiscall of one word; no
	// caller): the search the detection inlines (PortPool `step` on, a
	// `step` of 0 taken as 1; see Free_Port in the .cpp). Named by
	// behavior.
	unsigned short Next_Free_Port(int step);

	// (?) Behavior and Delta written to the settings INI and the INI to
	// RA2MD.INI, as Detect_Once does after a detection (0x5D9360; its
	// second part 0x5D9380 is listed apart; no caller). Named by behavior.
	void Save_Settings();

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

	// (?) The detection itself (thiscall; Detect_Once asks it): `*changed`
	// cleared, then the behaviour found.
	// - A source port given by the user (SessionClass +0x301C): 1, or 9
	//   with the Netgear switch (+0x2F48); nothing asked.
	// - The manglers' addresses: the server list's hosts (WOL::ManglerHosts,
	//   the first WOL::ManglerCount; their port the one given with the last
	//   of them, else 0x10E1), then the four built-in names, looked up
	//   (gethostbyname) until a name is empty, one is not found, four
	//   different addresses are known or 300 system clock ticks pass; fewer
	//   than three: 1.
	// - A spare socket on the next free port of the pool (PortPool one on,
	//   up to 256 tries, each opened and closed again; slots 26 and 27),
	//   opened, the interface listening (slot 7); the first mangler asked
	//   (packet 0x7F000000) for up to 360 ticks: no answer, 1; the port
	//   unchanged, Delta 0 and `*changed` set, 1 (the socket closed in both).
	//   The second mangler asked from the same port (0x7F000001): no answer
	//   or the port unchanged, 1. Else 2, or 4 when the two saw different
	//   ports.
	// - Up to three rounds: four spare sockets on the pool's next ports
	//   (steps 1, 1, 2, 3; a port that does not open: the ones before it
	//   closed, the behaviour so far), the first mangler asked from each
	//   (packets id .. id + 3, the id ten on each round) for up to 720
	//   ticks, the sockets closed. Fewer than four answers: SavedDelta
	//   restored (when it is not 0 and SavedBehavior is above 1), the
	//   behaviour so far. Four: Port_Allocation_Delta; a delta becomes
	//   Delta, bit 0x10 (absolute) or 0x20 (relative) is added and a good
	//   pattern sets `*changed`; none: SavedDelta restored likewise and the
	//   next round.
	// - With bit 2: without bit 0x10, bit 0x40; with it, two more spare
	//   sockets (the first left open when the second does not open) and the
	//   first mangler asked from the first for up to 240 ticks (no answer:
	//   both closed, the behaviour so far); three queries sent from the first
	//   to the mangler's next port, then the mangler asked from the second;
	//   bit 0x40 when its answer is not the first's plus Delta (the two
	//   sockets are left open, quirk kept).
	// - Bit 8 when the command line named a Netgear router (WOL::RouterKind
	//   2) or the Netgear switch is set.
	// Named by behavior.
	unsigned Detect_Behavior(bool * changed);

	// (?) The port allocation pattern of four ports (thiscall that does not
	// read the object; Detect_Behavior asks it): the ports the mangler saw
	// (`seen`) sorted, smallest first, the ports they were sent from
	// (`original`) moved with them (a bubble sort over `count`; the checks
	// read four whatever `count`). Steps of 1 (incremental) or 2
	// (semi-incremental) between all four: that step, absolute and good.
	// Equal steps: that step, absolute, good; the first two equal or the
	// last two equal: that step, absolute, not good. Else the original
	// ports taken off the seen ones (as words) and the steps of what is
	// left compared: all equal, that step, relative and good; two of them
	// equal (the first and second, the first and third, or the second and
	// third, in that order), that step, relative, not good; none: 0, not
	// relative, not good. `*relative` and `*good` are always written; the
	// answer may be negative. Named by behavior.
	int Port_Allocation_Delta(int count, unsigned short * original, unsigned short * seen, bool * relative,
		bool * good) const;

	// (?) The port the firewall will show for the next connection made from
	// `port` (thiscall; the WOL code at 0x793D20 asks it): `port` itself
	// when nothing is detected yet or bit 0 is set. Else the mangler (the
	// server list's current one, WOL::CurrentMangler, when the list has
	// any; else mangler1.westwood.com at 0x10E1) looked up (`port` when it
	// is not found); with bit 2 a spare socket opened on the pool's next
	// free port (as Detect_Behavior; `port` when it does not open) and the
	// interface listening. The mangler asked from that port (0 without bit
	// 2) as packet NextQueryId for up to 180 system clock ticks (30 for
	// each answer); NextQueryId one on, the spare socket closed. No answer:
	// `port`. Without bit 2 the port seen; with it, Delta on from the seen
	// port (bit 0x10), or for Delta 100 the seen port less the socket's
	// plus 100 plus `port`, or the next multiple of Delta above the seen
	// port plus `port` modulo Delta; then less 0xFFFF above 0xFFFF and
	// 0x400 more below 0x400. Named by behavior.
	unsigned short Next_Mangled_Port(unsigned short port);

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

	// (?) The id of Next_Mangled_Port's next query (0x7F100000 at the
	// start; one on after each). Named by behavior.
	static int NextQueryId; // 0x830CA8
};
