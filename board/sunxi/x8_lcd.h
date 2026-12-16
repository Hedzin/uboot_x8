/* SPDX-License-Identifier: GPL-2.0+ */
#ifndef _X8_LCD_H_
#define _X8_LCD_H_

/*
 * Fixed framebuffer address for the X8 480x800 RGB565 panel (768000 bytes).
 * Must not overlap the Linux kernel image, which is decompressed to
 * 0x80008000..~0x808b0ac8, nor the bootz/kernel load areas at 0x81000000+.
 */
#define X8_FB_BASE	0x80C00000
#define X8_FB_WIDTH	480
#define X8_FB_HEIGHT	800

void x8_lcd_init(void);

#endif
