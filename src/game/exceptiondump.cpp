#include "platform/systemcall.h"
#include "game/exceptiondump.h"

#include "game/buildinfo.h"
#include "core/basicstructures.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "graphics/surface.h"
#include "platform/crashprobe.h"
#include "platform/file.h"
#include "platform/module.h"
#include "platform/mouse.h"
#include "platform/osversion.h"
#include "platform/sleep.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "shell/gamewindow.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstdio>
#include <cstring>

static_assert(sizeof(Exceptions::Record32) == 0x1C);
static_assert(sizeof(Exceptions::Context32) == 0xCC);
static_assert(sizeof(Exceptions::Symbol) == 0x100);

namespace Exceptions {

// 0x8B3A88; no initializer (zero at start).
void * ImageHelp[9] = {};

// 0x8A3A08; no initializer.
char Text[TextSize] = {};

int Depth = -1;          // 0x820E5C
bool Flag_820E60 = true; // 0x820E60

namespace {

// The names GetProcAddress is asked for (0x820E64, null-terminated).
char const * const ImageHelpNames[] = {"SymCleanup", "SymGetSymFromAddr", "SymInitialize", "SymLoadModule",
	"SymSetOptions", "SymUnloadModule", "StackWalk", "SymFunctionTableAccess", "SymGetModuleBaseType"};

// The codes with a description (0x7E8838, ended by -1) and the
// descriptions, one more for the end (0x820E8C).
unsigned const Codes[] = {0xC0000005u, 0xC000008Cu, 0x80000003u, 0x80000002u, 0xC000008Du, 0xC000008Eu,
	0xC000008Fu, 0xC0000090u, 0xC0000091u, 0xC0000092u, 0xC0000093u, 0xC000001Du, 0xC0000006u, 0xC0000094u,
	0xC0000095u, 0xC0000026u, 0xC0000025u, 0xC0000096u, 0x80000004u, 0xC00000FDu, 0xFFFFFFFFu};
char const * const Descriptions[] = {
	"Error code: EXCEPTION_ACCESS_VIOLATION\r\r\nDescription: The thread tried to read from or write to a virtual "
	"address for which it does not have the appropriate access.",
	"Error code: EXCEPTION_ARRAY_BOUNDS_EXCEEDED\r\r\nDescription: The thread tried to access an array element that is "
	"out of bounds and the underlying hardware supports bounds checking.",
	"Error code: EXCEPTION_BREAKPOINT\r\r\nDescription: A breakpoint was encountered.",
	"Error code: EXCEPTION_DATATYPE_MISALIGNMENT\r\r\nDescription: The thread tried to read or write data that is "
	"misaligned on hardware that does not provide alignment. For example, 16-bit values must be aligned on 2-byte "
	"boundaries; 32-bit values on 4-byte boundaries, and so on.",
	"Error code: EXCEPTION_FLT_DENORMAL_OPERAND\r\r\nDescription: One of the operands in a floating-point operation is "
	"denormal. A denormal value is one that is too small to represent as a standard floating-point value.",
	"Error code: EXCEPTION_FLT_DIVIDE_BY_ZERO\r\r\nDescription: The thread tried to divide a floating-point value by a "
	"floating-point divisor of zero.",
	"Error code: EXCEPTION_FLT_INEXACT_RESULT\r\r\nDescription: The result of a floating-point operation cannot be "
	"represented exactly as a decimal fraction.",
	"Error code: EXCEPTION_FLT_INVALID_OPERATION\r\r\nDescription: Some strange unknown floating point operation was "
	"attempted.",
	"Error code: EXCEPTION_FLT_OVERFLOW\r\r\nDescription: The exponent of a floating-point operation is greater than "
	"the magnitude allowed by the corresponding type.",
	"Error code: EXCEPTION_FLT_STACK_CHECK\r\r\nDescription: The stack overflowed or underflowed as the result of a "
	"floating-point operation.",
	"Error code: EXCEPTION_FLT_UNDERFLOW\r\r\nDescription:\tThe exponent of a floating-point operation is less than "
	"the magnitude allowed by the corresponding type.",
	"Error code: EXCEPTION_ILLEGAL_INSTRUCTION\r\r\nDescription:\tThe thread tried to execute an invalid instruction.",
	"Error code: EXCEPTION_IN_PAGE_ERROR\r\r\nDescription:\tThe thread tried to access a page that was not present, "
	"and the system was unable to load the page. For example, this exception might occur if a network connection "
	"is lost while running a program over the network.",
	"Error code: EXCEPTION_INT_DIVIDE_BY_ZERO\r\r\nDescription: The thread tried to divide an integer value by an "
	"integer divisor of zero.",
	"Error code: EXCEPTION_INT_OVERFLOW\r\r\nDescription: The result of an integer operation caused a carry out of "
	"the most significant bit of the result.",
	"Error code: EXCEPTION_INVALID_DISPOSITION\r\r\nDescription: An exception handler returned an invalid "
	"disposition to the exception dispatcher. Programmers using a high-level language such as C should never "
	"encounter this exception.",
	"Error code: EXCEPTION_NONCONTINUABLE_EXCEPTION\r\r\nDescription: The thread tried to continue execution after a "
	"noncontinuable exception occurred.",
	"Error code: EXCEPTION_PRIV_INSTRUCTION\r\r\nDescription: The thread tried to execute an instruction whose "
	"operation is not allowed in the current machine mode.",
	"Error code: EXCEPTION_SINGLE_STEP\r\r\nDescription: A trace trap or other single-instruction mechanism signaled "
	"that one instruction has been executed.",
	"Error code: EXCEPTION_STACK_OVERFLOW\r\r\nDescription: The thread used up its stack.",
	"Error code: ?????\r\r\nDescription: Unknown exception.",
};
static_assert(sizeof(Codes) / sizeof(Codes[0]) == sizeof(Descriptions) / sizeof(Descriptions[0]));

// lstrlenA / lstrcatA onto Text, only while both lengths together stay
// under 0xFFFF (the executable's test before each one).
void Append(char const * piece)
{
	if (std::strlen(piece) + std::strlen(Text) < 0xFFFF) { // 0x7E11AC
		std::strcat(Text, piece); // 0x7E1160
	}
}

template<typename Proc>
Proc Function(int index)
{
	return reinterpret_cast<Proc>(ImageHelp[index]);
}

} // namespace

} // namespace Exceptions

// gamemd 0x4C85E0 Exceptions::Dump_Exception_Info(Exceptions::Pointers32 const *) (?)
void Exceptions::Dump_Exception_Info(Pointers32 const * pointers)
{
	using namespace Exceptions;
	Debug::Log("Dump exception info\n"); // 0x822184
	std::memset(Text, 0, TextSize); // rep stos of 0x4000 dwords

	void * const library = Platform::Load_Library("IMAGEHLP.DLL"); // 0x822174
	if (library != nullptr) {
		Debug::Log("Found IMAGEHLP.DLL - linking to required functions\n");
		for (int i = 0; i < 9; ++i) {
			ImageHelp[i] = Platform::Get_Proc_Address(library, ImageHelpNames[i]); // 0x7E1250
		}
	} else {
		Debug::Log("Unable to load IMAGEHLP.DLL\n");
	}
	if (ImageHelp[4] != nullptr) { // 0x8B3A98
		Function<SymSetOptionsProc>(4)(4);
	}

	unsigned moduleBase = 0;
	bool symbols = false;
	bool initialized = false;
	if (ImageHelp[2] != nullptr) { // 0x8B3A90
		initialized = Function<SymInitializeProc>(2)(Platform::Current_Process(), nullptr, 0) != 0;
	}
	if (!initialized) {
		// The %s's argument is a pushed 0, as in the executable.
		Debug::Log("SymInitialize failed with code %d - %s\n", Platform::Last_Error(), nullptr);
	} else {
		Debug::Log("Symbols are available\r\n\n");
		symbols = true;
		if (ImageHelp[4] != nullptr) {
			Function<SymSetOptionsProc>(4)(6);
		}
		char path[0x104];
		path[0] = 0;
		Platform::Module_File_Name(path, 0x104); // 0x7E11A8 with module 0
		if (ImageHelp[3] != nullptr) { // 0x8B3A94
			moduleBase = Function<SymLoadModuleProc>(3)(Platform::Current_Process(), nullptr, path, nullptr, 0, 0);
		}
		if (moduleBase == 0) {
			Debug::Log("SymLoad failed for module %s with code %d - %s\n", path, Platform::Last_Error(), nullptr);
		}
	}

	Record32 const & record = *pointers->Record;
	Context32 const & context = *pointers->Context;
	unsigned accessKind = 0xFFFFFFFFu;
	unsigned accessAddress = 0;
	if (record.Code == 0xC0000005u) {
		Debug::Log("Exception is access violation\n");
		accessKind = record.Information[0];    // +0x14
		accessAddress = record.Information[1]; // +0x18
	} else {
		Debug::Log("Exception code is %d\n", record.Code);
	}

	int index = 0;
	while (Codes[index] != 0xFFFFFFFFu) {
		if (Codes[index] == record.Code) {
			Debug::Log("Found exception description\n");
			break;
		}
		++index;
	}
	Append(Descriptions[index]);
	Append("\r\n");

	// The executable's 256-byte line buffer (wsprintfA, 0x7E14B0). It is
	// only written below for an access violation before the EIP line;
	// otherwise it holds whatever the executable's stack held (left
	// uninitialized here).
	char line[0x100];
	if constexpr (Fixes::Enabled) {
		// FIX ExceptionLineUninitialized: the executable appends its uninitialized line buffer when the fault is not an access violation and EIP is a bad code pointer; C++ cannot reproduce that stack garbage; this starts the buffer empty.
		line[0] = '\0';
	}
	if (record.Code == 0xC0000005u) {
		std::snprintf(line, sizeof(line), "Access address:%08X ", accessAddress);
		Append(line);
		Append(accessKind == 0 ? "was read from.\r\n" : "was written to.\r\n");
	}

	Symbol symbol;
	symbol.SizeOfStruct = 0x18;
	symbol.Address = context.Eip; // +0xB8
	symbol.Size = 0;
	symbol.MaxNameLength = 0xE8;
	unsigned displacement = 0;
	if (!Platform::Is_Bad_Code_Ptr(context.Eip)) { // 0x7E11B4
		bool named = false;
		if (ImageHelp[1] != nullptr // 0x8B3A8C
			&& Function<SymGetSymFromAddrProc>(1)(Platform::Current_Process(), context.Eip, &displacement, &symbol)
				!= 0) {
			std::snprintf(line, sizeof(line), "Exception occurred at %08X - %s + %08X\r\n", context.Eip, symbol.Name,
				displacement);
			named = true;
		}
		if (!named) {
			Debug::Log("Failed to get symbol for EIP\r\n");
			if (ImageHelp[1] != nullptr) {
				Debug::Log("SymGetSymFromAddr failed with code %d - %s\n", Platform::Last_Error(), nullptr);
			}
			std::snprintf(line, sizeof(line), "Exception occurred at %08X\r\n", context.Eip);
		}
	} else {
		// Quirk kept: the line is not written, so the one before goes in.
		Debug::Log("context->Eip is bad code pointer\n");
	}
	Append(line);

	std::snprintf(line, sizeof(line), "\r\nVersion %s\r\n", Product_Version_Text()); // 0x74FDC0
	Append(line);
	std::snprintf(line, sizeof(line), "Internal Version %s\r\n", VersionClass::Instance.Version_Name()); // 0xA8ECE0; 0x74FAE0
	Append(line);

	char date[0x80];
	date[0] = 0;
	BuildInfo::Date(date, 0x80); // 0x777AC0
	char builder[0x80];
	char number[0x80];
	char const * const builderName = BuildInfo::Builder_Name(builder, 0x80); // 0x777B60
	char const * const numberText = BuildInfo::Number_Text(number, 0x80);    // 0x777B30
	std::snprintf(line, sizeof(line), "Release Build: %s by %s - %s\r\n", numberText, builderName, date);
	Append(line);

	int family = 5;
	bool hasMMX = false;
	Game::IdentifyProcessor(&family, &hasMMX, nullptr, 0); // 0x4E6150
	std::snprintf(line, sizeof(line), "CPU %s, MMX %s, Vendor: %s\r\n", Game::Processor_Name(), // 0x4E62B0
		hasMMX ? "Yes" : "No", "Not available");
	Append(line);
	Append("\r\nDetails:\r\n");

	Debug::Log("Register dump...\n");
	std::snprintf(line, sizeof(line), "Eip:%08X\tEsp:%08X\tEbp:%08X\r\n", context.Eip, context.Esp, context.Ebp);
	Append(line);
	std::snprintf(line, sizeof(line), "Eax:%08X\tEbx:%08X\tEcx:%08X\r\n", context.Eax, context.Ebx, context.Ecx);
	Append(line);
	std::snprintf(line, sizeof(line), "Edx:%08X\tEsi:%08X\tEdi:%08X\r\n", context.Edx, context.Esi, context.Edi);
	Append(line);
	std::snprintf(line, sizeof(line), "EFlags:%08X \r\n", context.EFlags);
	Append(line);
	std::snprintf(line, sizeof(line), "CS:%04x  SS:%04x  DS:%04x  ES:%04x  FS:%04x  GS:%04x\r\n", context.SegCs,
		context.SegSs, context.SegDs, context.SegEs, context.SegFs, context.SegGs);
	Append(line);

	Debug::Log("EIP bytes dump...\n");
	std::snprintf(line, sizeof(line), "\r\nBytes at CS:EIP (%08X)  : ", context.Eip);
	unsigned address = context.Eip;
	for (int i = 0; i < 0x20; ++i, ++address) {
		unsigned char byte = 0;
		if (Platform::Is_Bad_Read_Ptr(address, 1) || !Platform::Read_Process_Memory(address, &byte, 1)) { // 0x7E115C
			std::strcat(line, "?? ");
		} else {
			char hex[0x100];
			std::snprintf(hex, sizeof(hex), "%02X ", byte);
			std::strcat(line, hex);
		}
	}
	std::strcat(line, "\r\n\r\n");
	Append(line);

	Debug::Log("Stack dump...\n");
	Append("Stack dump (* indicates possible code address) :\r\n");
	address = context.Esp; // +0xC4
	for (int i = 0; i < 0x400; ++i, address += 4) {
		unsigned value = 0;
		if (Platform::Is_Bad_Read_Ptr(address, 4) || !Platform::Read_Process_Memory(address, &value, 4)) {
			std::snprintf(line, sizeof(line), "%08X: ", address);
			std::strcat(line, "????????\r\n");
		} else if (Platform::Is_Bad_Code_Ptr(value)) {
			std::snprintf(line, sizeof(line), "%08X: %08X ", address, value);
			std::strcat(line, "DATA_PTR\r\n");
		} else {
			std::snprintf(line, sizeof(line), "%08X: %08X", address, value);
			if (symbols) {
				// The symbol's header for the stack (the name area is not
				// cleared again; Flags keeps what it had).
				symbol.SizeOfStruct = 0x100;
				symbol.MaxNameLength = 0x80;
				symbol.Size = 0;
				symbol.Address = value;
				if (ImageHelp[1] != nullptr
					&& Function<SymGetSymFromAddrProc>(1)(Platform::Current_Process(), value, &displacement, &symbol)
						!= 0) {
					// Into the module path's buffer in the executable.
					char named[0x104];
					std::snprintf(named, sizeof(named), " - %s + %08X", symbol.Name, displacement);
					std::strcat(line, named);
				}
			} else {
				std::strcat(line, " *");
			}
			std::strcat(line, "\r\n");
		}
		Append(line);
	}

	if (symbols) {
		if (ImageHelp[0] != nullptr) { // 0x8B3A88
			Function<SymCleanupProc>(0)(Platform::Current_Process());
		}
		if (moduleBase != 0 && ImageHelp[5] != nullptr) { // 0x8B3A9C
			Function<SymUnloadModuleProc>(5)(Platform::Current_Process(), 0); // base 0: quirk kept
		}
	}
	if (library != nullptr) {
		Platform::Free_Library(library); // 0x7E1224
	}
	Append("\r\n\r\n");
}

// gamemd 0x4C8FE0 Exceptions::Exception_Handler(unsigned, Exceptions::Pointers32 const *) (?)
int Exceptions::Exception_Handler(unsigned code, Pointers32 const * pointers)
{
	(void)code;
	Debug::Log("Exception!\n"); // 0x822204
	Game::StreamerThreadFlush(); // 0x53E6B0
	++Depth;                     // 0x820E5C
	if (Depth == 0) {
		Dump_Exception_Info(pointers); // 0x4C85E0
		// CreateFileA (0x7E11BC): GENERIC_WRITE, no sharing, CREATE_ALWAYS.
		char const * name = "except.txt"; // 0x8221F8
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 except.txt (0.1): a stamped name.
			name = Library::Gamma1::Except_Name(name);
		}
		int const file = Platform::File_Open(name, Platform::FileOpenMode::Write);
		if (file != Platform::InvalidFileHandle) {
			unsigned written = 0;
			Platform::File_Write(file, Text, static_cast<unsigned>(std::strlen(Text)), written); // 0x7E11AC, 0x7E11A0
			Platform::File_Close(file); // 0x7E11E0
		}
	}

	Surface * const surfaces[] = {DSurface::Primary, DSurface::Hidden, DSurface::Composite, Game::TileSurface,
		DSurface::Sidebar, DSurface::Alternate}; // 0x887308, 0x88730C, 0x88731C, 0x8872FC, 0x887300, 0x887310
	bool locked = false;
	for (Surface * const surface : surfaces) {
		if (surface != nullptr && surface->IsLocked()) { // slot 27
			locked = true;
			break;
		}
	}
	if ((locked && OSVersionClass::Instance.IsWin9x) // 0x887624
		|| Platform::Current_Thread_Id() != Game::MainThreadId) { // 0x7E11D0; 0xB730E8
		Debug::Log("Can't bring up exception dialog due to Win16 mutex or threading issues\n");
		return 0;
	}
	Debug::Log("Exception_Dialog()\n");
	if (Exception_Dialog() != 0x481) { // 0x4C84E0
		return 0;
	}
	Flag_820E60 = false;
	if (Depth == 0) {
		Depth = -1;
	} else if (Depth == 2) {
		return 0;
	}
	if (UI::TopDialog != nullptr) { // 0xB72F44
		UI::EndDialog(UI::TopDialog); // 0x622720
	}
	return 1;
}

// gamemd 0x4C84E0 Exceptions::Exception_Dialog() (?)
std::intptr_t Exceptions::Exception_Dialog()
{
	Game::StreamerThreadFlush(); // 0x53E6B0
	switch (Depth) {
	case 1:
		if (Platform::Alloc_Console() == 0) { // 0x7E1218
			Platform::Free_Console();          // 0x7E1210
			Platform::Alloc_Console();
		}
		Platform::Console_Print("Error - Recursive exception detected. Program halted.\r\n"
			" See EXCEPT.TXT file for details\r\r\n"); // 0x7DD4F4; 0x821CC0
		Platform::Sleep_For(4000); // 0x7E11F0
		Platform::Console_Get_Key(); // 0x7DD1D7
		Platform::Free_Console();
		return 0x481;
	case 2:
		return 0x481;
	case 3:
		Platform::Exit_Process(0); // 0x7E1214; does not return
		return 0x481;
	default:
		break;
	}
	Platform::Mouse_ShowCursor(true); // 0x7E13DC
	void const * const dialogTemplate = UI::GetResource(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xF7)),
		reinterpret_cast<char const *>(static_cast<std::uintptr_t>(5))); // 0x4A3B40; RT_DIALOG
	std::intptr_t answer = 0;
	if (dialogTemplate != nullptr) {
		Debug::Log("Resource found\n");
		answer = Platform::Dialog_Box_Indirect(Game::hInstance, dialogTemplate, Game::hWnd, &Exception_Dialog_Proc,
			0); // 0x7E13D8; 0xB732F0, 0xB73550
	} else {
		Debug::Log("Resource not found\n");
		answer = Platform::Dialog_Box(Game::hInstance, 0xF7, Game::hWnd, &Exception_Dialog_Proc, 0); // 0x7E13D4
	}
	Platform::Mouse_ShowCursor(false);
	return answer;
}

// gamemd 0x4C83E0 Exceptions::Exception_Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Exceptions::Exception_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	switch (message) {
	case 0x110: // WM_INITDIALOG
		Debug::Log("WM_INITDIALOG\n");
		Platform::Set_Dialog_Item_Text(dialog, 0x484, Text); // 0x7E13D0; 0x8A3A08
		Platform::Set_Focus(dialog);                          // 0x7E13CC
		if (Game::hWnd != nullptr) {                          // 0xB73550
			Game::CenterWindowIn(dialog, Game::hWnd);         // 0x777080
		}
		Platform::Show_Window(dialog, 1); // 0x7E1498; SW_SHOWNORMAL
		SessionIpb::RegisterHwnd(dialog); // 0x53E3C0
		return 0;
	case 0x10: // WM_CLOSE
		Platform::End_Modal_Dialog(dialog, 0x481); // 0x7E13C8
		SessionIpb::UnregisterHwnd(dialog);        // 0x53E420
		return 0;
	case 0x111: // WM_COMMAND
		switch (static_cast<unsigned>(wParam) & 0xFFFFu) {
		case 0x47D:
			Platform::Message_Box(dialog,
				"Sorry, you can only attempt an emergency save if you were in the map editor when the exception "
				"occurred.\t",
				"Bummer", 0x30); // 0x7E1460; 0x821C3C, 0x821CA8
			return 0;
		case 0x481:
			Platform::End_Modal_Dialog(dialog, 0x481);
			return 0;
		default:
			return 0;
		}
	case 0x216: // WM_MOVING
		// The answer's low byte (and eax, 0xFF).
		return Game::OnWindowMoving(reinterpret_cast<LTRBStruct *>(lParam)) ? 1 : 0; // 0x776D80
	default:
		return 0;
	}
}
