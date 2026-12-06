// The serial-port and device shims' Windows paths (wave 28d): the default
// device of platform/comm.h, platform/commbreak.h, platform/deviceio.h,
// cddrive/cdtrayshim.h and platform/cd.h's Volume_Label. On Windows the
// defaults are checked against what the API answers directly or the
// effect they leave, on a file in a fresh temporary directory (the
// prefix has no serial port and no CD drive); on the host the
// stand-ins' answers. The handlers answer first everywhere. Expected
// values by hand.
#include "cddrive/cdtrayshim.h"
#include "platform/cd.h"
#include "platform/comm.h"
#include "platform/commbreak.h"
#include "platform/deviceio.h"
#include "w28d_common.h"

#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

int BreakCalls = 0;

bool On_Break(int handle, bool on)
{
	++BreakCalls;
	return handle == 7 && on;
}

void TestHandlersFirst()
{
	Platform::CommBreakHandler = &On_Break;
	Check("handler: set break", Platform::Set_Comm_Break(7) && !Platform::Clear_Comm_Break(7) && BreakCalls == 2);
	Platform::CommBreakHandler = nullptr;
	Platform::VolumeLabelHandler = [](char const *, char * label, unsigned, unsigned *) {
		std::strcpy(label, "YURI");
		return true;
	};
	char label[16] = {};
	Check("handler: the label", Platform::Volume_Label("D:\\", label, sizeof label, nullptr)
		&& std::strcmp(label, "YURI") == 0);
	Platform::VolumeLabelHandler = nullptr;
}

#ifdef _WIN32

HANDLE Native(int handle)
{
	return reinterpret_cast<HANDLE>(static_cast<INT_PTR>(handle));
}

std::string Fresh_Directory()
{
	char temp[MAX_PATH];
	::GetTempPathA(sizeof temp, temp);
	char name[MAX_PATH];
	std::snprintf(name, sizeof name, "%sopenyr-w28d-devices-%lu-%lu", temp, ::GetCurrentProcessId(), ::GetTickCount());
	::CreateDirectoryA(name, nullptr);
	return name;
}

// A call of the port's on the file: the shim's answer and error are the
// API's.
void Same(char const * what, bool shim, unsigned shimError, BOOL direct, DWORD directError)
{
	Check(what, shim == (direct != FALSE) && (shim || shimError == directError));
}

void TestPortOnFile(std::string const & directory)
{
	std::string const path = directory + "\\port.bin";
	HANDLE const made = ::CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
	::CloseHandle(made);

	Platform::CommDevice & device = Platform::Default_Comm();
	int const handle = device.Open(path.c_str());
	Check("open: CreateFileA's handle", handle != -1);
	int const event = device.Create_Event(true, false);
	Check("event: made, not signalled", event != 0 && ::WaitForSingleObject(Native(event), 0) == WAIT_TIMEOUT);

	// Overlapped writes and reads through the port's calls.
	Platform::CommOverlapped overlapped;
	overlapped.Event = event;
	unsigned moved = 0;
	if (!device.Write(handle, "w28d", 4, &moved, &overlapped)) {
		Check("write: pending", device.Last_Error() == ERROR_IO_PENDING);
	}
	Check("write: four bytes", device.Get_Overlapped_Result(handle, &overlapped, &moved, true) && moved == 4u + Mutate);
	Check("event: reset", device.Reset_Event(event) && ::WaitForSingleObject(Native(event), 0) == WAIT_TIMEOUT);
	Platform::CommOverlapped again;
	again.Event = event;
	char back[8] = {};
	if (!device.Read(handle, back, 4, &moved, &again)) {
		Check("read: pending", device.Last_Error() == ERROR_IO_PENDING);
	}
	Check("read: the bytes back", device.Get_Overlapped_Result(handle, &again, &moved, true) && moved == 4
		&& std::memcmp(back, "w28d", 4) == 0);

	// The port's own calls on a file answer as the API does.
	Platform::CommState state;
	bool shim = device.Get_State(handle, &state);
	unsigned shimError = device.Last_Error();
	DCB dcb{};
	dcb.DCBlength = sizeof dcb;
	BOOL direct = ::GetCommState(Native(handle), &dcb);
	Same("port: GetCommState", shim, shimError, direct, ::GetLastError());
	shim = device.Setup(handle, 0x400, 0x400);
	shimError = device.Last_Error();
	direct = ::SetupComm(Native(handle), 0x400, 0x400);
	Same("port: SetupComm", shim, shimError, direct, ::GetLastError());
	shim = device.Purge(handle, 0xF);
	shimError = device.Last_Error();
	direct = ::PurgeComm(Native(handle), 0xF);
	Same("port: PurgeComm", shim, shimError, direct, ::GetLastError());
	shim = device.Escape(handle, SETDTR);
	shimError = device.Last_Error();
	direct = ::EscapeCommFunction(Native(handle), SETDTR);
	Same("port: EscapeCommFunction", shim, shimError, direct, ::GetLastError());
	unsigned word = 0;
	DWORD directWord = 0;
	shim = device.Get_Modem_Status(handle, &word);
	shimError = device.Last_Error();
	direct = ::GetCommModemStatus(Native(handle), &directWord);
	Same("port: GetCommModemStatus", shim, shimError, direct, ::GetLastError());
	shim = device.Get_Mask(handle, &word);
	shimError = device.Last_Error();
	direct = ::GetCommMask(Native(handle), &directWord);
	Same("port: GetCommMask", shim, shimError, direct, ::GetLastError());
	Platform::CommStatus status;
	COMSTAT directStatus;
	shim = device.Clear_Error(handle, &word, &status);
	shimError = device.Last_Error();
	direct = ::ClearCommError(Native(handle), &directWord, &directStatus);
	Same("port: ClearCommError", shim, shimError, direct, ::GetLastError());
	Platform::CommTimeouts timeouts;
	COMMTIMEOUTS directTimeouts{};
	shim = device.Set_Timeouts(handle, &timeouts);
	shimError = device.Last_Error();
	direct = ::SetCommTimeouts(Native(handle), &directTimeouts);
	Same("port: SetCommTimeouts", shim, shimError, direct, ::GetLastError());
	shim = device.Set_State(handle, &state);
	shimError = device.Last_Error();
	direct = ::SetCommState(Native(handle), &dcb);
	Same("port: SetCommState", shim, shimError, direct, ::GetLastError());
	shim = Platform::Set_Comm_Break(handle);
	shimError = ::GetLastError();
	direct = ::SetCommBreak(Native(handle));
	Same("port: SetCommBreak", shim, shimError, direct, ::GetLastError());
	shim = Platform::Clear_Comm_Break(handle);
	shimError = ::GetLastError();
	direct = ::ClearCommBreak(Native(handle));
	Same("port: ClearCommBreak", shim, shimError, direct, ::GetLastError());

	Check("close: the port and the event", device.Close(handle) && device.Close(event));
	Check("close: a closed handle", !device.Close(handle) && device.Last_Error() == ERROR_INVALID_HANDLE);

	// The CD code's open: CreateFileA with its arguments.
	void * const file = Platform::Device_Open(path.c_str(), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, 0);
	Check("device: the file opened", file != Platform::Device_Invalid());
	DWORD read = 0;
	char bytes[8] = {};
	Check("device: its bytes", ::ReadFile(file, bytes, 4, &read, nullptr) && read == 4 && std::memcmp(bytes, "w28d", 4) == 0);
	// DeviceIoControl on it: FSCTL_GET_COMPRESSION, as the API answers.
	unsigned short format = 0xFFFF;
	unsigned returned = 0;
	int const ioShim = Platform::Device_Io_Control(file, 0x9003C, nullptr, 0, &format, 2, &returned, nullptr);
	DWORD const ioError = ::GetLastError();
	unsigned short directFormat = 0xFFFF;
	DWORD directReturned = 0;
	BOOL const ioDirect = ::DeviceIoControl(file, 0x9003C, nullptr, 0, &directFormat, 2, &directReturned, nullptr);
	Check("device: DeviceIoControl", (ioShim != 0) == (ioDirect != FALSE)
		&& (ioShim != 0 ? format == directFormat && returned == directReturned : ioError == ::GetLastError()));
	::CloseHandle(file);
	// VWIN32 (Windows 9x only): as CreateFileA answers.
	void * const vwin32 = Platform::Device_Open("\\\\.\\vwin32", 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE);
	HANDLE const direct32 = ::CreateFileA("\\\\.\\vwin32", 0, 0, nullptr, 0, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
	Check("device: vwin32 as CreateFileA", (vwin32 == Platform::Device_Invalid()) == (direct32 == INVALID_HANDLE_VALUE));
	if (vwin32 != Platform::Device_Invalid()) {
		::CloseHandle(vwin32);
	}
	if (direct32 != INVALID_HANDLE_VALUE) {
		::CloseHandle(direct32);
	}
	::DeleteFileA(path.c_str());
}

void TestVolumes()
{
	for (char const * root : {"C:\\", "Q:\\"}) {
		char label[0x40] = {};
		unsigned error = 0;
		bool const shim = Platform::Volume_Label(root, label, sizeof label, &error);
		char direct[0x40] = {};
		BOOL const got = ::GetVolumeInformationA(root, direct, sizeof direct, nullptr, nullptr, nullptr, nullptr, 0);
		DWORD const directError = ::GetLastError();
		Check("volume: as GetVolumeInformationA", shim == (got != FALSE)
			&& (shim ? std::strcmp(label, direct) == 0 : error == directError));
	}
	char label[0x40] = {};
	Check("volume: C: has one", Platform::Volume_Label("C:\\", label, sizeof label, nullptr) != (Mutate != 0));
}

#else

void TestHost()
{
	Platform::CommDevice & device = Platform::Default_Comm();
	unsigned bytes = 0;
	Check("host: no port", device.Open("COM1") == -1 && !device.Close(3) && !device.Setup(3, 1, 1)
		&& device.Create_Event(true, false) == 0 && !device.Read(3, &bytes, 1, &bytes, nullptr) && device.Last_Error() == 0);
	Check("host: no break", !Platform::Set_Comm_Break(3) && !Platform::Clear_Comm_Break(3));
	Check("host: no device", Platform::Device_Io_Control(nullptr, 1, nullptr, 0, nullptr, 0, &bytes, nullptr) == 0
		&& Platform::Device_Open("\\\\.\\vwin32", 0, 0, 3, 0) == Platform::Device_Invalid());
	char label[16] = {};
	unsigned error = 0;
	Check("host: no volume", !Platform::Volume_Label("D:\\", label, sizeof label, &error) && error == 3u + Mutate);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#ifdef _WIN32
	std::string const directory = Fresh_Directory();
	TestPortOnFile(directory);
	TestVolumes();
	::RemoveDirectoryA(directory.c_str());
#else
	TestHost();
#endif
	return W28d::Result("w28d_devices_test");
}
