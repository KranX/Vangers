#include "ui/actint_menu_draw.h"

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "iscreen/iscreen.h"

extern unsigned char *aciCurColorScheme;

void redraw_fnc(int x, int y, int sx, int sy, int fnc);

namespace vangers::ui {

void DrawActIntMenu(fncMenu *menu) {
	int i, b_col, sx = 0, sy = 0;
	unsigned char *buf = nullptr;
	fncMenuItem *p = menu->firstItem;
	iScreenObject *obj = nullptr;

	menu->flags &= ~FM_REDRAW;
	if (!(menu->flags & FM_ACTIVE)) {
		if (!menu->curFunction && menu->bml) {
			menu->bml->show();
		} else {
			redraw_fnc(menu->PosX, menu->PosY, menu->SizeX, menu->SizeY, menu->curFunction);
		}
	} else {
		menu->init_redraw();

		if (!menu->iScreenOwner) {
			buf = new unsigned char[menu->SizeX * menu->SizeY];
		} else {
			if (!(menu->iScreenOwner->flags & EL_DATA_LOADED)) {
				return;
			}
			obj = (iScreenObject *)menu->iScreenOwner->owner;
			obj->flags |= OBJ_MUST_REDRAW;
			if (!menu->bCol) {
				obj->flags |= OBJ_CLEAR_FON;
			}
			buf = (unsigned char *)menu->iScreenOwner->fdata;

			sx = menu->iScreenOwner->SizeX;
			sy = menu->iScreenOwner->SizeY;
		}

		if (!(menu->flags & FM_NO_ALIGN)) {
			b_col = (menu->bCol == -1) ? aciCurColorScheme[ACI_BACK_COL] : menu->bCol;
			memset(buf, b_col, menu->SizeX * menu->SizeY);
		}

		if (menu->items->Size) {
			if (menu->prefix) {
				menu->curItem->redraw_str(
					menu->SizeX, menu->SizeY, buf, menu->PrefixX, menu->PrefixY, menu->prefix
				);
				if (menu->postfix) {
					menu->curItem->redraw_str(
						menu->SizeX,
						menu->SizeY,
						buf,
						menu->PrefixX + menu->PrefixSX + menu->curItem->SizeX + FM_PREFIX_DELTA * 2,
						menu->PrefixY,
						menu->postfix
					);
				}
			}
			if (menu->VItems < menu->items->Size) {
				if (menu->flags & FM_RANGE_FONT) {
					menu->up_obj->flags |= FM_RANGE_FONT;
					menu->down_obj->flags |= FM_RANGE_FONT;
				}
				if (!(menu->flags & FM_NO_ALIGN)) {
					menu->up_obj->redraw(
						menu->SizeX,
						menu->SizeY,
						buf,
						menu->up_obj->PosX + menu->PrefixDelta,
						menu->up_obj->PosY
					);
					menu->down_obj->redraw(
						menu->SizeX,
						menu->SizeY,
						buf,
						menu->down_obj->PosX + menu->PrefixDelta,
						menu->down_obj->PosY
					);
				} else {
					menu->up_obj->redraw(
						sx,
						sy,
						buf,
						menu->up_obj->PosX + menu->PrefixDelta + menu->PosX,
						menu->up_obj->PosY + menu->PosY
					);
					menu->down_obj->redraw(
						sx,
						sy,
						buf,
						menu->down_obj->PosX + menu->PrefixDelta + menu->PosX,
						menu->down_obj->PosY + menu->PosY
					);
				}
			}
			if (!(menu->flags & FM_NO_ALIGN)) {
				for (i = 0; i < menu->VItems; i++) {
					if (p == menu->curItem) {
						p->flags |= FM_SELECTED;
					} else {
						p->flags &= ~FM_SELECTED;
					}

					p->redraw(menu->SizeX, menu->SizeY, buf, p->PosX + menu->PrefixDelta, p->PosY);
					p = (fncMenuItem *)p->next;
					if (p == menu->firstItem) {
						i = menu->VItems;
					}
				}
			} else {
				for (i = 0; i < menu->VItems; i++) {
					if (p == menu->curItem) {
						p->flags |= FM_SELECTED;
					} else {
						p->flags &= ~FM_SELECTED;
					}

					p->redraw(
						sx, sy, buf, p->PosX + menu->PrefixDelta + menu->PosX, p->PosY + menu->PosY
					);
					p = (fncMenuItem *)p->next;
					if (p == menu->firstItem) {
						i = menu->VItems;
					}
				}
			}
			if (!menu->iScreenOwner) {
				XGR_PutSpr(menu->PosX, menu->PosY, menu->SizeX, menu->SizeY, buf, XGR_BLACK_FON);
				delete[] buf;
			}
		}
	}
	if (menu->ibs) {
		menu->ibs->show();
	}

	if (menu->flags & FM_OFF) {
		menu->flags &= ~(FM_ACTIVE | FM_OFF);
	}
}

} // namespace vangers::ui
