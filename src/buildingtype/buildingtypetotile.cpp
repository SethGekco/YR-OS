// BuildingTypeClass: the ToTile= tiles read again (wave 17b, lower range).
#include "buildingtype/buildingtypeclass.h"

#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"

// gamemd 0x465CC0 BuildingTypeClass::Init_ToTile() (?)
void BuildingTypeClass::Init_ToTile()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xA83C78, read anew each time
		BuildingTypeClass * const type = Array.Items[i]; // 0xA83C6C
		char tile[0x3C];
		tile[0] = '\0';
		CCINIClass::INI_Rules->ReadString(type->ID, "ToTile", nullptr, tile, sizeof tile); // 0x887048; 0x528A10
		int const index = IsometricTileTypeClass::FindIndex(tile); // 0x544CE0
		if (index >= 0 && index < IsometricTileTypeClass::Array.Count) { // 0xA8ED38
			type->ToTile = IsometricTileTypeClass::Array.Items[index]; // 0xA8ED2C; +0xE58
		}
	}
}
