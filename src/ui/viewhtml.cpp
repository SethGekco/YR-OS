// A page shown in the system's web browser (ui/viewhtml.h), wave 23b.

#include "ui/viewhtml.h"

#include "platform/process.h"
#include "platform/tempfile.h"
#include "runtime/fixes.h"
#include "wol/shell.h"

#include <cstdio>
#include <cstring>

// gamemd 0x551630 View_Html_External(char const *) (?)
bool View_Html_External(char const * url)
{
	if (url == nullptr || std::strlen(url) == 0) {
		return false;
	}
	char windows[260] = {};
	Platform::Windows_Directory(windows, 0x104); // 0x7E10E8
	char file[260] = {};
	Platform::Temp_File_Name(windows, "WWS", 0, file); // 0x7E10E4; 0x829774
	char * const dot = std::strrchr(file, '.'); // 0x7C8DF0
	if constexpr (Fixes::Enabled) {
		// FIX ViewHtmlNoDot: the executable copies through the null
		// strrchr answer of a name without a '.'; this appends ".html".
		if (dot == nullptr) {
			std::strncat(file, ".html", sizeof(file) - std::strlen(file) - 1);
		} else {
			std::strcpy(dot, ".html");
		}
	} else {
		std::strcpy(dot, ".html"); // 0x82976C, as the executable's inlined strcpy (the name is short)
	}
	// CreateFileA (0x7E11BC): GENERIC_WRITE, no sharing, CREATE_ALWAYS,
	// FILE_ATTRIBUTE_NORMAL; INVALID_HANDLE_VALUE ends it with false.
	std::FILE * const stream = std::fopen(file, "wb");
	if (stream == nullptr) {
		return false;
	}
	char const title[] = "<title>ViewHTML</title>"; // 0x829754
	std::fwrite(title, 1, std::strlen(title), stream); // WriteFile 0x7E11A0
	std::fclose(stream); // CloseHandle 0x7E11E0
	char program[260] = {};
	int const found = WOL::Shell_Find_Executable(file, nullptr, program); // 0x7E138C
	std::remove(file); // DeleteFileA 0x7E10E0
	if (found <= 0x20) {
		return false;
	}
	char command[260];
	if constexpr (Fixes::Enabled) {
		// FIX ViewHtmlCommandBound: the executable's sprintf (0x7C8EF4)
		// writes a url longer than 252 characters past the 260 bytes on its
		// stack; this cuts the command line there.
		std::snprintf(command, sizeof(command), "[open] %s", url); // 0x829748
	} else {
		std::sprintf(command, "[open] %s", url);
	}
	// CreateProcessA (0x7E10DC) with no flags and a zeroed STARTUPINFOA
	// (cb 0x44); true when it answers 1. Neither handle is closed.
	return Platform::Process_Create(program, command, 0, false, nullptr) != nullptr;
}
