#include "copyprotection/copyprotection.h"

#include "game/versionclass.h"
#include "platform/registry.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "platform/window.h"

#include <cstring>

namespace CopyProtection {

char * ProtectedData = nullptr; // 0x89F75C

// gamemd 0x49F740 CopyProtection::DispatchLauncherMessage(MSG *)
void DispatchLauncherMessage(Platform::Message const * message)
{
	if (message->Id != 0xBEEF) { // +0x04
		return;
	}
	ProtectedData = static_cast<char *>(Platform::Map_Shared_Section(message->LParam)); // +0x0C
}

// The registry key and value both checks read (0x81F554, 0x81F550).
namespace {

char const SysIdKey[] = "WChat\\SysID";
char const SysIdValue[] = "ID";

// RegOpenKeyExA (KEY_READ), RegQueryValueExA into a DWORD, RegCloseKey:
// whether a DWORD value is there, and it.
bool ReadSysId(unsigned & id)
{
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryClassesRoot, SysIdKey, 0x20019, &key) != 0) { // 0x7E100C
		return false;
	}
	unsigned type = 0;
	unsigned size = 4;
	unsigned value = 0;
	long const result = Platform::Registry_Query_Value(key, SysIdValue, &type, &value, &size); // 0x7E1008
	Platform::Registry_Close_Key(key); // 0x7E1004
	if (result != 0 || type != Platform::RegistryDword) {
		return false;
	}
	id = value;
	return true;
}

} // namespace

// The debug prints of the functions below are the compiled-out no-op
// 0x4068E0 and are left out.

// gamemd 0x49F5C0 CopyProtection::IsLauncherRunning()
bool IsLauncherRunning()
{
	unsigned lastError = 0;
	void * const mutex = Platform::Create_Mutex("48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E", &lastError); // 0x81F3E0
	if (mutex != nullptr) {
		Platform::Close_Handle(mutex);
	}
	return lastError == 0xB7; // ERROR_ALREADY_EXISTS
}

// gamemd 0x49F620 CopyProtection::NotifyLauncher()
bool NotifyLauncher()
{
	Platform::Message message;
	Platform::Peek_Message(&message, 0x400, 0x400, false); // makes the queue
	unsigned const openBy = Platform_TimeGetTime() + 60000;
	if (Platform_TimeGetTime() >= openBy) {
		return false;
	}
	void * event = nullptr;
	for (;;) {
		event = Platform::Open_Event("D6E7FC97-64F9-4d28-B52C-754EDF721C6F"); // 0x81F498
		if (event != nullptr) {
			break;
		}
		Platform::Sleep_For(0);
		if (Platform_TimeGetTime() >= openBy) {
			return false;
		}
	}
	Platform::Set_Event(event);
	Platform::Close_Handle(event);
	unsigned const answerBy = Platform_TimeGetTime() + 10000;
	if (Platform_TimeGetTime() > answerBy) {
		return false;
	}
	for (;;) {
		if (Platform::Peek_Message(&message, 0xBEEF, 0xBEEF, true) && message.Id == 0xBEEF) {
			ProtectedData = static_cast<char *>(Platform::Map_Shared_Section(message.LParam)); // 0x7E1244
			return ProtectedData != nullptr;
		}
		Platform::Sleep_For(0);
		if (Platform_TimeGetTime() > answerBy) {
			return false;
		}
	}
}

// gamemd 0x49F7A0 CopyProtection::CheckProtectedData()
bool CheckProtectedData()
{
	if (ProtectedData != nullptr) {
		return std::strcmp(ProtectedData, "UIDATA,3DDATA,MAPS") == 0; // 0x81F560, inlined
	}
	unsigned id = 0;
	return ReadSysId(id) && id == VersionClass::Instance.Version_Number(); // 0xA8ECE0; 0x74F760
}

// gamemd 0x49F8B0 CopyProtection::ShutDown()
void ShutDown()
{
	if (ProtectedData != nullptr) {
		Platform::Unmap_Shared_Section(ProtectedData); // 0x7E1238
		ProtectedData = nullptr;
	}
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryClassesRoot, SysIdKey, 0xF003F, &key) == 0) { // KEY_ALL_ACCESS
		Platform::Registry_Delete_Value(key, SysIdValue); // 0x7E1010
		Platform::Registry_Close_Key(key);
	}
}

// gamemd 0x49F920 CopyProtection::CheckVersion()
bool CheckVersion()
{
	unsigned id = 0;
	return ReadSysId(id) && id == VersionClass::Instance.Version_Number();
}

} // namespace CopyProtection
