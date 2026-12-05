// Wave 26 (w26a12): XMP::IsPrime, WWMessageBox::On_Command, the modeless
// dialog lookup and the accelerator list's add and remove, the firewall
// helper's constructor, Next_Free_Port and Save_Settings, and two exit
// routines (UI::ModelessDialogs and MPGameModeClass::ModeList's list).
//
// Expected values by hand from the disassembly; the primes from a Python
// model (sympy): 1000003 and 1073807359 are prime, 2^32 + 7 is 11 x 6323 x
// 61751, and 2144961253 = 32749 x 65497 passes Fermat's test to bases 2
// and 3 with no factor in the table (a composite IsPrime takes for a
// prime; 32749 follows the converted ExponentMod). RA2MD.INI is written
// in this test's own directory w26a12_misc.d.
// VERIFIES 0x5C9020
// VERIFIES 0x5D3760
// VERIFIES 0x5D4C90
// VERIFIES 0x5D4F20
// VERIFIES 0x5D4FA0
// VERIFIES 0x5D5010
// VERIFIES 0x5D5B20
// VERIFIES 0x5D8FB0
// VERIFIES 0x5D9060
// VERIFIES 0x5D9360
// VERIFIES 0x5D9380
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/windowops.h"
#include "platform/windowtext.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "runtime/xmp.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>

// The exit routines destroy these statics (their vtables and storage).
static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<void *>>);
static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<MPGameModeClass *>>);

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestPrime()
{
	unsigned int n[2] = {2, 0};
	Check("prime: 2 is even", !XMP::IsPrime(n, 2));
	n[0] = 3;
	Check("prime: 3", XMP::IsPrime(n, 2));
	n[0] = 32719;
	Check("prime: the table's last", XMP::IsPrime(n, 2));
	n[0] = 9;
	Check("prime: 9", !XMP::IsPrime(n, 2));
	n[0] = 98157;
	Check("prime: 3 x 32719", !XMP::IsPrime(n, 2));
	n[0] = 65537;
	Check("prime: 65537, past the table", XMP::IsPrime(n, 2));
	// 32749 is prime, but ExponentMod's answer for it is not 1 (a modulus
	// below 2^16; FermatTest says the same): IsPrime follows it.
	n[0] = 32749;
	Check("prime: 32749 as FermatTest has it", !XMP::IsPrime(n, 2) && !XMP::FermatTest(n, 2, 2));
	n[0] = 1000003;
	Check("prime: 1000003", XMP::IsPrime(n, 2));
	n[0] = 1073807359u;
	Check("prime: 1073807359", XMP::IsPrime(n, 2));
	n[0] = 2144961253u;
	Check("prime: a base 2 and 3 pseudoprime passes", XMP::IsPrime(n, 2));
	n[0] = 7;
	n[1] = 1;
	Check("prime: 2^32 + 7", !XMP::IsPrime(n, 2));
}

int answer = -1;
std::intptr_t AnswerOf(void *, int index)
{
	return index == 8 ? reinterpret_cast<std::intptr_t>(&answer) : 0;
}

void TestCommand()
{
	Platform::WindowLongHandler = &AnswerOf;
	struct Case
	{
		int Id;
		unsigned Notification;
		int Expected;
	};
	Case const cases[] = {
		{0x5AE, 0, 0}, {1, 0, 1}, {2, 0, 1}, {0x5AF, 0, 2},  // set
		{1, 1, -1}, {0x5AE, 5, -1}, {3, 0, -1}, {0, 0, -1}, {-1, 0, -1}, {0x5B0, 0, -1}, // not
	};
	for (Case const & c : cases) {
		answer = -1;
		WWMessageBox::On_Command(reinterpret_cast<void *>(0x10), c.Id, nullptr, c.Notification);
		if (answer != c.Expected) {
			std::printf("FAIL command %d %u: %d\n", c.Id, c.Notification, answer);
			++failures;
		}
	}
	Platform::WindowLongHandler = nullptr;
}

int windows[3] = {};
int TitleOf(void * window, char * buffer, int size)
{
	char const * const title = window == &windows[0] ? "Alpha" : window == &windows[1] ? "Beta" : "Gamma";
	std::snprintf(buffer, static_cast<std::size_t>(size), "%s", title);
	return static_cast<int>(std::strlen(buffer));
}

void TestDialogs()
{
	Platform::WindowTextHandler = &TitleOf;
	int const count = UI::ModelessDialogs.Count;
	Check("find: empty list", count != 0 || Find_Modeless_Dialog("Alpha") == nullptr);
	UI::ModelessDialogs.AddItem(&windows[0]);
	UI::ModelessDialogs.AddItem(&windows[1]);
	Check("find: second", Find_Modeless_Dialog("Beta") == &windows[1]
		&& std::strcmp(ModelessDialogTitle, "Beta") == 0);
	Check("find: first", Find_Modeless_Dialog("Alpha") == &windows[0]);
	Check("find: case counts", Find_Modeless_Dialog("alpha") == nullptr);
	Check("find: none", Find_Modeless_Dialog("Gamma") == nullptr
		&& std::strcmp(ModelessDialogTitle, "Beta") == 0);
	UI::ModelessDialogs.Count = count;
	Platform::WindowTextHandler = nullptr;

	int const kept = Accelerators.Count;
	void * const a1 = &windows[0];
	void * const a2 = &windows[1];
	void * const w1 = reinterpret_cast<void *>(0x100);
	void * const w2 = reinterpret_cast<void *>(0x200);
	void * const w3 = reinterpret_cast<void *>(0x300);
	Add_Accelerator(w1, a1);
	Add_Accelerator(w2, a2);
	Add_Accelerator(w3, a1);
	Check("accelerators: added", Accelerators.Count == kept + 3 && Accelerators.Items[kept].Accelerator == a1
		&& Accelerators.Items[kept].Window == w1 && Accelerators.Items[kept + 2].Window == w3);
	Remove_Accelerator(&windows[2]);
	Check("accelerators: none removed", Accelerators.Count == kept + 3);
	Remove_Accelerator(a1);
	Check("accelerators: the first taken out", Accelerators.Count == kept + 2
		&& Accelerators.Items[kept].Accelerator == a2 && Accelerators.Items[kept].Window == w2
		&& Accelerators.Items[kept + 1].Accelerator == a1 && Accelerators.Items[kept + 1].Window == w3);
	Remove_Accelerator(a1);
	Remove_Accelerator(a2);
	Check("accelerators: emptied", Accelerators.Count == kept);
}

void TestFirewall()
{
	FirewallHelperClass made;
	Check("firewall: made", made.Behavior == 0 && made.SavedBehavior == 0 && made.Delta == 0 && made.SavedDelta == 0);

	WinsockInterfaceClass * const savedFace = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	made.PortPool = 0x1000;
	Check("port: a step of 0 is 1", made.Next_Free_Port(0) == 0x1001 && made.PortPool == 0x1001);
	Check("port: a step of 5", made.Next_Free_Port(5) == 0x1006 && made.PortPool == 0x1006);
	made.PortPool = 0xFFFF;
	// Past 0xFFFF: the port is the sum as a word, the pool 0x800.
	Check("port: wraps", made.Next_Free_Port(2) == 0x0001 && made.PortPool == 0x800);
	WinsockInterfaceClass::Instance = savedFace;

	mkdir("w26a12_misc.d", 0755);
	if (chdir("w26a12_misc.d") != 0) {
		Check("firewall: directory", false);
		return;
	}
	std::remove("RA2MD.INI");
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	made.Behavior = 9;
	made.Delta = 3;
	made.SavedBehavior = 77;
	made.Save_Settings();
	std::string text;
	if (std::FILE * const file = std::fopen("RA2MD.INI", "rb")) {
		char buffer[1024];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) != 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	Check("save: written", text.find("[MultiPlayer]") != std::string::npos
		&& text.find("FirewallSettings=9") != std::string::npos && text.find("FirewallDelta=3") != std::string::npos);
	Check("save: the INI", CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "FirewallSettings", 0) == 9);
	std::remove("RA2MD.INI");
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	if (chdir("..") != 0) {
		Check("firewall: back", false);
	}
}

} // namespace

int main()
{
	SessionClass::Instance.GameMode = 0;
	TestPrime();
	TestCommand();
	TestDialogs();
	TestFirewall();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
