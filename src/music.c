/* music.c - XM playback with dxm 0.9 (Lars Olsson, 2001)
 *
 * dxm runs entirely on the AICA's ARM7: dxm/player.bin is loaded at the start
 * of sound RAM, the module (converted beforehand to dxm's format by
 * dxm/loader.c, assets/happy.dxm) at 0x10000. The two CPUs talk through the
 * XM_INFO structure at 0xb000 of sound RAM (dxm/dxm.h).
 *
 * This replaces dxm's own SH-4 side (control.c), which had its own G2 bus
 * accessors and a dxm_set_stereo() that wrote to the "play" field.
 */

#include <kos.h>
#include <dc/spu.h>
#include <dc/g2bus.h>
#include "music.h"

extern const uint8_t dxm_driver[], dxm_driver_end[];
extern const uint8_t dxm_module[], dxm_module_end[];

#define AICA_RAM        0xa0800000      /* sound RAM, as seen from the SH-4 */
#define AICA_CHANNELS   0xa0700000      /* 64 voices, 0x80 bytes each */

#define DRIVER_ADDR     0x00000000
#define MODULE_ADDR     0x00010000      /* XM_HEADER_ADDR in dxm.h */
#define XM_INFO_ADDR    0x0000b000

/* First fields of XM_INFO (written by the SH-4; "done" by the ARM). */
#define XM_STEREO       (AICA_RAM + XM_INFO_ADDR + 0)
#define XM_PLAY         (AICA_RAM + XM_INFO_ADDR + 4)
#define XM_DONE         (AICA_RAM + XM_INFO_ADDR + 12)

static int playing;

static void silence_voices(void) {
    int ch;

    for(ch = 0; ch < 64; ch++) {
        /* KYONEX with KYONB clear: key off, then volume to minimum. */
        g2_write_32(AICA_CHANNELS + ch * 0x80 + 0x00, 0x8000);
        g2_write_32(AICA_CHANNELS + ch * 0x80 + 0x28, 0xff00);
    }
}

int music_start(void) {
    size_t driver_size = (size_t)(dxm_driver_end - dxm_driver);
    size_t module_size = (size_t)(dxm_module_end - dxm_module);
    uint64_t deadline;

    if(MODULE_ADDR + module_size > 0x200000)
        return -1;

    spu_disable();                      /* ARM held in reset */
    silence_voices();
    spu_memset(0, 0, MODULE_ADDR);      /* driver, stack and XM_INFO */
    spu_memload(DRIVER_ADDR, (void *)dxm_driver, (driver_size + 3) & ~3);
    spu_memload(MODULE_ADDR, (void *)dxm_module, (module_size + 3) & ~3);
    spu_enable();                       /* ARM starts at 0: crt0.s */

    /* The driver sets "done" once its init_xm(0) has run. */
    deadline = timer_ms_gettime64() + 1000;
    while(g2_read_32(XM_DONE) == 0) {
        if(timer_ms_gettime64() > deadline) {
            music_stop();
            return -1;
        }
        thd_pass();
    }

    g2_write_32(XM_STEREO, 1);
    g2_write_32(XM_PLAY, 1);
    playing = 1;
    return 0;
}

void music_stop(void) {
    if(playing)
        g2_write_32(XM_PLAY, 0);
    spu_disable();
    silence_voices();
    playing = 0;
}
