// The crash report's shim (platform/crashprobe.h).

#include "platform/crashprobe.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace Platform {

void * (*LoadLibraryHandler)(char const * name) = nullptr;
void * (*GetProcAddressHandler)(void * module, char const * name) = nullptr;
unsigned (*LastErrorHandler)() = nullptr;
unsigned (*FormatMessageHandler)(unsigned error, char * buffer, unsigned size) = nullptr;
bool (*ReadProcessMemoryHandler)(unsigned address, void * out, unsigned size) = nullptr;
bool (*IsCodeHandler)(unsigned address) = nullptr;
int (*AllocConsoleHandler)() = nullptr;
int (*FreeConsoleHandler)() = nullptr;
void (*ConsolePrintHandler)(char const * text) = nullptr;
int (*ConsoleGetKeyHandler)() = nullptr;
void (*ExitProcessHandler)(unsigned exitCode) = nullptr;
std::intptr_t (*DialogBoxIndirectHandler)(void * instance, void const * dialogTemplate, void * parent,
	DialogProc proc, std::intptr_t param) = nullptr;
std::intptr_t (*DialogBoxHandler)(void * instance, unsigned id, void * parent, DialogProc proc,
	std::intptr_t param) = nullptr;
int (*EndModalDialogHandler)(void * dialog, std::intptr_t result) = nullptr;
int (*SetDialogItemTextHandler)(void * dialog, int id, char const * text) = nullptr;
unsigned (*CurrentThreadIdHandler)() = nullptr;

void * Load_Library(char const * name)
{
	return LoadLibraryHandler != nullptr ? LoadLibraryHandler(name) : nullptr;
}

void * Get_Proc_Address(void * module, char const * name)
{
	return GetProcAddressHandler != nullptr ? GetProcAddressHandler(module, name) : nullptr;
}

void * Current_Process()
{
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(-1));
}

unsigned Last_Error()
{
	return LastErrorHandler != nullptr ? LastErrorHandler() : 0;
}

unsigned Format_Message(unsigned error, char * buffer, unsigned size)
{
	if (FormatMessageHandler != nullptr) {
		return FormatMessageHandler(error, buffer, size);
	}
	if (size != 0) {
		buffer[0] = '\0';
	}
	return 0;
}

bool Read_Process_Memory(unsigned address, void * out, unsigned size)
{
	return ReadProcessMemoryHandler != nullptr && ReadProcessMemoryHandler(address, out, size);
}

bool Is_Bad_Read_Ptr(unsigned address, unsigned size)
{
	unsigned char scratch[16];
	// The callers ask for 1 and 4 bytes; a larger probe is read in pieces.
	for (unsigned done = 0; done < size; done += sizeof(scratch)) {
		unsigned const piece = size - done < sizeof(scratch) ? size - done : static_cast<unsigned>(sizeof(scratch));
		if (!Read_Process_Memory(address + done, scratch, piece)) {
			return true;
		}
	}
	return false;
}

bool Is_Bad_Code_Ptr(unsigned address)
{
	return IsCodeHandler == nullptr || !IsCodeHandler(address);
}

int Alloc_Console()
{
	return AllocConsoleHandler != nullptr ? AllocConsoleHandler() : 1;
}

int Free_Console()
{
	return FreeConsoleHandler != nullptr ? FreeConsoleHandler() : 1;
}

void Console_Print(char const * text)
{
	if (ConsolePrintHandler != nullptr) {
		ConsolePrintHandler(text);
		return;
	}
	std::fputs(text, stderr);
}

int Console_Get_Key()
{
	return ConsoleGetKeyHandler != nullptr ? ConsoleGetKeyHandler() : 0;
}

void Exit_Process(unsigned exitCode)
{
	if (ExitProcessHandler != nullptr) {
		ExitProcessHandler(exitCode);
		return;
	}
	std::_Exit(static_cast<int>(exitCode));
}

std::intptr_t Dialog_Box_Indirect(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param)
{
	return DialogBoxIndirectHandler != nullptr ? DialogBoxIndirectHandler(instance, dialogTemplate, parent, proc, param)
											   : -1;
}

std::intptr_t Dialog_Box(void * instance, unsigned id, void * parent, DialogProc proc, std::intptr_t param)
{
	return DialogBoxHandler != nullptr ? DialogBoxHandler(instance, id, parent, proc, param) : -1;
}

int End_Modal_Dialog(void * dialog, std::intptr_t result)
{
	return EndModalDialogHandler != nullptr ? EndModalDialogHandler(dialog, result) : 1;
}

int Set_Dialog_Item_Text(void * dialog, int id, char const * text)
{
	return SetDialogItemTextHandler != nullptr ? SetDialogItemTextHandler(dialog, id, text) : 1;
}

unsigned Current_Thread_Id()
{
	return CurrentThreadIdHandler != nullptr ? CurrentThreadIdHandler() : 1;
}

} // namespace Platform
