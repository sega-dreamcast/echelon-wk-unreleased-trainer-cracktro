/* music.h - XM playback with dxm (Lars Olsson, 2001) on the AICA's ARM */

#ifndef MUSIC_H
#define MUSIC_H

int music_start(void);      /* loads the driver and the module, plays; < 0 on error */
void music_stop(void);      /* stops the ARM and silences every voice */

#endif
