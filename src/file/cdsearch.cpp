// The CD file search paths set from a list, and the file search along
// them (wave 18, lower range).

#include "file/cdfileclass.h"

#include "cddrive/cddrivemanagerclass.h"
#include "platform/findfile.h"
#include "runtime/fixes.h"

#include <cstdlib>
#include <cstring>

char CDFileClass::RawPath[0x200] = {}; // 0x89E41C
void * CDFileClass::FindHandle = Platform::Find_Invalid(); // 0x81C8EC

namespace {

// _strdup (0x7D5408): a malloc'ed copy.
char * Duplicate(char const * text)
{
	std::size_t const size = std::strlen(text) + 1;
	char * const copy = static_cast<char *>(std::malloc(size));
	if (copy != nullptr) {
		std::memcpy(copy, text, size);
	}
	return copy;
}

// strcat into a buffer of `size` bytes, cut at its end (the fixes'
// bounded strcat; the executable's is unbounded).
void Append_Bounded(char * buffer, std::size_t size, char const * text)
{
	std::size_t const used = std::strlen(buffer);
	if (used + 1 >= size) {
		return;
	}
	std::strncat(buffer, text, size - 1 - used);
}

// The attributes FindFirst refuses: hidden, system, directory, temporary.
unsigned const Refused = 0x116;

} // namespace

// gamemd 0x47AB10 CDFileClass::SetSearchPaths(char const *) (?)
bool CDFileClass::SetSearchPaths(char const * list)
{
	bool found = false;
	if (list == nullptr) {
		return false;
	}
	char * const copy = Duplicate(list); // 0x7D5408
	if (copy != RawPath) { // always: the copy is new (see the header)
		if constexpr (Fixes::Enabled) {
			// FIX CDSearchPathBound: the executable strcat's the list into
			// RawPath's 0x200 bytes and strcpy's an entry into its 260
			// bytes unbounded; this cuts them at the buffers' ends.
			Append_Bounded(RawPath, sizeof(RawPath), ";"); // 0x81C8FC
			Append_Bounded(RawPath, sizeof(RawPath), copy);
		} else {
			std::strcat(RawPath, ";"); // 0x81C8FC
			std::strcat(RawPath, copy);
		}
	}
	for (char * token = std::strtok(copy, ";"); token != nullptr; token = std::strtok(nullptr, ";")) { // 0x7C9CC2
		std::size_t const length = std::strlen(token);
		if (length == 0) {
			continue;
		}
		char entry[260]; // 0x104 bytes
		if constexpr (Fixes::Enabled) {
			// FIX CDSearchPathBound (as above), with room for the '\\'
			std::strncpy(entry, token, sizeof(entry) - 2);
			entry[sizeof(entry) - 2] = '\0';
		} else {
			std::strcpy(entry, token);
		}
		char const last = entry[std::strlen(entry) - 1];
		if (last != ':' && last != '\\') {
			std::strcat(entry, "\\"); // 0x815E74
		}
		if (std::strncmp(entry, "?:", 2) == 0) { // 0x81C8F8
			if (CurrentDrive == 0) { // 0x89E414
				continue;
			}
			found = true;
			if (CDDriveManagerClass::GetCDNumber(CurrentDrive, 0x78) > -1) { // 0x4A80D0
				entry[0] = static_cast<char>(CurrentDrive + 'A');
				AddSearchPath(entry); // in line: a node of 8 bytes, the path _strdup'ed, at the end
			}
			continue;
		}
		int const drive = static_cast<signed char>(entry[0]) - 'A';
		if (drive > 0 && CDDriveManagerClass::GetCDNumber(drive, 0x78) == 2) {
			found = true;
			AddSearchPath(entry);
		}
	}
	std::free(copy); // 0x7C93E8
	return !found;
}

// gamemd 0x47AAC0 CDFileClass::RefreshSearchPaths() (?)
bool CDFileClass::RefreshSearchPaths()
{
	ClearSearchPaths(); // in line
	return SetSearchPaths(RawPath);
}

// gamemd 0x47AF70 CDFileClass::FindFirst(char *) (?)
bool CDFileClass::FindFirst(char * name)
{
	if (name == nullptr) {
		return false;
	}
	if (FindHandle != Platform::Find_Invalid()) {
		Platform::Find_Close(FindHandle); // 0x7E1300
		FindHandle = Platform::Find_Invalid();
	}
	char pattern[260];
	if constexpr (Fixes::Enabled) {
		// FIX CDFindPatternBound: the executable strcpy's the name, and
		// later each search path and the name, into its 260-byte buffer
		// unbounded; this cuts them at the buffer's end.
		std::strncpy(pattern, name, sizeof(pattern) - 1);
		pattern[sizeof(pattern) - 1] = '\0';
	} else {
		std::strcpy(pattern, name);
	}
	Platform::FindData data;
	void * handle = Platform::Find_First(pattern, &data); // 0x7E1208
	if (handle == Platform::Find_Invalid() || (data.Attributes & Refused) != 0) {
		handle = Platform::Find_Invalid();
		for (SearchPath const * path = First; path != nullptr; path = path->Next) { // 0x89E410
			if constexpr (Fixes::Enabled) {
				// FIX CDFindPatternBound (as above)
				pattern[0] = '\0';
				Append_Bounded(pattern, sizeof(pattern), path->Path);
				Append_Bounded(pattern, sizeof(pattern), name);
			} else {
				std::strcpy(pattern, path->Path);
				std::strcat(pattern, name);
			}
			void * const next = Platform::Find_First(pattern, &data);
			if (next != Platform::Find_Invalid() && (data.Attributes & Refused) == 0) {
				handle = next;
				break;
			}
		}
		if (handle == Platform::Find_Invalid()) {
			return false;
		}
	}
	std::strcpy(name, data.FileName);
	FindHandle = handle;
	return true;
}

// gamemd 0x47B0C0 CDFileClass::FindNext(char *) (?)
bool CDFileClass::FindNext(char * name)
{
	if (name == nullptr) {
		return false;
	}
	Platform::FindData data;
	if (FindHandle != Platform::Find_Invalid() && Platform::Find_Next(FindHandle, &data) == 1) { // 0x7E120C
		std::strcpy(name, data.FileName);
		return true;
	}
	name[0] = '\0';
	return false;
}

// gamemd 0x47B130 CDFileClass::FindClose() (?)
void CDFileClass::FindClose()
{
	if (FindHandle != Platform::Find_Invalid()) { // 0x81C8EC
		Platform::Find_Close(FindHandle); // 0x7E1300
		FindHandle = Platform::Find_Invalid();
	}
}
