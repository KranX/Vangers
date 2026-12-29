
/* ---------------------------- INCLUDE SECTION ----------------------------- */

#include "../global.h"
#include "../iscreen/hfont.h"
#include "../runtime.h"
#include "../settings/text_encoding.h"
#include "lang.h"
#include "localization/catalog.h"

#include "aci_evnt.h"
#include "aci_scr.h"

#include "../iscreen/ime.h"
#include "../iscreen/text.h"
#include "../settings/settings.h"
#include "../text/utf8.h"
#include "../xgamepad.h"
#include "a_consts.h"
#include "acsconst.h"
#include "raster_text.h"
#include "text.h"
#include "ttf_font.h"

#include <algorithm>
#include <limits>
#include <string_view>

#include "../iscreen/iscreen.h"
#include "../network.h"

#ifndef _WIN32
#	include <arpa/inet.h> // ntohl() FIXME: remove
#endif

/* ----------------------------- STRUCT SECTION ----------------------------- */
/* ----------------------------- EXTERN SECTION ----------------------------- */

extern int iMouseX;
extern int iMouseY;

extern int NetworkON;

extern iScreenOption **iScrOpt;
int acs_is_legacy_caller(void);

/* --------------------------- PROTOTYPE SECTION ---------------------------- */

int iGetKeyName(int vkey, int shift, int lng_flag);
void ibsout(int x, int y, void *ptr);

int acsEventActive(aciScreenEventCommand *p);

void acsSetFlush(int x, int y, int sx, int sy);

aciScreenResource *acsGetResource(int id);
void acsGetResourceSize(aciScreenResource *p, int &x, int &y, int &sx, int &sy);
int acsGetMaxFrame(int res_id);

void aOutStr(int x, int y, int font, int color, unsigned char *str, int space = 1);

void acsOutStr(
	int x,
	int y,
	int fnt,
	int col,
	unsigned char *str,
	int space,
	vangers::text::Underlay *background
);
void aciPutSpr32(int x, int y, int sx, int sy, void *buf, int col, int col_sz);
int acsStrLen(int fnt, unsigned char *str, int space);
int aStrHeight(int font);

void acsChangeStrState(int id);

void acsLoadFonts(void);
void acsFreeFonts(void);

void acsHandleExtEvent(int code, int data0 = 0, int data1 = 0, int data2 = 0);

/* --------------------------- DEFINITION SECTION --------------------------- */

#define aci_FREE_LIST(lst, p1, p2, tp) \
	p1 = (tp *)lst->fPtr;              \
	while (p1) {                       \
		p2 = (tp *)p1->next;           \
		delete p1;                     \
		p1 = p2;                       \
	}                                  \
	lst->ClearList();

#define ACS_MAX_FONT 2
#define ACS_INPUT_TIMER 3

const int ACS_DELTA_X = (800 - 640) / 2;
const int ACS_DELTA_Y = (600 - 480) / 2;

int acsInputTimer = 0;
int acsInputFlag = 0;

int acsFirstRedraw = 0;

aciScreenDispatcher *acsScrD;

HFont **acsFntTable = NULL;
namespace {
std::unique_ptr<vangers::actint::TtfFont> acsTtf;
std::vector<std::shared_ptr<const std::vector<vangers::actint::FontIcon>>> acsIcons;

vangers::actint::TextLayout acsLayout(const char *text, int font, int colour, int space) {
	vangers::actint::FontStyle style;
	style.cell_width = acsFntTable[font]->SizeX;
	style.cell_height = acsFntTable[font]->SizeY;
	style.spacing = style.line_spacing = space;
	style.range = true;
	style.embossed = true;
	style.fixed_pitch = true;
	style.zero_range_transparent = true;
	style.highlight_numbers = false;
	style.colour = colour & 255;
	style.colour_size = (colour >> 8) & 255;
	style.icons = acsIcons[font];
	return acsTtf->layout(text, style);
}
} // namespace

int aciCurCredits00 = 0;
int acsSequenceCounter = 0;

static inline bool acs_legacy_caller(void) {
	return acs_is_legacy_caller();
}

static inline int acs_timer_ticks(int legacy_ticks) {
	if (legacy_ticks <= 0)
		return 0;
	if (acs_legacy_caller())
		return legacy_ticks;

	int ticks = (int)round(legacy_ticks * GAME_TIME_COEFF);
	return ticks > 0 ? ticks : 1;
}

static inline int acs_timer_limit_ticks(int legacy_ticks) {
	if (legacy_ticks < 0)
		return -1;
	if (acs_legacy_caller())
		return legacy_ticks;

	int ticks = (int)round((legacy_ticks + 1) * GAME_TIME_COEFF) - 1;
	return ticks >= 0 ? ticks : 0;
}

static inline int acs_sequence_step_ticks(void) {
	int ticks = (int)round(GAME_TIME_COEFF);
	return ticks > 0 ? ticks : 1;
}

int acsEventActive(aciScreenEventCommand *p) {
	aciScreenObject *obj;
	switch (p->code) {
	case ACS_EXEC_SEQUENCE:
		obj = acsScrD->GetObject(p->data[0]);
		if (obj->activeSeq)
			return 0;
		break;
	case ACS_INPUT_STRING:
		if (acsScrD->activeInput)
			return 0;
		break;
	case ACS_EXT_EVENT:
		if (p->data[0] == ACS_CHANGE_SOUND_MODE) {
			obj = acsScrD->GetObject(ACS_SOUND_MODE);
			if (obj->activeSeq)
				return 0;
		}
		if (p->data[0] == ACS_CHANGE_MUSIC_MODE) {
			obj = acsScrD->GetObject(ACS_MUSIC_MODE);
			if (obj->activeSeq)
				return 0;
		}
		if (p->data[0] == ACS_CHANGE_TUTORIAL_MODE) {
			obj = acsScrD->GetObject(ACS_TUTORIAL_MODE);
			if (obj->activeSeq)
				return 0;
		}
	}
	return 1;
}

aciScreenResource *acsGetResource(int id) {
	return acsScrD->GetResource(id);
}

void acsSetFlush(int x, int y, int sx, int sy) {
	acsScrD->flushLine->put(0, x, y, sx, sy);
}

aciScreenScroller::aciScreenScroller(void) {
	type = ACS_SCROLLER_OBJ;

	CurValue = 0;
	MaxValue = 1;
	Color = BackColor = 0;

	ScrResID = 0;
	ScrRes = NULL;

	sResID = 0;
	sRes = NULL;

	ActiveSX = ActiveSY = 0;

	ScrResSX = ScrResSY = 0;
	sResSX = sResSY = 0;
}

aciScreenScroller::~aciScreenScroller(void) {}

aciScreenInputField::aciScreenInputField(void) {
	type = ACS_INPUT_FIELD_OBJ;

	MaxStrLen = 0;
	string = NULL;
	Color = 140;
	Space = 1;

	Color0 = 140;
	Color1 = -1;
	Color2 = -1;

	font = 0;
}

aciScreenInputField::~aciScreenInputField(void) {
	if (string)
		delete[] string;
}

aciScreen::aciScreen(void) {
	ID = 0;
	flags = 0;

	backResID = 0;
	backRes = NULL;

	events = new XList;
	objList = new XList;
	resources = new XList;
}

aciScreen::~aciScreen(void) {
	aciScreenEvent *ev, *ev1;
	aciScreenObject *obj, *obj1;
	aciScreenResource *res, *res1;

	res = (aciScreenResource *)resources->fPtr;
	while (res) {
		res1 = (aciScreenResource *)res->next;
		res->free();
		acsFreeResource(res);
		res = res1;
	}
	delete resources;

	aci_FREE_LIST(events, ev, ev1, aciScreenEvent);
	delete events;

	obj = (aciScreenObject *)objList->fPtr;
	while (obj) {
		obj1 = (aciScreenObject *)obj->next;
		acsFreeObject(obj);
		obj = obj1;
	}
	delete objList;
}

aciScreenDispatcher::aciScreenDispatcher(void) {
	flags = 0;
	curScr = NULL;
	curScrID = 1;

	QuantCode = 0;

	activeInput = NULL;

	scrList = new XList;
	resources = new XList;

	eventLine = new aciScreenEventLine;
	flushLine = new aciScreenEventLine;
}

aciScreenDispatcher::~aciScreenDispatcher(void) {
	// aciScreen *scr, *scr1;
	aciScreenResource *res, *res1;

	res = (aciScreenResource *)resources->fPtr;
	while (res) {
		res1 = (aciScreenResource *)res->next;
		res->free();
		acsFreeResource(res);
		res = res1;
	}
	delete resources;

	// aci_FREE_LIST(scrList,NULL,NULL,aciScreen);
	delete scrList;

	delete eventLine;
	delete flushLine;
}

aciScreenEventLine::aciScreenEventLine(void) {
	clear();
}

aciScreenEventCommand::aciScreenEventCommand(void) {
	init();
}

aciScreenObject::aciScreenObject(void) {
	ID = 0;
	type = ACS_BASE_OBJ;

	PosX = PosY = 0;
	SizeX = SizeY = 0;

	flags = 0;

	curFrame = 0;
	ResID = -1;
	resPtr = NULL;

	frameSeq = new XList;
	events = new XList;
}

aciScreenObject::~aciScreenObject(void) {
	aciScreenFrameSequence *s, *s1;
	aciScreenEvent *ev, *ev1;

	aci_FREE_LIST(frameSeq, s, s1, aciScreenFrameSequence);
	delete frameSeq;

	aci_FREE_LIST(events, ev, ev1, aciScreenEvent);
	delete events;
}

aciScreenFrameSequence::aciScreenFrameSequence(void) {
	ID = 0;
	ResourceID = -1;
	StartFrame = EndFrame = CurFrame = FrameDelta = 0;
}

aciScreenEvent::aciScreenEvent(void) {
	flags = 0;
	CurTimer = 0;
	MaxTimer = 1;

	commSeq = new XList;
	keyObj = new aciScreenKeyObject;
}

aciScreenEvent::~aciScreenEvent(void) {
	aciScreenEventCommand *p, *p1;
	aci_FREE_LIST(commSeq, p, p1, aciScreenEventCommand);
	delete commSeq;
	delete keyObj;
}

aciScreenKeyObject::aciScreenKeyObject(void) {
	codes = new XList;
}

aciScreenKeyObject::~aciScreenKeyObject(void) {
	aciScreenKey *p, *p1;
	aci_FREE_LIST(codes, p, p1, aciScreenKey);
	delete codes;
}

aciScreenResource::aciScreenResource(void) {
	ID = 0;
	type = ACS_NONE;
	flags = 0;

	fname = NULL;
}

aciScreenResource::~aciScreenResource(void) {
	if (fname)
		delete fname;
}

aciScreenResourceBMP::aciScreenResourceBMP(void) {
	type = ACS_BMP;
	SizeX = SizeY = 0;
	data = NULL;
}

aciScreenResourceBMP::~aciScreenResourceBMP(void) {
	if (data)
		delete data;
}

aciScreenResourceBML::aciScreenResourceBML(void) {
	type = ACS_BML;
	SizeX = SizeY = NumFrames = 0;
	data = NULL;
}

aciScreenResourceBML::~aciScreenResourceBML(void) {
	if (data)
		delete data;
}

aciScreenResourceBMO::aciScreenResourceBMO(void) {
	type = ACS_BMO;
	SizeX = SizeY = NumFrames = 0;
	OffsX = OffsY = 0;
	data = NULL;
}

aciScreenResourceBMO::~aciScreenResourceBMO(void) {
	if (data)
		delete data;
}

aciScreenResourceXBM::aciScreenResourceXBM(void) {
	type = ACS_XBM;
	PosX = PosY = 0;
	CenterX = CenterY = 0;
	bSizeX = bSizeY = 0;
	SizeX = SizeY = 0;
	SideX = SideY = 0;

	ImageSize = 0;
	data = NULL;
}

aciScreenResourceXBM::~aciScreenResourceXBM(void) {
	if (data)
		delete data;
}

void aciScreenResourceBMP::load(void) {
	XStream fh;
	short sx, sy;
	int sz;

	if (!fname)
		return;
	fh.open(fname, XS_IN);

	fh > sx > sy;

	SizeX = sx;
	SizeY = sy;
	sz = SizeX * SizeY;

	data = new unsigned char[sz];
	fh.read(data, sz);

	fh.close();

	flags |= ACS_LOADED;
}

void aciScreenResourceBMP::free(void) {
	if (flags & ACS_LOADED && data) {
		delete data;
	}
	flags &= ~ACS_LOADED;
	data = NULL;
}

void aciScreenResourceBML::load(void) {
	XStream fh;
	short sx, sy, num;
	int i, sz;

	if (!fname)
		return;
	fh.open(fname, XS_IN);

	fh > sx > sy > num;

	SizeX = sx;
	SizeY = sy;
	NumFrames = num;
	sz = SizeX * SizeY * NumFrames;

	data = new unsigned char[sz];
	fh.read(data, sz);

	fh.close();

	frameTable = new unsigned char *[NumFrames];
	for (i = 0; i < NumFrames; i++)
		frameTable[i] = data + i * SizeX * SizeY;

	flags |= ACS_LOADED;
}

void aciScreenResourceBML::free(void) {
	if (flags & ACS_LOADED) {
		if (data)
			delete data;
		if (frameTable)
			delete frameTable;
	}
	flags &= ~ACS_LOADED;
	data = NULL;
	frameTable = NULL;
}

void aciScreenResourceBMO::load(void) {
	XStream fh;
	short sx, sy, num, ox, oy;
	int i, sz;

	if (!(flags & ACS_BUILD_RESOURCE)) {
		if (!fname)
			return;
		fh.open(fname, XS_IN);

		fh > sx > sy > num > ox > oy;

		SizeX = sx;
		SizeY = sy;
		OffsX = ox;
		OffsY = oy;
		NumFrames = num;
		sz = SizeX * SizeY * NumFrames;

		data = new unsigned char[sz];
		fh.read(data, sz);

		fh.close();
	} else {
		NumFrames = 1;
		sz = SizeX * SizeY * NumFrames;
		data = new unsigned char[sz];
		XGR_GetSpr(OffsX, OffsY, SizeX, SizeY, data);
	}

	frameTable = new unsigned char *[NumFrames];
	for (i = 0; i < NumFrames; i++)
		frameTable[i] = data + i * SizeX * SizeY;

	flags |= ACS_LOADED;
}

void aciScreenResourceBMO::free(void) {
	if (flags & ACS_LOADED) {
		if (data) {
			delete[] data;
		}
		if (frameTable) {
			delete[] frameTable;
		}
	}
	flags &= ~ACS_LOADED;
	data = NULL;
	frameTable = NULL;
}

void aciScreenResourceXBM::load(void) {
	XStream fh;
	if (!fname)
		return;

	fh.open(fname, XS_IN);
	fh > PosX > PosY > bSizeX > bSizeY > SizeX > SizeY > ImageSize;
	data = new unsigned char[ImageSize];
	fh.read(data, ImageSize);
	fh.close();

	SideX = SizeX / 2;
	SideY = SizeY / 2;

	CenterX = PosX + SideX;
	CenterY = PosY + SideY;

	flags |= ACS_LOADED;
}

void aciScreenResourceXBM::free(void) {
	if (flags & ACS_LOADED && data) {
		delete data;
	}
	flags &= ~ACS_LOADED;
	data = NULL;
}

void aciScreenResourceBMP::redraw(int x, int y, int frame, int mode) {
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;

	if (data) {
		XGR_PutSpr(x, y, SizeX, SizeY, data, mode);
		if (!(flags & ACS_NO_FLUSH))
			acsSetFlush(x, y, SizeX, SizeY);
	}
}

void aciScreenResourceBML::redraw(int x, int y, int frame, int mode) {
	if (data && frameTable) {
		XGR_PutSpr(x, y, SizeX, SizeY, frameTable[frame], mode);
		if (!(flags & ACS_NO_FLUSH))
			acsSetFlush(x, y, SizeX, SizeY);
	}
}

void aciScreenResourceBMO::redraw(int x, int y, int frame, int mode) {
	if (data && frameTable) {
		if (x == -1 && y == -1) {
			XGR_PutSpr(OffsX, OffsY, SizeX, SizeY, frameTable[frame], mode);
			if (!(flags & ACS_NO_FLUSH))
				acsSetFlush(OffsX, OffsY, SizeX, SizeY);
		} else {
			XGR_PutSpr(x, y, SizeX, SizeY, frameTable[frame], mode);
			if (!(flags & ACS_NO_FLUSH))
				acsSetFlush(x, y, SizeX, SizeY);
		}
	}
}

void aciScreenResourceXBM::redraw(int x, int y, int frame, int mode) {
	if (data) {
		if (x == -1 && y == -1) {
			ibsout(PosX, PosY, data);
			if (!(flags & ACS_NO_FLUSH))
				acsSetFlush(PosX, PosY, SizeX, SizeY);
		} else {
			ibsout(x, y, data);
			if (!(flags & ACS_NO_FLUSH))
				acsSetFlush(x, y, SizeX, SizeY);
		}
	}
}

int aciScreenKeyObject::KeyTrap(int code) {
	aciScreenKey *p = (aciScreenKey *)codes->fPtr;
	while (p) {
		// std::cout<<"aciScreenKeyObject::KeyTrap "<<p->code<<" "<<code<<std::endl;
		if (p->code == code)
			return 1;
		p = (aciScreenKey *)p->next;
	}
	return 0;
}

void aciScreenKeyObject::AddKey(int code) {
	aciScreenKey *p = new aciScreenKey;
	p->code = code;
	codes->AddElement((XListElement *)p);
}

void aciScreenEventCommand::init(void) {
	int i;
	for (i = 0; i < 4; i++)
		data[i] = 0;
	code = StartTimer = 0;
	flags = 0;
}

void aciScreenEventLine::put(int cd, int dt0, int dt1, int dt2, int dt3) {
	if (size < ACS_EVENT_LINE_SIZE) {
		auto &command = table[last_index];
		command.code = cd;
		command.data[0] = dt0;
		command.data[1] = dt1;
		command.data[2] = dt2;
		command.data[3] = dt3;

		last_index++;
		if (last_index >= ACS_EVENT_LINE_SIZE)
			last_index = 0;
		size++;
	} else
		ErrH.Abort("Event buffer overflow...");
}

aciScreenEventCommand *aciScreenEventLine::get(void) {
	aciScreenEventCommand *p;
	if (size) {
		p = &table[first_index];

		first_index++;
		if (first_index >= ACS_EVENT_LINE_SIZE)
			first_index = 0;

		size--;
		return p;
	}
	return NULL;
}

void aciScreenEventLine::clear(void) {
	size = 0;
	first_index = 0;
	last_index = 0;
}

void aciScreenEvent::AddCommand(aciScreenEventCommand *p) {
	commSeq->AddElement((XListElement *)p);
}

void aciScreenObject::AddSeq(aciScreenFrameSequence *p) {
	frameSeq->AddElement((XListElement *)p);
}

void aciScreenObject::AddEvent(aciScreenEvent *p) {
	events->AddElement((XListElement *)p);
}

void aciScreen::AddEvent(aciScreenEvent *p) {
	events->AddElement((XListElement *)p);
}

void aciScreen::AddObject(aciScreenObject *p) {
	objList->AddElement((XListElement *)p);
}

void aciScreen::AddResource(aciScreenResource *p) {
	resources->AddElement((XListElement *)p);
}

void aciScreenDispatcher::AddScreen(aciScreen *p) {
	scrList->AddElement((XListElement *)p);
}

void aciScreenDispatcher::AddResource(aciScreenResource *p) {
	resources->AddElement((XListElement *)p);
}

aciScreenResource *aciScreen::GetResource(int id) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		if (p->ID == id)
			return p;
		p = (aciScreenResource *)p->next;
	}
	return NULL;
}

aciScreenResource *aciScreenDispatcher::GetResource(int id) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		if (p->ID == id)
			return p;
		p = (aciScreenResource *)p->next;
	}
	return curScr->GetResource(id);
}

aciScreen *aciScreenDispatcher::GetScreen(int id) {
	aciScreen *p = (aciScreen *)scrList->fPtr;
	while (p) {
		if (p->ID == id)
			return p;
		p = (aciScreen *)p->next;
	}
	return NULL;
}

aciScreenObject *aciScreenDispatcher::GetObject(int id) {
	return curScr->GetObject(id);
}

aciScreenInputField *aciScreenDispatcher::GetInputField(int id) {
	auto *obj = GetObject(id);
	return obj && obj->type == ACS_INPUT_FIELD_OBJ ? static_cast<aciScreenInputField *>(obj)
												   : nullptr;
}

aciScreenObject *aciScreen::GetObject(int id) {
	aciScreenObject *p = (aciScreenObject *)objList->fPtr;
	while (p) {
		if (p->ID == id)
			return p;
		p = (aciScreenObject *)p->next;
	}
	return NULL;
}

void aciScreen::alloc_mem(void) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		p->load();
		p = (aciScreenResource *)p->next;
	}
}

void aciScreen::free_mem(void) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		p->free();
		p = (aciScreenResource *)p->next;
	}
}

void aciScreenDispatcher::alloc_mem(void) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		p->load();
		p = (aciScreenResource *)p->next;
	}
	curScr = GetScreen(curScrID);
	curScr->prepare();
	curScr->alloc_mem();
	curScr->init_objects();

	curScr->backRes = GetResource(curScr->backResID);

	flags &= ~ACS_NEED_EXIT;
	flags |= ACS_FORCED_REDRAW;
	flags |= ACS_FIRST_REDRAW;
	acsSequenceCounter = 0;

	KeyTrap(ACS_STARTUP_KEY, nullptr);

	acsLoadFonts();
}

void aciScreenDispatcher::free_mem(void) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	if (activeInput)
		CancelInput();
	while (p) {
		p->free();
		p = (aciScreenResource *)p->next;
	}

	acsFreeFonts();
}

void aciScreen::init_objects(void) {
	aciScreenObject *p = (aciScreenObject *)objList->fPtr;
	while (p) {
		p->init();
		p->prepare();
		p = (aciScreenObject *)p->next;
	}
}

void aciScreenDispatcher::KeyTrap(int code, SDL_Event *event) {
	if (activeInput) {
		InputQuant(event);
	}
	if (event && (event->type != SDL_EVENT_KEY_DOWN || (activeInput && vangers::ime::composing())))
		return;
	curScr->KeyTrap(code);
}

void aciScreen::KeyTrap(int code) {
	// std::cout<<"aciScreen::KeyTrap"<<std::endl;
	int x, y, mouse = 0;
	aciScreenEvent *ev;
	aciScreenObject *p;

	if (code < 0) {
		mouse = 1;
		x = iMouseX;
		y = iMouseY;
	}

	ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		if (!(ev->flags & ACS_EVENT_ACTIVE) && ev->KeyTrap(code))
			ev->Start();
		ev = (aciScreenEvent *)ev->next;
	}

	p = (aciScreenObject *)objList->fPtr;
	while (p) {
		if (!mouse || p->CheckXY(x, y)) {
			const bool sliderInput = mouse && p->type == ACS_SCROLLER_OBJ &&
									 code != iMOUSE_MOVE_CODE && acs_legacy_caller();
			ev = (aciScreenEvent *)p->events->fPtr;
			while (ev) {
				if (ev->KeyTrap(code)) {
					if (!(ev->flags & ACS_EVENT_ACTIVE))
						ev->Start();
					else if (sliderInput) {
						// Keep the latest held position without restarting the
						// script: the music setter runs a step after the slider.
						ev->mouseX = x;
						ev->sliderMoved = true;
					}
				}
				ev = (aciScreenEvent *)ev->next;
			}
		}
		p = (aciScreenObject *)p->next;
	}
}

void aciScreenObject::prepare(void) {
	aciScreenFrameSequence *seq;
	activeSeq = NULL;

	StopEvents();
	seq = (aciScreenFrameSequence *)frameSeq->fPtr;
	while (seq) {
		if (seq->StartFrame == ACS_MAX_FRAME)
			seq->StartFrame = acsGetMaxFrame(seq->ResourceID);
		if (seq->EndFrame == ACS_MAX_FRAME)
			seq->EndFrame = acsGetMaxFrame(seq->ResourceID);
		seq = (aciScreenFrameSequence *)seq->next;
	}
}

void aciScreenObject::StopEvents(void) {
	aciScreenEvent *ev;
	ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		ev->Stop();
		ev = (aciScreenEvent *)ev->next;
	}
}

int aciScreenObject::isActive(void) {
	aciScreenEvent *ev;
	ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		if (ev->flags & ACS_EVENT_ACTIVE)
			return 1;
		ev = (aciScreenEvent *)ev->next;
	}
	return 0;
}

void aciScreen::prepare(void) {
	aciScreenEvent *ev;

	ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		ev->Stop();
		ev = (aciScreenEvent *)ev->next;
	}
}

void aciScreenEvent::Start(void) {
	Stop();
	mouseX = iMouseX;
	CurTimer = 0;
	flags |= ACS_EVENT_ACTIVE;
}

void aciScreenEvent::Stop(void) {
	flags &= ~ACS_EVENT_ACTIVE;
	sliderMoved = false;
	aciScreenEventCommand *p = (aciScreenEventCommand *)commSeq->fPtr;
	while (p) {
		p->flags &= ~ACS_COMMAND_STARTED;
		p = (aciScreenEventCommand *)p->next;
	}
}

static bool is_slider_command(const aciScreenEventCommand &command) {
	return command.code == ACS_CHANGE_SCROLLER ||
		   (command.code == ACS_EXT_EVENT && (command.data[0] == ACS_SET_SOUND_VOLUME ||
												 command.data[0] == ACS_SET_MUSIC_VOLUME));
}

void aciScreenEvent::Quant(void) {
	aciScreenEventCommand *p = (aciScreenEventCommand *)commSeq->fPtr;
	int nextQuant = 1;

	while (p) {
		// Refresh only slider commands that have already reached their start
		// time. A refresh must not hold back the rest of the event.
		bool send = sliderMoved && (p->flags & ACS_COMMAND_STARTED) && is_slider_command(*p);
		if (acs_timer_ticks(p->StartTimer) == CurTimer) {
			if (p->flags & ACS_COMMAND_STARTED) {
				if (!acsEventActive(p))
					nextQuant = 0;
			} else {
				p->flags |= ACS_COMMAND_STARTED;
				send = true;
				nextQuant = 0;
			}
		}
		if (send) {
			const int argument = p->code == ACS_CHANGE_SCROLLER ? mouseX : p->data[1];
			acsScrD->eventLine->put(p->code, p->data[0], argument, p->data[2], p->data[3]);
		}
		p = (aciScreenEventCommand *)p->next;
	}
	if (nextQuant) {
		// A continuous drag is still the same gesture. Keep its completed
		// commands available until motion stops, rather than delaying the
		// setter again for the first two ticks of every new script cycle.
		const int limit = acs_timer_limit_ticks(MaxTimer);
		if (CurTimer < limit || !sliderMoved)
			++CurTimer;
		if (CurTimer > limit)
			Stop();
	}
	sliderMoved = false;
}

void aciScreenObject::EventQuant(void) {
	aciScreenEvent *ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		if (ev->flags & ACS_EVENT_ACTIVE)
			ev->Quant();
		ev = (aciScreenEvent *)ev->next;
	}
}

void aciScreen::EventQuant(void) {
	aciScreenObject *p = (aciScreenObject *)objList->fPtr;
	aciScreenEvent *ev = (aciScreenEvent *)events->fPtr;
	while (ev) {
		if (ev->flags & ACS_EVENT_ACTIVE)
			ev->Quant();
		ev = (aciScreenEvent *)ev->next;
	}
	while (p) {
		p->EventQuant();
		p = (aciScreenObject *)p->next;
	}
}

void aciScreenDispatcher::EventQuant(void) {
	curScr->EventQuant();
}

void aciScreenDispatcher::FlushEvents(void) {
	aciScreenEventCommand *ev;

	while (eventLine->size) {
		ev = eventLine->get();
		switch (ev->code) {
		case ACS_EXIT:
			QuantCode = ev->data[0]; // resume game pause
			flags |= ACS_NEED_EXIT;
			break;
		case ACS_SET_RESOURCE:
			SetResource(ev->data[0], ev->data[1], ev->data[2]);
			break;
		case ACS_EXEC_SEQUENCE:
			SetSequence(ev->data[0], ev->data[1]);
			break;
		case ACS_CHANGE_SCROLLER:
			ChangeScroller(
				ev->data[0],
				acs_legacy_caller() ? ev->data[1] : XGR_MouseObj.PosX + XGR_MouseObj.SpotX
			);
			break;
		case ACS_INPUT_STRING:
			PrepareInput(ev->data[0]);
			break;
		case ACS_EXT_EVENT:
			acsHandleExtEvent(ev->data[0], ev->data[1], ev->data[2], ev->data[3]);
			break;
		case ACS_CHANGE_STR_STATE:
			acsChangeStrState(ev->data[0]);
			break;
		}
		// std::cout<<"aciScreenDispatcher::FlushEvents "<<ev->code<<"
		// QuantCode:"<<QuantCode<<std::endl;
	}
}

void aciScreenDispatcher::flush(void) {
	aciScreenEventCommand *ev;
	while (flushLine->size) {
		ev = flushLine->get();
		XGR_Flush(ev->data[0], ev->data[1], ev->data[2], ev->data[3]);
	}
}

void aciScreenObject::redraw(void) {
	if (resPtr)
		resPtr->redraw(PosX, PosY, curFrame, XGR_HIDDEN_FON);
	acsSetFlush(PosX, PosY, SizeX, SizeY);
	flags &= ~ACS_REDRAW_OBJECT;
}

void aciScreen::ChangeCoords(int dx, int dy) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		p->change_coords(dx, dy);
		p = (aciScreenResource *)p->next;
	}
}

void aciScreenDispatcher::ChangeCoords(int dx, int dy) {
	aciScreenResource *p = (aciScreenResource *)resources->fPtr;
	while (p) {
		p->change_coords(dx, dy);
		p = (aciScreenResource *)p->next;
	}
	curScr->ChangeCoords(dx, dy);
}

int aciScreen::redraw(int force) {
	int ret = 0;
	aciScreenResource *res = (aciScreenResource *)resources->fPtr;
	aciScreenObject *p = (aciScreenObject *)objList->fPtr;
	if (force && backRes) {
		backRes->redraw(-1, -1, 0, XGR_HIDDEN_FON);
	}
	if (acsFirstRedraw) {
		while (res) {
			if (res->flags & ACS_BUILD_RESOURCE) {
				res->free();
				res->load();
			}
			res = (aciScreenResource *)res->next;
		}
		acsFirstRedraw = 0;
	}
	while (p) {
		if (force || p->flags & ACS_REDRAW_OBJECT) {
			p->redraw();
			ret = 1;
		}
		p = (aciScreenObject *)p->next;
	}
	return ret;
}

int aciScreenDispatcher::redraw(void) {
	int force, ret = 0;

	if (flags & ACS_FORCED_REDRAW) {
		force = 1;
		flags ^= ACS_FORCED_REDRAW;
	} else
		force = 0;

	if (flags & ACS_FIRST_REDRAW) {
		flags ^= ACS_FIRST_REDRAW;
		acsFirstRedraw = 1;
	} else
		acsFirstRedraw = 0;

	ret = curScr->redraw(force);
	return ret;
}

int aciScreenDispatcher::Quant(int flush_log) {
	int sz, obj_flag = 0;

	EventQuant();
	FlushEvents();
	ObjectQuant();

	if (activeInput) {
		acsInputTimer++;
		if (acsInputTimer >= acs_timer_ticks(ACS_INPUT_TIMER)) {
			acsInputTimer = 0;
			acsInputFlag = 1;
		}
		if (acsInputFlag) {
			sz = strlen(activeInput->string);
			if (activeInput->string[sz - 1] == '_')
				activeInput->string[sz - 1] = ' ';
			else
				activeInput->string[sz - 1] = '_';
			activeInput->flags |= ACS_REDRAW_OBJECT;
			acsInputFlag = 0;
		}
	}

	obj_flag = redraw();

	if (flush_log)
		flush();
	else
		flushLine->clear();

	if (!obj_flag && !NetworkON) {
		// KDWIN::Sleep(100);
	}

	return QuantCode;
}

int aciScreenDispatcher::ObjectQuant(void) {
	int ret = 0;
	int sequence_step = 0;
	int active_sequence = 0;
	aciScreenObject *p = (aciScreenObject *)curScr->objList->fPtr;

	while (p) {
		if (p->activeSeq) {
			active_sequence = 1;
			break;
		}
		p = (aciScreenObject *)p->next;
	}

	if (acs_legacy_caller())
		sequence_step = active_sequence;
	else {
		if (active_sequence) {
			if (++acsSequenceCounter >= acs_sequence_step_ticks()) {
				acsSequenceCounter = 0;
				sequence_step = 1;
			}
		} else
			acsSequenceCounter = 0;
	}

	p = (aciScreenObject *)curScr->objList->fPtr;
	while (p) {
		if (p->activeSeq) {
			p->ResID = p->activeSeq->ResourceID;
			p->resPtr = GetResource(p->ResID);
			p->curFrame = p->activeSeq->CurFrame;
			if (sequence_step) {
				if (p->activeSeq->CurFrame == p->activeSeq->EndFrame)
					p->activeSeq = NULL;
				else
					p->activeSeq->CurFrame += p->activeSeq->FrameDelta;
			}
			p->flags |= ACS_REDRAW_OBJECT;
			ret = 1;
		}
		p->Quant();
		p = (aciScreenObject *)p->next;
	}
	return ret;
}

void aciScreenResource::set_name(char *p) {
	int sz = strlen(p) + 1;
	fname = new char[sz];
	strcpy(fname, p);
}

void aciScreenDispatcher::SetResource(int obj_id, int res_id, int fr) {
	aciScreenResource *res = GetResource(res_id);
	aciScreenObject *obj = GetObject(obj_id);

	if (obj && res) {
		obj->ResID = res->ID;
		obj->resPtr = res;
		if (fr == ACS_MAX_FRAME)
			fr = acsGetMaxFrame(res_id);
		obj->curFrame = fr;
		res->flags |= ACS_NO_FLUSH;
		acsGetResourceSize(res, obj->PosX, obj->PosY, obj->SizeX, obj->SizeY);
	} else
		ErrH.Abort("SetResource() failed...");
}

void aciScreenDispatcher::SetSequence(int obj_id, int seq_id) {
	aciScreenFrameSequence *seq;
	aciScreenObject *obj = GetObject(obj_id);

	if (obj) {
		seq = obj->GetSequence(seq_id);
		obj->activeSeq = seq;
		seq->CurFrame = seq->StartFrame;
	} else
		ErrH.Abort("SetSequence() failed...");
}

aciScreenFrameSequence *aciScreenObject::GetSequence(int id) {
	aciScreenFrameSequence *seq = (aciScreenFrameSequence *)frameSeq->fPtr;
	while (seq) {
		if (seq->ID == id)
			return seq;
		seq = (aciScreenFrameSequence *)seq->next;
	}
	return NULL;
}

int acsGetMaxFrame(int res_id) {
	aciScreenResource *p;
	aciScreenResourceBML *bml;
	aciScreenResourceBMO *bmo;

	p = acsScrD->GetResource(res_id);
	if (!p)
		return 0;

	switch (p->type) {
	case ACS_BML:
		bml = (aciScreenResourceBML *)p;
		return (bml->NumFrames - 1);
	case ACS_BMO:
		bmo = (aciScreenResourceBMO *)p;
		return (bmo->NumFrames - 1);
	}
	return 0;
}

void acsGetResourceSize(aciScreenResource *p, int &x, int &y, int &sx, int &sy) {
	aciScreenResourceBMP *bmp;
	aciScreenResourceBML *bml;
	aciScreenResourceBMO *bmo;
	aciScreenResourceXBM *xbm;

	switch (p->type) {
	case ACS_BMP:
		bmp = (aciScreenResourceBMP *)p;
		sx = bmp->SizeX;
		sy = bmp->SizeY;
		break;
	case ACS_BML:
		bml = (aciScreenResourceBML *)p;
		sx = bml->SizeX;
		sy = bml->SizeY;
		break;
	case ACS_BMO:
		bmo = (aciScreenResourceBMO *)p;
		x = bmo->OffsX;
		y = bmo->OffsY;
		sx = bmo->SizeX;
		sy = bmo->SizeY;
		break;
	case ACS_XBM:
		xbm = (aciScreenResourceXBM *)p;
		x = xbm->PosX;
		y = xbm->PosY;
		sx = xbm->SizeX;
		sy = xbm->SizeY;
		break;
	}
}

int aciScreenObject::CheckXY(int x, int y) {
	if (x >= PosX && x < PosX + SizeX && y >= PosY && y < PosY + SizeY)
		return 1;
	return 0;
}

int aciScreenScroller::CheckXY(int x, int y) {
	int dx = 0;
	if (ScrRes)
		dx = ScrResSX * 3;
	if (x >= PosX - dx && x < PosX + SizeX + dx && y >= PosY && y < PosY + SizeY)
		return 1;
	return 0;
}

aciScreenResource *acsAllocResource(int type) {
	aciScreenResource *p = NULL;
	aciScreenResourceBMP *bmp;
	aciScreenResourceBML *bml;
	aciScreenResourceBMO *bmo;
	aciScreenResourceXBM *xbm;

	switch (type) {
	case ACS_BMP:
		bmp = new aciScreenResourceBMP;
		p = bmp;
		break;
	case ACS_BML:
		bml = new aciScreenResourceBML;
		p = bml;
		break;
	case ACS_BMO:
		bmo = new aciScreenResourceBMO;
		p = bmo;
		break;
	case ACS_XBM:
		xbm = new aciScreenResourceXBM;
		p = xbm;
		break;
	}
	return p;
}

void acsFreeResource(aciScreenResource *p) {
	aciScreenResourceBMP *bmp;
	aciScreenResourceBML *bml;
	aciScreenResourceBMO *bmo;
	aciScreenResourceXBM *xbm;

	switch (p->type) {
	case ACS_BMP:
		bmp = (aciScreenResourceBMP *)p;
		delete bmp;
		break;
	case ACS_BML:
		bml = (aciScreenResourceBML *)p;
		delete bml;
		break;
	case ACS_BMO:
		bmo = (aciScreenResourceBMO *)p;
		delete bmo;
		break;
	case ACS_XBM:
		xbm = (aciScreenResourceXBM *)p;
		delete xbm;
		break;
	}
}

aciScreenObject *acsAllocObject(int type) {
	aciScreenObject *p = NULL;
	aciScreenScroller *scr;
	aciScreenInputField *inp;
	switch (type) {
	case ACS_BASE_OBJ:
		p = new aciScreenObject;
		break;
	case ACS_SCROLLER_OBJ:
		scr = new aciScreenScroller;
		p = scr;
		break;
	case ACS_INPUT_FIELD_OBJ:
		inp = new aciScreenInputField;
		p = inp;
		break;
	}
	return p;
}

void acsFreeObject(aciScreenObject *p) {
	aciScreenScroller *scr;
	aciScreenInputField *inp;
	switch (p->type) {
	case ACS_BASE_OBJ:
		delete p;
		break;
	case ACS_SCROLLER_OBJ:
		scr = (aciScreenScroller *)p;
		delete scr;
		break;
	case ACS_INPUT_FIELD_OBJ:
		inp = (aciScreenInputField *)p;
		delete inp;
		break;
	}
}

void aciScreenScroller::redraw(void) {
	int x, y, dx, dy, sx, _sx, _sy, sdx, sdy;

	if (ActiveSX)
		_sx = ActiveSX;
	else
		_sx = SizeX;

	if (ActiveSY)
		_sy = ActiveSY;
	else
		_sy = SizeY;

	sdx = (SizeX - _sx) / 2;
	sdy = (SizeY - _sy) / 2;

	if (flags & ACS_BACK_RES)
		aciScreenObject::redraw();
	if (Color) {
		if (!ScrRes)
			sx = (CurValue * _sx) / MaxValue;
		else
			sx = (CurValue * (_sx - ScrResSX)) / MaxValue + ScrResSX / 2;

		XGR_Rectangle(PosX + sdx, PosY + sdy, _sx, _sy, BackColor, BackColor, XGR_FILLED);
		XGR_Rectangle(PosX + sdx, PosY + sdy, sx, _sy, Color, Color, XGR_FILLED);
	}
	if (!(flags & ACS_BACK_RES))
		aciScreenObject::redraw();
	if (sRes) {
		dx = (SizeX - sResSX) / 2;
		dy = (SizeY - sResSY) / 2;
		sRes->redraw(PosX + dx, PosY + dy, 0, XGR_HIDDEN_FON);
	}
	if (ScrRes) {
		sx = (CurValue * (_sx - ScrResSX)) / MaxValue;
		x = PosX + sx;
		y = PosY + ((SizeY - ScrResSY) >> 1);
		ScrRes->redraw(x + sdx, y, 0, XGR_HIDDEN_FON);
	}
}

void aciScreenScroller::Change(int x) {
	x -= PosX;
	CurValue = (x * MaxValue) / SizeX;

	if (CurValue < 0)
		CurValue = 0;
	if (CurValue > MaxValue)
		CurValue = MaxValue;

	flags |= ACS_REDRAW_OBJECT;
}

void aciScreenInputField::redraw(void) {
	textBackground.restore(XGR_Obj.get_active_render_buffer(), XGR_MAXX, XGR_MAXY);
	aciScreenObject::redraw();
	const auto measure = [&](const char *text) {
		return flags & ACS_ISCREEN_FONT ? acsStrLen(font, (unsigned char *)text, Space)
										: aStrLenUtf8(text, font, Space);
	};
	const bool editing = flags & ACS_ACTIVE_STRING;
	vangers::ime::Line line;
	if (editing)
		line = vangers::ime::field_line(string, SizeX, measure);
	char *shown = editing ? line.text.data() : string;
	int x = PosX;
	if (flags & ACS_ALIGN_CENTER)
		x += (SizeX - (editing ? line.advance : measure(shown))) / 2;
	if (editing)
		line.place(x, PosY, flags & ACS_ISCREEN_FONT ? acsFntTable[font]->SizeY : aStrHeight(font));
	if (flags & ACS_ISCREEN_FONT)
		acsOutStr(x, PosY, font, Color, (unsigned char *)shown, Space, &textBackground);
	else
		aOutStrUtf8(x, PosY, font, Color, shown, Space, &textBackground);
}

void aciScreenDispatcher::ChangeScroller(int obj_id, int x) {
	aciScreenScroller *p = (aciScreenScroller *)GetObject(obj_id);
	p->Change(x);
}

void aciScreenDispatcher::SetScroller(int obj_id, int v, int max_v) {
	aciScreenScroller *p = (aciScreenScroller *)GetObject(obj_id);
	if (!max_v)
		max_v = 1;
	p->CurValue = (p->MaxValue * v) / max_v;
	p->flags |= ACS_REDRAW_OBJECT;
}

void aciScreenScroller::init(void) {
	int x, y;
	aciScreenObject::init();
	ScrRes = acsGetResource(ScrResID);
	if (ScrRes)
		acsGetResourceSize(ScrRes, x, y, ScrResSX, ScrResSY);

	sRes = acsGetResource(sResID);
	if (sRes)
		acsGetResourceSize(sRes, x, y, sResSX, sResSY);
}

void aciScreenDispatcher::InputQuant(SDL_Event *event) {
	if (!activeInput || !event)
		return;
	if (vangers::ime::consume(*event)) {
		activeInput->flags |= ACS_REDRAW_OBJECT;
		return;
	}
	if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
		if (!XGamepadOwnsEvent(*event) || XGamepadGeneratedButtonEvent(*event))
			return;
		const auto button = static_cast<SDL_GamepadButton>(event->gbutton.button);
		if (XGamepadButtonMatchesAction("menu_cancel", button) ||
			XGamepadButtonMatchesAction("pause", button)) {
			CancelInput();
			return;
		}
		if (!vangers::ime::composing() && XGamepadButtonMatchesAction("menu_confirm", button)) {
			DoneInput();
			return;
		}
		return;
	}
	if (event->type == SDL_EVENT_KEY_DOWN) {
		if (event->key.key == SDLK_RETURN) {
			DoneInput();
			return;
		}
		if (event->key.key == SDLK_ESCAPE) {
			CancelInput();
			return;
		}
		if (event->key.key != SDLK_LEFT && event->key.key != SDLK_BACKSPACE)
			return;
	} else if (event->type != SDL_EVENT_TEXT_INPUT) {
		return;
	}
	// Cursor is always the final ASCII byte, even while blinking as a space.
	std::string value(activeInput->string);
	value.pop_back();
	if (event->type == SDL_EVENT_KEY_DOWN)
		vangers::text::pop_back(value);
	else
		vangers::iscreen::append_input(value, event->text.text, activeInput->MaxStrLen, false);
	activeInput->set_string(value.c_str());
	const auto end = std::strlen(activeInput->string);
	activeInput->string[end] = '_';
	activeInput->string[end + 1] = 0;
	activeInput->flags |= ACS_REDRAW_OBJECT;
}

void aciScreenDispatcher::PrepareInput(int obj_id) {
	if (auto *p = GetInputField(obj_id)) {
		if (activeInput) {
			activeInput->StopEvents();
			CancelInput();
		}
		inputBackup = p->string;
		const auto end = p->placeholder ? 0 : inputBackup.size();
		p->string[end] = '_';
		p->string[end + 1] = 0;
		p->flags |= ACS_ACTIVE_STRING | ACS_REDRAW_OBJECT;
		activeInput = p;
		vangers::ime::start();
	}
}

void aciScreenInputField::alloc_str(void) {
	if (MaxStrLen < 0 || MaxStrLen > (std::numeric_limits<int>::max() - 2) / 4)
		ErrH.Abort("Invalid ACS string length");
	delete[] string;
	string = new char[size_t(MaxStrLen) * 4 + 2]{};
}

void aciScreenInputField::set_string(const char *p) {
	if (!string)
		ErrH.Abort("ACS string requires string_len before string");
	try {
		vangers::iscreen::copy_text(string, p, MaxStrLen);
	} catch (const std::exception &error) {
		ErrH.Abort(error.what());
	}
}

void acsLoadFonts(void) {
	int i;
	XBuffer XBuf;
	if (acsFntTable)
		acsFreeFonts();
	acsFntTable = new HFont *[ACS_MAX_FONT];
	for (i = 0; i < ACS_MAX_FONT; i++) {
		XBuf.init();
		XBuf < "resource/actint/640x480/hfonts/font";
		if (i < 10)
			XBuf < "0";
		XBuf <= i < ".fnc";
		acsFntTable[i] = new HFont;
		acsFntTable[i]->Flags |= FONT_COLORS;
		acsFntTable[i]->load(XBuf.GetBuf());

		acsFntTable[i]->data[32]->LeftOffs = acsFntTable[i]->data[95]->LeftOffs;
		acsFntTable[i]->data[32]->RightOffs = acsFntTable[i]->data[95]->RightOffs;
	}
	if (vangers::settings::settings_manager().get().video.ttf_text) {
		acsTtf = std::make_unique<vangers::actint::TtfFont>(vangers::actint::FontFamily::Display);
		for (int f = 0; f < ACS_MAX_FONT; ++f) {
			auto icons = std::make_shared<std::vector<vangers::actint::FontIcon>>(32);
			for (int c = 0; c < 32; ++c) {
				const auto &glyph = *acsFntTable[f]->data[c];
				auto &icon = (*icons)[c];
				icon.left = glyph.LeftOffs;
				icon.right = glyph.RightOffs;
				icon.pixels.assign(glyph.HeightMap, glyph.HeightMap + glyph.SizeX * glyph.SizeY);
			}
			acsIcons.push_back(icons);
		}
	}
}

void acsFreeFonts(void) {
	acsTtf.reset();
	acsIcons.clear();
	int i;
	if (!acsFntTable)
		return;
	for (i = 0; i < ACS_MAX_FONT; i++)
		delete acsFntTable[i];
	delete[] acsFntTable;
	acsFntTable = NULL;
}

void acsOutStr(
	int x,
	int y,
	int fnt,
	int col,
	unsigned char *str,
	int space,
	vangers::text::Underlay *background
) {
	if (acsTtf)
		return aPaintScreenText(x, y, acsLayout((const char *)str, fnt, col, space), background);
	auto legacy = vangers::settings::utf8_to_cp866((const char *)str);
	str = (unsigned char *)legacy.data();
	int _x, _y, i, sx, sy, ss, sz = strlen((char *)str), col_sz;
	HFont *p = acsFntTable[fnt];
	HChar *ch;
	unsigned char *ptr;

	col_sz = (col >> 8) & 0xFF;
	col &= 0xFF;

	_x = x;
	_y = y;
	for (i = 0; i < sz; i++) {
		ch = p->data[str[i]];
		ptr = ch->HeightMap;

		sx = ch->SizeX;
		sy = ch->SizeY;
		ss = sx * sy;

		if (str[i] == '\n') {
			_x = x;
			_y += sy + space;
		} else {
			aciPutSpr32(_x - ch->LeftOffs, _y, sx, sy, ptr, col, col_sz);
			_x += sx - ch->RightOffs - ch->LeftOffs + space;
		}
	}
}

int aciScreenDispatcher::GetObjectValue(int obj_id, int flag) {
	int ret = 0;
	aciScreenObject *p = GetObject(obj_id);
	if (p) {
		switch (p->type) {
		case ACS_BASE_OBJ:
			if (p->curFrame)
				ret = 1;
			break;
		case ACS_SCROLLER_OBJ:
			if (!flag)
				ret = ((aciScreenScroller *)p)->CurValue;
			else
				ret = ((aciScreenScroller *)p)->MaxValue;
			break;
		}
	}
	return ret;
}

int acsStrLen(int fnt, unsigned char *str, int space) {
	if (acsTtf)
		return acsLayout((const char *)str, fnt, 0, space).width;
	auto legacy = vangers::settings::utf8_to_cp866((const char *)str);
	str = (unsigned char *)legacy.data();
	int i, sx, sz = strlen((char *)str), len = 0;
	HFont *p = acsFntTable[fnt];
	HChar *ch;

	for (i = 0; i < sz; i++) {
		ch = p->data[str[i]];
		sx = ch->SizeX;

		if (str[i] != '\n') {
			len += sx - ch->RightOffs - ch->LeftOffs + space;
		}
	}
	return len;
}

bool aciScreenInputField::is_blank() const {
	return std::string_view(string).find_first_not_of(' ') == std::string_view::npos;
}

void aciScreenDispatcher::CancelInput(void) {
	activeInput->set_string(inputBackup.c_str());
	activeInput->flags |= ACS_REDRAW_OBJECT;
	activeInput->flags &= ~ACS_ACTIVE_STRING;
	activeInput = NULL;
	inputBackup.clear();
	vangers::ime::stop();
}

void aciScreenDispatcher::DoneInput(void) {
	// The cursor is a single trailing ASCII byte, even while blinking.
	auto *value = activeInput->string;
	value[std::strlen(value) - 1] = 0;
	if (activeInput->placeholder && activeInput->is_blank()) {
		CancelInput();
		return;
	}
	activeInput->placeholder = false;
	activeInput->flags |= ACS_REDRAW_OBJECT;
	activeInput->flags &= ~ACS_ACTIVE_STRING;
	activeInput = NULL;
	inputBackup.clear();
	vangers::ime::stop();
}

void aciScreenInputField::Quant(void) {
	int prev = Color;
	Color = Color0;
	if (!(flags & ACS_ACTIVE_STRING)) {
		if (Color1 != -1 &&
			CheckXY(
				XGR_MouseObj.PosX + XGR_MouseObj.SpotX, XGR_MouseObj.PosY + XGR_MouseObj.SpotY
			)) {
			Color = Color1;
		}
	} else {
		if (Color2 != -1)
			Color = Color2;
	}
	if (prev != Color)
		flags |= ACS_REDRAW_OBJECT;
}

void aciScreenInputField::init(void) {
	textBackground.changes.clear();
	Color = Color0;
	flags &= ~ACS_ACTIVE_STRING;
}

void aciScreenInputField::change_state(void) {
	set_state(!toggleOn);
}

void aciScreenInputField::set_state(int v) {
	toggleOn = v != 0;
	set_string(vangers::localization::text(toggleOn ? "actint.aciSTR_ON" : "actint.aciSTR_OFF"));
	flags |= ACS_REDRAW_OBJECT;
}

void acsChangeStrState(int id) {
	if (auto *p = acsScrD->GetInputField(id))
		p->change_state();
}

void acsSetStrState(int id, int state) {
	if (auto *p = acsScrD->GetInputField(id))
		p->set_state(state);
}

int acsGetStrState(int id) {
	const auto *p = acsScrD->GetInputField(id);
	return p && p->get_state();
}
