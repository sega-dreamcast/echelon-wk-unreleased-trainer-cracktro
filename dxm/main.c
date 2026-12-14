/* main.c - main routines */

#include "types.h"
#include "dxm.h"

/* extern prototypes */
extern void hw_init(void);

/* prototypes */
void init_xm(uint32);
void play_xm(void);

static const char id[] __attribute__ ((section (".text"))) =
	"dxm $Id: main.c,v 1.1.1.1 2001/09/08 10:48:15 ejstans Exp $";


/* this should of course be in soundRAM */
static XM_INFO *xm_info = (XM_INFO *)XM_INFO_ADDR;

extern sint32 FIQ_div;		/* divisor for irq counter to get proper
				   tick rate */
extern volatile uint32 counter;	/* interrupt counter (bumped by the FIQ) */

/* keep gcc from complaining */
void
atexit()
{
}

/* main */
int
main()
{
	uint32 next;

	/* initialize voice channels */
	hw_init();

	/* initialize variables */
	init_xm(0);

	/* inform SH4 that initialization is done */
	xm_info->done = 1;

	/* main-loop */
	/* DreamAgain fix: dxm 0.9 tested (counter % FIQ_div) == 0, which calls
	   play_xm() again and again for as long as the counter stays on that
	   value (and FIQ_div can change in between). Play exactly one tick
	   every FIQ_div timer interrupts instead. */
	next = counter;
	while (1) {
		if ((sint32)(counter - next) >= 0) {
			next += FIQ_div;
			play_xm();
		}
	}

}
