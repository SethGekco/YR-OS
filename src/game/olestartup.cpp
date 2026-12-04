#include "game/olestartup.h"

#include "platform/com.h"

OleStartup::OleStartup()
{
	Platform_OleInitialize(nullptr); // 0x7E15D4
}

OleStartup::~OleStartup()
{
	Platform_OleUninitialize(); // 0x7E15D0
}

// gamemd 0x77B8A0 OleStartup::Instance initializer (?)
// gamemd 0x77B8C0 OleStartup::Instance exit routine (?)
OleStartup OleStartup::Instance;
