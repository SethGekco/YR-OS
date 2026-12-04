#include "runtime/debuglog.h"

// gamemd 0x4068E0 Debug::Log(char const *, ...) (?)
void Debug::Log(char const * format, ...)
{
	(void)format; // a lone ret: nothing is printed
}

// gamemd 0x4129B0 Debug::LogText(char const *) (?)
void Debug::LogText(char const * text)
{
	Log(text); // 0x4068E0
}
