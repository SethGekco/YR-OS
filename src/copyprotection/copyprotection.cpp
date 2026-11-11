#include "copyprotection/copyprotection.h"

#include "platform/window.h"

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

} // namespace CopyProtection
