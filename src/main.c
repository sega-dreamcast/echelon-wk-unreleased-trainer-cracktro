/* main.c - Echelon trainer menu (Wayne Kerr, unreleased, January 2001)
 *
 * Dreamcast rebuild of the trainer menu Wayne Kerr made for Echelon and never
 * released, from the HTML5 version preserved on Flashtro: tunnel of wireframe
 * squares, copper bars, scroller, and "Happier Sundays" by Radix played by
 * dxm on the AICA.
 *
 * Up / down (pad or stick) move the cursor, A or left / right toggle
 * NOPE / YEAH (both added for the Dreamcast). START quits (it only counts
 * once it has been seen released, so holding it in the launcher does not quit
 * at once): back to dcload if it started the program, else to the BIOS menu.
 */

#include <kos.h>
#include <dc/fs_dcload.h>
#include "trainer.h"
#include "gfx_pvr.h"
#include "music.h"

KOS_INIT_FLAGS(INIT_IRQ | INIT_CONTROLLER | INIT_QUIET);

/* Buttons held on any controller (the analog stick counts as the pad). */
static uint32_t buttons_held(void) {
    maple_device_t *dev;
    uint32_t held = 0;
    int i;

    for(i = 0; (dev = maple_enum_type(i, MAPLE_FUNC_CONTROLLER)) != NULL; i++) {
        cont_state_t *st = (cont_state_t *)maple_dev_status(dev);

        if(!st)
            continue;
        held |= st->buttons;
        if(st->joyy < -64)
            held |= CONT_DPAD_UP;
        if(st->joyy > 64)
            held |= CONT_DPAD_DOWN;
        if(st->joyx < -64)
            held |= CONT_DPAD_LEFT;
        if(st->joyx > 64)
            held |= CONT_DPAD_RIGHT;
    }
    return held;
}

int main(int argc, char **argv) {
    uint32_t prev = 0;
    int armed = 0;

    (void)argc;
    (void)argv;

    if(gfx_init() < 0)
        return 1;
    trainer_init();
    music_start();      /* no music is not a reason to stop */

    for(;;) {
        uint32_t held = buttons_held(), pressed = held & ~prev;

        prev = held;
        if(!(held & CONT_START))
            armed = 1;
        else if(armed)
            break;

        if(pressed & CONT_DPAD_UP)
            trainer_move(-1);
        if(pressed & CONT_DPAD_DOWN)
            trainer_move(1);
        if(pressed & (CONT_A | CONT_DPAD_LEFT | CONT_DPAD_RIGHT))
            trainer_toggle();

        gfx_begin();
        trainer_frame();
        gfx_end();
    }

    music_stop();
    gfx_shutdown();
    vid_clear(0, 0, 0);

    while(buttons_held() & CONT_START)
        thd_pass();

    /* By default KOS returns to its caller. That is right for dcload, but on
       a disc the caller is the bootstrap (IP.BIN), which has nothing left to
       run: the screen stayed black. */
    if(!syscall_dcload_detected())
        arch_set_exit_path(ARCH_EXIT_MENU);
    return 0;
}
