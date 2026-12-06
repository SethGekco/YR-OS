#include "runtime/debuglog.h"

#include <cstdarg>
#include <cstdio>

void (*Debug::LogSink)(char const * text) = nullptr;

// gamemd 0x4068E0 Debug::Log(char const *, ...) (?)
void Debug::Log(char const * format, ...)
{
	// A lone ret in the executable: nothing is printed.
	if (LogSink == nullptr) {
		return;
	}
	char text[1024];
	std::va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof text, format, args);
	va_end(args);
	LogSink(text);
}

// gamemd 0x4129B0 Debug::LogText(char const *) (?)
void Debug::LogText(char const * text)
{
	Log(text); // 0x4068E0
}
