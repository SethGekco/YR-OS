/* Runs the game's Blowfish.dll (Westwood's cipher class, CLSID
 * {1440AD10-6AA8-11D1-B6F9-00A024DDAFD1}, IBlowfish
 * {E0113100-6A7C-11D1-B6F9-00A024DDAFD1}) under Wine on a list of jobs and
 * prints its answers, for tools/oracle/blowfish_test.py.
 *   blowfish_oracle.exe <Blowfish.dll> <jobs.txt>
 * Each job line: the key in hex, a space, the data in hex ("-" for none;
 * a key of "*" skips SetKey). Each answer line: the data enciphered, the
 * data deciphered (Encrypt and Decrypt each on the job's own data, after
 * SetKey), then SetKey's, Encrypt's and Decrypt's answers in hex. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct Blowfish Blowfish;
typedef struct {
	long (__stdcall *QueryInterface)(Blowfish *, const GUID *, void **);
	unsigned long (__stdcall *AddRef)(Blowfish *);
	unsigned long (__stdcall *Release)(Blowfish *);
	long (__stdcall *SetKey)(Blowfish *, int, const void *);
	void *Slot4;
	void *Slot5;
	long (__stdcall *Encrypt)(Blowfish *, int, const void *, void *);
	long (__stdcall *Decrypt)(Blowfish *, int, const void *, void *);
} BlowfishVtbl;
struct Blowfish { BlowfishVtbl *Vtbl; };

typedef struct Factory Factory;
typedef struct {
	long (__stdcall *QueryInterface)(Factory *, const GUID *, void **);
	unsigned long (__stdcall *AddRef)(Factory *);
	unsigned long (__stdcall *Release)(Factory *);
	long (__stdcall *CreateInstance)(Factory *, void *, const GUID *, void **);
	long (__stdcall *LockServer)(Factory *, int);
} FactoryVtbl;
struct Factory { FactoryVtbl *Vtbl; };

static const GUID ClassId = {0x1440AD10u, 0x6AA8, 0x11D1, {0xB6, 0xF9, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
static const GUID BlowfishId = {0xE0113100u, 0x6A7C, 0x11D1, {0xB6, 0xF9, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
static const GUID FactoryId = {0x00000001u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static int Unhex(const char *text, unsigned char *out, int room)
{
	int count = 0;
	if (text[0] == '-') {
		return 0;
	}
	while (text[0] && text[1] && count < room) {
		unsigned value = 0;
		sscanf(text, "%2x", &value);
		out[count++] = (unsigned char)value;
		text += 2;
	}
	return count;
}

static void Hex(const unsigned char *bytes, int count)
{
	int i;
	if (count == 0) {
		printf("-");
	}
	for (i = 0; i < count; ++i) {
		printf("%02x", bytes[i]);
	}
}

int main(int argc, char **argv)
{
	typedef long (__stdcall *GetClassObject)(const GUID *, const GUID *, void **);
	HMODULE module;
	GetClassObject get;
	Factory *factory = NULL;
	Blowfish *cipher = NULL;
	FILE *jobs;
	static char line[8192];
	if (argc < 3) {
		fprintf(stderr, "blowfish_oracle.exe <Blowfish.dll> <jobs.txt>\n");
		return 2;
	}
	module = LoadLibraryA(argv[1]);
	get = module ? (GetClassObject)GetProcAddress(module, "DllGetClassObject") : NULL;
	if (get == NULL || get(&ClassId, &FactoryId, (void **)&factory) < 0 || factory == NULL) {
		fprintf(stderr, "no class object\n");
		return 1;
	}
	if (factory->Vtbl->CreateInstance(factory, NULL, &BlowfishId, (void **)&cipher) < 0 || cipher == NULL) {
		fprintf(stderr, "no cipher\n");
		return 1;
	}
	jobs = fopen(argv[2], "r");
	if (jobs == NULL) {
		return 1;
	}
	while (fgets(line, sizeof(line), jobs)) {
		static unsigned char key[1024], data[2048], out[2048];
		char *space = strchr(line, ' ');
		int keyLength, dataLength;
		if (space == NULL) {
			continue;
		}
		*space = '\0';
		{
			long setResult = 0, encryptResult, decryptResult;
			keyLength = line[0] == '*' ? 0 : Unhex(line, key, sizeof(key));
			dataLength = Unhex(space + 1, data, sizeof(data));
			if (line[0] != '*') {
				setResult = cipher->Vtbl->SetKey(cipher, keyLength, key);
			}
			memset(out, 0xEE, sizeof(out));
			encryptResult = cipher->Vtbl->Encrypt(cipher, dataLength, data, out);
			Hex(out, dataLength);
			printf(" ");
			memset(out, 0xEE, sizeof(out));
			decryptResult = cipher->Vtbl->Decrypt(cipher, dataLength, data, out);
			Hex(out, dataLength);
			printf(" %lx %lx %lx\n", (unsigned long)setResult, (unsigned long)encryptResult,
				(unsigned long)decryptResult);
		}
		fflush(stdout);
	}
	return 0;
}
