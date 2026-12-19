#include "ui/actint_widget_draw.h"

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "actint/credits.h"
#include "iscreen/iscreen.h"

extern aciFont **aScrFonts32;
#ifdef _ACI_BML_FONTS_
extern aciFont **aScrFonts;
#else
extern iScreenFont **aScrFonts;
#endif

void swap_buf_col(int src, int dest, int sx, int sy, unsigned char *buf);
void mem_putspr(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int bsy,
	unsigned char *src,
	unsigned char *dst
);

namespace vangers::ui {

void DrawActIntButton(aButton *button) {
	const int index = button->cur_frame * button->SizeX * button->SizeY;
	char *ptr = button->frameSeq + index;

	XGR_PutSpr(button->PosX, button->PosY, button->SizeX, button->SizeY, ptr, XGR_HIDDEN_FON);
	button->flags &= ~B_REDRAW;
}

void DrawActIntCounter(CounterPanel *counter) {
	int i, x, y, digits, ox, dx = vangers::legacy::cell_size() + 1, v = *counter->value_ptr, col,
							 bcol = vangers::legacy::cur_color_scheme()[ACI_BACK_COL], col_sz = 0;
	char *ptr;
	unsigned char *buf = NULL, *p = NULL;
	iScreenObject *obj;

	if (counter->ID == CREDITS_COUNTER) {
		v = aciGetCurCredits();
	}

#ifdef _ACI_BML_FONTS_
	if (counter->flags & CP_RANGE_FONT) {
		col = vangers::legacy::cur_color_scheme()[FM_SELECT_START];
		col_sz = vangers::legacy::cur_color_scheme()[FM_SELECT_SIZE];
	} else {
		col = (vangers::legacy::cur_color_scheme()[COUNTER_BORDER_COL] << 8) | vangers::legacy::cur_color_scheme()[COUNTER_COL];
	}
#else
	col = vangers::legacy::cur_color_scheme()[COUNTER_COL];
#endif

	unsigned char *frm = vangers::legacy::cell_frame();

	counter->last_value = v;

	if (counter->flags & CP_RANGE_FONT) {
		y = (dx - aScrFonts32[counter->font]->SizeY) >> 1;
		ox = (dx - aScrFonts32[counter->font]->SizeX) >> 1;
	} else {
		y = (dx - aScrFonts[counter->font]->SizeY) >> 1;
		ox = (dx - aScrFonts[counter->font]->SizeX) >> 1;
	}

	if (!counter->iScreenOwner) {
		buf = new unsigned char[counter->SizeX * counter->SizeY];
	} else {
		if (!(counter->iScreenOwner->flags & EL_DATA_LOADED)) {
			return;
		}
		obj = (iScreenObject *)counter->iScreenOwner->owner;
		obj->flags |= OBJ_MUST_REDRAW;
		buf = (unsigned char *)counter->iScreenOwner->fdata;
	}
	p = new unsigned char[dx * dx];

	memset(buf, 0, counter->SizeX * counter->SizeY);
	memcpy(p, frm, dx * dx);

	counter->xconv->init();
	*counter->xconv <= v;

	ptr = counter->xconv->address();
	digits = strlen(ptr);

	x = 0;
	swap_buf_col(1, bcol, dx, dx, p);
	swap_buf_col(2, bcol, dx, dx, p);
	for (i = 0; i < counter->MaxLen; i++) {
		mem_putspr(x, 0, dx, dx, counter->SizeX, counter->SizeY, p, buf);
		x += dx - 1;
	}

	x = (counter->MaxLen - digits) * dx;
	for (i = 0; i < digits; i++) {
		if (counter->flags & CP_RANGE_FONT) {
			aPutChar32(x + ox, y, counter->font, col, col_sz, ptr[i], counter->SizeX, buf);
		} else {
			aPutChar(x + ox, y, counter->font, col, ptr[i], counter->SizeX, counter->SizeY, buf);
		}
		x += dx - 1;
	}
	if (!counter->iScreenOwner) {
		XGR_PutSpr(
			counter->PosX, counter->PosY, counter->SizeX, counter->SizeY, buf, XGR_HIDDEN_FON
		);
		if (counter->ibs) {
			counter->ibs->show();
		}
	}

	counter->flags &= ~CP_REDRAW;
	if (!counter->iScreenOwner) {
		delete[] buf;
	}
	delete[] p;
}

void DrawActIntIndicator(aIndData *indicator, int dx, int dy) {
	int i, x, y;
	for (i = 0; i < indicator->NumVals; i++) {
		if (*indicator->value_ptr[i] != indicator->value[i]) {
			indicator->build_pict();
			i = indicator->NumVals;
		}
	}
	if (dx == -1) {
		XGR_PutSpr(
			indicator->PosX,
			indicator->PosY,
			indicator->SizeX,
			indicator->SizeY,
			indicator->pict_buf,
			XGR_HIDDEN_FON
		);
		if (indicator->bml) {
			indicator->bml->show();
		}
	} else {
		switch (indicator->CornerNum) {
		case IND_UP_LEFT:
			x = dx;
			y = dy;
			break;
		case IND_UP_RIGHT:
			x = XGR_MAXX - dx - indicator->SizeX;
			y = dy;
			break;
		case IND_DN_RIGHT:
			x = XGR_MAXX - dx - indicator->SizeX;
			y = XGR_MAXY - dy - indicator->SizeY;
			break;
		case IND_DN_LEFT:
			x = dx;
			y = XGR_MAXY - dy - indicator->SizeY;
			break;
		default:
			x = 0;
			y = 0;
			break;
		}
		XGR_PutSpr(x, y, indicator->SizeX, indicator->SizeY, indicator->pict_buf, XGR_HIDDEN_FON);
	}
}

} // namespace vangers::ui
