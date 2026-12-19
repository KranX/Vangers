// Drawing implementation for the native iScreen widgets.
//
// The bodies used to live in src/iscreen/iscreen.cpp. Moving them here gives the
// UI layer ownership of the pixel code while the native iScreen classes keep
// their layout, state and event implementation, matching the ActInt split in
// actint_menu_draw.cpp, actint_panel_draw.cpp and actint_widget_draw.cpp.
#include "common.h"
#include "global.h"

#include "actint/a_consts.h"
#include "actint/aci_scr.h"
#include "actint/actint.h"
#include "actint/item_api.h"
#include "actint/mlstruct.h"
#include "avi.h"
#include "iscreen/hfont.h"
#include "iscreen/i_mem.h"
#include "iscreen/iscreen.h"
#include "sound/hsound.h"


#ifdef _LEGACY_VS_DEBUG
#endif

#define iS_STR_COL_START 144
#define iS_STR_COL_SIZE 1

#define iS_STR_COL0_START 0
#define iS_STR_COL0_SIZE 1

#define S_STRING_DELTA 3

// Declarations owned by the iScreen pixel helpers and the low-level draw
// primitives. They stay in their original translation units; only the widget
// drawing bodies moved here.
void iPutStr(
	int x,
	int y,
	int fnt,
	unsigned char *str,
	int mode,
	int scale,
	int space,
	int level,
	int hide_mode
);
void i_terrPutStr(
	int x,
	int y,
	int fnt,
	unsigned char *str,
	int mode,
	int scale,
	int space,
	int level,
	int hide_mode,
	int terr
);
void put_buf(
	int x,
	int y,
	int sx,
	int sy,
	unsigned char *buf,
	unsigned char *mask,
	int lev,
	int hide_mode
);
void put_tbuf(
	int x,
	int y,
	int sx,
	int sy,
	unsigned char *buf,
	unsigned char *mask,
	int lev,
	int hide_mode,
	int terr
);
void add_buf(int x, int y, int sx, int sy, unsigned char *buf, int lev);
void put_buf2col(int x, int y, int sx, int sy, unsigned char *buf, int null_lev, int n_mode = 0);
void put_fon(int x, int y, int sx, int sy, unsigned char *buf);
void put_map(int x, int y, int sx, int sy);
void scale_buf(int sx, int sy, int sc, unsigned char *p, unsigned char *p1);
void dscale_buf(
	int sx,
	int sy,
	int sc,
	unsigned char *p,
	unsigned char *p1,
	int dx,
	int dy,
	int lev
);
void smooth_buf(int sx, int sy, unsigned char *buf, int steps);
void iregRender(int x0, int y0, int x1, int y1);
void iPutStr2buf(
	int x,
	int y,
	int font,
	int sx,
	int sy,
	unsigned char *str,
	unsigned char *buf,
	int len,
	int sc,
	int space
);

void iScreenElement::redraw(int x, int y, int sc, int sm, int hide_mode) {
	int i, v = 0, maxv = 0, bsx = 0, bsy = 0, bs = 0, sp = 0, pv = 0, offs, lev = 0,
		   col = iS_STR_COL_START, col_sz = iS_STR_COL_SIZE, dx1, dx2, dy1, dy2;
	int null_lev = null_level;
	unsigned char *p, *p1, *data = NULL;

	if (flags & EL_NO_SCALE && scale != 256)
		return;

	//	  if(flags & EL_NO_SCALE)
	//		  sc = 256;

	if (flags & EL_HIDE)
		hide_mode = 1;

	if (flags & EL_SCALE_NULL) {
		null_lev = (null_level * sc) >> 8;
	}
	// std::cout<<"iScreenElement::redraw"<<std::endl;
	switch (type) {
	case I_AVI_ELEM:
		// std::cout<<"I_AVI_ELEM"<<std::endl;
		if (flags & AVI_STOPPED)
			return;
		break;
	case I_AVI_BORDER_ELEM:
		// std::cout<<"I_AVI_BORDER_ELEM"<<std::endl;
		bsx = ((iAVIBorderElement *)this)->ShapeX;
		bsy = ((iAVIBorderElement *)this)->ShapeY;
		bs = ((iAVIBorderElement *)this)->border_size;
		lev = ((iAVIBorderElement *)this)->border_null_level;
		col = ((iAVIBorderElement *)this)->border_level;

		lev = (lev * sc) >> 8;
		col = (col * sc) >> 8;
		break;
	case I_STRING_ELEM:
		// std::cout<<"I_STRING_ELEM"<<std::endl;
		data = (unsigned char *)(((iStringElement *)this)->string);
		break;
	case I_S_STRING_ELEM:
		// std::cout<<"I_S_STRING_ELEM"<<std::endl;
		data = (unsigned char *)(((iS_StringElement *)this)->string);
		if (((iScreenObject *)owner)->flags & OBJ_SELECTABLE &&
			!(((iScreenObject *)owner)->flags & OBJ_SELECTED)) {
			col = iS_STR_COL0_START;
			col_sz = iS_STR_COL0_SIZE;
		}
		break;
	case I_BITMAP_ELEM:
		// std::cout<<"I_BITMAP_ELEM"<<std::endl;
		data = (unsigned char *)(((iBitmapElement *)this)->fdata);
		break;
	case I_SCROLLER_ELEM:
		// std::cout<<"I_SCROLLER_ELEM"<<std::endl;
		data = (unsigned char *)(((iScrollerElement *)this)->fdata);
		v = ((iScrollerElement *)this)->Value;
		pv = ((iScrollerElement *)this)->prevValue;

		if (pv > v) {
			pv = v;
			v = ((iScrollerElement *)this)->prevValue;
		}
		maxv = ((iScrollerElement *)this)->maxValue;
		bsx = ((iScrollerElement *)this)->bSizeX;
		bsy = ((iScrollerElement *)this)->bSizeY;
		sp = ((iScrollerElement *)this)->space;
		break;
	case I_TERRAIN_ELEM:
		// std::cout<<"I_TERRAIN_ELEM"<<std::endl;
		data = ((iScreenObject *)owner)->fonData;
		bsx = ((iScreenObject *)owner)->SizeX;
		bsy = ((iScreenObject *)owner)->SizeY;
		break;
	}

	if (scale != 256)
		sc = (sc * scale) >> 8;

	if (!sm) {
		// std::cout<<"sm = 0"<<std::endl;
		switch (type) {
		case I_STRING_ELEM:
			if (terrainNum == -1)
				iPutStr(
					x + lX,
					y + lY,
					((iStringElement *)this)->font,
					data,
					0,
					sc,
					((iStringElement *)this)->space,
					null_lev,
					hide_mode
				);
			else
				i_terrPutStr(
					x + lX,
					y + lY,
					((iStringElement *)this)->font,
					data,
					0,
					sc,
					((iStringElement *)this)->space,
					null_lev,
					hide_mode,
					terrainNum
				);
			break;
		case I_S_STRING_ELEM:
			dx1 = (x + lX < S_STRING_DELTA) ? (x + lX) : S_STRING_DELTA;
			dx2 = (x + lX + SizeX < I_MAP_RES_X - 1 - S_STRING_DELTA)
					  ? S_STRING_DELTA
					  : ((I_MAP_RES_X - 1) - (x + lX + SizeX));
			dy1 = (y + lY < S_STRING_DELTA) ? (y + lY) : S_STRING_DELTA;
			dy2 = (y + lY + SizeY < I_RES_Y - 1 - S_STRING_DELTA)
					  ? S_STRING_DELTA
					  : ((I_RES_Y - 1) - (y + lY + SizeY));
			bsx = SizeX + dx1 + dx2;
			bsy = SizeY + dy1 + dy2;
			_iALLOC_A_(unsigned char, p, bsx *bsy);

			memset(p, 0, bsx * bsy);
			lev = (null_lev * abs(sc)) >> 8;

			//				  iPutS_Str(dx1,dy1,((iS_StringElement*)this) ->
			// font,col,data,bsx,bsy,p,((iStringElement*)this) -> space);
			//				  s_smooth_buf(bsx,bsy,p,0,iS_STR_SEG_START_COL);

			aPutStr32(
				dx1,
				dy1,
				((iS_StringElement *)this)->font,
				col,
				col_sz,
				data,
				bsx,
				p,
				((iStringElement *)this)->space
			);
			put_buf2col(x + lX - dx1, y + lY - dy1, bsx, bsy, p, lev);

			_iFREE_A_(unsigned char, p, bsx *bsy);
			break;
		case I_BITMAP_ELEM:
			_iALLOC_A_(unsigned char, p, SizeX *SizeY);
			if (!(flags & EL_PICTURE)) {
				scale_buf(SizeX, SizeY, sc, (unsigned char *)(((iBitmapElement *)this)->fdata), p);
				if (terrainNum == -1)
					put_buf(x + lX, y + lY, SizeX, SizeY, p, data, null_lev, hide_mode);
				else
					put_tbuf(
						x + lX, y + lY, SizeX, SizeY, p, data, null_lev, hide_mode, terrainNum
					);
			} else {
				lev = (null_lev * abs(sc)) >> 8;
				if (lev) {
					if (flags & EL_HIDDEN_FON)
						put_buf2col(x + lX, y + lY, SizeX, SizeY, data, lev, 0);
					else
						put_buf2col(x + lX, y + lY, SizeX, SizeY, data, lev, 1);
					if (((iBitmapElement *)this)->ibs)
						((iBitmapElement *)this)->ibs->show();
				} else
					put_map(x + lX, y + lY, SizeX, SizeY);
			}
			_iFREE_A_(unsigned char, p, SizeX *SizeY);
			break;
		case I_SCROLLER_ELEM:
			if (((iScrollerElement *)this)->dir == I_RIGHT) {
				offs = sp + bsx;
				_iALLOC_A_(unsigned char, p, bsx *bsy);
				for (i = 0; i < pv; i++) {
					scale_buf(
						bsx, bsy, sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				for (i = pv; i < v; i++) {
					scale_buf(
						bsx,
						bsy,
						((iScrollerElement *)this)->scale,
						(unsigned char *)(((iScrollerElement *)this)->fdata),
						p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				for (i = v; i < maxv; i++) {
					scale_buf(
						bsx, bsy, -sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				_iFREE_A_(unsigned char, p, bsx *bsy);
			}
			if (((iScrollerElement *)this)->dir == I_UP) {
				offs = sp + bsx;
				_iALLOC_A_(unsigned char, p, bsx *bsy);
				for (i = maxv - 1; i >= v; i--) {
					scale_buf(
						bsx, bsy, -sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				for (i = v - 1; i >= pv; i--) {
					scale_buf(
						bsx,
						bsy,
						((iScrollerElement *)this)->scale,
						(unsigned char *)(((iScrollerElement *)this)->fdata),
						p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				for (i = pv - 1; i >= 0; i--) {
					scale_buf(
						bsx, bsy, sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				_iFREE_A_(unsigned char, p, bsx *bsy);
			}
			if (((iScrollerElement *)this)->dir == I_LEFT) {
				offs = sp + bsx;
				_iALLOC_A_(unsigned char, p, bsx *bsy);
				for (i = maxv - 1; i >= v; i--) {
					scale_buf(
						bsx, bsy, -sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				for (i = v - 1; i >= pv; i--) {
					scale_buf(
						bsx,
						bsy,
						((iScrollerElement *)this)->scale,
						(unsigned char *)(((iScrollerElement *)this)->fdata),
						p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				for (i = pv - 1; i >= 0; i--) {
					scale_buf(
						bsx, bsy, sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX + offs, y + lY, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX + offs,
							y + lY,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsx;
				}
				_iFREE_A_(unsigned char, p, bsx *bsy);
			}
			if (((iScrollerElement *)this)->dir == I_DOWN) {
				offs = sp + bsx;
				_iALLOC_A_(unsigned char, p, bsx *bsy);
				for (i = 0; i < pv; i++) {
					scale_buf(
						bsx, bsy, sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				for (i = pv; i < v; i++) {
					scale_buf(
						bsx,
						bsy,
						((iScrollerElement *)this)->scale,
						(unsigned char *)(((iScrollerElement *)this)->fdata),
						p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				for (i = v; i < maxv; i++) {
					scale_buf(
						bsx, bsy, -sc, (unsigned char *)(((iScrollerElement *)this)->fdata), p
					);
					if (terrainNum == -1)
						put_buf(x + lX, y + lY + offs, bsx, bsy, p, data, null_lev, hide_mode);
					else
						put_tbuf(
							x + lX,
							y + lY + offs,
							bsx,
							bsy,
							p,
							data,
							null_lev,
							hide_mode,
							terrainNum
						);
					offs += sp + bsy;
				}
				_iFREE_A_(unsigned char, p, bsx *bsy);
			}
			break;
		case I_TERRAIN_ELEM:
			_iALLOC_A_(unsigned char, p1, bsx *bsy);

			if (sc) {
				sc = ((iTerrainElement *)this)->scale_strength;

				if (sc > 0)
					dscale_buf(
						bsx,
						bsy,
						256 - sc,
						data,
						p1,
						lX,
						0,
						((iTerrainElement *)this)->def_null_level
					);
				else
					dscale_buf(
						bsx,
						bsy,
						256 + sc,
						data,
						p1,
						lX,
						0,
						((iTerrainElement *)this)->def_null_level
					);
			} else {
				memcpy(p1, data, bsx * bsy);
			}

			put_fon(x, y, bsx, bsy, p1);
			_iFREE_A_(unsigned char, p1, bsx *bsy);
			break;
		case I_AVI_ELEM: { // Draw video
			fncMenu *menu = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
			uint8_t *screen = XGR_Obj.get_2d_render_buffer();
			uint32_t *screenRgba = XGR_Obj.get_2d_rgba_render_buffer();
			int offsetX = x + lX - vangers::legacy::screen_offs();
			int offsetY = y + lY;

			lev = (null_lev * abs(sc)) >> 8;

			if (((iAVIElement *)this)->check_visible() && !(menu && menu->flags & FM_ACTIVE)) {
				AVIPrepareFrame(((iAVIElement *)this)->data);
				AVIDrawFrame(
					((iAVIElement *)this)->data,
					offsetX,
					offsetY,
					xgrScreenSizeX,
					screenRgba,
					lev / 82.0f
				);

				if (((iAVIElement *)this)->ibs)
					((iAVIElement *)this)->ibs->show(screen);
			} else {
				XGR_Obj.fill(0, screen);
				XGR_Obj.fill(0, screenRgba);
			}
		} break;
		case I_AVI_BORDER_ELEM:
			if (((iAVIBorderElement *)this)->border_type == AVI_FLAT_BORDER) {
				_iALLOC_A_(unsigned char, p, SizeX *SizeY);
				memset(p, col, SizeX * SizeY);
				offs = (bs + 1) + (bs + 1) * SizeX;
				dx1 = SizeX - (bs * 2) - 1;
				dy1 = SizeY - (bs * 2) - 1;
				for (i = 0; i < dy1; i++) {
					memset(p + offs, 0, dx1);
					offs += SizeX;
				}
				add_buf(x + lX, y + lY, SizeX, SizeY, p, lev);
				_iFREE_A_(unsigned char, p, SizeX *SizeY);
			}
			break;
		}
	} else {
		_iALLOC_A_(unsigned char, p, SizeX *SizeY);
		_iALLOC_A_(unsigned char, p1, SizeX *SizeY);
		switch (type) {
		case I_STRING_ELEM:
			memset(p, HFONT_NULL_LEVEL, SizeX * SizeY);
			iPutStr2buf(
				0,
				0,
				((iStringElement *)this)->font,
				SizeX,
				SizeY,
				data,
				p,
				0,
				sc,
				((iStringElement *)this)->space
			);
			scale_buf(SizeX, SizeY, sc, p, p1);
			smooth_buf(SizeX, SizeY, p1, sm);
			if (terrainNum == -1)
				put_buf(x + lX, y + lY, SizeX, SizeY, p1, p1, null_lev, hide_mode);
			else
				put_tbuf(x + lX, y + lY, SizeX, SizeY, p1, p1, null_lev, hide_mode, terrainNum);
			break;
		case I_BITMAP_ELEM:
			scale_buf(SizeX, SizeY, sc, data, p);
			smooth_buf(SizeX, SizeY, p, sm);
			if (terrainNum == -1)
				put_buf(x + lX, y + lY, SizeX, SizeY, p, data, null_lev, hide_mode);
			else
				put_tbuf(x + lX, y + lY, SizeX, SizeY, p, data, null_lev, hide_mode, terrainNum);
			break;
		}
		_iFREE_A_(unsigned char, p1, SizeX *SizeY);
		_iFREE_A_(unsigned char, p, SizeX *SizeY);
	}
}

int iScreenObject::CheckXY(int x, int y) {
	x -= PosX;
	y -= PosY;

	if (x >= 0 && y >= 0 && x <= SizeX && y <= SizeY)
		return 1;
	return 0;
}

void iScreenObject::redraw(int mode) {
	int hide_mode = flags & OBJ_HIDE;
	iScreenElement *p = (iScreenElement *)ElementList->last;

	if (flags & OBJ_PIC_PRESENT && flags & OBJ_CLEAR_FON) {
		if (FlushX == -1) {
			iregRender(PosX, PosY, PosX + SizeX, PosY + SizeY);
		} else {
			iregRender(FlushX, FlushY, FlushX + FlushSX, FlushY + FlushSY);
		}
		flags ^= OBJ_CLEAR_FON;
	}

	if (flags & OBJ_REINIT) {
		FlushX = PosX;
		FlushY = PosY;
		FlushSX = SizeX;
		FlushSY = SizeY;

		if (flags & OBJ_AUTO_SIZE) {
			SizeX = SizeY = 0;
			PosX = nPosX;
			PosY = nPosY;

			while (p) {
				p->lX = p->nlX;
				p->lY = p->nlY;

				p->SizeX = p->SizeY = 0;

				p = (iScreenElement *)p->prev;
			}

			flags &= ~OBJ_ALIGN;
			flags &= ~OBJ_SET_COORDS;
		}
		init();
		flags &= ~OBJ_REINIT;

		if (FlushX > PosX)
			FlushX = PosX;
		if (FlushX + FlushSX < PosX + SizeX)
			FlushSX = PosX + SizeX - FlushX;
		if (FlushY > PosY)
			FlushY = PosY;
		if (FlushY + FlushSY < PosY + SizeY)
			FlushSY = PosY + SizeY - FlushY;
		getfon();
	}

	p = (iScreenElement *)ElementList->last;
	while (p) {
		if (!(p->flags & EL_NO_REDRAW) && p->type != I_S_STRING_ELEM && p->type != I_AVI_ELEM &&
			!(p->flags & EL_PICTURE))
			p->redraw(PosX, PosY, curHeightScale, SmoothLevel, hide_mode);
		p = (iScreenElement *)p->prev;
	}
	if (!(flags & OBJ_AVI_PRESENT) && !(flags & OBJ_AVI_BORDER) && !(flags & OBJ_PIC_PRESENT)) {
		if (FlushX == -1) {
			iregRender(PosX, PosY, PosX + SizeX, PosY + SizeY);
		} else {
			iregRender(FlushX, FlushY, FlushX + FlushSX, FlushY + FlushSY);
		}
	}

	p = (iScreenElement *)ElementList->last;
	while (p) {
		if (!(p->flags & EL_NO_REDRAW) &&
			(p->flags & EL_PICTURE || p->type == I_S_STRING_ELEM || p->type == I_AVI_ELEM))
			p->redraw(PosX, PosY, curHeightScale, SmoothLevel, hide_mode);
		p = (iScreenElement *)p->prev;
	}
#ifdef _LEGACY_VS_DEBUG
	if (vangers::legacy::bounds_log())
		map_rectangle(PosX + 1, PosY + 1, SizeX - 2, SizeY - 2, 111);
#endif
	if (!(flags & OBJ_AVI_PRESENT) || flags & OBJ_AVI_STOPPED) {
		if (FlushX == -1) {
			put_map(PosX, PosY, SizeX, SizeY);
		} else {
			put_map(FlushX, FlushY, FlushSX, FlushSY);
		}
	}
	if (mode)
		flush();
}

void iScreen::redraw(int mode) {
	iScreenObject *p;
	p = (iScreenObject *)objList->last;
	while (p) {
		p->putfon();
		p = (iScreenObject *)p->prev;
	}
	p = (iScreenObject *)TerrainList->last;
	while (p) {
		p->putfon();
		p = (iScreenObject *)p->prev;
	}
	p = (iScreenObject *)TerrainList->last;
	while (p) {
		p->redraw(mode);
		p = (iScreenObject *)p->prev;
	}
	p = (iScreenObject *)objList->last;
	while (p) {
		p->redraw(mode);
		p = (iScreenObject *)p->prev;
	}
}

void iScreenDispatcher::redraw(int mode) {
	iScreenObject *p;
	if (!vangers::legacy::act_int_log()) {
		p = (iScreenObject *)ObjHeap->last;
		while (p) {
			p->redraw(mode);
			p = (iScreenObject *)p->prev;
		}
	}
	curScr->getfon();
	curScr->redraw(mode);
}
