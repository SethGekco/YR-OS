#pragma once

// Platform shim, not a conversion (wave 19b, for Game::SendStatisticsPacket
// 0x6C6F50): two KERNEL32 calls that tell about the computer.
//   GetModuleFileNameA (0x7E11A8) of the game's module (the handle at
//   0xB732F0) into `buffer` of `size` bytes: the length copied, 0 when it
//   fails. Without a handler: this program's file (/proc/self/exe), cut
//   to `size` - 1 characters; 0 when the host cannot say.
//   GlobalMemoryStatus (0x7E10D8): its dwTotalPhys, the computer's memory
//   in bytes. The executable is marked large-address-aware, so Windows
//   answers at most 0xFFFFFFFF. Without a handler: the host's memory
//   (sysconf), capped the same way.
namespace Platform {

unsigned Module_File_Name(char * buffer, unsigned size);
extern unsigned (*ModuleFileNameHandler)(char * buffer, unsigned size);

unsigned Total_Physical_Memory();
extern unsigned (*TotalPhysicalMemoryHandler)();

} // namespace Platform
