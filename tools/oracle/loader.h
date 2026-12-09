/* Shared by the oracles in tools/oracle: map re/gamemd-spawn.exe at its
   fixed base inside this program and call its code with faults caught.
   Each oracle is linked at 0x300000 without relocations
   (-Wl,--image-base,0x300000 -Wl,--disable-dynamicbase
   -Wl,--disable-reloc-section): its zeroed Arena then spans the
   executable's range, which nothing Wine allocates at start-up can take. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *Image;
static unsigned char Arena[0xB00000] __attribute__((aligned(4096)));
DWORD SavedEsp;
/* The thread in call_guarded (its TEB's ClientId.UniqueThread, fs:0x24):
   a fault on any other thread is not a guarded call's, and SavedEsp is not
   its stack (12-08: a match host's stall-guard thread, sent there, looped). */
volatile DWORD GuardedThread;
/* 1 while call_guarded's call runs: a fault outside one (the host's own
   code between calls) is not sent to recover_point, whose SavedEsp is then
   a stale frame (12-08: a match host's fault in its own setup came back
   there and ran on in garbage), but on to the host's unhandled-fault path. */
volatile DWORD InCall;
static volatile DWORD FaultCode, FaultEip;
/* The faulting thread's registers (EAX EBX ECX EDX ESI EDI EBP ESP) and the
   32 stack words from its ESP up, for a report that asks (MATCH_FAULTREGS). */
static volatile DWORD FaultContext[40];
/* The faulting (or, for the match host's watchdog, broken off) thread's
   stack from its ESP up, as far as its region goes and at most 2048 words:
   the callers of a fault deep inside a conversion (MATCH_FAULTREGS). */
static volatile DWORD FaultStack[2048];
static volatile DWORD FaultStackCount;
static void save_stack(DWORD esp)
{
	MEMORY_BASIC_INFORMATION info;
	DWORD n = 0;
	if (VirtualQuery((void const *)esp, &info, sizeof info) && info.State == MEM_COMMIT) {
		n = ((DWORD)info.BaseAddress + info.RegionSize - esp) / 4;
		if (n > 2048)
			n = 2048;
		for (DWORD i = 0; i < n; ++i)
			FaultStack[i] = ((DWORD const *)esp)[i];
	}
	FaultStackCount = n;
}

int __cdecl call_guarded(void *f);
void recover_point(void);
__asm__(
	".globl _call_guarded\n"
	"_call_guarded:\n"
	"  push %ebp\n push %ebx\n push %esi\n push %edi\n"
	"  mov %esp, _SavedEsp\n"
	"  mov %fs:0x24, %eax\n"
	"  mov %eax, _GuardedThread\n"
	"  movl $1, _InCall\n"
	"  mov 20(%esp), %eax\n"
	"  call *%eax\n"
	"  xor %eax, %eax\n"
	"  jmp 1f\n"
	".globl _recover_point\n"
	"_recover_point:\n"
	"  mov _SavedEsp, %esp\n"
	"  mov $1, %eax\n"
	"1:\n"
	"  movl $0, _InCall\n"
	"  pop %edi\n pop %esi\n pop %ebx\n pop %ebp\n"
	"  ret\n");

static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e)
{
	DWORD code = e->ExceptionRecord->ExceptionCode;
	if (code == 0x406D1388 || code == DBG_PRINTEXCEPTION_C) /* thread name, OutputDebugString */
		return EXCEPTION_CONTINUE_SEARCH;
	if (!InCall || (GuardedThread && GetCurrentThreadId() != GuardedThread))
		return EXCEPTION_CONTINUE_SEARCH;
	FaultCode = code;
	FaultEip = e->ContextRecord->Eip;
	{
		CONTEXT const *r = e->ContextRecord;
		DWORD const regs[8] = {r->Eax, r->Ebx, r->Ecx, r->Edx, r->Esi, r->Edi, r->Ebp, r->Esp};
		for (int i = 0; i < 8; ++i)
			FaultContext[i] = regs[i];
		/* the faulting thread's own stack: readable */
		for (int i = 0; i < 32; ++i)
			FaultContext[8 + i] = ((DWORD const *)r->Esp)[i];
		save_stack(r->Esp);
	}
	e->ContextRecord->Eip = (DWORD)recover_point;
	e->ContextRecord->Esp = SavedEsp;
	return EXCEPTION_CONTINUE_EXECUTION;
}

static void missing_import(void) { *(volatile int *)0 = 0x1D0; }

static void __attribute__((unused)) set_cw(void)
{
	unsigned short cw = 0x27F;
	__asm__ volatile("fninit\n fldcw %0" : : "m"(cw));
}

/* Copies the executable's headers and sections into place and binds its
   imports (a missing DLL or name binds to a stub that faults). 1 when done. */
static int map_image(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f) { fprintf(stderr, "cannot open %s\n", path); return 0; }
	fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
	unsigned char *file = malloc(n);
	if (fread(file, 1, n, f) != (size_t)n) return 0;
	fclose(f);
	IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)file;
	IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(file + dos->e_lfanew);
	DWORD base = nt->OptionalHeader.ImageBase, size = nt->OptionalHeader.SizeOfImage;
	/* The executable's range lies inside this program's own zeroed Arena
	   (linked at 0x300000 without relocations), so nothing Wine allocates
	   at start-up can take it. */
	DWORD old;
	if ((DWORD)Arena > base || (DWORD)Arena + sizeof Arena < base + size
	    || !VirtualProtect((void *)base, size, PAGE_EXECUTE_READWRITE, &old)) {
		fprintf(stderr, "arena %p-%p does not cover 0x%lx-0x%lx (error %lu)\n",
		        Arena, Arena + sizeof Arena, base, base + size, GetLastError());
		return 0;
	}
	Image = (unsigned char *)base;
	memcpy(Image, file, nt->OptionalHeader.SizeOfHeaders);
	IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
	for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
		memcpy(Image + s[i].VirtualAddress, file + s[i].PointerToRawData,
		       s[i].SizeOfRawData < s[i].Misc.VirtualSize || !s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize);
	IMAGE_DATA_DIRECTORY *idir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	int bound = 0, stubbed = 0;
	for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(Image + idir->VirtualAddress); d->Name; ++d) {
		const char *dll = (const char *)(Image + d->Name);
		HMODULE m = LoadLibraryA(dll);
		DWORD *names = (DWORD *)(Image + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
		DWORD *iat = (DWORD *)(Image + d->FirstThunk);
		for (; *names; ++names, ++iat) {
			FARPROC p = NULL;
			if (m) p = (*names & 0x80000000) ? GetProcAddress(m, (LPCSTR)(UINT_PTR)(*names & 0xFFFF))
			                                 : GetProcAddress(m, (const char *)(Image + *names + 2));
			if (p) { *iat = (DWORD)p; ++bound; } else { *iat = (DWORD)missing_import; ++stubbed; }
		}
	}
	fprintf(stderr, "mapped at 0x%lx, %d imports bound, %d stubbed\n", base, bound, stubbed);
	AddVectoredExceptionHandler(1, on_fault);
	return 1;
}
