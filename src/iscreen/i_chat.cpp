/* ---------------------------- INCLUDE SECTION ----------------------------- */

#include "../legacy/legacy_state.h"
#include "../global.h"
#include "../settings/text_encoding.h"

#include "../actint/actint.h"
#include "../actint/item_api.h"
#include "../network.h"
#include "controls.h"
#include "hfont.h"
#include "i_chat.h"
#include "i_str.h"
#include "iscreen.h"

#include "../network.h"

#ifndef _WIN32
#	include <arpa/inet.h> // ntohl() FIXME: remove
#endif

/* ----------------------------- EXTERN SECTION ----------------------------- */

extern XBuffer *iResBuf;


extern const char *iSTR_WORLD_NONE_CHAR;
extern const char *iSTR_WORLD_FOSTRAL_CHAR;
extern const char *iSTR_WORLD_GLORX_CHAR;
extern const char *iSTR_WORLD_NECROSS_CHAR;
extern const char *iSTR_WORLD_XPLO_CHAR;
extern const char *iSTR_WORLD_KHOX_CHAR;
extern const char *iSTR_WORLD_BOOZEENA_CHAR;
extern const char *iSTR_WORLD_WEEXOW_CHAR;
extern const char *iSTR_WORLD_HMOK_CHAR;
extern const char *iSTR_WORLD_THREALL_CHAR;
extern const char *iSTR_WORLD_ARK_A_ZNOY_CHAR;
extern const char *iSTR_COLOR_GREEN_CHAR;
extern const char *iSTR_COLOR_ORANGE_CHAR;
extern const char *iSTR_COLOR_BLUE_CHAR;
extern const char *iSTR_COLOR_YELLOW_CHAR;
extern const char *iSTR_COLOR_RED_CHAR;
extern const char *iSTR_COLOR_WHITE_CHAR;
extern const char *iSTR_COLOR_GRAY_CHAR;
extern const char *iSTR_COLOR_BLACK_CHAR;
extern const char *iSTR_COLOR_CAMOUFLAGE_CHAR;
extern const char *iSTR_COLOR_PATROL_CHAR;
extern const char *iSTR_MUTE_ALL;
extern const char *iSTR_CLEAR_LOG;
extern const char *iSTR_BACKGROUND;
extern const char *iSTR_LEAVE_CHAT;
extern const char *iSTR_All;
extern const char *iSTR_Yellow;
extern const char *iSTR_Orange;
extern const char *iSTR_Blue;
extern const char *iSTR_Green;
extern const char *iSTR_Red;
extern const char *iSTR_White;
extern const char *iSTR_Gray;
extern const char *iSTR_Black;
extern const char *iSTR_Camouflage;
extern const char *iSTR_Patrol;

extern aciFont **aScrFonts32;

/* --------------------------- PROTOTYPE SECTION ---------------------------- */

int iGetKeyName(int vkey, int shift, int lng_flag);

void aOutText32(int x, int y, int color, void *text, int font, int hspace, int vspace);
int aTextWidth32(void *text, int font, int hspace);
int aTextHeight32(void *text, int font, int vspace);

void iChatInit(void);
void iChatQuant(int flush = 0);
void iChatFinit(void);
void iChatKeyQuant(SDL_Event *k);
void iChatMouseQuant(int x, int y, int bt);

void iInitChatButtons(void);
void iInitChatScreen(void);

void iChatInputChar(SDL_Event *code);
void iChatInputChar(const char *input_char);
void iChatInputFlush(void);
void iChatInputBack(void);
void iChatInputEditing(SDL_Event *code);
void iChatInputDrawCursor(void);

void iChatMouseHandler(iChatButton *bt, int bt_id);
void iChatClearButtons(void);
void iChatClearLog(void);

iChatButton *iGetChatButton(int id);
iChatButton *iGetChatPlayerButton(int id);

void put_map(int x, int y, int sx, int sy);

int getCharGroup(char chr);
/* --------------------------- DEFINITION SECTION --------------------------- */

#define ICS_INPUT_TIMER 10
#define ICS_INPUT_MAX_LENGTH 200

// Button IDs...
#define ICS_UP_BUTTON 0x01
#define ICS_DN_BUTTON 0x02

#define ICS_ALL_BUTTON 0x03
#define ICS_GREEN_BUTTON 0x04
#define ICS_ORANGE_BUTTON 0x05
#define ICS_BLUE_BUTTON 0x06
#define ICS_YELLOW_BUTTON 0x07

#define ICS_MUTE_BUTTON 0x08
#define ICS_CLEAR_BUTTON 0x09

#define ICS_PLAYER1_BUTTON 0x0A
#define ICS_PLAYER2_BUTTON 0x0B
#define ICS_PLAYER3_BUTTON 0x0C
#define ICS_PLAYER4_BUTTON 0x0D
#define ICS_PLAYER5_BUTTON 0x0E

#define ICS_EXIT_BUTTON 0x0F

#define ICS_BACK_BUTTON 0x10

#define ICS_RED_BUTTON 0x11
#define ICS_WHITE_BUTTON 0x12
#define ICS_GRAY_BUTTON 0x13
#define ICS_BLACK_BUTTON 0x14
#define ICS_CAMOUFLAGE_BUTTON 0x15
#define ICS_PATROL_BUTTON 0x16

// Chat Screen Colors...
const int ICS_FON_COLOR = 184;
const int ICS_BORDER_COLOR = 184;

const int ICS_STRING_COL0 = 227 + (3 << 16);
const int ICS_STRING_COL1 = 88 + (1 << 16);

const int ICS_iFON_COLOR = 80;
const int ICS_iBORDER_COLOR = 80;

const int ICS_iSTRING_COL0 = 2 + (3 << 16);
const int ICS_iSTRING_COL1 = 144 + (1 << 16);

// Chat Screen Coordinates...
#define ICS_DELTA 10

#define ICS_HISTORY_SIZE_X 450
#define ICS_HISTORY_SIZE_Y 320

#define ICS_BUTTON_SIZE_X 170
#define ICS_BUTTON_SIZE_Y 20

static XList *iChatButtons = NULL;
static iChatHistoryScreen *iChatHistory = NULL;
static iChatInputField *iChatInput = NULL;






static iChatInputField iChatInputPrev;

static bool iChatReady(void) {
	return vangers::legacy::chat_on() && iChatInput && iChatInput->XConv && iChatHistory && iChatButtons;
}

static void iChatNormalizeInput(void) {
	if (!iChatInput)
		return;

	if ((iChatInput->string).empty())
		iChatInput->string = ">";
	else if ((iChatInput->string)[0] != '>')
		(iChatInput->string).insert((iChatInput->string).begin(), '>');

	const int length = (int)((iChatInput->string).length());
	iChatInput->cursorPosition = std::min(std::max(iChatInput->cursorPosition, 1), length);
	iChatInput->selectionPosition = std::min(std::max(iChatInput->selectionPosition, 1), length);
	iChatInput->leftDrawPosition = std::min(std::max(iChatInput->leftDrawPosition, 1), length);
	iChatInput->rightDrawPosition =
		std::min(std::max(iChatInput->rightDrawPosition, iChatInput->leftDrawPosition), length);

	if (!iChatInput->XConv)
		return;

	if (iChatInput->cursorPosition < iChatInput->leftDrawPosition) {
		iChatInput->leftDrawPosition = iChatInput->cursorPosition;
		iChatInput->rightDrawPosition =
			iChatInput->getRightDrawPositionByLeft(iChatInput->leftDrawPosition);
	} else if (iChatInput->cursorPosition > iChatInput->rightDrawPosition) {
		iChatInput->rightDrawPosition = iChatInput->cursorPosition;
		iChatInput->leftDrawPosition =
			iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
	}

	iChatInput->leftDrawPosition = std::min(std::max(iChatInput->leftDrawPosition, 1), length);
	iChatInput->rightDrawPosition =
		std::min(std::max(iChatInput->rightDrawPosition, iChatInput->leftDrawPosition), length);
}

static int aciChatColors0[10] = {(214 | (2 << 16)),
	(230 | (2 << 16)),
	(244 | (2 << 16)),
	(150 | (2 << 16)),
	(177 | (2 << 16)),
	(6 | (2 << 16)),
	(6 | (2 << 16)),
	(6 | (2 << 16)),
	(214 | (2 << 16)),
	(244 | (2 << 16))};

static int aciChatColors1[10] = {(244 | (2 << 16)),
	(134 | (2 << 16)),
	(150 | (2 << 16)),
	(176 | (2 << 16)),
	(196 | (2 << 16)),
	(230 | (2 << 16)),
	(230 | (2 << 16)),
	(230 | (2 << 16)),
	(244 | (2 << 16)),
	(150 | (2 << 16))};

int selectionColorI = (244 | (2 << 16)); // aciChatColors0[2] blue color for selection
int selectionColor = (150 | (2 << 16));	 // aciChatColors1[2]

int cursorColorI = (6 | (2 << 16));	 // aciChatColors0[5] white color for cursor
int cursorColor = (230 | (2 << 16)); // aciChatColors1[5]
int cursorWidth = 2;

int counterColorI = 2 + (3 << 16);	// ICS_iSTRING_COL0 gray color for counter
int counterColor = 227 + (3 << 16); // ICS_STRING_COL0

int scrollBgColorI = 2 + (3 << 16);	 // ICS_iSTRING_COL0 gray color for scroll background
int scrollBgColor = 227 + (3 << 16); // ICS_STRING_COL0
int scrollColorI = (6 | (2 << 16));	 // aciChatColors0[5] white color for scroll
int scrollColor = (230 | (2 << 16)); // aciChatColors1[5]
int scrollSizeX = 5;

static const char *iChatWorlds[] = {iSTR_WORLD_NONE_CHAR,
	iSTR_WORLD_FOSTRAL_CHAR,
	iSTR_WORLD_GLORX_CHAR,
	iSTR_WORLD_NECROSS_CHAR,
	iSTR_WORLD_XPLO_CHAR,
	iSTR_WORLD_KHOX_CHAR,
	iSTR_WORLD_BOOZEENA_CHAR,
	iSTR_WORLD_WEEXOW_CHAR,
	iSTR_WORLD_HMOK_CHAR,
	iSTR_WORLD_THREALL_CHAR,
	iSTR_WORLD_ARK_A_ZNOY_CHAR};

static const char *iChatColors[] = {iSTR_COLOR_GREEN_CHAR,
	iSTR_COLOR_ORANGE_CHAR,
	iSTR_COLOR_BLUE_CHAR,
	iSTR_COLOR_YELLOW_CHAR,
	iSTR_COLOR_RED_CHAR,
	iSTR_COLOR_WHITE_CHAR,
	iSTR_COLOR_GRAY_CHAR,
	iSTR_COLOR_BLACK_CHAR,
	iSTR_COLOR_CAMOUFLAGE_CHAR,
	iSTR_COLOR_PATROL_CHAR};

iChatScreenObject::iChatScreenObject(void) {
	ID = 0;
	type = ICS_STRING;
	flags = 0;

	font = 0;

	PosX = PosY = 0;
	SizeX = SizeY = 0;
	fonColor = borderColor = 0;
}

void iChatScreenObject::redraw(void) {
	if (vangers::legacy::chat_back_log())
		XGR_Rectangle(PosX, PosY, SizeX, SizeY, borderColor, fonColor, XGR_FILLED);
	else
		XGR_Rectangle(PosX, PosY, SizeX, SizeY, borderColor, fonColor, XGR_OUTLINED);
}

void iChatScreenObject::flush(void) {
	XGR_Flush(PosX, PosY, SizeX, SizeY);
}

iChatInputField::iChatInputField(void) {
	string = std::string();

	XConv = new XBuffer(256);

	if (!vangers::legacy::screen_chat())
		color = ICS_STRING_COL1;
	else
		color = ICS_iSTRING_COL1;

	cursorPosition = 0;
	selectionPosition = 0;
	leftDrawPosition = 0;
	rightDrawPosition = 0;
}

void iChatInputField::redraw(void) {
	iChatScreenObject::redraw();

	this->selectionRedraw();
	this->counterRedraw();

	XConv->init();
	*XConv < CurPlayerName <
		(char *)((">" + string.substr(leftDrawPosition, rightDrawPosition - leftDrawPosition))
				.c_str());

	aOutText32(PosX, PosY, color, XConv->address(), font, 1, 0);
}

void iChatInputField::selectionRedraw(void) {
	int color;
	if (vangers::legacy::screen_chat()) {
		color = selectionColorI;
	} else {
		color = selectionColor;
	}

	int leftSelectionPosition = std::min(
		std::max(std::min(cursorPosition, selectionPosition), leftDrawPosition), rightDrawPosition
	);
	int rightSelectionPosition = std::min(
		std::max(std::max(cursorPosition, selectionPosition), leftDrawPosition), rightDrawPosition
	);

	XConv->init();
	*XConv < CurPlayerName <
		(char *)((">" + string.substr(leftDrawPosition, leftSelectionPosition - leftDrawPosition))
				.c_str());
	int left_x = aTextWidth32(XConv->address(), font, 1);

	XConv->init();
	*XConv < CurPlayerName <
		(char *)((">" + string.substr(leftDrawPosition, rightSelectionPosition - leftDrawPosition))
				.c_str());
	int right_x = aTextWidth32(XConv->address(), font, 1);

	XGR_Rectangle(PosX + left_x, PosY, right_x - left_x, SizeY, color, color, XGR_FILLED);
}

void iChatInputField::counterRedraw(void) {
	int color;
	if (vangers::legacy::screen_chat()) {
		color = counterColorI;
	} else {
		color = counterColor;
	}

	XConv->init();
	*XConv < (char *)((std::to_string(ICS_INPUT_MAX_LENGTH)).c_str());
	int x = aTextWidth32(XConv->address(), font, 1);

	XConv->init();
	*XConv < (char *)((std::to_string(ICS_INPUT_MAX_LENGTH - (string.length() - 1))).c_str());

	XGR_Rectangle(PosX - x - 10, PosY, x + 10, SizeY, fonColor, fonColor, XGR_FILLED);
	aOutText32(PosX - x - 10, PosY, color, XConv->address(), font, 1, 0);
}

int iChatInputField::getLeftDrawPositionByRight(int rightPosition) {
	rightPosition = std::min((int)(string.length()), rightPosition);

	int leftPosition = rightPosition - 1;
	while (leftPosition >= 1) {
		XConv->init();
		*XConv < CurPlayerName <
			(char *)((">" + string.substr(leftPosition, rightPosition - leftPosition)).c_str());

		if (aTextWidth32(XConv->address(), font, 1) > SizeX - 10) {
			break;
		}

		leftPosition -= 1;
	}

	return leftPosition + 1;
}

int iChatInputField::getRightDrawPositionByLeft(int leftPosition) {
	leftPosition = std::max(1, leftPosition);

	int rightPosition = leftPosition + 1;
	while (rightPosition <= (int)(string.length())) {
		XConv->init();
		*XConv < CurPlayerName <
			(char *)((">" + string.substr(leftPosition, rightPosition - leftPosition)).c_str());

		if (aTextWidth32(XConv->address(), font, 1) > SizeX - 10) {
			break;
		}

		rightPosition += 1;
	}

	return rightPosition - 1;
}

iChatHistoryScreen::iChatHistoryScreen(void) {
	position = 0;
}

void iChatHistoryScreen::redraw(void) {
	iChatScreenObject::redraw();

	this->redrawScroll();

	int y = 0;

	for (int i = position; i < std::min((int)(data.size()), position + ICS_HISTORY_MAX_MESSAGES);
		i++) {
		if (data[i].text.length()) {
			aOutText32(PosX, PosY + y, data[i].color, (char *)(data[i].text.c_str()), font, 1, 0);
		}
		y += aTextHeight32((char *)(data[i].text.c_str()), font, 0) + 2;
	}
}

void iChatHistoryScreen::redrawScroll(void) {
	int bgColor, color;
	if (vangers::legacy::screen_chat()) {
		bgColor = scrollBgColorI;
		color = scrollColorI;
	} else {
		bgColor = scrollBgColor;
		color = scrollColor;
	}

	int dataSize = (int)(data.size());
	int messages_num = std::max(ICS_HISTORY_MAX_MESSAGES, dataSize);
	int maxPosition = std::max(0, dataSize - ICS_HISTORY_MAX_MESSAGES);
	int safePosition = std::max(0, std::min(position, maxPosition));
	float percent = (float)safePosition / messages_num;
	float percentSizeY = (float)ICS_HISTORY_MAX_MESSAGES / messages_num;

	XGR_Rectangle(PosX + SizeX, PosY, scrollSizeX, SizeY, bgColor, bgColor, XGR_FILLED);
	XGR_Rectangle(
		PosX + SizeX,
		PosY + round(percent * SizeY),
		scrollSizeX,
		round(percentSizeY * SizeY),
		color,
		color,
		XGR_FILLED
	);
}

iChatButton::iChatButton(int num_state) {
	CurState = 0;
	NumState = num_state;
	StateColors = new int[NumState];

	extData = 0;

	string = new char[ISC_MAX_STRING_LEN];
	memset(string, 0, ISC_MAX_STRING_LEN);
}

iChatButton::~iChatButton(void) {
	delete[] StateColors;
	delete[] string;
}

void iChatButton::redraw(void) {
	int dx, dy;
	iChatScreenObject::redraw();
	dx = (SizeX - aTextWidth32(string, font, 1)) / 2;
	dy = (SizeY - aTextHeight32(string, font, 0)) / 2;

	aOutText32(PosX + dx, PosY + dy, StateColors[CurState], string, font, 1, 0);
}

void iChatScreenObject::init(int x, int y, int sx, int sy, int col1, int col2) {
	PosX = x;
	PosY = y;

	SizeX = sx;
	SizeY = sy;

	fonColor = col1;
	borderColor = col2;
}

void iChatInit(void) {
	int x, y, sx, sy, bsx, col0, col1, bcol;
	iChatButton *p;

	sx = ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X;
	sy = ICS_HISTORY_SIZE_Y + ICS_DELTA * 2 + ICS_BUTTON_SIZE_Y * 2;

	//	  bsx = (sx - ICS_DELTA * 2) / 3;
	bsx = (ICS_HISTORY_SIZE_X - ICS_DELTA * 2) / 3;

	x = (XGR_MAXX - sx) / 2;
	y = (XGR_MAXY - sy) / 2;

	if (!vangers::legacy::screen_chat())
		bcol = ICS_BORDER_COLOR;
	else {
		y -= 30;
		x -= (XGR_MAXX - 800) / 2;
		y -= (XGR_MAXY - 600) / 2;
		bcol = ICS_iBORDER_COLOR;
	}

	iChatButtons = new XList;

	iChatHistory = new iChatHistoryScreen;
	iChatHistory->init(
		x,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 1,
		ICS_HISTORY_SIZE_X,
		ICS_HISTORY_SIZE_Y,
		bcol,
		bcol
	);
	iChatHistory->position = std::max(0, message_dispatcher.ListSize - ICS_HISTORY_MAX_MESSAGES);

	iChatInput = new iChatInputField;
	iChatInput->init(
		x,
		y + ICS_HISTORY_SIZE_Y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 1,
		ICS_HISTORY_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	iChatInput->string = ">";
	iChatInput->cursorPosition = 1;
	iChatInput->selectionPosition = 1;
	iChatInput->leftDrawPosition = 1;
	iChatInput->rightDrawPosition = 1;
	iChatInputPrev = *iChatInput;

	p = new iChatButton(2);
	p->init(x, y, bsx, ICS_BUTTON_SIZE_Y, bcol, bcol);
	p->ID = ICS_MUTE_BUTTON;
	p->set_string(iSTR_MUTE_ALL);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p->CurState = vangers::legacy::chat_mute();

	p = new iChatButton(1);
	p->init(x + bsx + ICS_DELTA, y, bsx, ICS_BUTTON_SIZE_Y, bcol, bcol);
	p->ID = ICS_CLEAR_BUTTON;
	p->set_string(iSTR_CLEAR_LOG);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	iChatButtons->AddElement((XListElement *)p);

	vangers::legacy::chat_back_log() = 1;
	if (!vangers::legacy::screen_chat()) {
		p = new iChatButton(2);
		p->init(x + (bsx + ICS_DELTA) * 3, y, ICS_BUTTON_SIZE_X, ICS_BUTTON_SIZE_Y, bcol, bcol);
		p->ID = ICS_BACK_BUTTON;
		p->set_string(iSTR_BACKGROUND);
		if (!vangers::legacy::screen_chat()) {
			col0 = ICS_STRING_COL0;
			col1 = ICS_STRING_COL1;
		} else {
			col0 = ICS_iSTRING_COL0;
			col1 = ICS_iSTRING_COL1;
		}
		p->set_color(0, col0);
		p->set_color(1, col1);
		p->CurState = 1;
		iChatButtons->AddElement((XListElement *)p);
	}
	//	  else {
	//		  iChatBackLog = 0;
	//	  }

	if (!vangers::legacy::screen_chat()) {
		p = new iChatButton(1);
		p->init(x + bsx * 2 + ICS_DELTA * 2, y, bsx, ICS_BUTTON_SIZE_Y, bcol, bcol);
		p->ID = ICS_EXIT_BUTTON;
		p->set_string(iSTR_LEAVE_CHAT);
		col0 = ICS_STRING_COL0;
		p->set_color(0, col0);
		iChatButtons->AddElement((XListElement *)p);
	}

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 1,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_ALL_BUTTON;
	p->set_string(iSTR_All);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 2,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_YELLOW_BUTTON;
	p->set_string(iSTR_Yellow);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 3,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_ORANGE_BUTTON;
	p->set_string(iSTR_Orange);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 4,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_BLUE_BUTTON;
	p->set_string(iSTR_Blue);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 5,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_GREEN_BUTTON;
	p->set_string(iSTR_Green);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 6,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_RED_BUTTON;
	p->set_string(iSTR_Red);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 2 + 1,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 2,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_WHITE_BUTTON;
	p->set_string(iSTR_White);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 2 + 1,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 3,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_GRAY_BUTTON;
	p->set_string(iSTR_Gray);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 2 + 1,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 4,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_BLACK_BUTTON;
	p->set_string(iSTR_Black);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 2 + 1,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 5,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_CAMOUFLAGE_BUTTON;
	p->set_string(iSTR_Camouflage);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 2 + 1,
		y + ICS_DELTA + (ICS_BUTTON_SIZE_Y + ICS_DELTA / 5) * 6,
		ICS_BUTTON_SIZE_X / 2 - 1,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PATROL_BUTTON;
	p->set_string(iSTR_Patrol);
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 4,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 6,
		ICS_BUTTON_SIZE_X / 2,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_UP_BUTTON;
	p->set_string("\x1E");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 7,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PLAYER1_BUTTON;
	p->set_string("123456789012345 (F/B)");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 8,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PLAYER2_BUTTON;
	p->set_string("123456789012345 (F/B)");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 9,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PLAYER3_BUTTON;
	p->set_string("123456789012345 (F/B)");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 10,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PLAYER4_BUTTON;
	p->set_string("123456789012345 (F/B)");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 11,
		ICS_BUTTON_SIZE_X,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_PLAYER5_BUTTON;
	p->set_string("123456789012345 (F/B)");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	p = new iChatButton(2);
	p->init(
		x + ICS_HISTORY_SIZE_X + ICS_DELTA + ICS_BUTTON_SIZE_X / 4,
		y + (ICS_BUTTON_SIZE_Y + ICS_DELTA) * 12,
		ICS_BUTTON_SIZE_X / 2,
		ICS_BUTTON_SIZE_Y,
		bcol,
		bcol
	);
	p->ID = ICS_DN_BUTTON;
	p->set_string("\x1F");
	if (!vangers::legacy::screen_chat()) {
		col0 = ICS_STRING_COL0;
		col1 = ICS_STRING_COL1;
	} else {
		col0 = ICS_iSTRING_COL0;
		col1 = ICS_iSTRING_COL1;
	}
	p->set_color(0, col0);
	p->set_color(1, col1);
	iChatButtons->AddElement((XListElement *)p);

	vangers::legacy::chat_exit() = 0;
	vangers::legacy::chat_on() = 1;
	vangers::legacy::keyboard_locked() = 1;

	XGR_MouseShow();

	iInitChatScreen();
	if (!SDL_StartTextInput(XGR_Obj.get_window()))
		ErrH.Abort(SDL_GetError(), XERR_USER, 0);
}

void iChatQuant(int flush) {
	iChatButton *p;
	if (!vangers::legacy::chat_on())
		return;
	if (!iChatReady())
		return;

	//	  if(iScreenChat) put_map(iScreenOffs,0,XGR_MAXX,XGR_MAXY);

	iInitChatScreen();
	p = (iChatButton *)iChatButtons->fPtr;
	while (p) {
		if (!(p->flags & ICS_HIDDEN_OBJECT))
			p->redraw();
		p = (iChatButton *)p->next;
	}

	iChatInput->redraw();
	iChatHistory->redraw();

	vangers::legacy::chat_cursor_timer()++;
	if (vangers::legacy::chat_cursor_timer() >= ICS_INPUT_TIMER) {
		vangers::legacy::chat_cursor_timer() = 0;
		vangers::legacy::chat_cursor_flag() = !vangers::legacy::chat_cursor_flag();
	}
	if (vangers::legacy::chat_cursor_flag()) {
		iChatInputDrawCursor();
	}

	if (flush) {
		p = (iChatButton *)iChatButtons->fPtr;
		while (p) {
			if (!(p->flags & ICS_HIDDEN_OBJECT))
				p->flush();
			p = (iChatButton *)p->next;
		}
		iChatInput->flush();
		iChatHistory->flush();
	}
}

void iChatFinit(void) {
	iChatButton *p, *p1;

	if (!vangers::legacy::chat_on() && !iChatButtons && !iChatHistory && !iChatInput)
		return;

	if (iChatButtons) {
		p = (iChatButton *)iChatButtons->fPtr;
		while (p) {
			p1 = (iChatButton *)p->next;
			delete p;
			p = p1;
		}
		delete iChatButtons;
	}

	if (iChatHistory)
		delete iChatHistory;

	if (iChatInput)
		delete iChatInput;

	vangers::legacy::chat_on() = vangers::legacy::screen_chat() = 0;
	vangers::legacy::chat_exit() = 0;
	vangers::legacy::keyboard_locked() = 0;

	iChatHistory = NULL;
	iChatInput = NULL;
	iChatButtons = NULL;
	SDL_StopTextInput(XGR_Obj.get_window());
}

void iChatKeyQuant(SDL_Event *k) {
	if (!k || !iChatReady()) {
		return;
	}

	iChatInputChar(k);
	iChatInputEditing(k);

	if (k->type != SDL_EVENT_KEY_DOWN) {
		return;
	}

	if (iCheckKeyID(iKEY_CHAT, k->key.scancode)) {
		vangers::legacy::chat_exit() = 1;
		return;
	}

	switch (k->key.scancode) {
	case SDL_SCANCODE_ESCAPE:
		vangers::legacy::chat_exit() = 1;
		break;
	case SDL_SCANCODE_RETURN:
		iChatInputFlush();
		break;
	case SDL_SCANCODE_BACKSPACE:
		iChatInputBack();
		break;
	default:
		break;
	}
}

void iChatMouseQuant(int x, int y, int bt) {
	if (!iChatReady())
		return;

	iChatButton *p = (iChatButton *)iChatButtons->fPtr;
	while (p) {
		if (p->check_xy(x, y))
			iChatMouseHandler(p, bt);
		p = (iChatButton *)p->next;
	}
}

void iChatMouseHandler(iChatButton *bt, int bt_id) {
	switch (bt->ID) {
	case ICS_EXIT_BUTTON:
		vangers::legacy::chat_exit() = 1;
		break;
	case ICS_UP_BUTTON:
		if (vangers::legacy::chat_skip())
			vangers::legacy::chat_skip()--;
		break;
	case ICS_DN_BUTTON:
		if (vangers::legacy::chat_skip() < vangers::legacy::players_list().size() - 5)
			vangers::legacy::chat_skip()++;
		break;

	case ICS_ALL_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_ALL;
		vangers::legacy::chat_filter_id() = 0;
		break;
	case ICS_YELLOW_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_YELLOW;
		break;
	case ICS_ORANGE_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_ORANGE;
		break;
	case ICS_BLUE_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_BLUE;
		break;
	case ICS_GREEN_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_GREEN;
		break;
	case ICS_RED_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_RED;
		break;
	case ICS_WHITE_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_WHITE;
		break;
	case ICS_GRAY_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_GRAY;
		break;
	case ICS_BLACK_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_BLACK;
		break;
	case ICS_CAMOUFLAGE_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_CAMOUFLAGE;
		break;
	case ICS_PATROL_BUTTON:
		iChatClearButtons();
		bt->CurState = 1;
		vangers::legacy::chat_filter() = MESSAGE_FOR_TEAM;
		vangers::legacy::chat_filter_id() = TEAM_PATROL;
		break;

	case ICS_MUTE_BUTTON:
		bt->CurState ^= 1;
		vangers::legacy::chat_mute() = bt->CurState;
		break;
	case ICS_BACK_BUTTON:
		bt->CurState ^= 1;
		vangers::legacy::chat_back_log() = bt->CurState;
		break;
	case ICS_CLEAR_BUTTON:
		iChatClearLog();
		break;
	case ICS_PLAYER1_BUTTON:
	case ICS_PLAYER2_BUTTON:
	case ICS_PLAYER3_BUTTON:
	case ICS_PLAYER4_BUTTON:
	case ICS_PLAYER5_BUTTON:
		if (!(bt->flags & ICS_HIDDEN_OBJECT)) {
			iChatClearButtons();
			bt->CurState = 1;
			vangers::legacy::chat_filter() = MESSAGE_FOR_PLAYER;
			vangers::legacy::chat_filter_id() = bt->extData;
		}
		break;
	}
}

void iChatClearButtons(void) {
	iChatButton *p = (iChatButton *)iChatButtons->fPtr;
	while (p) {
		switch (p->ID) {
		case ICS_ALL_BUTTON:
		case ICS_YELLOW_BUTTON:
		case ICS_ORANGE_BUTTON:
		case ICS_BLUE_BUTTON:
		case ICS_GREEN_BUTTON:
		case ICS_RED_BUTTON:
		case ICS_WHITE_BUTTON:
		case ICS_GRAY_BUTTON:
		case ICS_BLACK_BUTTON:
		case ICS_CAMOUFLAGE_BUTTON:
		case ICS_PATROL_BUTTON:
		case ICS_PLAYER1_BUTTON:
		case ICS_PLAYER2_BUTTON:
		case ICS_PLAYER3_BUTTON:
		case ICS_PLAYER4_BUTTON:
		case ICS_PLAYER5_BUTTON:
			p->CurState = 0;
			break;
		}
		p = (iChatButton *)p->next;
	}
}

iChatButton *iGetChatPlayerButton(int id) {
	iChatButton *p = (iChatButton *)iChatButtons->fPtr;
	while (p) {
		switch (p->ID) {
		case ICS_ALL_BUTTON:
		case ICS_YELLOW_BUTTON:
		case ICS_ORANGE_BUTTON:
		case ICS_BLUE_BUTTON:
		case ICS_GREEN_BUTTON:
		case ICS_RED_BUTTON:
		case ICS_WHITE_BUTTON:
		case ICS_GRAY_BUTTON:
		case ICS_BLACK_BUTTON:
		case ICS_CAMOUFLAGE_BUTTON:
		case ICS_PATROL_BUTTON:
		case ICS_PLAYER1_BUTTON:
		case ICS_PLAYER2_BUTTON:
		case ICS_PLAYER3_BUTTON:
		case ICS_PLAYER4_BUTTON:
		case ICS_PLAYER5_BUTTON:
			if (p->extData == id)
				return p;
			break;
		}
		p = (iChatButton *)p->next;
	}
	return 0;
}

void iChatInputDrawCursor(void) {
	if (!iChatReady())
		return;
	iChatNormalizeInput();

	int color;
	if (vangers::legacy::screen_chat()) {
		color = cursorColorI;
	} else {
		color = cursorColor;
	}

	int cursorPosition = std::min(
		iChatInput->rightDrawPosition,
		std::max(iChatInput->leftDrawPosition, iChatInput->cursorPosition)
	);

	iChatInput->XConv->init();
	*iChatInput->XConv < CurPlayerName <
		(char *)((
			">" +
			(iChatInput->string)
				.substr(iChatInput->leftDrawPosition, cursorPosition - iChatInput->leftDrawPosition)
		)
				.c_str());
	int x = aTextWidth32(iChatInput->XConv->address(), iChatInput->font, 1);

	XGR_Rectangle(
		iChatInput->PosX + x - cursorWidth / 2,
		iChatInput->PosY,
		cursorWidth,
		iChatInput->SizeY,
		color,
		color,
		XGR_FILLED
	);
}

void iChatInputChar(const char *input_char) {
	if (!iChatReady() || !input_char || !input_char[0])
		return;
	iChatNormalizeInput();

	unsigned char chr;

	aciFont *hfnt = aScrFonts32[iChatInput->font];

	const std::string encoded = vangers::settings::utf8_to_cp866(input_char);
	if (encoded.empty())
		return;
	chr = static_cast<unsigned char>(encoded.front());

	if (hfnt && chr < hfnt->Size) {
		int leftSelectionPosition =
			std::min(iChatInput->cursorPosition, iChatInput->selectionPosition);
		int rightSelectionPosition =
			std::max(iChatInput->cursorPosition, iChatInput->selectionPosition);

		std::string new_string = (iChatInput->string).substr(0, leftSelectionPosition);
		new_string.push_back(chr);
		new_string += (iChatInput->string).substr(rightSelectionPosition);

		// length without string[0] = '>'
		if (new_string.length() - 1 > ICS_INPUT_MAX_LENGTH) {
			return;
		}

		vangers::legacy::chat_cursor_flag() = true;
		vangers::legacy::chat_cursor_timer() = 0;

		iChatInputPrev = *iChatInput;

		iChatInput->string = new_string;
		iChatInput->rightDrawPosition = std::max(
			std::min(iChatInput->rightDrawPosition, (int)((iChatInput->string).length())),
			iChatInput->cursorPosition + 1
		);
		iChatInput->leftDrawPosition =
			iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
		iChatInput->cursorPosition = leftSelectionPosition + 1;
		iChatInput->selectionPosition = iChatInput->cursorPosition;
		iChatNormalizeInput();
	}
}

void iChatInputChar(SDL_Event *event) {
	if (event && iChatReady() && event->type == SDL_EVENT_TEXT_INPUT) {
		iChatInputChar(event->text.text);
	}
}

void iChatInputFlush(void) {
	if (!iChatReady())
		return;
	iChatNormalizeInput();

	vangers::legacy::chat_cursor_flag() = true;
	vangers::legacy::chat_cursor_timer() = 0;

	if ((iChatInput->string).length() > 1) {
		std::string string = iChatInput->string;

		int leftPosition = 1;
		for (int rightPosition = 2; rightPosition <= (int)(string.length()); rightPosition++) {
			iChatInput->XConv->init();
			*iChatInput->XConv < CurPlayerName <
				(char *)((": " + string.substr(leftPosition, rightPosition - leftPosition))
						.c_str());

			if (aTextWidth32(iChatInput->XConv->address(), iChatInput->font, 1) >
				iChatHistory->SizeX - 10) {
				message_dispatcher.send(
					(char *)(string.substr(leftPosition, rightPosition - leftPosition - 1).c_str()),
					vangers::legacy::chat_filter(),
					vangers::legacy::chat_filter_id()
				);
				leftPosition = rightPosition - 1;
			}
		}

		message_dispatcher.send(
			(char *)(string.substr(leftPosition).c_str()), vangers::legacy::chat_filter(), vangers::legacy::chat_filter_id()
		);
	}

	iChatInput->string = ">";
	iChatInput->cursorPosition = 1;
	iChatInput->selectionPosition = 1;
	iChatInput->rightDrawPosition = 1;
	iChatInput->leftDrawPosition = 1;

	iChatInputPrev = *iChatInput;

	// jump to the end of new history after sending message
	iChatHistory->position = std::max(0, message_dispatcher.ListSize - ICS_HISTORY_MAX_MESSAGES);
}

void iChatInputBack(void) {
	if (!iChatReady())
		return;
	iChatNormalizeInput();

	vangers::legacy::chat_cursor_flag() = true;
	vangers::legacy::chat_cursor_timer() = 0;

	int leftPosition = std::min(iChatInput->cursorPosition, iChatInput->selectionPosition);
	int rightPosition = std::max(iChatInput->cursorPosition, iChatInput->selectionPosition);

	if (leftPosition == rightPosition) {
		if (iChatInput->cursorPosition <= 1)
			return;
		leftPosition = iChatInput->cursorPosition - 1;
		rightPosition = iChatInput->cursorPosition;
	}

	leftPosition = std::max(leftPosition, 1);
	rightPosition =
		std::min(std::max(rightPosition, leftPosition), (int)((iChatInput->string).length()));
	if (leftPosition >= rightPosition)
		return;

	iChatInputPrev = *iChatInput;

	std::string new_string =
		(iChatInput->string).substr(0, leftPosition) + (iChatInput->string).substr(rightPosition);

	iChatInput->string = new_string;
	iChatInput->cursorPosition = leftPosition;
	iChatInput->selectionPosition = iChatInput->cursorPosition;
	if (iChatInput->cursorPosition <= iChatInput->leftDrawPosition) {
		iChatInput->leftDrawPosition =
			iChatInput->getLeftDrawPositionByRight(iChatInput->cursorPosition + 1);
		iChatInput->rightDrawPosition =
			iChatInput->getRightDrawPositionByLeft(iChatInput->leftDrawPosition);
	} else {
		iChatInput->rightDrawPosition =
			std::min(iChatInput->rightDrawPosition, (int)((iChatInput->string).length()));
		iChatInput->leftDrawPosition =
			iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
	}
	iChatNormalizeInput();
}

void iChatInputEditing(SDL_Event *event) {
	if (!event || !iChatReady())
		return;
	iChatNormalizeInput();

	if (event->type == SDL_EVENT_MOUSE_WHEEL) {
		const int x = XGR_MouseObj.PosX;
		const int y = XGR_MouseObj.PosY;

		iChatHistory->SizeX += scrollSizeX; // check history bounds with scroll
		if (iChatHistory->check_xy(x, y)) {
			if (event->wheel.y > 0) {
				iChatHistory->scrollUp();
			} else if (event->wheel.y < 0) {
				iChatHistory->scrollDown();
			}
		}
		iChatHistory->SizeX -= scrollSizeX;
	} else if (event->type == SDL_EVENT_KEY_DOWN) {
		SDL_Keycode keycode = event->key.key;
		SDL_Keymod keymod = event->key.mod;

		// because SDL doesn't know what numlock is
		if (!(keymod & SDL_KMOD_NUM)) {
			switch (keycode) {
			case SDLK_KP_2:
				keycode = SDLK_DOWN;
				break;
			case SDLK_KP_4:
				keycode = SDLK_LEFT;
				break;
			case SDLK_KP_6:
				keycode = SDLK_RIGHT;
				break;
			case SDLK_KP_8:
				keycode = SDLK_UP;
				break;
			}
		}

		if (keycode == SDLK_LEFT) {
			vangers::legacy::chat_cursor_flag() = true;
			vangers::legacy::chat_cursor_timer() = 0;

			int position = iChatInput->cursorPosition;

			if (keymod & SDL_KMOD_CTRL) {
				std::string string = iChatInput->string;
				int group = getCharGroup(string[position - 1]);

				while (position > 1 && getCharGroup(string[position - 1]) == group) {
					position -= 1;
				}
			} else if (!(keymod & SDL_KMOD_SHIFT) && position != iChatInput->selectionPosition) {
				position = std::min(position, iChatInput->selectionPosition);
			} else {
				position = std::max(1, position - 1);
			}

			iChatInput->cursorPosition = position;
			if (!(keymod & SDL_KMOD_SHIFT)) {
				iChatInput->selectionPosition = position;
			}

			iChatInput->leftDrawPosition = std::min(iChatInput->leftDrawPosition, position);
			iChatInput->rightDrawPosition =
				iChatInput->getRightDrawPositionByLeft(iChatInput->leftDrawPosition);
		} else if (keycode == SDLK_RIGHT) {
			vangers::legacy::chat_cursor_flag() = true;
			vangers::legacy::chat_cursor_timer() = 0;

			int position = iChatInput->cursorPosition;

			if (keymod & SDL_KMOD_CTRL) {
				std::string string = iChatInput->string;
				int group = getCharGroup(string[position]);

				while (position < (int)string.length() && getCharGroup(string[position]) == group) {
					position += 1;
				}
			} else if (!(keymod & SDL_KMOD_SHIFT) && position != iChatInput->selectionPosition) {
				position = std::max(position, iChatInput->selectionPosition);
			} else {
				position = std::min(position + 1, (int)((iChatInput->string).length()));
			}

			iChatInput->cursorPosition = position;
			if (!(keymod & SDL_KMOD_SHIFT)) {
				iChatInput->selectionPosition = position;
			}

			iChatInput->rightDrawPosition = std::max(iChatInput->rightDrawPosition, position);
			iChatInput->leftDrawPosition =
				iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
		} else if (keycode == SDLK_UP) {
			vangers::legacy::chat_cursor_flag() = true;
			vangers::legacy::chat_cursor_timer() = 0;

			if (iChatInput->cursorPosition == 1) {
				iChatHistory->scrollUp();
			}

			iChatInput->cursorPosition = 1;
			if (!(keymod & SDL_KMOD_SHIFT)) {
				iChatInput->selectionPosition = iChatInput->cursorPosition;
			}

			iChatInput->leftDrawPosition = 1;
			iChatInput->rightDrawPosition =
				iChatInput->getRightDrawPositionByLeft(iChatInput->leftDrawPosition);
		} else if (keycode == SDLK_DOWN) {
			vangers::legacy::chat_cursor_flag() = true;
			vangers::legacy::chat_cursor_timer() = 0;

			if (iChatInput->cursorPosition == (int)((iChatInput->string).length())) {
				iChatHistory->scrollDown();
			}

			iChatInput->cursorPosition = (iChatInput->string).length();
			if (!(keymod & SDL_KMOD_SHIFT)) {
				iChatInput->selectionPosition = iChatInput->cursorPosition;
			}

			iChatInput->rightDrawPosition = iChatInput->cursorPosition;
			iChatInput->leftDrawPosition =
				iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
		} else if (keycode == SDLK_A && (keymod & SDL_KMOD_CTRL)) {
			iChatInput->cursorPosition = (iChatInput->string).length();
			iChatInput->selectionPosition = 1;
			iChatInput->rightDrawPosition = iChatInput->cursorPosition;
			iChatInput->leftDrawPosition =
				iChatInput->getLeftDrawPositionByRight(iChatInput->rightDrawPosition);
		} else if (keycode == SDLK_V && (keymod & SDL_KMOD_CTRL) && SDL_HasClipboardText()) {
			iChatInputField prevBuf = *iChatInput;

			char *clipboard = SDL_GetClipboardText();
			if (clipboard) {
				for (size_t i = 0; i < strlen(clipboard); i++) {
					char chr[3] = {clipboard[i], 0, 0};
					if ((unsigned char)(chr[0]) >= 128 && clipboard[i + 1]) {
						chr[1] = clipboard[i + 1];
						i++;
					}

					if (chr[0] < 32 && chr[1] == 0)
						chr[0] = ' ';

					iChatInputChar(chr);
				}
				SDL_free(clipboard);
			}

			iChatInputPrev = prevBuf;
		} else if ((keycode == SDLK_C || keycode == SDLK_X) && (keymod & SDL_KMOD_CTRL)) {
			int leftSelectionPosition =
				std::min(iChatInput->cursorPosition, iChatInput->selectionPosition);
			int rightSelectionPosition =
				std::max(iChatInput->cursorPosition, iChatInput->selectionPosition);

			if (leftSelectionPosition == rightSelectionPosition) {
				return;
			}

			std::string copy_string =
				(iChatInput->string)
					.substr(leftSelectionPosition, rightSelectionPosition - leftSelectionPosition);
			const std::string new_string = vangers::settings::cp866_to_utf8(copy_string);

			SDL_SetClipboardText(new_string.c_str());

			if (keycode == SDLK_X) {
				iChatInputField prevBuf = *iChatInput;
				iChatInputBack();
				iChatInputPrev = prevBuf;
			}
		} else if (keycode == SDLK_Z && (keymod & SDL_KMOD_CTRL)) {
			iChatInputField prevBuf = *iChatInput;
			XBuffer *activeXConv = iChatInput->XConv;
			*iChatInput = iChatInputPrev;
			iChatInput->XConv = activeXConv;
			iChatNormalizeInput();
			iChatInputPrev = prevBuf;
		}
	}
}

// returns "group" of the char: 0 - space, 1 - symbol, 2 - letter/number
int getCharGroup(char chr) {
	if (chr == ' ') {
		return 0;
	} else {
		std::string symbols = "~`!@\"#$;%^:&?*()_-+=[{]}\\|/\'<>,.";

		for (size_t i = 0; i < symbols.length(); i++) {
			if (chr == symbols[i]) {
				return 1;
			}
		}

		return 2;
	}
}

void iInitChatScreen(void) {
	int teamFilterID = ICS_GREEN_BUTTON + vangers::legacy::chat_filter_id();
	iChatButton *p;
	MessageElement *el;

	iInitChatButtons();
	iChatClearButtons();

	if (vangers::legacy::chat_filter_id() > 3) {
		teamFilterID = teamFilterID + 9;
	}

	switch (vangers::legacy::chat_filter()) {
	case MESSAGE_FOR_ALL:
		p = iGetChatButton(ICS_ALL_BUTTON);
		p->CurState = 1;
		break;
	case MESSAGE_FOR_TEAM:
		p = iGetChatButton(teamFilterID);
		p->CurState = 1;
		break;
	case MESSAGE_FOR_PLAYER:
		if (!vangers::legacy::players_list().find(vangers::legacy::chat_filter_id())) {
			p = iGetChatButton(ICS_ALL_BUTTON);
			p->CurState = 1;
			vangers::legacy::chat_filter() = MESSAGE_FOR_ALL;
			vangers::legacy::chat_filter_id() = 0;
		}
		p = iGetChatPlayerButton(vangers::legacy::chat_filter_id());
		if (!p) {
			vangers::legacy::chat_skip() = 0;
			while (!p) {
				iInitChatButtons();
				p = iGetChatPlayerButton(vangers::legacy::chat_filter_id());
				if (!p)
					vangers::legacy::chat_skip()++;
			}
		}
		p->CurState = 1;
		break;
	}

	// jump to the end of new history if last position at the current history end
	if (iChatHistory->position + ICS_HISTORY_MAX_MESSAGES == (int)((iChatHistory->data).size())) {
		iChatHistory->position =
			std::max(0, message_dispatcher.ListSize - ICS_HISTORY_MAX_MESSAGES);
	}

	el = message_dispatcher.first();
	(iChatHistory->data).clear();
	if (!vangers::legacy::chat_mute()) {
		while (el) {
			iChatHistory->add_str(el->message, el->color);
			el = (MessageElement *)el->next;
		}
	}
	int maxPosition = std::max(0, (int)(iChatHistory->data.size()) - ICS_HISTORY_MAX_MESSAGES);
	iChatHistory->position = std::max(0, std::min(iChatHistory->position, maxPosition));
}

void iInitChatButtons(void) {
	int i;
	PlayerData *p = vangers::legacy::players_list().first();
	iChatButton *bt;

	if (!p)
		return;

	if (vangers::legacy::players_list().size() < 5) {
		vangers::legacy::chat_skip() = 0;
		bt = iGetChatButton(ICS_UP_BUTTON);
		bt->flags |= ICS_HIDDEN_OBJECT;
		bt = iGetChatButton(ICS_DN_BUTTON);
		bt->flags |= ICS_HIDDEN_OBJECT;
	} else {
		bt = iGetChatButton(ICS_UP_BUTTON);
		bt->flags &= ~ICS_HIDDEN_OBJECT;
		bt = iGetChatButton(ICS_DN_BUTTON);
		bt->flags &= ~ICS_HIDDEN_OBJECT;
	}

	for (i = 0; i < 5; i++) {
		bt = iGetChatButton(ICS_PLAYER1_BUTTON + i);
		bt->flags |= ICS_HIDDEN_OBJECT;
	}
	for (i = 0; i < vangers::legacy::chat_skip(); i++) {
		if (p) {
			p = (PlayerData *)p->next;
		} else {
			vangers::legacy::chat_skip() = 0;
			p = vangers::legacy::players_list().first();
		}
	}
	for (i = 0; i < 5; i++) {
		if (p->client_ID == vangers::legacy::global_station())
			p = (PlayerData *)p->next;
		if (!p)
			break;
		bt = iGetChatButton(ICS_PLAYER1_BUTTON + i);
		iResBuf->init();
		*iResBuf < p->name < " " < iChatWorlds[p->body.world + 1] < "/" <
			iChatColors[p->body.color];
		bt->set_string(iResBuf->address());
		bt->flags &= ~ICS_HIDDEN_OBJECT;
		bt->extData = p->client_ID;
		p = (PlayerData *)p->next;
		if (!p)
			break;
	}
}

iChatButton *iGetChatButton(int id) {
	iChatButton *p = (iChatButton *)iChatButtons->fPtr;
	while (p) {
		if (p->ID == id)
			return p;
		p = (iChatButton *)p->next;
	}
	return NULL;
}

void iChatClearLog(void) {
	MessageElement *p, *p1;
	p = message_dispatcher.first();
	while (p) {
		p1 = (MessageElement *)p->next;
		delete p;
		p = p1;
	}
	message_dispatcher.ClearList();

	(iChatHistory->data).clear();
	iChatHistory->position = 0;
}

void iChatHistoryScreen::add_str(char *str, int col) {
	int color = (vangers::legacy::screen_chat()) ? aciChatColors0[col] : aciChatColors1[col];
	data.push_back(Message(str, color));
}
