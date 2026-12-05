#include "ui/pcx.h"

#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "runtime/fixes.h"
#include "graphics/surface.h"

#include "runtime/pending.h"

#include <cstring>

// gamemd 0x600530 PCX::Instance initializer (?)
// gamemd 0x600550 PCX::Instance exit routine (?)
PCX PCX::Instance;          // 0xAC4848
// gamemd 0x6BA220 PCX::LastFound exit routine (?)
// A bare return, registered by PCX::GetSurface (0x6BA15D) once.
PCX::Entry PCX::LastFound;  // 0xB0B948

char const * DialogBackgroundPicture = "dbak6440.pcx"; // 0x833654

// gamemd 0x6B9450 PCX::PCX() (?)
PCX::PCX() : Pictures(0x80, &HashName)
{
}

// gamemd 0x6B9530 PCX::~PCX() (?)
PCX::~PCX()
{
	Wstring key; // [esp+0x14], 0x7B4620
	while (Pictures.Count != 0) { // +0x04
		// The load before the removal, as Remove computes it.
		float const load = FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(Pictures.Count - 1),
			static_cast<double>(static_cast<int>(Pictures.TableSize)))); // fild qword, fidiv dword, fstp dword
		int const size = static_cast<int>(Pictures.TableSize); // +0x08, read once
		if (size <= 0) { // jle
			break;
		}
		int bucket = 0;
		while (Pictures.Table[bucket] == nullptr) {
			++bucket;
			if (bucket >= size) {
				break;
			}
		}
		if (bucket >= size) { // the scan ran off the table: no node left
			break;
		}
		// (A test of the index against -1 follows here: never true.)
		key = Pictures.Table[bucket]->Key; // 0x7B4940
		Entry const value = Pictures.Table[bucket]->Value; // rep movsd, 0xC1 words
		Dictionary<Wstring, Entry>::Node * const node = Pictures.Table[bucket]; // read again
		Dictionary<Wstring, Entry>::Node * const next = node->Next; // +0x308, read before the node's test
		delete node; // ~Wstring 0x7B46F0, then 0x7C8B3D (tested for null)
		Pictures.Table[bucket] = next;
		--Pictures.Count;
		if (static_cast<double>(load) <= Pictures.ShrinkThreshold // fcomp against the double at +0x20
			&& Pictures.TableSize > static_cast<unsigned>(Pictures.MinTableSize) // +0x30, jbe
			&& Pictures.KeepSize != true) { // cmp byte 1 at +0x14
			Pictures.Shrink(); // inline
		}
		delete value.Surface; // slot 0 with 1, when there is one
	}
	// ~Wstring (0x7B46F0) on the key at the end of the body, then
	// Pictures' destructor (the Dictionary destructor inline; its Shrink
	// is the out-of-line 0x6BAEF0 there, whose second test of the size and
	// KeepSize changes nothing).
}

// gamemd 0x6B94E0 PCX::HashName(Wstring const &) (?)
unsigned PCX::HashName(Wstring const & name)
{
	unsigned hash = static_cast<unsigned>(name.Length()); // 0x7B54B0
	for (unsigned i = 0; i < static_cast<unsigned>(name.Length()); ++i) {
		// movsx: the character signed.
		hash += static_cast<unsigned>(static_cast<int>(static_cast<signed char>(name.PeekBuffer()[i])) + static_cast<int>(i)); // 0x7B5400
		hash = (hash << 8) ^ (hash >> 24);
	}
	return hash;
}

// The pictures' dictionary's out-of-line members.
// gamemd 0x6BAC40 Dictionary<Wstring, PCX::Entry>::Remove(Wstring const &, PCX::Entry *) (?)
template bool Dictionary<Wstring, PCX::Entry>::Remove(Wstring const &, PCX::Entry *);
// gamemd 0x6BAFA0 Dictionary<Wstring, PCX::Entry>::Expand() (?)
template void Dictionary<Wstring, PCX::Entry>::Expand();

// gamemd 0x6BAEF0 Dictionary<Wstring, PCX::Entry>::Shrink() (?)
void PCX::Shrink_Pictures()
{
	if (static_cast<unsigned>(Pictures.MinTableSize) < Pictures.TableSize && !Pictures.KeepSize) { // +0x30, +0x08: jbe; cmp byte 1 at +0x14
		Pictures.Shrink();
	}
}

// gamemd 0x6B9370 PCX::Warm_Color(int, int, int) (?)
unsigned PCX::Warm_Color(int red, int green, int blue)
{
	int const warm = green * 15 / 10; // imul by 0x66666667: the signed quotient
	return Drawing::RGB_To_Int(warm > 0xFF ? 0xFF : warm, red, blue / 4); // in line; cdq, and 3, sar 2
}

// gamemd 0x6BA230 PCX::UnloadFile(char const *) (?)
void PCX::UnloadFile(char const * name)
{
	Wstring const key(name); // 0x7B4630
	if (Pictures.Count == 0) { // +0x04
		return; // ~Wstring 0x7B46F0
	}
	// The bucket walk inline (keys compared with 0x7B4780).
	Entry * const found = Pictures.Find(key);
	if (found == nullptr) {
		return;
	}
	Entry entry = *found; // rep movsd, 0xC1 words
	// Remove's steps in line (the value not copied out a second time):
	// the node unlinked and freed, Count one less, the table halved
	// (0x6BAEF0) when the load before is at most ShrinkThreshold.
	Entry unused;
	Pictures.Remove(key, &unused);
	delete entry.Surface; // slot 0 with 1, when there is one
}

// gamemd 0x6B93E0 PCX::Warm_Palette(BytePalette &) (?)
void PCX::Warm_Palette(BytePalette & palette)
{
	for (ColorStruct & entry : palette.Entries) {
		unsigned char const red = entry.R;
		int const green = entry.G * 15 / 10; // imul by 0x66666667: the signed quotient
		entry.R = static_cast<unsigned char>(green > 0xFF ? 0xFF : green);
		entry.G = red;
		entry.B = static_cast<unsigned char>(entry.B / 4); // cdq, and 3, sar 2
	}
}

// gamemd 0x6BA140 PCX::GetSurface(const char*, BytePalette*)
BSurface * PCX::GetSurface(char const * name, BytePalette * palette)
{
	Wstring const key(name); // 0x7B4630
	// The function-local static is built on first use (only its surface
	// word stored; BytePalette has no constructor in the executable) and
	// its destructor registered (0x7C978A, atexit); here it is a class
	// static.
	LastFound.Surface = nullptr;
	// The bucket walk is inline (count +0x04, hash function +0x18, the
	// bucket mask from +0x0C, next node +0x308); keys compare with
	// Wstring::operator== (0x7B4780).
	Entry const * const found = Pictures.Find(key);
	if (found == nullptr) {
		return nullptr; // ~Wstring, 0x7B46F0
	}
	LastFound = *found; // rep movsd, 0xC1 words
	if (palette != nullptr) {
		*palette = LastFound.Palette; // rep movsd, 0xC0 words
	}
	return LastFound.Surface;
}

#include "graphics/surface.h"

// gamemd 0x6BA580 PCX::BlitToSurface(RectangleStruct*, DSurface*, BSurface*, WORD)
bool PCX::BlitToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, unsigned short key)
{
	unsigned char * const to = static_cast<unsigned char *>(dest->Lock(0, 0)); // slot 23
	if (to == nullptr) {
		return false;
	}
	unsigned short const * from = static_cast<unsigned short const *>(source->Lock(0, 0));
	if (from == nullptr) {
		dest->Unlock(); // slot 24
		return false;
	}
	// The rectangle's corner only; its size is read and dropped.
	int const x = rect->X;
	int const y = rect->Y;
	int const width = source->GetWidth();   // slot 31
	int const height = source->GetHeight(); // slot 32
	int const stride = dest->GetPitch() / 2; // slot 29; cdq, sub, sar: toward zero
	// FIX PCXBlitBound: the executable writes every pixel of the source
	// along `dest`'s pitch unchecked, past `dest` for a source that does
	// not fit at the corner; this writes only the pixels inside `dest`
	// (its size asked once, slots 31 and 32).
	int destWidth = 0;
	int destHeight = 0;
	if constexpr (Fixes::Enabled) {
		destWidth = dest->GetWidth();
		destHeight = dest->GetHeight();
	}
	for (int row = 0; row < height; ++row) {
		for (int column = 0; column < width; ++column, ++from) {
			unsigned short const pixel = *from;
			if (pixel == key) {
				continue;
			}
			int const toX = x + column;
			int const toY = y + row;
			if constexpr (Fixes::Enabled) {
				if (toX < 0 || toX >= destWidth || toY < 0 || toY >= destHeight) {
					continue;
				}
			}
			unsigned short * const target = reinterpret_cast<unsigned short *>(to) + (toY * stride + toX);
			*target = pixel;
		}
	}
	dest->Unlock();
	source->Unlock();
	return true;
}

// gamemd 0x6B9D00 PCX::ForceLoadFile(const char*, int, int)
bool PCX::ForceLoadFile(char const * name, int mode, int remap)
{
	unsigned char colors[0x300] = {}; // zeroed three bytes at a time
	// The entry's palette is not set in the executable unless `mode` is 1
	// (the stack's bytes); black here.
	Entry entry;
	CCFileClass file(name); // 0x4739F0
	Surface * surface = Read_PCX_File(&file, colors, nullptr, 0); // 0x630310
	if (surface == nullptr) {
		return false; // the file's destructor inline
	}
	if (mode == 2) {
		// Each colour packed: each byte shifted right (8 bits, the count
		// masked to five), then left into place (32 bits); the low word kept.
		unsigned short pixels[0x100];
		for (int i = 0; i < 0x100; ++i) {
			unsigned const red = colors[i * 3];
			unsigned const green = colors[i * 3 + 1];
			unsigned const blue = colors[i * 3 + 2];
			unsigned const packed = ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)) // 0x8A0DDC, 0x8A0DD8
				| ((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31))       // 0x8A0DD4, 0x8A0DD0
				| ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)); // 0x8A0DE4, 0x8A0DE0
			pixels[i] = static_cast<unsigned short>(packed);
		}
		RectangleStruct rect;
		surface->GetRect(&rect); // slot 30
		// The new surface inline (operator new 0x20, Buffer 0x43AD00).
		auto * const wide = new BSurface(rect.Width, rect.Height, 2, nullptr);
		auto * const to = static_cast<unsigned short *>(wide->Lock(0, 0)); // slot 23
		auto const * const from = static_cast<unsigned char const *>(surface->Lock(0, 0));
		int const count = rect.Width * rect.Height;
		for (int i = 0; i < count; ++i) {
			to[i] = pixels[from[i]];
		}
		surface->Unlock(); // slot 24
		wide->Unlock();
		delete surface; // slot 0 with 1
		surface = wide;
	} else if (mode == 1) {
		std::memcpy(static_cast<void *>(&entry.Palette), colors, sizeof(colors)); // rep movsd, 0xC0 words
	}
	if (remap != 0 && mode == 1) {
		RectangleStruct rect;
		surface->GetRect(&rect); // slot 30
		auto * const bytes = static_cast<unsigned char *>(surface->Lock(0, 0));
		int const count = rect.Width * rect.Height;
		for (int i = 0; i < count; ++i) {
			bytes[i] = colors[bytes[i] * 3];
		}
		surface->Unlock();
	}
	entry.Surface = static_cast<BSurface *>(surface);
	Wstring key(name); // 0x7B4630
	key.ToLower();     // 0x7B5B30
	if (Pictures.Count != 0) {
		// The bucket walk inline (keys compared with 0x7B4780); the entry
		// found copied out, its surface kept aside and the copy's cleared
		// before Remove copies it out again.
		Entry * const found = Pictures.Find(key);
		if (found != nullptr) {
			Entry old = *found;
			BSurface * const oldSurface = old.Surface;
			old.Surface = nullptr;
			Pictures.Remove(key, &old); // 0x6BAC40
			delete oldSurface; // slot 0 with 1, when there is one
		}
	}
	// Insert inline: the node (operator new 0x30C, 0x7B4620), the key
	// (0x7B4940), the entry, the head of its bucket, Expand (0x6BAFA0).
	Pictures.Insert(key, entry);
	return true; // ~Wstring 0x7B46F0, the file's destructor inline
}

// gamemd 0x6BA120 PCX::LoadRemappedFile(const char*) (?)
bool PCX::LoadRemappedFile(char const * name)
{
	return ForceLoadFile(name, 1, 1);
}

namespace {

int const Remapped = -1;

// LoadPCXFiles' calls in order after the background (each name a string
// of the executable at the address given), with ForceLoadFile's mode
// (remap 0), or Remapped for LoadRemappedFile.
struct PictureLoad
{
	char const * Name;
	int Mode;
};

PictureLoad const ShellPictures[] = {
	{"gdii.pcx", 2}, // 0x8363C4
	{"nodi.pcx", 2}, // 0x8363B8
	{"rani.pcx", 2}, // 0x8363AC
	{"usai.pcx", 2}, // 0x8363A0
	{"japi.pcx", 2}, // 0x836394
	{"frai.pcx", 2}, // 0x836388
	{"geri.pcx", 2}, // 0x83637C
	{"gbri.pcx", 2}, // 0x836370
	{"djbi.pcx", 2}, // 0x836364
	{"arbi.pcx", 2}, // 0x836358
	{"lati.pcx", 2}, // 0x83634C
	{"rusi.pcx", 2}, // 0x836340
	{"obsi.pcx", 2}, // 0x836334
	{"yrii.pcx", 2}, // 0x836328
	{"arrow_uu.pcx", 2}, // 0x836318
	{"arrow_ud.pcx", 2}, // 0x836308
	{"arrow_du.pcx", 2}, // 0x8362F8
	{"arrow_dd.pcx", 2}, // 0x8362E8
	{"leftbar.pcx", 2}, // 0x8362DC
	{"rightbar.pcx", 2}, // 0x8362CC
	{"trakgrip.pcx", 2}, // 0x835A00
	{"sbgript.pcx", 2}, // 0x8359C8
	{"sbgripm.pcx", 2}, // 0x8359E4
	{"sbgripb.pcx", 2}, // 0x8359AC
	{"gsbgript.pcx", 2}, // 0x8359D4
	{"gsbgripm.pcx", 2}, // 0x8359F0
	{"gsbgripb.pcx", 2}, // 0x8359B8
	{"bar_ll.pcx", 2}, // 0x8362C0
	{"bar_lr.pcx", 2}, // 0x8362B4
	{"bar_ul.pcx", 2}, // 0x8362A8
	{"bar_ur.pcx", 2}, // 0x83629C
	{"dlgsysi.pcx", 1}, // 0x836290
	{"dlgsysa.pcx", Remapped}, // 0x836284
	{"wouban.pcx", 2}, // 0x836278
	{"wodban.pcx", 2}, // 0x83626C
	{"wouleave.pcx", 2}, // 0x83625C
	{"wodleave.pcx", 2}, // 0x83624C
	{"wousqlch.pcx", 2}, // 0x83623C
	{"wodsqlch.pcx", 2}, // 0x83622C
	{"woudcon.pcx", 2}, // 0x836220
	{"woddcon.pcx", 2}, // 0x836214
	{"woukick.pcx", 2}, // 0x836208
	{"wodkick.pcx", 2}, // 0x8361FC
	{"wouhelp.pcx", 2}, // 0x8361F0
	{"wodhelp.pcx", 2}, // 0x8361E4
	{"woufind.pcx", 2}, // 0x8361D8
	{"wodfind.pcx", 2}, // 0x8361CC
	{"wouopt.pcx", 2}, // 0x8361C0
	{"wodopt.pcx", 2}, // 0x8361B4
	{"woutrny.pcx", 2}, // 0x8361A8
	{"wodtrny.pcx", 2}, // 0x83619C
	{"wouclan.pcx", 2}, // 0x836190
	{"wodclan.pcx", 2}, // 0x836184
	{"woufgame.pcx", 2}, // 0x836174
	{"wodfgame.pcx", 2}, // 0x836164
	{"wouact.pcx", 2}, // 0x836158
	{"wodact.pcx", 2}, // 0x83614C
	{"wouref.pcx", 2}, // 0x836140
	{"wodref.pcx", 2}, // 0x836134
	{"tab_tlu.pcx", 2}, // 0x835944
	{"tab_tmu.pcx", 2}, // 0x836128
	{"tab_tru.pcx", 2}, // 0x83611C
	{"tab_tld.pcx", 2}, // 0x836110
	{"tab_tmd.pcx", 2}, // 0x836104
	{"tab_trd.pcx", 2}, // 0x8360F8
	{"tab_ftl.pcx", 2}, // 0x835908
	{"tab_ftr.pcx", 2}, // 0x8358FC
	{"tab_ftm.pcx", 2}, // 0x835920
	{"tab_fbr.pcx", 2}, // 0x8358E4
	{"tab_fbl.pcx", 2}, // 0x8358F0
	{"tab_fbm.pcx", 2}, // 0x835914
	{"tab_fmr.pcx", 2}, // 0x83592C
	{"tab_fml.pcx", 2}, // 0x835938
	{"woloper.pcx", 2}, // 0x8360EC
	{"wolsqlch.pcx", 2}, // 0x8360DC
	{"woltrny.pcx", 2}, // 0x8360D0
	{"woluser.pcx", 2}, // 0x8360C4
	{"wolvoice.pcx", 2}, // 0x8360B4
	{"wolpriv.pcx", 2}, // 0x8360A8
	{"wolacpt.pcx", 2}, // 0x81B2AC
	{"wolhost.pcx", 2}, // 0x81B2B8
	{"wolclan.pcx", 2}, // 0x83609C
	{"wolob.pcx", 2}, // 0x831DDC
	{"wolnob.pcx", 2}, // 0x831DD0
	{"wolrslkob.pcx", 2}, // 0x83608C
	{"wolrslknob.pcx", 2}, // 0x83607C
	{"gt18.pcx", 2}, // 0x836070
	{"private.pcx", 2}, // 0x836064
	{"corporal.pcx", 2}, // 0x836054
	{"sergeant.pcx", 2}, // 0x836044
	{"lieutena.pcx", 2}, // 0x836034
	{"major.pcx", 2}, // 0x836028
	{"colonel.pcx", 2}, // 0x83601C
	{"stargen.pcx", 2}, // 0x836010
	{"briggenr.pcx", 2}, // 0x836000
	{"general.pcx", 2}, // 0x835FF4
	{"comchief.pcx", 2}, // 0x835FE4
	{"cooperat.pcx", 2}, // 0x835FD4
	{"number0.pcx", 2}, // 0x835FC8
	{"number1.pcx", 2}, // 0x835FBC
	{"number2.pcx", 2}, // 0x835FB0
	{"number3.pcx", 2}, // 0x835FA4
	{"number4.pcx", 2}, // 0x835F98
	{"number5.pcx", 2}, // 0x835F8C
	{"number6.pcx", 2}, // 0x835F80
	{"number7.pcx", 2}, // 0x835F74
	{"number8.pcx", 2}, // 0x835F68
	{"number9.pcx", 2}, // 0x835F5C
	{"dnarrowp.pcx", 2}, // 0x835F4C
	{"uparrowp.pcx", 2}, // 0x835F3C
	{"dnarrowr.pcx", 2}, // 0x835F2C
	{"uparrowr.pcx", 2}, // 0x835F1C
	{"gdnarrowp.pcx", 2}, // 0x835F0C
	{"guparrowp.pcx", 2}, // 0x835EFC
	{"gdnarrowr.pcx", 2}, // 0x835EEC
	{"guparrowr.pcx", 2}, // 0x835EDC
	{"trofl.pcx", 2}, // 0x835A1C
	{"trofm.pcx", 2}, // 0x835A28
	{"trofr.pcx", 2}, // 0x835A10
	{"sb_psh_u.pcx", 2}, // 0x835ECC
	{"sb_psh_d.pcx", 2}, // 0x835EBC
	{"sb_rel_u.pcx", 2}, // 0x835EAC
	{"sb_rel_d.pcx", 2}, // 0x835E9C
	{"bst_chkd.pcx", 2}, // 0x835E8C
	{"bst_uchk.pcx", 2}, // 0x835E7C
	{"bst_chkg.pcx", 2}, // 0x835E6C
	{"bst_uckg.pcx", 2}, // 0x835E5C
	{"ccd_i.pcx", 2}, // 0x835E50
	{"cce_i.pcx", 2}, // 0x835998
	{"cud_i.pcx", 2}, // 0x835E44
	{"cue_i.pcx", 2}, // 0x835974
	{"cce_ir.pcx", 2}, // 0x835980
	{"cce_il.pcx", 2}, // 0x83598C
	{"bue_li30.pcx", 2}, // 0x835E34
	{"bue_mi30.pcx", 2}, // 0x835E24
	{"bue_ri30.pcx", 2}, // 0x835E14
	{"bde_li30.pcx", 2}, // 0x835E04
	{"bde_mi30.pcx", 2}, // 0x835DF4
	{"bde_ri30.pcx", 2}, // 0x835DE4
	{"bud_li30.pcx", 2}, // 0x835DD4
	{"bud_mi30.pcx", 2}, // 0x835DC4
	{"bud_ri30.pcx", 2}, // 0x835DB4
	{"bue_li24.pcx", 2}, // 0x835DA4
	{"bue_mi24.pcx", 2}, // 0x835D94
	{"bue_ri24.pcx", 2}, // 0x835D84
	{"bde_li24.pcx", 2}, // 0x835D74
	{"bde_mi24.pcx", 2}, // 0x835D64
	{"bde_ri24.pcx", 2}, // 0x835D54
	{"bud_li24.pcx", 2}, // 0x835D44
	{"bud_mi24.pcx", 2}, // 0x835D34
	{"bud_ri24.pcx", 2}, // 0x835D24
	{"wolreslk.pcx", 2}, // 0x835D14
	{"woluclan.pcx", 2}, // 0x835D04
	{"woldclan.pcx", 2}, // 0x835CF4
	{"wolupriv.pcx", 2}, // 0x835CE4
	{"woldpriv.pcx", 2}, // 0x835CD4
	{"wolurslkob.pcx", 2}, // 0x835CC4
	{"woldrslkob.pcx", 2}, // 0x835CB4
	{"pingg.pcx", 2}, // 0x835CA8
	{"pingy.pcx", 2}, // 0x835C9C
	{"pingr.pcx", 2}, // 0x835C90
	{"mpascrnlbar01.pcx", 2}, // 0x835C7C
	{"mpascrnlbar02.pcx", 2}, // 0x835C68
	{"mpascrnlbar03.pcx", 2}, // 0x835C54
	{"mpascrnlbar04.pcx", 2}, // 0x835C40
	{"mpascrnlbar05.pcx", 2}, // 0x835C2C
	{"mpascrnlbar06.pcx", 2}, // 0x835C18
	{"mpascrnlbar07.pcx", 2}, // 0x835C04
	{"mpascrnlbar08.pcx", 2}, // 0x835BF0
	{"mpascrnlbar09.pcx", 2}, // 0x835BDC
	{"mpascrnlbar10.pcx", 2}, // 0x835BC8
	{"mpsscrnlbar01.pcx", 2}, // 0x835BB4
	{"mpsscrnlbar02.pcx", 2}, // 0x835BA0
	{"mpsscrnlbar03.pcx", 2}, // 0x835B8C
	{"mpsscrnlbar04.pcx", 2}, // 0x835B78
	{"mpsscrnlbar05.pcx", 2}, // 0x835B64
	{"mpsscrnlbar06.pcx", 2}, // 0x835B50
	{"mpsscrnlbar07.pcx", 2}, // 0x835B3C
	{"mpsscrnlbar08.pcx", 2}, // 0x835B28
	{"mpsscrnlbar09.pcx", 2}, // 0x835B14
	{"mpsscrnlbar10.pcx", 2}, // 0x835B00
	{"mpyscrnlbar01.pcx", 2}, // 0x835AEC
	{"mpyscrnlbar02.pcx", 2}, // 0x835AD8
	{"mpyscrnlbar03.pcx", 2}, // 0x835AC4
	{"mpyscrnlbar04.pcx", 2}, // 0x835AB0
	{"mpyscrnlbar05.pcx", 2}, // 0x835A9C
	{"mpyscrnlbar06.pcx", 2}, // 0x835A88
	{"mpyscrnlbar07.pcx", 2}, // 0x835A74
	{"mpyscrnlbar08.pcx", 2}, // 0x835A60
	{"mpyscrnlbar09.pcx", 2}, // 0x835A4C
	{"mpyscrnlbar10.pcx", 2}, // 0x835A38
};

} // namespace

// gamemd 0x61F210 LoadPCXFiles()
void LoadPCXFiles()
{
	// Each call on PCX::Instance (0xAC4848).
	PCX::Instance.ForceLoadFile(DialogBackgroundPicture, 2, 0); // 0x833654
	for (PictureLoad const & load : ShellPictures) {
		if (load.Mode == Remapped) {
			PCX::Instance.LoadRemappedFile(load.Name); // 0x6BA120
		} else {
			PCX::Instance.ForceLoadFile(load.Name, load.Mode, 0); // 0x6B9D00
		}
	}
}

// pending 0x6BA690 PCX::BlitMasked(RectangleStruct const *, Surface *, BSurface *, BSurface *, BytePalette *, int, int, int) (?)
int PCX::BlitMasked(RectangleStruct const * rect, Surface * dest, BSurface * image, BSurface * alpha,
	BytePalette * palette, int unknown1, int sourceX, int unknown2)
{
	return Pending::Call<int>(0x6BA690, this, rect, dest, image, alpha, palette, unknown1, sourceX, unknown2);
}
