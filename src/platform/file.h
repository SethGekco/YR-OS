#pragma once

// Platform shim, not a conversion: the operating system's file calls as
// the executable uses them (Win32 CreateFileA, ReadFile, WriteFile,
// SetFilePointer, GetFileSize, CloseHandle, DeleteFileA, the file times),
// over POSIX here; a Windows version comes later. Handles are the OS's,
// -1 when there is none (INVALID_HANDLE_VALUE is -1 in the executable
// too). A failed call leaves its reason in File_LastError (GetLastError
// there, errno here); the values differ between the two systems, and the
// file classes only pass them on.
namespace Platform {

int const InvalidFileHandle = -1;

// The four ways the executable opens a file, with CreateFileA's arguments.
enum class FileOpenMode
{
	Read,       // GENERIC_READ, share read+write, OPEN_EXISTING, RANDOM_ACCESS
	Write,      // GENERIC_WRITE, exclusive, CREATE_ALWAYS
	ReadWrite,  // GENERIC_READ|WRITE, exclusive, OPEN_ALWAYS
	Probe,      // GENERIC_READ, share read, OPEN_EXISTING (Exists' test open)
};

// A handle, or InvalidFileHandle. POSIX has no share modes; they are not
// reproduced.
int File_Open(char const * name, FileOpenMode mode);

// False on failure (CloseHandle).
bool File_Close(int handle);

// False on failure; `bytesRead` is what was read (0 at the end of the
// file), like ReadFile. A read interrupted by a signal is retried.
bool File_Read(int handle, void * buffer, unsigned count, unsigned & bytesRead);

// False on failure; writes everything it can before giving up, like
// WriteFile on a disk file.
bool File_Write(int handle, void const * buffer, unsigned count, unsigned & bytesWritten);

// The new position, or 0xFFFFFFFF on failure (SetFilePointer's
// INVALID_SET_FILE_POINTER). `whence` is SEEK_SET / SEEK_CUR / SEEK_END
// (0 / 1 / 2, FileSeekMode's values).
unsigned File_Seek(int handle, int offset, int whence);

// The size, or 0xFFFFFFFF on failure (GetFileSize's INVALID_FILE_SIZE).
unsigned File_Size(int handle);

// False on failure (DeleteFileA).
bool File_Delete(char const * name);

// The reason the last failed call failed.
unsigned File_LastError();

// The last-write time of an open file as a DOS date in the high word and
// DOS time in the low word (FileTimeToDosDateTime of the UTC file time,
// which converts no time zone), or 0 when the handle is bad.
unsigned File_Time(int handle);

// Sets the access and last-write times to a DOS date/time packed the same
// way; false for a closed handle or a date DosDateTimeToFileTime rejects.
bool File_SetTime(int handle, unsigned dosDateTime);

// GetFileTime's last-write time of an open file (the executable passes
// null for the creation and access times): the FILETIME, 100-nanosecond
// steps since 1 January 1601 UTC, its low and high words. False for a bad
// handle (the words untouched). Wave 19b, for Game::SendStatisticsPacket.
bool File_WriteTime(int handle, unsigned & low, unsigned & high);

} // namespace Platform
