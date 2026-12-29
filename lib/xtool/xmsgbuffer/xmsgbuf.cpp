
/* ---------------------------- INCLUDE SECTION ----------------------------- */

#include "xglobal.h"

/* ----------------------------- EXTERN SECTION ----------------------------- */
/* --------------------------- PROTOTYPE SECTION ---------------------------- */
/* --------------------------- DEFINITION SECTION --------------------------- */

XMessageBuffer *XMsgBuf = NULL;

void XMessageBuffer::put(SDL_Event *p) {
	//	std::cout<<"XMessageBuffer::put Size:"<<Size<<std::endl;
	if (Size < XMSG_BUFFER_SIZE) {
		table[LastIndex].store(*p);
		LastIndex++;
		if (LastIndex >= XMSG_BUFFER_SIZE)
			LastIndex = 0;
		Size++;
	} else
		ErrH.Abort("XMessageBuffer overflow...");
}

void XMessageBuffer::put_front(const SDL_Event &event) {
	if (Size >= XMSG_BUFFER_SIZE)
		ErrH.Abort("XMessageBuffer overflow...");
	FirstIndex = FirstIndex ? FirstIndex - 1 : XMSG_BUFFER_SIZE - 1;
	table[FirstIndex].store(event);
	++Size;
}

int XMessageBuffer::get(SDL_Event *p) {
	if (Size) {
		*p = table[FirstIndex].event;

		FirstIndex++;
		if (FirstIndex >= XMSG_BUFFER_SIZE)
			FirstIndex = 0;

		Size--;

		return 1;
	}
	return 0;
}

void XMessageBuffer::clear(void) {
	Size = 0;
	FirstIndex = LastIndex = 0;
}
