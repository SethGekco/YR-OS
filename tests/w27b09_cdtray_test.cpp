// The CD tray code of CDDriveList (CDControlClass in the executable's debug
// strings, 0x479740 .. 0x47A6CF) and its DOS volume lock (CDVolumeLock,
// 0x47A6D0 .. 0x47A847), wave 27 batch w27b09: the Windows NT way (the
// volume's handle and its file system controls) and the Windows 9x way
// (INT 21h IOCTLs through the VWIN32 device). Driven through the shims
// (GetDriveTypeA, CreateFileA, DeviceIoControl, Sleep, CloseHandle), every
// call written to one log in order: the drive asked, the name and flags
// opened, each control code with its one in-byte, each DOS IOCTL with its
// register block (and the media lock block where EDX points at it) as it
// went in, each wait and each close. Expected values worked out by hand
// from the disassembly of each function (re/packets-converted), stack
// slots followed through the pushes.
// VERIFIES 0x479740
// VERIFIES 0x479900
// VERIFIES 0x4799B0
// VERIFIES 0x4799D0
// VERIFIES 0x479A40
// VERIFIES 0x479AB0
// VERIFIES 0x479B00
// VERIFIES 0x479B50
// VERIFIES 0x479BA0
// VERIFIES 0x479D60
// VERIFIES 0x479EA0
// VERIFIES 0x479EF0
// VERIFIES 0x47A080
// VERIFIES 0x47A1B0
// VERIFIES 0x47A2D0
// VERIFIES 0x47A3F0
// VERIFIES 0x47A560
// VERIFIES 0x47A620
// VERIFIES 0x47A6D0
// VERIFIES 0x47A6F0
#include "cddrive/cd.h"
#include "cddrive/cdtrayshim.h"
#include "cddrive/cdvolumelock.h"
#include "platform/deviceio.h"
#include "platform/osversion.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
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

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof text, "%X", value);
	return text;
}

// Every platform call, in order.
std::vector<std::string> events;

void Expect(char const * what, std::vector<std::string> const & expected)
{
	if (events == expected) {
		return;
	}
	std::printf("FAIL %s\n", what);
	std::size_t const count = events.size() > expected.size() ? events.size() : expected.size();
	for (std::size_t i = 0; i < count; ++i) {
		std::printf("  %2zu got  %s\n     want %s\n", i, i < events.size() ? events[i].c_str() : "-",
			i < expected.size() ? expected[i].c_str() : "-");
	}
	++failures;
}

// --- GetDriveTypeA -----------------------------------------------------------

unsigned driveType = 5; // DRIVE_CDROM

unsigned DriveType(char const * root)
{
	events.push_back(std::string("type ") + root);
	return driveType;
}

// --- CreateFileA -------------------------------------------------------------

char volumeTag = 0;
char vwin32Tag = 0;
void * const Volume = &volumeTag;
void * const VWin32 = &vwin32Tag;
bool openFails = false;

void * Open(char const * name, unsigned access, unsigned share, unsigned creation, unsigned flags)
{
	char line[96];
	std::snprintf(line, sizeof line, "open %s %X %u %u %X", name, access, share, creation, flags);
	events.push_back(line);
	if (openFails) {
		return Platform::Device_Invalid();
	}
	return std::strcmp(name, "\\\\.\\vwin32") == 0 ? VWin32 : Volume;
}

// --- Sleep and CloseHandle ---------------------------------------------------

void Wait(unsigned milliseconds)
{
	events.push_back("sleep " + std::to_string(milliseconds));
}

void Close(void * handle)
{
	events.push_back(handle == Volume ? "close volume" : handle == VWin32 ? "close vwin32" : "close ?");
}

// --- DeviceIoControl ---------------------------------------------------------

// A register the device leaves as it came.
constexpr unsigned Keep = 0xFFFF1234u;

// What one call answers; a call that fails writes nothing back.
struct Answer
{
	int Result = 1;
	unsigned Flags = 0; // written back by a call that works
	unsigned EAX = Keep;
	unsigned EDX = Keep;
	unsigned EDI = Keep;
	unsigned ESI = Keep;
	int NumLocks = -1; // the media lock block's count written back, -1 none
};

// The answers in call order; the default answer once they run out.
std::deque<Answer> answers;

int Io(void * device, unsigned code, void * in, unsigned inSize, void * out, unsigned outSize, unsigned * returned,
	void * overlapped)
{
	Answer answer;
	if (!answers.empty()) {
		answer = answers.front();
		answers.pop_front();
	}
	if (code == 1) {
		// VWIN32_DIOC_DOS_IOCTL: the register block both ways.
		bool const shape = device == VWin32 && in != nullptr && in == out && inSize == 0x1C && outSize == 0x1C
			&& returned != nullptr && overlapped == nullptr;
		auto * const r = static_cast<Platform::DiocRegisters *>(in);
		auto * const block = static_cast<MediaLockParameters *>(Platform::DiocParameterBlock);
		std::string const edx = block != nullptr
				&& r->EDX == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(block))
			? "blk"
			: Hex(r->EDX);
		std::string line = "dioc EBX=" + Hex(r->EBX) + " EDX=" + edx + " ECX=" + Hex(r->ECX) + " EAX=" + Hex(r->EAX)
			+ " EDI=" + Hex(r->EDI) + " ESI=" + Hex(r->ESI) + " F=" + Hex(r->Flags);
		if (block != nullptr) {
			line += " op=" + std::to_string(block->Operation) + " n=" + std::to_string(block->NumLocks);
		}
		if (!shape) {
			line += " BAD";
		}
		events.push_back(line);
		if (answer.Result != 0) {
			r->Flags = answer.Flags;
			if (answer.EAX != Keep) {
				r->EAX = answer.EAX;
			}
			if (answer.EDX != Keep) {
				r->EDX = answer.EDX;
			}
			if (answer.EDI != Keep) {
				r->EDI = answer.EDI;
			}
			if (answer.ESI != Keep) {
				r->ESI = answer.ESI;
			}
			if (answer.NumLocks >= 0 && block != nullptr) {
				block->NumLocks = static_cast<unsigned char>(answer.NumLocks);
			}
			*returned = 0x1C;
		}
	} else {
		// A volume's control: no answer buffer, at most one in-byte.
		bool const shape = device == Volume && out == nullptr && outSize == 0 && returned != nullptr
			&& overlapped == nullptr && (in != nullptr) == (inSize != 0);
		std::string line = "io " + Hex(code);
		if (in != nullptr) {
			line += " in=" + std::to_string(*static_cast<unsigned char *>(in)) + "/" + std::to_string(inSize);
		}
		if (!shape) {
			line += " BAD";
		}
		events.push_back(line);
	}
	return answer.Result;
}

void Reset(std::deque<Answer> next = {})
{
	events.clear();
	answers = std::move(next);
	openFails = false;
	driveType = 5;
}

std::deque<Answer> Failures(int count)
{
	Answer failed;
	failed.Result = 0;
	return std::deque<Answer>(static_cast<std::size_t>(count), failed);
}

Answer Failed()
{
	Answer failed;
	failed.Result = 0;
	return failed;
}

Answer Carry()
{
	Answer carry;
	carry.Flags = 1;
	return carry;
}

// --- expected lines ------------------------------------------------------------

std::string TypeLine(char letter)
{
	return std::string("type ") + letter + ":\\";
}

std::string OpenLine(char letter, char const * access)
{
	return std::string("open \\\\.\\") + letter + ": " + access + " 3 3 0";
}

std::string const OpenVWin32 = "open \\\\.\\vwin32 0 0 0 4000000";

std::string Registers(unsigned ebx, std::string const & edx, unsigned ecx, unsigned edi, unsigned esi, unsigned flags)
{
	return "dioc EBX=" + Hex(ebx) + " EDX=" + edx + " ECX=" + Hex(ecx) + " EAX=440D EDI=" + Hex(edi) + " ESI="
		+ Hex(esi) + " F=" + Hex(flags);
}

// Lock_Logical_Volume's call (CL 0x4A) in category `category`.
std::string LockLine(unsigned ebx, unsigned category, unsigned edx = 0, unsigned edi = 0, unsigned esi = 0,
	unsigned flags = 0)
{
	return Registers(ebx, Hex(edx), (category << 8) | 0x4A, edi, esi, flags);
}

// Unlock_Logical_Volume's call (CL 0x6A).
std::string UnlockLine(unsigned ebx, unsigned category = 0x48, unsigned edi = 0, unsigned esi = 0, unsigned flags = 0)
{
	return Registers(ebx, "0", (category << 8) | 0x6A, edi, esi, flags);
}

// A media lock call (CL 0x48, category 8) with the block in EDX.
std::string MediaLine(unsigned ebx, int operation, int count, unsigned edi = 0, unsigned esi = 0, unsigned flags = 0)
{
	return Registers(ebx, "blk", 0x848, edi, esi, flags) + " op=" + std::to_string(operation)
		+ " n=" + std::to_string(count);
}

// The eject call (CL 0x49, category 8).
std::string EjectLine(unsigned ebx)
{
	return Registers(ebx, "0", 0x849, 0, 0, 0);
}

// `count` tries of control `code`, each followed by the 500 ms wait.
void Tries(std::vector<std::string> & log, char const * code, int count)
{
	for (int i = 0; i < count; ++i) {
		log.push_back(std::string("io ") + code);
		log.push_back("sleep 500");
	}
}

std::vector<std::string> operator+(std::vector<std::string> a, std::vector<std::string> const & b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}

// --- the Windows NT volume steps ---------------------------------------------

void TestOpenAndClose()
{
	// VERIFIES 0x479900: a CD-ROM read only, a removable drive read and
	// write; any other kind never opened.
	Reset();
	Check("open: a CD-ROM's handle", CDDriveList::Open_Volume(3) == Volume);
	Expect("open: a CD-ROM", {TypeLine('D'), OpenLine('D', "80000000")});
	Reset();
	driveType = 2;
	Check("open: a removable drive's handle", CDDriveList::Open_Volume(0) == Volume);
	Expect("open: a removable drive", {TypeLine('A'), OpenLine('A', "C0000000")});
	Reset();
	driveType = 3;
	Check("open: a fixed drive, none", CDDriveList::Open_Volume(2) == Platform::Device_Invalid());
	Expect("open: a fixed drive, not opened", {TypeLine('C')});
	Reset();
	driveType = 1;
	Check("open: no root, none", CDDriveList::Open_Volume(2) == Platform::Device_Invalid());
	Expect("open: no root, not opened", {TypeLine('C')});
	Reset();
	openFails = true;
	Check("open: a failed open's answer", CDDriveList::Open_Volume(4) == Platform::Device_Invalid());
	Expect("open: a failed open", {TypeLine('E'), OpenLine('E', "80000000")});
	// The drive sign extended, plus 'A' (0x20 is 'a').
	Reset();
	CDDriveList::Open_Volume(0x20);
	Expect("open: the drive plus 'A'", {TypeLine('a'), OpenLine('a', "80000000")});

	// VERIFIES 0x4799B0
	Reset();
	Check("close: CloseHandle's answer", CDDriveList::Close_Volume(Volume));
	Expect("close: the handle closed", {"close volume"});
}

void TestVolumeControls()
{
	// VERIFIES 0x4799D0: at most 20 tries, 500 ms after each failure.
	Reset();
	Check("lock: at once", CDDriveList::Lock_Volume(Volume));
	Expect("lock: one try", {"io 90018"});
	Reset({Failed(), Failed()});
	Check("lock: the third try", CDDriveList::Lock_Volume(Volume));
	Expect("lock: three tries", {"io 90018", "sleep 500", "io 90018", "sleep 500", "io 90018"});
	Reset(Failures(21));
	Check("lock: 20 failures", !CDDriveList::Lock_Volume(Volume));
	std::vector<std::string> twenty;
	Tries(twenty, "90018", 20);
	Expect("lock: 20 tries, each waited after", twenty);
	Check("lock: no 21st try", answers.size() == 1);

	// VERIFIES 0x479A40
	Reset({Failed()});
	Check("unlock: the second try", CDDriveList::Unlock_Volume(Volume));
	Expect("unlock: two tries", {"io 9001C", "sleep 500", "io 9001C"});
	Reset(Failures(20));
	Check("unlock: 20 failures", !CDDriveList::Unlock_Volume(Volume));
	twenty.clear();
	Tries(twenty, "9001C", 20);
	Expect("unlock: 20 tries", twenty);

	// VERIFIES 0x479AB0: once; any nonzero answer works.
	Answer seven;
	seven.Result = 7;
	Reset({seven});
	Check("dismount: works", CDDriveList::Dismount_Volume(Volume));
	Expect("dismount: one call", {"io 90020"});
	Reset({Failed(), Failed()});
	Check("dismount: fails", !CDDriveList::Dismount_Volume(Volume));
	Expect("dismount: no second try", {"io 90020"});

	// VERIFIES 0x479B00: the one byte of the argument.
	Reset();
	Check("removal: prevented", CDDriveList::Prevent_Removal_Of_Volume(Volume, true));
	Expect("removal: byte 1", {"io 2D4804 in=1/1"});
	Reset({Failed()});
	Check("removal: failed", !CDDriveList::Prevent_Removal_Of_Volume(Volume, false));
	Expect("removal: byte 0", {"io 2D4804 in=0/1"});

	// VERIFIES 0x479B50
	Reset();
	Check("auto eject: works", CDDriveList::Auto_Eject_Volume(Volume));
	Expect("auto eject: one call", {"io 2D4808"});
	Reset({Failed()});
	Check("auto eject: fails", !CDDriveList::Auto_Eject_Volume(Volume));
}

// Eject_Volume's and Force_CD_Eject's shared steps for drive D: opened as
// a CD-ROM.
std::vector<std::string> const OpenD = {TypeLine('D'), OpenLine('D', "80000000")};
std::vector<std::string> const EjectSteps = {"io 90018", "io 90020", "io 2D4804 in=0/1", "io 2D4808"};

void TestEjectVolume()
{
	// VERIFIES 0x479BA0: lock, dismount, let go, eject; stop at the first
	// failure; the volume closed after any of them.
	Reset();
	Check("eject: works", CDDriveList::Eject_Volume(3));
	Expect("eject: every step", OpenD + EjectSteps + std::vector<std::string>{"close volume"});
	Reset();
	driveType = 2;
	Check("eject: a removable drive", CDDriveList::Eject_Volume(4));
	Expect("eject: read and write", std::vector<std::string>{TypeLine('E'), OpenLine('E', "C0000000")} + EjectSteps
		+ std::vector<std::string>{"close volume"});
	Reset();
	driveType = 3;
	Check("eject: a fixed drive", !CDDriveList::Eject_Volume(3));
	Expect("eject: a fixed drive, nothing opened", {TypeLine('D')});
	Reset();
	openFails = true;
	Check("eject: not opened", !CDDriveList::Eject_Volume(3));
	Expect("eject: not opened, not closed", OpenD);
	Reset(Failures(20));
	Check("eject: never locked", !CDDriveList::Eject_Volume(3));
	std::vector<std::string> log = OpenD;
	Tries(log, "90018", 20);
	log.push_back("close volume");
	Expect("eject: 20 tries, closed", log);
	Reset({Failed(), Answer(), Failed()});
	Check("eject: not dismounted", !CDDriveList::Eject_Volume(3));
	Expect("eject: stops at the dismount", OpenD
		+ std::vector<std::string>{"io 90018", "sleep 500", "io 90018", "io 90020", "close volume"});
	Reset({Answer(), Answer(), Failed()});
	Check("eject: not let go", !CDDriveList::Eject_Volume(3));
	Expect("eject: stops at the removal", OpenD
		+ std::vector<std::string>{"io 90018", "io 90020", "io 2D4804 in=0/1", "close volume"});
	Reset({Answer(), Answer(), Answer(), Failed()});
	Check("eject: not ejected", !CDDriveList::Eject_Volume(3));
	Expect("eject: the eject failed", OpenD + EjectSteps + std::vector<std::string>{"close volume"});
}

// The 9x eject of drive D: (logical 4) as the default device answers it:
// the volume locked, the lock status (no count: one unlock), the eject,
// the volume unlocked and the device closed.
std::vector<std::string> const Eject95D = {OpenVWin32, LockLine(4, 0x48), MediaLine(4, 2, 0), MediaLine(4, 1, 1),
	EjectLine(4), UnlockLine(4), "close vwin32"};

void TestForceEject()
{
	// VERIFIES 0x479740: Windows NT, Eject_Volume's steps without an
	// answer.
	CDDriveList list;
	OSVersionClass::Instance.IsWin9x = false;
	Reset();
	list.Force_CD_Eject(3);
	Expect("force: every step", OpenD + EjectSteps + std::vector<std::string>{"close volume"});
	Reset();
	driveType = 4; // DRIVE_REMOTE
	list.Force_CD_Eject(3);
	Expect("force: a network drive, nothing opened", {TypeLine('D')});
	Reset();
	openFails = true;
	list.Force_CD_Eject(3);
	Expect("force: not opened", OpenD);
	Reset(Failures(20));
	list.Force_CD_Eject(3);
	std::vector<std::string> log = OpenD;
	Tries(log, "90018", 20);
	log.push_back("close volume");
	Expect("force: never locked, closed", log);
	Reset({Answer(), Failed()});
	list.Force_CD_Eject(3);
	Expect("force: not dismounted", OpenD + std::vector<std::string>{"io 90018", "io 90020", "close volume"});
	Reset({Answer(), Answer(), Failed()});
	list.Force_CD_Eject(3);
	Expect("force: not let go", OpenD
		+ std::vector<std::string>{"io 90018", "io 90020", "io 2D4804 in=0/1", "close volume"});
	Reset({Answer(), Answer(), Answer(), Failed()});
	list.Force_CD_Eject(3);
	Expect("force: the eject failed", OpenD + EjectSteps + std::vector<std::string>{"close volume"});

	// Windows 9x: Eject_CD_95, no drive type asked.
	OSVersionClass::Instance.IsWin9x = true;
	Reset();
	list.Force_CD_Eject(3);
	Expect("force: the 9x way", Eject95D);
	OSVersionClass::Instance.IsWin9x = false;
}

// Lock_CD_Drive_NT and Unlock_CD_Drive_NT: the same body, the removal byte
// 1 and 0.
void TestTrayNT()
{
	struct Case
	{
		char const * Name;
		bool (*Run)(char);
		char const * Removal;
	};
	// VERIFIES 0x479D60
	// VERIFIES 0x479EA0: the unlock tries, the close and true.
	// VERIFIES 0x479EF0
	Case const cases[] = {
		{"lock", &CDDriveList::Lock_CD_Drive_NT, "io 2D4804 in=1/1"},
		{"unlock", &CDDriveList::Unlock_CD_Drive_NT, "io 2D4804 in=0/1"},
	};
	for (Case const & c : cases) {
		std::string const name = std::string("tray NT ") + c.Name;
		Reset();
		Check((name + ": true").c_str(), c.Run(3));
		Expect((name + ": every step").c_str(), OpenD
			+ std::vector<std::string>{"io 90018", c.Removal, "io 9001C", "close volume"});
		Reset();
		driveType = 3;
		Check((name + ": a fixed drive, false").c_str(), !c.Run(3));
		Expect((name + ": a fixed drive, nothing opened").c_str(), {TypeLine('D')});
		Reset();
		openFails = true;
		Check((name + ": not opened, false").c_str(), !c.Run(3));
		Expect((name + ": not opened").c_str(), OpenD);
		// Never locked: no removal, the unlock tried all the same.
		Reset(Failures(20));
		Check((name + ": never locked, true").c_str(), c.Run(3));
		std::vector<std::string> log = OpenD;
		Tries(log, "90018", 20);
		log.push_back("io 9001C");
		log.push_back("close volume");
		Expect((name + ": never locked").c_str(), log);
		// The removal failing changes nothing.
		Reset({Answer(), Failed()});
		Check((name + ": the removal failed, true").c_str(), c.Run(3));
		Expect((name + ": the removal failed").c_str(), OpenD
			+ std::vector<std::string>{"io 90018", c.Removal, "io 9001C", "close volume"});
		// Never unlocked: 20 tries, true.
		Reset(std::deque<Answer>{Answer(), Answer()} );
		for (Answer const & failed : Failures(20)) {
			answers.push_back(failed);
		}
		Check((name + ": never unlocked, true").c_str(), c.Run(3));
		log = OpenD + std::vector<std::string>{"io 90018", c.Removal};
		Tries(log, "9001C", 20);
		log.push_back("close volume");
		Expect((name + ": never unlocked").c_str(), log);
		// Unlocked at the third try.
		Reset({Answer(), Answer(), Failed(), Failed()});
		Check((name + ": unlocked late, true").c_str(), c.Run(3));
		Expect((name + ": unlocked late").c_str(), OpenD
			+ std::vector<std::string>{"io 90018", c.Removal, "io 9001C", "sleep 500", "io 9001C", "sleep 500",
				"io 9001C", "close volume"});
	}
}

// --- the Windows 9x way ----------------------------------------------------------

// Five rounds of both categories failing: ten calls, a second's wait after
// each round.
std::vector<std::string> NeverLocked(unsigned ebx)
{
	std::vector<std::string> log;
	for (int round = 0; round < 5; ++round) {
		log.push_back(LockLine(ebx, 0x48));
		log.push_back(LockLine(ebx, 0x08));
		log.push_back("sleep 1000");
	}
	return log;
}

void TestLockLogicalVolume()
{
	// VERIFIES 0x47A6F0
	Reset();
	Check("lock volume: FAT32 at once", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 4, 0, 0));
	Expect("lock volume: one call", {LockLine(4, 0x48)});
	// BL the drive's byte (not sign extended), BH the level, DX the
	// permissions sign extended.
	Reset();
	Check("lock volume: level and permissions", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32,
		static_cast<char>(0x81), 3, static_cast<short>(-2)));
	Expect("lock volume: BX and EDX", {LockLine(0x381, 0x48, 0xFFFFFFFEu)});
	// The carry: the disk category next, EBX, EDX, ECX and EAX set again,
	// the rest as the first call wrote it back.
	Answer back;
	back.Flags = 1;
	back.EAX = 0xB4;
	back.EDX = 0x55;
	back.EDI = 0x66;
	back.ESI = 0x77;
	Reset({back});
	Check("lock volume: the disk category", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 1, 5));
	Expect("lock volume: from the first's answer", {LockLine(0x102, 0x48, 5), LockLine(0x102, 0x08, 5, 0x66, 0x77, 1)});
	// A failed call: the next category.
	Reset({Failed()});
	Check("lock volume: failed, then the disk", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 0, 0));
	Expect("lock volume: two calls", {LockLine(2, 0x48), LockLine(2, 0x08)});
	// Only the carry bit counts.
	Answer otherFlags;
	otherFlags.Flags = 0xFFFFFFFEu;
	Reset({otherFlags});
	Check("lock volume: other flags", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 0, 0));
	Expect("lock volume: other flags, one call", {LockLine(2, 0x48)});
	// Five rounds, a second's wait after each: false.
	Reset(Failures(11));
	Check("lock volume: never", !CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 0, 0));
	Expect("lock volume: five rounds", NeverLocked(2));
	Check("lock volume: no eleventh call", answers.size() == 1);
	// The third round's first call works.
	Reset(Failures(4));
	Check("lock volume: the third round", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 0, 0));
	Expect("lock volume: two waits", {LockLine(2, 0x48), LockLine(2, 0x08), "sleep 1000", LockLine(2, 0x48),
		LockLine(2, 0x08), "sleep 1000", LockLine(2, 0x48)});
	// The block is cleared once: a later round starts from the last answer.
	Answer carry = Carry();
	carry.EDI = 0x99;
	Reset({carry, carry});
	Check("lock volume: the second round", CDVolumeLock::Lock_Logical_Volume(nullptr, VWin32, 2, 0, 0));
	Expect("lock volume: the second round keeps the answer", {LockLine(2, 0x48), LockLine(2, 0x08, 0, 0x99, 0, 1),
		"sleep 1000", LockLine(2, 0x48, 0, 0x99, 0, 1)});
}

void TestCloseVWin32()
{
	// VERIFIES 0x47A6D0
	Reset();
	Check("close vwin32: CloseHandle's answer", CDVolumeLock::Close_VWin32(nullptr, VWin32));
	Expect("close vwin32: the handle closed", {"close vwin32"});
}

void TestUnlockMedia()
{
	// VERIFIES 0x47A3F0: the status, then that many unlocks.
	CDDriveList list;
	Answer three;
	three.NumLocks = 3;
	Reset({three});
	Check("unlock media: three locks", list.Unlock_Media(VWin32, 4));
	Expect("unlock media: three unlocks", {MediaLine(4, 2, 0), MediaLine(4, 1, 3), MediaLine(4, 1, 3),
		MediaLine(4, 1, 3)});
	// No count: one unlock all the same.
	Reset();
	Check("unlock media: no count", list.Unlock_Media(VWin32, 4));
	Expect("unlock media: one unlock", {MediaLine(4, 2, 0), MediaLine(4, 1, 1)});
	// The status call fails: false at once.
	Reset({Failed()});
	Check("unlock media: no status", !list.Unlock_Media(VWin32, 4));
	Expect("unlock media: the status only", {MediaLine(4, 2, 0)});
	// The status's carry with 0xB0 (not locked) or 1 (not supported): on,
	// the block as the status left it (the carry still set going in).
	Answer notLocked = Carry();
	notLocked.EAX = 0xB0;
	notLocked.EDI = 0x11;
	notLocked.ESI = 0x22;
	Reset({notLocked});
	Check("unlock media: not locked", list.Unlock_Media(VWin32, 4));
	Expect("unlock media: not locked, one unlock", {MediaLine(4, 2, 0), MediaLine(4, 1, 1, 0x11, 0x22, 1)});
	Answer unsupported = Carry();
	unsupported.EAX = 1;
	Reset({unsupported});
	Check("unlock media: not supported", list.Unlock_Media(VWin32, 4));
	Expect("unlock media: not supported, one unlock", {MediaLine(4, 2, 0), MediaLine(4, 1, 1, 0, 0, 1)});
	// Any other error: false.
	Answer other = Carry();
	other.EAX = 0xB2;
	Reset({other});
	Check("unlock media: another error", !list.Unlock_Media(VWin32, 4));
	Expect("unlock media: another error, no unlock", {MediaLine(4, 2, 0)});
	Reset({Carry()}); // EAX left 0x440D
	Check("unlock media: the carry, EAX as sent", !list.Unlock_Media(VWin32, 4));
	// An unlock failing or carrying: false at once.
	Reset({three, Answer(), Failed()});
	Check("unlock media: the second unlock fails", !list.Unlock_Media(VWin32, 4));
	Expect("unlock media: two unlocks", {MediaLine(4, 2, 0), MediaLine(4, 1, 3), MediaLine(4, 1, 3)});
	Reset({three, Carry()});
	Check("unlock media: the first unlock carries", !list.Unlock_Media(VWin32, 4));
	Expect("unlock media: one unlock", {MediaLine(4, 2, 0), MediaLine(4, 1, 3)});
	// The count read again after each unlock.
	Answer one;
	one.NumLocks = 1;
	Reset({one, three});
	Check("unlock media: the count grows", list.Unlock_Media(VWin32, 4));
	Expect("unlock media: three unlocks after all", {MediaLine(4, 2, 0), MediaLine(4, 1, 1), MediaLine(4, 1, 3),
		MediaLine(4, 1, 3)});
	// The drive sign extended.
	Reset();
	Check("unlock media: a high drive", list.Unlock_Media(VWin32, static_cast<char>(0x90)));
	Expect("unlock media: EBX sign extended", {MediaLine(0xFFFFFF90u, 2, 0), MediaLine(0xFFFFFF90u, 1, 1)});
}

void TestLockAndEjectMedia()
{
	// VERIFIES 0x47A560: Unlock_Media first, then one lock from a block of
	// its own (cleared, no count).
	CDDriveList list;
	Answer status;
	status.NumLocks = 2;
	status.EDI = 0x11;
	status.ESI = 0x22;
	Reset({status});
	Check("lock media: locked", list.Lock_Media(VWin32, 5));
	Expect("lock media: the unlocks, then the lock", {MediaLine(5, 2, 0), MediaLine(5, 1, 2, 0x11, 0x22),
		MediaLine(5, 1, 2, 0x11, 0x22), MediaLine(5, 0, 0)});
	// Unlock_Media's answer is not looked at.
	Reset({Failed()});
	Check("lock media: the unlock failed, locked all the same", list.Lock_Media(VWin32, 5));
	Expect("lock media: the status, then the lock", {MediaLine(5, 2, 0), MediaLine(5, 0, 0)});
	Reset({Answer(), Answer(), Failed()});
	Check("lock media: the lock failed", !list.Lock_Media(VWin32, 5));
	Reset({Answer(), Answer(), Carry()});
	Check("lock media: the lock carried", !list.Lock_Media(VWin32, 5));
	Answer otherFlags;
	otherFlags.Flags = 0xFFFFFFFEu;
	Reset({Answer(), Answer(), otherFlags});
	Check("lock media: only the carry counts", list.Lock_Media(VWin32, 5));

	// VERIFIES 0x47A620: one call, the block cleared, no lock block.
	Reset();
	Check("eject media: ejected", list.Eject_Media(VWin32, 6));
	Expect("eject media: one call", {EjectLine(6)});
	Reset({Failed()});
	Check("eject media: failed", !list.Eject_Media(VWin32, 6));
	Reset({Carry()});
	Check("eject media: carried", !list.Eject_Media(VWin32, 6));
	Answer two;
	two.Flags = 2;
	Reset({two});
	Check("eject media: only the carry counts", list.Eject_Media(VWin32, 6));
	Reset();
	list.Eject_Media(VWin32, static_cast<char>(0x80));
	Expect("eject media: EBX sign extended", {EjectLine(0xFFFFFF80u)});
}

void TestEject95()
{
	// VERIFIES 0x47A080: drive D: is logical 4.
	CDDriveList list;
	Reset();
	list.Eject_CD_95(3);
	Expect("eject 95: every step", Eject95D);
	// The eject's block is its own, cleared: what the device wrote back
	// into the media calls does not reach it.
	Answer status;
	status.NumLocks = 2;
	status.EDI = 0x11;
	status.ESI = 0x22;
	Reset({Answer(), status});
	list.Eject_CD_95(3);
	Expect("eject 95: two locks undone", {OpenVWin32, LockLine(4, 0x48), MediaLine(4, 2, 0),
		MediaLine(4, 1, 2, 0x11, 0x22), MediaLine(4, 1, 2, 0x11, 0x22), EjectLine(4), UnlockLine(4), "close vwin32"});
	// Never locked: the device left open.
	Reset(Failures(10));
	list.Eject_CD_95(3);
	Expect("eject 95: never locked, the device left open", std::vector<std::string>{OpenVWin32} + NeverLocked(4));
	// The media not unlocked: the volume unlocked, the device left open.
	Reset({Answer(), Failed()});
	list.Eject_CD_95(3);
	Expect("eject 95: the media not unlocked", {OpenVWin32, LockLine(4, 0x48), MediaLine(4, 2, 0), UnlockLine(4)});
	// The eject failing or carrying: unlocked and closed all the same.
	Reset({Answer(), Answer(), Answer(), Failed()});
	list.Eject_CD_95(3);
	Expect("eject 95: the eject failed", Eject95D);
	Reset({Answer(), Answer(), Answer(), Carry()});
	list.Eject_CD_95(3);
	Expect("eject 95: the eject carried", Eject95D);
	// Drive 0x7F: logical 0x80, the byte in BL for the lock, sign extended
	// everywhere else.
	Reset();
	list.Eject_CD_95(0x7F);
	Expect("eject 95: logical 0x80", {OpenVWin32, LockLine(0x80, 0x48), MediaLine(0xFFFFFF80u, 2, 0),
		MediaLine(0xFFFFFF80u, 1, 1), EjectLine(0xFFFFFF80u), UnlockLine(0xFFFFFF80u), "close vwin32"});
}

void TestTray95()
{
	CDDriveList list;
	// VERIFIES 0x47A1B0: drive C: is logical 3.
	Reset();
	Check("lock 95: locked", list.Lock_CD_Drive_95(2));
	Expect("lock 95: every step", {OpenVWin32, LockLine(3, 0x48), MediaLine(3, 2, 0), MediaLine(3, 1, 1),
		MediaLine(3, 0, 0), UnlockLine(3), "close vwin32"});
	Reset(Failures(10));
	Check("lock 95: never locked", !list.Lock_CD_Drive_95(2));
	Expect("lock 95: the device left open", std::vector<std::string>{OpenVWin32} + NeverLocked(3));
	Reset({Answer(), Answer(), Answer(), Carry()});
	Check("lock 95: the media lock carried", !list.Lock_CD_Drive_95(2));
	Expect("lock 95: unlocked and closed all the same", {OpenVWin32, LockLine(3, 0x48), MediaLine(3, 2, 0),
		MediaLine(3, 1, 1), MediaLine(3, 0, 0), UnlockLine(3), "close vwin32"});
	Reset({Answer(), Answer(), Answer(), Failed()});
	Check("lock 95: the media lock failed", !list.Lock_CD_Drive_95(2));

	// VERIFIES 0x47A2D0
	Reset();
	Check("unlock 95: unlocked", list.Unlock_CD_Drive_95(2));
	Expect("unlock 95: every step", {OpenVWin32, LockLine(3, 0x48), MediaLine(3, 2, 0), MediaLine(3, 1, 1),
		UnlockLine(3), "close vwin32"});
	Reset(Failures(10));
	Check("unlock 95: never locked", !list.Unlock_CD_Drive_95(2));
	Expect("unlock 95: the device left open", std::vector<std::string>{OpenVWin32} + NeverLocked(3));
	Reset({Answer(), Failed()});
	Check("unlock 95: the media not unlocked", !list.Unlock_CD_Drive_95(2));
	Expect("unlock 95: unlocked and closed all the same", {OpenVWin32, LockLine(3, 0x48), MediaLine(3, 2, 0),
		UnlockLine(3), "close vwin32"});
}

} // namespace

int main()
{
	Platform::DriveTypeHandler = &DriveType;
	Platform::DeviceOpenHandler = &Open;
	Platform::DeviceIoControlHandler = &Io;
	Platform::SleepHandler = &Wait;
	Platform::CloseHandleHandler = &Close;

	TestOpenAndClose();
	TestVolumeControls();
	TestEjectVolume();
	TestForceEject();
	TestTrayNT();
	TestLockLogicalVolume();
	TestCloseVWin32();
	TestUnlockMedia();
	TestLockAndEjectMedia();
	TestEject95();
	TestTray95();

	Platform::DriveTypeHandler = nullptr;
	Platform::DeviceOpenHandler = nullptr;
	Platform::DeviceIoControlHandler = nullptr;
	Platform::SleepHandler = nullptr;
	Platform::CloseHandleHandler = nullptr;

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w27b09_cdtray: all passed\n");
	return 0;
}
