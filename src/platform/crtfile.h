#pragma once

// Platform shim, not a conversion: the C runtime's file-descriptor calls
// the VQA library's default stream handler (VQA::FileStream, 0x7BF240)
// makes, the executable's statically linked _open (0x7D5433), _close
// (0x7D2A74), _read (0x7D07DF), _lseek (0x7D7638) and _filelength
// (0x7DDF78): on Windows the C runtime's own calls with the executable's
// flags (binary: no text translation, which the runtime's text default
// would make), over POSIX on the host. Descriptors are the OS's; -1 is
// failure, as in the runtime.
namespace Platform {

// _open's flags as the executable passes them: 0x8000 is _O_BINARY (no
// text translation, which POSIX does not have), with _O_RDONLY (0).
int const CrtOpenBinary = 0x8000;

// A descriptor for reading `name`, or -1. Only reading is supported (the
// one use passes _O_BINARY | _O_RDONLY).
int Crt_Open(char const * name, int flags);

// 0, or -1 for a bad descriptor.
int Crt_Close(int fd);

// The bytes read (0 at the end), or -1.
int Crt_Read(int fd, void * buffer, unsigned count);

// The new place, or -1 (`whence` SEEK_SET / SEEK_CUR / SEEK_END: 0, 1, 2).
long Crt_Lseek(int fd, long offset, int whence);

// The file's length, or -1.
long Crt_FileLength(int fd);

// The C runtime's _putws (0x7CB12E): `text` then a line feed to the
// standard output, each 16-bit character as one byte (the runtime's
// _fputwc in the C locale; a character above 0xFF fails it there and is
// written as '?' on the host; on Windows the runtime's _putws itself).
// 0, or -1 (WEOF) when the output fails. Tests may install
// PutWideLineHandler to see the lines.
int Crt_Put_Wide_Line(char16_t const * text);
extern int (*PutWideLineHandler)(char16_t const * text);

} // namespace Platform
