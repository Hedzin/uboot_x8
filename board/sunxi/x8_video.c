// SPDX-License-Identifier: GPL-2.0+
/*
 * X8 handheld console — minimal DM video driver.
 * Wraps x8_lcd_init() (DE-BE/TCON + panel init) into a UCLASS_VIDEO device so
 * U-Boot's vidconsole draws the boot log on the 480x800 RGB565 framebuffer.
 */
#include <common.h>
#include <dm.h>
#include <video.h>
#include "x8_lcd.h"

#ifndef CONFIG_SPL_BUILD

static int x8_video_bind(struct udevice *dev)
{
	struct video_uc_plat *plat = dev_get_uclass_plat(dev);

	plat->size = X8_FB_WIDTH * X8_FB_HEIGHT * 2;	/* RGB565 */
	plat->base = X8_FB_BASE;			/* fixed framebuffer */

	return 0;
}

static int x8_video_probe(struct udevice *dev)
{
	struct video_priv *uc_priv = dev_get_uclass_priv(dev);

	x8_lcd_init();

	uc_priv->xsize = X8_FB_WIDTH;
	uc_priv->ysize = X8_FB_HEIGHT;
	uc_priv->bpix = VIDEO_BPP16;
	uc_priv->rot = 3;	/* panel is portrait 480x800, case is landscape */
	video_set_flush_dcache(dev, true);

	return 0;
}

static const struct udevice_id x8_video_ids[] = {
	{ .compatible = "x8,lcd" },
	{ }
};

U_BOOT_DRIVER(x8_video) = {
	.name		= "x8_video",
	.id		= UCLASS_VIDEO,
	.of_match	= x8_video_ids,
	.bind		= x8_video_bind,
	.probe		= x8_video_probe,
};

#endif /* CONFIG_SPL_BUILD */
