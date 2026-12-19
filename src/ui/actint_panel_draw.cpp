#include "ui/actint_panel_draw.h"

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "iscreen/iscreen.h"

extern aciFont **aScrFonts32;
#ifdef _ACI_BML_FONTS_
extern aciFont **aScrFonts;
#else
extern iScreenFont **aScrFonts;
#endif

namespace vangers::ui {

void DrawActIntInfoPanel(InfoPanel *panel) {
	int i, x, y, fnt, col, col1 = 0, col_sz = 0, tmp1, tmp2;
	unsigned char *buf;
	iScreenObject *obj;
	InfoPanelItem *p = (InfoPanelItem *)panel->items->first;

	if (!panel->iScreenOwner) {
		buf = new unsigned char[panel->SizeX * panel->SizeY];
	} else {
		if (!(panel->iScreenOwner->flags & EL_DATA_LOADED)) {
			return;
		}
		obj = (iScreenObject *)panel->iScreenOwner->owner;
		obj->flags |= OBJ_MUST_REDRAW;
		if (!panel->bCol) {
			obj->flags |= OBJ_CLEAR_FON;
		}
		buf = (unsigned char *)panel->iScreenOwner->fdata;
	}

	const int b_col = (panel->bCol == -1) ? vangers::legacy::cur_color_scheme()[ACI_BACK_COL] : panel->bCol;
	memset(buf, b_col, panel->SizeX * panel->SizeY);

	if (!(panel->flags & IP_RANGE_FONT)) {
		y = panel->OffsY + ((panel->SizeY - panel->items->Size *
												(aScrFonts[panel->font]->SizeY + panel->vSpace)) >>
							   1);
	} else {
		y = panel->OffsY + ((panel->SizeY - panel->items->Size * (aScrFonts32[panel->font]->SizeY +
																	 panel->vSpace)) >>
							   1);
	}

	for (i = 0; i < panel->items->Size; i++) {
		if (p->font == -1) {
			fnt = panel->font;
		} else {
			fnt = p->font;
		}

#ifdef _ACI_BML_FONTS_
		col1 = (vangers::legacy::cur_color_scheme()[FM_SELECT_BORDER_COL] << 8) | vangers::legacy::cur_color_scheme()[FM_SELECT_COL];
		if (p->color == -1) {
			if (!(panel->flags & IP_RANGE_FONT)) {
				col = (vangers::legacy::cur_color_scheme()[FM_UNSELECT_BORDER_COL] << 8) |
					  vangers::legacy::cur_color_scheme()[FM_UNSELECT_COL];
				col |= (col1 << 16);
			} else {
				col = (vangers::legacy::cur_color_scheme()[FM_SELECT_START] << 16) |
					  vangers::legacy::cur_color_scheme()[FM_UNSELECT_START];
				col_sz =
					(vangers::legacy::cur_color_scheme()[FM_SELECT_SIZE] << 16) | vangers::legacy::cur_color_scheme()[FM_UNSELECT_SIZE];
			}
		} else {
			if (!(panel->flags & IP_RANGE_FONT)) {
				col = col1;
			} else {
				if (p->color & (~0xFFFF)) {
					tmp1 = p->color & 0xFF;
					tmp2 = (p->color >> 8) & 0xFF;
					col = (tmp2 << 16) | tmp1;

					tmp1 = (p->color >> 16) & 0xFF;
					tmp2 = (p->color >> 24) & 0xFF;
					col_sz = (tmp2 << 16) | tmp1;
				} else {
					col = (vangers::legacy::cur_color_scheme()[FM_SELECT_START] << 16) |
						  vangers::legacy::cur_color_scheme()[FM_SELECT_START];
					col_sz = (vangers::legacy::cur_color_scheme()[FM_SELECT_SIZE] << 16) |
							 vangers::legacy::cur_color_scheme()[FM_SELECT_SIZE];
				}
			}
		}
#else
		if (p->color == -1) {
			col = vangers::legacy::cur_color_scheme()[FM_UNSELECT_COL];
		} else {
			col = vangers::legacy::cur_color_scheme()[FM_SELECT_COL];
		}
#endif

		if (panel->flags & IP_NO_ALIGN) {
			x = panel->OffsX;
		} else {
			if (!(panel->flags & IP_RANGE_FONT)) {
				x = panel->OffsX +
					((panel->SizeX -
						 aStrLen((unsigned char *)p->ID_ptr.c_str(), panel->font, panel->hSpace)) >>
						1);
			} else {
				x = panel->OffsX +
					((panel->SizeX -
						 aStrLen32((void *)p->ID_ptr.c_str(), panel->font, panel->hSpace)) >>
						1);
			}
		}
		if (y < 0) {
			ErrH.Abort("InfoPanel overflow...");
		}
		if (!(panel->flags & IP_RANGE_FONT)) {
			aPutStr(
				x, y, fnt, col, (unsigned char *)p->ID_ptr.c_str(), panel->SizeX, buf, panel->hSpace
			);
		} else {
			aPutStr32(
				x, y, fnt, col, col_sz, (void *)p->ID_ptr.c_str(), panel->SizeX, buf, panel->hSpace
			);
		}

		if (!(panel->flags & IP_RANGE_FONT)) {
			y += aScrFonts[panel->font]->SizeY + panel->vSpace;
		} else {
			y += aScrFonts32[panel->font]->SizeY + panel->vSpace;
		}

		p = (InfoPanelItem *)p->next;
	}
	if (!panel->iScreenOwner) {
		XGR_PutSpr(panel->PosX, panel->PosY, panel->SizeX, panel->SizeY, buf, XGR_BLACK_FON);
		delete[] buf;
	}

	if (panel->ibs) {
		panel->ibs->show();
	}
	panel->flags &= ~IP_REDRAW;
}

} // namespace vangers::ui
