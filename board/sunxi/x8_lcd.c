// SPDX-License-Identifier: GPL-2.0+
/*
 * X8 handheld console — LCD bring-up.
 * ILI9806E-like RGB panel 480x800; 9-bit SPI commands on PE8(SDO)/PE9(SCK)/PE10(CSB).
 * RGB interface on PD0..PD21 (mux 2), backlight PE12, RS PD12.
 * Ported from payloads/panel-id/lcd_native.c (proven on hardware 2026-12-13).
 */
#include <common.h>
#include <asm/io.h>
#include <linux/delay.h>
#include "x8_lcd.h"

#define CCM		0x01c20000
#define PIO		0x01c20800
#define TCON		0x01c0c000
#define DEBE		0x01e60000
#define PD		(PIO + 3 * 0x24)
#define PE		(PIO + 4 * 0x24)
#define FB_BASE		X8_FB_BASE
#define WIDTH		480
#define HEIGHT		800

struct pcmd {
	u8 cmd;
	u8 len;
	u8 data[34];
};
#include "x8_lcd_init.inc"

static u32 pe_data;

static void delay_loops(volatile u32 count)
{
	while (count--)
		__asm__ __volatile__("nop");
}

static void pin_cfg(u32 port, u32 pin, u32 value)
{
	u32 addr = port + (pin >> 3) * 4;
	u32 shift = (pin & 7) * 4;

	writel((readl(addr) & ~(0xf << shift)) | (value << shift), addr);
}

static void pin_pull(u32 port, u32 pin, u32 value)
{
	u32 addr = port + 0x1c + (pin >> 4) * 4;
	u32 shift = (pin & 15) * 2;

	writel((readl(addr) & ~(3 << shift)) | (value << shift), addr);
}

static void pe_write(u32 pin, u32 value)
{
	if (value)
		pe_data |= 1u << pin;
	else
		pe_data &= ~(1u << pin);
	writel(pe_data, PE + 0x10);
}

static void spi_word(u32 dc, u8 value)
{
	pe_write(10, 0);		/* CSB low */
	delay_loops(40);
	pe_write(8, dc);		/* D/C bit on SDO */
	delay_loops(40);
	pe_write(9, 1);			/* SCK high */
	delay_loops(40);
	pe_write(9, 0);
	delay_loops(40);
	for (int bit = 7; bit >= 0; bit--) {
		pe_write(8, (value >> bit) & 1);
		delay_loops(40);
		pe_write(9, 1);
		delay_loops(40);
		pe_write(9, 0);
		delay_loops(40);
	}
	delay_loops(40);
	pe_write(10, 1);		/* CSB high */
	delay_loops(40);
}

static void panel_init(void)
{
	for (u32 i = 0; i < ARRAY_SIZE(fw_init); i++) {
		spi_word(0, fw_init[i].cmd);
		for (u32 j = 0; j < fw_init[i].len; j++)
			spi_word(1, fw_init[i].data[j]);
		if (fw_init[i].cmd == 0x11)
			mdelay(120);
		else if (fw_init[i].cmd == 0x29)
			mdelay(20);
		else
			mdelay(1);
	}
}

static void display_clocks_init(void)
{
	const u32 resets = (1 << 4) | (1 << 12) | (1 << 14);

	/* hold display modules in reset */
	writel(readl(CCM + 0x2c4) & ~resets, CCM + 0x2c4);
	/* open TCON0/DE-BE/DE-FE module gates */
	writel(readl(CCM + 0x64) | resets, CCM + 0x64);
	/* open DE DRAM port */
	writel(readl(CCM + 0x100) | (1 << 24) | (1 << 26), CCM + 0x100);
	/* PLL_VIDEO = 24MHz * 25 / 2 = 300MHz */
	writel((1 << 31) | (25 << 8) | 2, CCM + 0x10);
	mdelay(25);
	writel(1 << 31, CCM + 0x118);	/* TCON0 clock gate */
	writel(1 << 31, CCM + 0x104);	/* DE-BE clock gate */
	writel(1 << 31, CCM + 0x10c);	/* DE-FE clock gate */
	mdelay(3);
	/* release resets */
	writel(readl(CCM + 0x2c4) | resets, CCM + 0x2c4);
	mdelay(3);
}

static void framebuffer_init(void)
{
	volatile u16 *fb = (volatile u16 *)FB_BASE;

	for (u32 y = 0; y < HEIGHT; y++)
		for (u32 x = 0; x < WIDTH; x++)
			fb[y * WIDTH + x] = y < HEIGHT / 2
				? (x < WIDTH / 2 ? 0xf800 : 0x07e0)
				: (x < WIDTH / 2 ? 0x001f : 0xffff);
}

static void display_init(void)
{
	u32 offset;

	/* reset DE-BE registers 0x800..0xffc */
	for (offset = 0x800; offset < 0x1000; offset += 4)
		writel(0, DEBE + offset);
	writel(0, TCON + 0x40);
	writel(0, TCON + 0x04);
	writel(0xf << 28, TCON + 0x44);
	writel(0xffffffff, TCON + 0x8c);

	writel(2, DEBE + 0x800);	/* MODCTL */
	writel(((HEIGHT - 1) << 16) | (WIDTH - 1), DEBE + 0x810);	/* LAY0_SIZE */
	writel(WIDTH * 16, DEBE + 0x840);	/* LINEWIDTH (RGB565) */
	writel(5 << 8, DEBE + 0x8a0);		/* ATT_CTRL1: FBFMT RGB565 */
	writel(FB_BASE << 3, DEBE + 0x850);	/* FB_ADDR low */
	writel(FB_BASE >> 29, DEBE + 0x860);	/* FB_ADDR high */
	writel(3, DEBE + 0x870);		/* REGBUFF reload */
	writel(((HEIGHT - 1) << 16) | (WIDTH - 1), DEBE + 0x808);	/* DISSIZE */
	writel(0, DEBE + 0x804);		/* BACKCOLOR */

	writel(((WIDTH - 1) << 16) | (HEIGHT - 1), TCON + 0x48);	/* BASIC0 */
	writel(((590 - 1) << 16) | (40 - 1), TCON + 0x4c);		/* BASIC1 HT/HBP */
	writel((1800 << 16) | (30 - 1), TCON + 0x50);			/* BASIC2 VT/VBP */
	writel(((30 - 1) << 16) | (5 - 1), TCON + 0x54);		/* BASIC3 HS/VS */
	writel(0, TCON + 0x58);
	writel(0, TCON + 0x60);
	writel(0x10000000, TCON + 0x88);	/* IO_POL */
	writel(0, TCON + 0x8c);			/* IO_TRI */
	writel((0xf << 28) | 9, TCON + 0x44);	/* DCLK div 9 */
	writel(1 << 31, TCON);			/* GCTL enable */
	writel((1 << 31) | (1 << 23) | (30 << 4), TCON + 0x40);	/* CTL enable */
	writel(0x103, DEBE + 0x800);		/* MODCTL: DE-BE on */
	writel(3, DEBE + 0x870);		/* REGBUFF reload */
}

void x8_lcd_init(void)
{
	u32 pin;

	printf("LCD: init X8 panel (480x800 RGB)\n");

	/* backlight off until display is ready */
	pin_cfg(PE, 12, 1);
	pin_pull(PE, 12, 0);
	pe_data = readl(PE + 0x10);
	pe_write(12, 0);

	/* RGB interface: PD0..PD21 mux 2 */
	for (pin = 0; pin <= 21; pin++) {
		pin_cfg(PD, pin, 2);
		pin_pull(PD, pin, 0);
	}
	/* PD12 = lcd_spi_rs, hold high */
	writel(readl(PD + 0x10) | (1 << 12), PD + 0x10);
	pin_pull(PD, 12, 1);
	pin_cfg(PD, 12, 1);

	display_clocks_init();
	framebuffer_init();

	/* SPI control lines: PE8 SDO, PE9 SCK, PE10 CSB */
	pe_data = readl(PE + 0x10);
	for (pin = 8; pin <= 10; pin++) {
		pin_cfg(PE, pin, 1);
		pin_pull(PE, pin, 0);
	}
	pe_write(10, 1);
	pe_write(9, 0);
	pe_write(8, 0);
	mdelay(2);

	panel_init();
	display_init();

	pe_write(12, 1);		/* backlight on */
	printf("LCD: done, RGBW quadrants active\n");
}
