#include "anim/nukestrike.h"

#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "game/game.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

// gamemd 0x4251F0 NukeStrikeAt(int, CellStruct const *) (?)
void NukeStrikeAt(int house, CellStruct const & cell)
{
	(void)house; // ECX, not read
	CoordStruct const centre{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
	MapClass::DamageArea(centre, RulesClass::Instance->AtomDamage, nullptr, RulesClass::Instance->NukeWarhead, false,
		nullptr); // 0x489280; +0x1530, +0xF8C
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238: a campaign
		Fade_Palette_To(FileSystem::TEMPERAT_PAL, 0x1E, &Game::CallBack); // 0x4A3C30; 0x885780, 0x48D080
	}
}
