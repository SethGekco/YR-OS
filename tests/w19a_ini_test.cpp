// INIClass::ReadRTTIName and CCINIClass::GetCRC (wave 19a, foundation).
//
// Expected values: the kinds by hand from the table at 0x816EE0 (Unit 1,
// Building 6, Infantry 15); the CRCs from Python, zlib.crc32 of the digest
// (the engine's CRC-32 of whole words is the standard one: "12345678" gives
// 0x9AE0DAAF in both) and hashlib.sha1(b"[A]\r\nK=V\r\n") for the body's
// digest (0x1D613D97), zlib.crc32(bytes(range(1, 21))) for a set digest
// (0x5789DFF8).
// VERIFIES 0x474FF0
// VERIFIES 0x476D80
#include "abstract/abstractclass.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestRTTIName()
{
	CCINIClass ini;
	ini.WriteString("S", "unit", "Unit");
	ini.WriteString("S", "lower", "building");
	ini.WriteString("S", "junk", "Tank");
	ini.WriteString("S", "none", "<none>");
	// 40 characters: the buffer keeps 31, which name nothing.
	ini.WriteString("S", "long", "Infantry________________________________");
	Check("a kind by name", ini.ReadRTTIName("S", "unit", AbstractType::Infantry) == AbstractType::Unit);
	Check("without case", ini.ReadRTTIName("S", "lower", AbstractType::Infantry) == AbstractType::Building);
	Check("a missing key: the default's name read back",
		ini.ReadRTTIName("S", "absent", AbstractType::Infantry) == AbstractType::Infantry);
	Check("a missing section: the default", ini.ReadRTTIName("T", "unit", AbstractType::Building) == AbstractType::Building);
	Check("a name not in the table: None", ini.ReadRTTIName("S", "junk", AbstractType::Unit) == AbstractType::None);
	Check("<none>: None", ini.ReadRTTIName("S", "none", AbstractType::Unit) == AbstractType::None);
	Check("a long value cut to 31: None", ini.ReadRTTIName("S", "long", AbstractType::Unit) == AbstractType::None);
	// A default the table does not list: its name is "Unknown", which the
	// table does not list either.
	Check("an unlisted default: None", ini.ReadRTTIName("S", "absent", static_cast<AbstractType>(200)) == AbstractType::None);
}

void TestCRC()
{
	{
		CCINIClass ini;
		ini.WriteString("A", "K", "V");
		Check("crc: not digested yet", !ini.Digested);
		Check("crc: of the body's SHA-1", ini.GetCRC() == 0x1D613D97u);
		Check("crc: digested, the digest kept", ini.Digested && ini.Digest[0] == 0x79 && ini.Digest[19] == 0x64);
		// Once digested the INI is not hashed again: a change is not seen.
		ini.WriteString("A", "K", "W");
		Check("crc: the old digest's after a change", ini.GetCRC() == 0x1D613D97u);
		ini.Digested = false;
		Check("crc: hashed again when not digested", ini.GetCRC() == 0xC7B26EBFu && ini.Digested);
	}
	{
		CCINIClass ini;
		ini.WriteString("A", "K", "V");
		ini.Digested = true;
		for (int i = 0; i < 20; ++i) {
			ini.Digest[i] = static_cast<unsigned char>(i + 1);
		}
		Check("crc: a digest already there is used", ini.GetCRC() == 0x5789DFF8u && ini.Digest[0] == 1);
	}
}

} // namespace

int main()
{
	TestRTTIName();
	TestCRC();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_ini: all passed\n");
	return 0;
}
