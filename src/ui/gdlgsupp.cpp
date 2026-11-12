#include "ui/gdlgsupp.h"

// gamemd 0x4E3320 GDlgSupp::ControlEId(int) (?)
int GDlgSupp::ControlEId(int row)
{
	switch (row) {
	case 0:
		return 0x6DA;
	case 1:
		return 0x6DB;
	case 2:
		return 0x6DC;
	case 3:
		return 0x6DD;
	case 4:
		return 0x6DE;
	case 5:
		return 0x6DF;
	case 6:
		return 0x6E0;
	case 7:
		return 0x6E1;
	default:
		return -1;
	}
}

// gamemd 0x4E37D0 GDlgSupp::ControlAId(int) (?)
int GDlgSupp::ControlAId(int row)
{
	switch (row) {
	case 0:
		return 0x6A1;
	case 1:
		return 0x510;
	case 2:
		return 0x513;
	case 3:
		return 0x51E;
	case 4:
		return 0x514;
	case 5:
		return 0x51F;
	case 6:
		return 0x520;
	case 7:
		return 0x521;
	default:
		return -1;
	}
}

// gamemd 0x4E3830 GDlgSupp::RowOfControlA(int) (?)
int GDlgSupp::RowOfControlA(int id)
{
	switch (id) {
	case 0x6A1:
		return 0;
	case 0x510:
		return 1;
	case 0x513:
		return 2;
	case 0x51E:
		return 3;
	case 0x514:
		return 4;
	case 0x51F:
		return 5;
	case 0x520:
		return 6;
	case 0x521:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E41D0 GDlgSupp::ControlBId(int) (?)
int GDlgSupp::ControlBId(int row)
{
	switch (row) {
	case 0:
		return 0x6A2;
	case 1:
		return 0x522;
	case 2:
		return 0x523;
	case 3:
		return 0x524;
	case 4:
		return 0x525;
	case 5:
		return 0x526;
	case 6:
		return 0x527;
	case 7:
		return 0x528;
	default:
		return -1;
	}
}

// gamemd 0x4E4230 GDlgSupp::RowOfControlB(int) (?)
int GDlgSupp::RowOfControlB(int id)
{
	switch (id) {
	case 0x6A2:
		return 0;
	case 0x522:
		return 1;
	case 0x523:
		return 2;
	case 0x524:
		return 3;
	case 0x525:
		return 4;
	case 0x526:
		return 5;
	case 0x527:
		return 6;
	case 0x528:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E4E60 GDlgSupp::ControlCId(int) (?)
int GDlgSupp::ControlCId(int row)
{
	switch (row) {
	case 0:
		return 0x6A3;
	case 1:
		return 0x6A4;
	case 2:
		return 0x6A5;
	case 3:
		return 0x6A6;
	case 4:
		return 0x6A7;
	case 5:
		return 0x6A8;
	case 6:
		return 0x6AA;
	case 7:
		return 0x6AB;
	default:
		return -1;
	}
}

// gamemd 0x4E4EC0 GDlgSupp::RowOfControlC(int) (?)
int GDlgSupp::RowOfControlC(int id)
{
	switch (id) {
	case 0x6A3:
		return 0;
	case 0x6A4:
		return 1;
	case 0x6A5:
		return 2;
	case 0x6A6:
		return 3;
	case 0x6A7:
		return 4;
	case 0x6A8:
		return 5;
	case 0x6AA:
		return 6;
	case 0x6AB:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E5940 GDlgSupp::ControlDId(int) (?)
int GDlgSupp::ControlDId(int row)
{
	switch (row) {
	case 0:
		return 0x76D;
	case 1:
		return 0x76E;
	case 2:
		return 0x76F;
	case 3:
		return 0x770;
	case 4:
		return 0x771;
	case 5:
		return 0x772;
	case 6:
		return 0x773;
	case 7:
		return 0x774;
	default:
		return -1;
	}
}

// gamemd 0x4E59A0 GDlgSupp::RowOfControlD(int) (?)
int GDlgSupp::RowOfControlD(int id)
{
	switch (id) {
	case 0x76D:
		return 0;
	case 0x76E:
		return 1;
	case 0x76F:
		return 2;
	case 0x770:
		return 3;
	case 0x771:
		return 4;
	case 0x772:
		return 5;
	case 0x773:
		return 6;
	case 0x774:
		return 7;
	default:
		return -1;
	}
}
