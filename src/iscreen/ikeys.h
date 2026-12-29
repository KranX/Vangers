#ifndef __IKEYS_H__
#define __IKEYS_H__
#include "xmsgbuf.h"

// #define _ISCREEN_GERMAN_

#define CUR_KEY_PRESSED 0x01
#define CUR_KEY_UNPRESSED 0x02

#undef SHIFT_PRESSED

const int MAX_SIZE = 500;

const int CTRL_PRESSED = 0x01;
const int SHIFT_PRESSED = 0x02;
const int KBD_ENABLE = 0x04;

struct KeyBuffer {
	XBufferedEvent *table;
	char *state_table;

	int size;
	int first_index;
	int last_index;
	int flag;

	int cur_state;

	void clear(void);
	void put(SDL_Event *key, int state);
	SDL_Event *get(void);

	KeyBuffer(void);
	~KeyBuffer(void);
	KeyBuffer(const KeyBuffer &) = delete;
	KeyBuffer &operator=(const KeyBuffer &) = delete;
};

void key(SDL_Event *);
void unpress_key(SDL_Event *);

void KBD_init(void);

// The UI consumes clicks on the next logic tick, possibly after release.
// A drag spans the held motion since the last tick, excluding button positions.
struct iScreenEvent;
struct iMouseButtonState {
	SDL_Point press{}, dragFrom{}, drag{};
	bool held = false;
	bool dragPending = false;
	iScreenEvent *sliderEvent = nullptr;

	void down(int x, int y);
	void up(int x, int y);
};

extern iMouseButtonState iLeftMouse, iRightMouse;
void iClearMouseEvents();
void iRecordMouseMovement(int flags, int x, int y);
SDL_Point iMousePositionFor(int code);
SDL_Point iSliderPositionFor(int code);

extern KeyBuffer *KeyBuf;
extern int KeyType;

#endif
