#include "runtime/debuglog.h"

// gamemd 0x4068E0 Debug::Log(char const *, ...) (?)
void Debug::Log(char const * format, ...)
{
	(void)format; // a lone ret: nothing is printed
}
