#ifndef VANGERS_XMSGBUF_H
#define VANGERS_XMSGBUF_H

#include <SDL3/SDL.h>
#include <string>

// SDL's text pointers expire at the next event pump. Both the platform
// queue and the game's keyboard queue may outlive that pump.
struct XBufferedEvent {
	SDL_Event event;
	std::string text;

	void store(const SDL_Event &source) {
		event = source;
		if (event.type == SDL_EVENT_TEXT_INPUT) {
			text = source.text.text ? source.text.text : "";
			event.text.text = text.c_str();
		} else if (event.type == SDL_EVENT_TEXT_EDITING) {
			text = source.edit.text ? source.edit.text : "";
			event.edit.text = text.c_str();
		}
	}
};

const int XMSG_BUFFER_SIZE = 4096;

struct XMessageBuffer {
	XBufferedEvent table[XMSG_BUFFER_SIZE];
	int Size = 0;
	int FirstIndex = 0;
	int LastIndex = 0;

	void clear(void);
	void put(SDL_Event *p);
	void put_front(const SDL_Event &event);
	int get(SDL_Event *p);
};

extern XMessageBuffer *XMsgBuf;

#endif
