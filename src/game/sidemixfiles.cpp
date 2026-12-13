#include "game/sidemixfiles.h"

#include "audio/voxclass.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "file/cdfileclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <new>

namespace {

// One archive closed: its deleting destructor (slot 0 with 1), the
// pointer nulled. ("Releasing %s" goes to the compiled-out debug print.)
void Release(MixFileClass *& archive)
{
	if (archive != nullptr) {
		delete archive;
	}
	archive = nullptr;
}

// Whether the file exists (a CCFileClass on the stack, slot 5 with false,
// destroyed again).
bool Exists(char const * name)
{
	CCFileClass file(name); // 0x4739F0
	return file.Exists(false); // slot 5 (+0x14)
}

} // namespace

// gamemd 0x534FA0 Game::Prepare_Side_Mixfiles(int) (?)
bool Game::Prepare_Side_Mixfiles(int side)
{
	VoxClass::SetEVAIndex(side); // 0x7534E0, before 2 becomes 1
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Sidebar.MixFileIndex= (Ares 0.1): the side's own
		// archives' number.
		int const mix = Library::Gamma1::Sidebar_Mix(side);
		if (mix > 0) {
			side = mix - 1;
		} else if (side == 2) {
			side = 1;
			// LIBRARY Alpha1 LoadSpecialYuriUI: Yuri's side keeps its own
			// number, so its archives are SIDEC03MD.MIX, SIDEC03.MIX (which
			// must exist) and SIDENC03.MIX, and its colour its own.
			if (Library::Alpha1::Special_Yuri_UI()) {
				side = 2;
			}
		}
	} else {
		if (side == 2) {
			side = 1;
		}
	}
	if (side == -1) {
		int const cd = CDDriveManagerClass::GetCDNumber(CDFileClass::CurrentDrive, 0x3C); // 0x4A80D0; 0x89E414
		if (cd != 0 && cd != 1) {
			return false; // "FAILED! This was not disk one or two" (debug print)
		}
		side = cd;
	}

	Release(MixFileClass::SideUnused); // 0x884E68
	Release(MixFileClass::SideC);      // 0x884E74
	Release(MixFileClass::SideCMD);    // 0x884E70
	Release(MixFileClass::SideNC);     // 0x884E78

	// The names are made in a 64-byte buffer on the stack (sprintf).
	char name[64];
	std::snprintf(name, sizeof(name), "SIDEC%02dMD.MIX", side + 1); // 0x827E0C
	if (Exists(name)) {
		// 0x28 bytes (0x7C8E17); a failed allocation leaves the pointer
		// null.
		MixFileClass::SideCMD = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey); // 0x5B3C20; 0x886980
	}
	// The stub reads neither the archive nor its argument (the original
	// calls it on SideCMD, null or not).
	MixFileClass::Stub_5B43F0(0); // 0x5B43F0

	std::snprintf(name, sizeof(name), "SIDEC%02d.MIX", side + 1); // 0x827DE4
	if (Exists(name)) {
		MixFileClass::SideC = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey);
		if (MixFileClass::SideC == nullptr) {
			return false; // "FAILED!"
		}
	}
	if (MixFileClass::SideC == nullptr) {
		return false; // "FAILED!"
	}
	MixFileClass::Stub_5B43F0(0);

	std::snprintf(name, sizeof(name), "SIDENC%02d.MIX", side + 1); // 0x827DD4
	if (Exists(name)) {
		MixFileClass::SideNC = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey);
	}

	OwnerDraw::Load_Side_Art(); // 0x72F350
	OwnerDraw::Set_Side_Color(side); // 0x72F440
	CCFileClass file("UIMD.INI"); // 0x827DC8
	if (CCINIClass::INI_UIMD.ReadCCFile(&file, false, false) == 0) { // 0x887208; 0x4741F0
		return false; // "Failed to load UIMD.INI!"
	}
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	RulesClass::Instance->Read_AdvancedCommandBar(&CCINIClass::INI_UIMD, mode != 0 && mode != 5); // 0x8871E0; 0x674650
	TabClass::Instance.Load_Command_Bar(); // 0x6D02B0 on 0x87F7E8 (MERGE: the map object's tab layer)
	return true;
}
