// VERIFIES 0x49F5C0
// VERIFIES 0x49F620
// VERIFIES 0x49F7A0
// VERIFIES 0x49F8B0
// VERIFIES 0x49F920
// VERIFIES 0x4A80D0
// The launcher hand-shake of the copy protection and the YR disc check
// (wave 14b, lower range), over the platform shims (platform/window.h,
// platform/registry.h, platform/cd.h). Expected values by hand from the
// disassembly; the version number is VersionClass::Version_Number's
// (converted) answer, asked again as the twin. The waits that run out (60
// and 10 seconds of the real clock) are not exercised.
#include "copyprotection/copyprotection.h"
#include "cddrive/cddrivemanagerclass.h"
#include "game/versionclass.h"
#include "platform/cd.h"
#include "platform/registry.h"
#include "platform/sleep.h"
#include "platform/window.h"

#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The kernel objects as the handlers see them.
std::string mutexName;
unsigned mutexError = 0;
bool mutexMade = true;
int mutexesMade = 0;
char mutexHandle;
std::vector<void *> closed;
std::string eventName;
int eventTries = 0;
int eventOpensAfter = 0;
char eventHandle;
int eventsSet = 0;
int sleeps = 0;

void * MakeMutex(char const * name, unsigned * lastError)
{
	++mutexesMade;
	mutexName = name;
	*lastError = mutexError;
	return mutexMade ? &mutexHandle : nullptr;
}

void * OpenEvent(char const * name)
{
	eventName = name;
	++eventTries;
	return eventTries > eventOpensAfter ? &eventHandle : nullptr;
}

bool SetEvent(void * event)
{
	if (event == &eventHandle) {
		++eventsSet;
	}
	return true;
}

void CloseHandle(void * handle)
{
	closed.push_back(handle);
}

void Yield(unsigned milliseconds)
{
	if (milliseconds == 0) {
		++sleeps;
	}
}

// The queue: the messages a peek can find, in order.
struct Queued
{
	unsigned Id;
	std::intptr_t LParam;
};
std::vector<Queued> queue;
std::vector<unsigned> peekedFirst;
std::vector<bool> peekedRemove;

bool Peek(Platform::Message * message, unsigned first, unsigned last, bool remove)
{
	peekedFirst.push_back(first);
	peekedRemove.push_back(remove);
	for (std::size_t i = 0; i < queue.size(); ++i) {
		if (queue[i].Id >= first && queue[i].Id <= last) {
			message->Id = queue[i].Id;
			message->LParam = queue[i].LParam;
			if (remove) {
				queue.erase(queue.begin() + static_cast<std::ptrdiff_t>(i));
			}
			return true;
		}
	}
	return false;
}

char section[] = "UIDATA,3DDATA,MAPS";
std::intptr_t mappedHandle = 0;
void * Map(std::intptr_t handle)
{
	mappedHandle = handle;
	return handle == 0x44 ? section : nullptr;
}
void const * unmapped = nullptr;
bool Unmap(void const * address)
{
	unmapped = address;
	return true;
}

void Reset()
{
	mutexName.clear();
	mutexError = 0;
	mutexMade = true;
	mutexesMade = 0;
	closed.clear();
	eventName.clear();
	eventTries = 0;
	eventOpensAfter = 0;
	eventsSet = 0;
	sleeps = 0;
	queue.clear();
	peekedFirst.clear();
	peekedRemove.clear();
	mappedHandle = 0;
	unmapped = nullptr;
	CopyProtection::ProtectedData = nullptr;
}

void SetId(unsigned id, unsigned type = Platform::RegistryDword, unsigned size = 4)
{
	unsigned char bytes[8] = {};
	std::memcpy(bytes, &id, 4);
	Platform::Registry_Set_Value(Platform::RegistryClassesRoot, "WChat\\SysID", "ID", type, bytes, size);
}

void TestLauncherRunning()
{
	Reset();
	mutexError = 0xB7;
	Check("running: the mutex there already", CopyProtection::IsLauncherRunning());
	Check("running: the named mutex, closed again", mutexName == "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E"
		&& closed.size() == 1 && closed[0] == &mutexHandle);
	Reset();
	Check("not running: a new mutex", !CopyProtection::IsLauncherRunning() && closed.size() == 1);
	// No handle (some other failure): nothing to close; the error decides.
	Reset();
	mutexMade = false;
	mutexError = 0xB7;
	Check("no handle, the error still ALREADY_EXISTS", CopyProtection::IsLauncherRunning() && closed.empty());
	Reset();
	mutexMade = false;
	mutexError = 5;
	Check("no handle, another error", !CopyProtection::IsLauncherRunning());
}

void TestNotify()
{
	// The event opens on the third try; the answer is waiting.
	Reset();
	eventOpensAfter = 2;
	queue.push_back({0x401, 0x11});
	queue.push_back({0xBEEF, 0x44});
	Check("notify: mapped", CopyProtection::NotifyLauncher());
	Check("notify: the queue made first (0x400, not removed)", !peekedFirst.empty() && peekedFirst[0] == 0x400
		&& !peekedRemove[0]);
	Check("notify: the event tried three times, yielding between", eventName == "D6E7FC97-64F9-4d28-B52C-754EDF721C6F"
		&& eventTries == 3 && sleeps == 2);
	Check("notify: set and closed", eventsSet == 1 && closed.size() == 1 && closed[0] == &eventHandle);
	Check("notify: 0xBEEF taken off, its section mapped", mappedHandle == 0x44
		&& CopyProtection::ProtectedData == section && queue.size() == 1 && queue[0].Id == 0x401
		&& peekedFirst.back() == 0xBEEF && peekedRemove.back());

	// A section that does not map: false at once.
	Reset();
	queue.push_back({0xBEEF, 0x45});
	Check("notify: the mapping fails", !CopyProtection::NotifyLauncher() && mappedHandle == 0x45
		&& CopyProtection::ProtectedData == nullptr && sleeps == 0);
}

void TestCheck()
{
	unsigned const version = VersionClass::Instance.Version_Number();
	Platform::Registry_Clear();
	Reset();
	// With the section: its text decides, the registry is not asked.
	SetId(version + 1);
	CopyProtection::ProtectedData = section;
	Check("data: the launcher's text", CopyProtection::CheckProtectedData());
	char other[] = "UIDATA,3DDATA,MAPX";
	CopyProtection::ProtectedData = other;
	Check("data: another text", !CopyProtection::CheckProtectedData());
	char shorter[] = "UIDATA";
	CopyProtection::ProtectedData = shorter;
	Check("data: a prefix", !CopyProtection::CheckProtectedData());
	CopyProtection::ProtectedData = nullptr;
	// Without: the ID value against the version.
	Check("registry: another version", !CopyProtection::CheckProtectedData() && !CopyProtection::CheckVersion());
	SetId(version);
	Check("registry: the version", CopyProtection::CheckProtectedData() && CopyProtection::CheckVersion());
	SetId(version, 3);
	Check("registry: not a DWORD", !CopyProtection::CheckProtectedData() && !CopyProtection::CheckVersion());
	SetId(version, Platform::RegistryDword, 8);
	Check("registry: too long for the DWORD", !CopyProtection::CheckProtectedData() && !CopyProtection::CheckVersion());
	Platform::Registry_Clear();
	Check("registry: no key", !CopyProtection::CheckProtectedData() && !CopyProtection::CheckVersion());

	// ShutDown: the view unmapped, the value deleted.
	SetId(version);
	CopyProtection::ProtectedData = section;
	CopyProtection::ShutDown();
	Check("shut down: unmapped, cleared", unmapped == section && CopyProtection::ProtectedData == nullptr);
	Check("shut down: the value gone", !Platform::Registry_Has_Value(Platform::RegistryClassesRoot, "WChat\\SysID", "ID"));
	unmapped = nullptr;
	CopyProtection::ShutDown();
	Check("shut down again: nothing to unmap, no key value", unmapped == nullptr);
	Platform::Registry_Clear();
}

// The drives as the handler sees them.
std::vector<std::string> roots;
int notReadyFor = 0;
unsigned failWith = 0x15;
char const * volume = "yr1";

bool Label(char const * root, char * label, unsigned size, unsigned * lastError)
{
	roots.push_back(root);
	if (notReadyFor > 0) {
		--notReadyFor;
		*lastError = failWith;
		return false;
	}
	std::snprintf(label, size, "%s", volume);
	return true;
}

void TestCDNumber()
{
	Platform::VolumeLabelHandler = Label;
	char const * const marker = "D:\\YR1.dsk"; // a plain file name on POSIX, a drive on Windows
	std::remove(marker);

	// The label matches (any case) but the marker file is missing.
	roots.clear();
	CheckIs("no marker: -1", CDDriveManagerClass::GetCDNumber(3, 100), -1);
	Check("no marker: the root of D:", roots.size() == 1 && roots[0] == "D:\\");
	std::FILE * file = std::fopen(marker, "wb");
#ifdef _WIN32
	// D:\ is a drive on Windows: the marker needs a writable D:, which
	// the Wine prefix has not; the cases that need it are skipped.
	bool const marked = file != nullptr;
	if (!marked) {
		std::printf("note: no drive D: to put %s on; the cases with the marker are skipped\n", marker);
	}
#else
	bool const marked = true;
	Check("wrote the marker", file != nullptr);
#endif
	if (file != nullptr) {
		std::fclose(file);
	}
	roots.clear();
	if (marked) {
		CheckIs("YR1 with the marker: 2", CDDriveManagerClass::GetCDNumber(3, 100), 2);
	}
	// Another label.
	volume = "RA2";
	CheckIs("another disc: -1", CDDriveManagerClass::GetCDNumber(3, 100), -1);
	volume = "YR1";
	// Not ready twice, then the label: asked three times.
	roots.clear();
	notReadyFor = 2;
	int const ready = CDDriveManagerClass::GetCDNumber(3, 1000);
	if (marked) {
		CheckIs("not ready, then ready: 2", ready, 2);
	}
	Check("not ready: asked three times", roots.size() == 3);
	// Another failure: at once.
	roots.clear();
	notReadyFor = 5;
	failWith = 3;
	CheckIs("no such drive: -1 at once", CDDriveManagerClass::GetCDNumber(3, 1000), -1);
	Check("no such drive: asked once", roots.size() == 1 && notReadyFor == 4);
	// A timeout of 0: -1 at once, even when not ready.
	roots.clear();
	notReadyFor = 5;
	failWith = 0x15;
	CheckIs("timeout 0: -1 at once", CDDriveManagerClass::GetCDNumber(3, 0), -1);
	Check("timeout 0: asked once", roots.size() == 1);
	notReadyFor = 0;
	// Another drive's marker is another name.
	CheckIs("E: has no marker: -1", CDDriveManagerClass::GetCDNumber(4, 100), -1);
	std::remove(marker);
	Platform::VolumeLabelHandler = nullptr;
}

} // namespace

int main()
{
	Platform::CreateMutexHandler = MakeMutex;
	Platform::OpenEventHandler = OpenEvent;
	Platform::SetEventHandler = SetEvent;
	Platform::CloseHandleHandler = CloseHandle;
	Platform::SleepHandler = Yield;
	Platform::PeekMessageHandler = Peek;
	Platform::SharedSectionMapper = Map;
	Platform::SharedSectionUnmapper = Unmap;
	TestLauncherRunning();
	TestNotify();
	TestCheck();
	TestCDNumber();
	Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
