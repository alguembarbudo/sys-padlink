#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#include <3ds.h>

#include "drawing.h"
#include "theme.h"
#include "switchpro_bgra.h"
#include "joycon_bgra.h"
#include "dualsense_bgra.h"
#include "xbox_bgra.h"
#include "steam_bgra.h"
#include "retro_bgra.h"
#include "joycon_left_bgra.h"
#include "joycon_right_bgra.h"

static const u8 fonts[] = { //Fonte 8x8 1BPP
	0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0 //tile:0
	, 0x18, 0x18, 0x18, 0x18, 0x18, 0x0, 0x18, 0x0 //tile:1
	, 0x6c, 0x6c, 0x6c, 0x0, 0x0, 0x0, 0x0, 0x0 //tile:2
	, 0x6c, 0x6c, 0xfe, 0x6c, 0xfe, 0x6c, 0x6c, 0x0 //tile:3
	, 0x18, 0x7e, 0xc0, 0x7c, 0x6, 0xfc, 0x18, 0x0 //tile:4
	, 0x0, 0xc6, 0xcc, 0x18, 0x30, 0x66, 0xc6, 0x0 //tile:5
	, 0x38, 0x6c, 0x38, 0x76, 0xdc, 0xcc, 0x76, 0x0 //tile:6
	, 0x30, 0x30, 0x60, 0x0, 0x0, 0x0, 0x0, 0x0 //tile:7
	, 0xc, 0x18, 0x30, 0x30, 0x30, 0x18, 0xc, 0x0 //tile:8
	, 0x30, 0x18, 0xc, 0xc, 0xc, 0x18, 0x30, 0x0 //tile:9
	, 0x0, 0x66, 0x3c, 0xff, 0x3c, 0x66, 0x0, 0x0 //tile:10
	, 0x0, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x0, 0x0 //tile:11
	, 0x0, 0x0, 0x0, 0x0, 0x0, 0x18, 0x18, 0x30 //tile:12
	, 0x0, 0x0, 0x0, 0x7e, 0x0, 0x0, 0x0, 0x0 //tile:13
	, 0x0, 0x0, 0x0, 0x0, 0x0, 0x18, 0x18, 0x0 //tile:14
	, 0x6, 0xc, 0x18, 0x30, 0x60, 0xc0, 0x80, 0x0 //tile:15
	, 0x7c, 0xce, 0xde, 0xf6, 0xe6, 0xc6, 0x7c, 0x0 //tile:16
	, 0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7e, 0x0 //tile:17
	, 0x7c, 0xc6, 0x6, 0x7c, 0xc0, 0xc0, 0xfe, 0x0 //tile:18
	, 0xfc, 0x6, 0x6, 0x3c, 0x6, 0x6, 0xfc, 0x0 //tile:19
	, 0xc, 0xcc, 0xcc, 0xcc, 0xfe, 0xc, 0xc, 0x0 //tile:20
	, 0xfe, 0xc0, 0xfc, 0x6, 0x6, 0xc6, 0x7c, 0x0 //tile:21
	, 0x7c, 0xc0, 0xc0, 0xfc, 0xc6, 0xc6, 0x7c, 0x0 //tile:22
	, 0xfe, 0x6, 0x6, 0xc, 0x18, 0x30, 0x30, 0x0 //tile:23
	, 0x7c, 0xc6, 0xc6, 0x7c, 0xc6, 0xc6, 0x7c, 0x0 //tile:24
	, 0x7c, 0xc6, 0xc6, 0x7e, 0x6, 0x6, 0x7c, 0x0 //tile:25
	, 0x0, 0x18, 0x18, 0x0, 0x0, 0x18, 0x18, 0x0 //tile:26
	, 0x0, 0x18, 0x18, 0x0, 0x0, 0x18, 0x18, 0x30 //tile:27
	, 0xc, 0x18, 0x30, 0x60, 0x30, 0x18, 0xc, 0x0 //tile:28
	, 0x0, 0x0, 0x7e, 0x0, 0x7e, 0x0, 0x0, 0x0 //tile:29
	, 0x30, 0x18, 0xc, 0x6, 0xc, 0x18, 0x30, 0x0 //tile:30
	, 0x3c, 0x66, 0xc, 0x18, 0x18, 0x0, 0x18, 0x0 //tile:31
	, 0x7c, 0xc6, 0xde, 0xde, 0xde, 0xc0, 0x7e, 0x0 //tile:32
	, 0x38, 0x6c, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6, 0x0 //tile:33
	, 0xfc, 0xc6, 0xc6, 0xfc, 0xc6, 0xc6, 0xfc, 0x0 //tile:34
	, 0x7c, 0xc6, 0xc0, 0xc0, 0xc0, 0xc6, 0x7c, 0x0 //tile:35
	, 0xf8, 0xcc, 0xc6, 0xc6, 0xc6, 0xcc, 0xf8, 0x0 //tile:36
	, 0xfe, 0xc0, 0xc0, 0xf8, 0xc0, 0xc0, 0xfe, 0x0 //tile:37
	, 0xfe, 0xc0, 0xc0, 0xf8, 0xc0, 0xc0, 0xc0, 0x0 //tile:38
	, 0x7c, 0xc6, 0xc0, 0xc0, 0xce, 0xc6, 0x7c, 0x0 //tile:39
	, 0xc6, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6, 0xc6, 0x0 //tile:40
	, 0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e, 0x0 //tile:41
	, 0x6, 0x6, 0x6, 0x6, 0x6, 0xc6, 0x7c, 0x0 //tile:42
	, 0xc6, 0xcc, 0xd8, 0xf0, 0xd8, 0xcc, 0xc6, 0x0 //tile:43
	, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xfe, 0x0 //tile:44
	, 0xc6, 0xee, 0xfe, 0xfe, 0xd6, 0xc6, 0xc6, 0x0 //tile:45
	, 0xc6, 0xe6, 0xf6, 0xde, 0xce, 0xc6, 0xc6, 0x0 //tile:46
	, 0x7c, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c, 0x0 //tile:47
	, 0xfc, 0xc6, 0xc6, 0xfc, 0xc0, 0xc0, 0xc0, 0x0 //tile:48
	, 0x7c, 0xc6, 0xc6, 0xc6, 0xd6, 0xde, 0x7c, 0x6 //tile:49
	, 0xfc, 0xc6, 0xc6, 0xfc, 0xd8, 0xcc, 0xc6, 0x0 //tile:50
	, 0x7c, 0xc6, 0xc0, 0x7c, 0x6, 0xc6, 0x7c, 0x0 //tile:51
	, 0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x0 //tile:52
	, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xfe, 0x0 //tile:53
	, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c, 0x38, 0x0 //tile:54
	, 0xc6, 0xc6, 0xc6, 0xc6, 0xd6, 0xfe, 0x6c, 0x0 //tile:55
	, 0xc6, 0xc6, 0x6c, 0x38, 0x6c, 0xc6, 0xc6, 0x0 //tile:56
	, 0xc6, 0xc6, 0xc6, 0x7c, 0x18, 0x30, 0xe0, 0x0 //tile:57
	, 0xfe, 0x6, 0xc, 0x18, 0x30, 0x60, 0xfe, 0x0 //tile:58
	, 0x3c, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3c, 0x0 //tile:59
	, 0xc0, 0x60, 0x30, 0x18, 0xc, 0x6, 0x2, 0x0 //tile:60
	, 0x3c, 0xc, 0xc, 0xc, 0xc, 0xc, 0x3c, 0x0 //tile:61
	, 0x10, 0x38, 0x6c, 0xc6, 0x0, 0x0, 0x0, 0x0 //tile:62
	, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0xff //tile:63
	, 0x18, 0x18, 0xc, 0x0, 0x0, 0x0, 0x0, 0x0 //tile:64
	, 0x0, 0x0, 0x7c, 0x6, 0x7e, 0xc6, 0x7e, 0x0 //tile:65
	, 0xc0, 0xc0, 0xc0, 0xfc, 0xc6, 0xc6, 0xfc, 0x0 //tile:66
	, 0x0, 0x0, 0x7c, 0xc6, 0xc0, 0xc6, 0x7c, 0x0 //tile:67
	, 0x6, 0x6, 0x6, 0x7e, 0xc6, 0xc6, 0x7e, 0x0 //tile:68
	, 0x0, 0x0, 0x7c, 0xc6, 0xfe, 0xc0, 0x7c, 0x0 //tile:69
	, 0x1c, 0x36, 0x30, 0x78, 0x30, 0x30, 0x78, 0x0 //tile:70
	, 0x0, 0x0, 0x7e, 0xc6, 0xc6, 0x7e, 0x6, 0xfc //tile:71
	, 0xc0, 0xc0, 0xfc, 0xc6, 0xc6, 0xc6, 0xc6, 0x0 //tile:72
	, 0x18, 0x0, 0x38, 0x18, 0x18, 0x18, 0x3c, 0x0 //tile:73
	, 0x6, 0x0, 0x6, 0x6, 0x6, 0x6, 0xc6, 0x7c //tile:74
	, 0xc0, 0xc0, 0xcc, 0xd8, 0xf8, 0xcc, 0xc6, 0x0 //tile:75
	, 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3c, 0x0 //tile:76
	, 0x0, 0x0, 0xcc, 0xfe, 0xfe, 0xd6, 0xd6, 0x0 //tile:77
	, 0x0, 0x0, 0xfc, 0xc6, 0xc6, 0xc6, 0xc6, 0x0 //tile:78
	, 0x0, 0x0, 0x7c, 0xc6, 0xc6, 0xc6, 0x7c, 0x0 //tile:79
	, 0x0, 0x0, 0xfc, 0xc6, 0xc6, 0xfc, 0xc0, 0xc0 //tile:80
	, 0x0, 0x0, 0x7e, 0xc6, 0xc6, 0x7e, 0x6, 0x6 //tile:81
	, 0x0, 0x0, 0xfc, 0xc6, 0xc0, 0xc0, 0xc0, 0x0 //tile:82
	, 0x0, 0x0, 0x7e, 0xc0, 0x7c, 0x6, 0xfc, 0x0 //tile:83
	, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x18, 0xe, 0x0 //tile:84
	, 0x0, 0x0, 0xc6, 0xc6, 0xc6, 0xc6, 0x7e, 0x0 //tile:85
	, 0x0, 0x0, 0xc6, 0xc6, 0xc6, 0x7c, 0x38, 0x0 //tile:86
	, 0x0, 0x0, 0xc6, 0xc6, 0xd6, 0xfe, 0x6c, 0x0 //tile:87
	, 0x0, 0x0, 0xc6, 0x6c, 0x38, 0x6c, 0xc6, 0x0 //tile:88
	, 0x0, 0x0, 0xc6, 0xc6, 0xc6, 0x7e, 0x6, 0xfc //tile:89
	, 0x0, 0x0, 0xfe, 0xc, 0x38, 0x60, 0xfe, 0x0 //tile:90
	, 0xe, 0x18, 0x18, 0x70, 0x18, 0x18, 0xe, 0x0 //tile:91
	, 0x18, 0x18, 0x18, 0x0, 0x18, 0x18, 0x18, 0x0 //tile:92
	, 0x70, 0x18, 0x18, 0xe, 0x18, 0x18, 0x70, 0x0 //tile:93
	, 0x76, 0xdc, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0 //tile:94
	, 0x0, 0x10, 0x38, 0x6c, 0xc6, 0xc6, 0xfe, 0x0 //tile:95
};


static u8 *get_screen_framebuffer(gfxScreen_t screen, u16 *width, u16 *height)
{
	return gfxGetFramebuffer(screen, GFX_LEFT, width, height);
}

static void clear_framebuffer(u8 *fb, u16 width, u16 height)
{
	if (fb != NULL && width > 0 && height > 0)
		memset(fb, 0, (size_t)width * height * 3);
}

static void draw_pixel_to_framebuffer(u8 *fb, u16 fb_width, u16 fb_height,
	int x, int y, u8 r, u8 g, u8 b)
{
	u32 offset;

	/*
	 * gfxGetFramebuffer() reports the physically rotated buffer dimensions:
	 * 240x400 (top) or 240x320 (bottom). UI coordinates are unrotated:
	 * 400x240 (top) or 320x240 (bottom).
	 */
	if (fb == NULL || x < 0 || y < 0 || x >= fb_height || y >= fb_width)
		return ;
	/* GSP_BGR8_OES is 3 bytes/pixel; pixels are stored column-major. */
	offset = ((u32)x * fb_width + (fb_width - 1 - (u32)y)) * 3;
	fb[offset] = b;
	fb[offset + 1] = g;
	fb[offset + 2] = r;
}

void clearScreenOn(gfxScreen_t screen)
{
	clearScreenColorOn(screen, 0, 0, 0);
}

void clearScreenColorOn(gfxScreen_t screen, u8 r, u8 g, u8 b)
{
	u16 width = 0;
	u16 height = 0;
	u8 *fb = get_screen_framebuffer(screen, &width, &height);
	size_t pixels;
	size_t i;

	if (fb == NULL || width == 0 || height == 0)
		return ;
	if (r == 0 && g == 0 && b == 0)
	{
		clear_framebuffer(fb, width, height);
		return ;
	}
	/*
	 * Fill in large memcpy blocks. A byte-at-a-time RGB loop is expensive
	 * on the emulated ARM11 when the menu redraws both screens every frame.
	 */
	{
		u8 pattern[768];
		size_t bytes;
		size_t offset = 0;
		size_t chunk;

		for (i = 0; i < sizeof(pattern) / 3; i++)
		{
			pattern[i * 3] = b;
			pattern[i * 3 + 1] = g;
			pattern[i * 3 + 2] = r;
		}
		pixels = (size_t)width * height;
		bytes = pixels * 3;
		while (offset < bytes)
		{
			chunk = bytes - offset;
			if (chunk > sizeof(pattern))
				chunk = sizeof(pattern);
			memcpy(fb + offset, pattern, chunk);
			offset += chunk;
		}
	}
}

void clearScreen(void)
{
	clearScreenOn(GFX_BOTTOM);
}

void drawPixelRGBScreen(gfxScreen_t screen, int x, int y, u8 r, u8 g, u8 b)
{
	u16 width = 0;
	u16 height = 0;
	u8 *fb = get_screen_framebuffer(screen, &width, &height);

	draw_pixel_to_framebuffer(fb, width, height, x, y, r, g, b);
}

void drawBoxScreen(gfxScreen_t screen, int x, int y, int box_width,
	int box_height, u8 r, u8 g, u8 b)
{
	u16 fb_width = 0;
	u16 fb_height = 0;
	u8 *fb = get_screen_framebuffer(screen, &fb_width, &fb_height);
	int x_start = x;
	int y_start = y;
	int x_end;
	int y_end;
	int px;
	int py;

	if (fb == NULL || box_width <= 0 || box_height <= 0)
		return ;
	x_end = x + box_width;
	y_end = y + box_height;
	if (x_start < 0)
		x_start = 0;
	if (y_start < 0)
		y_start = 0;
	if (x_end > fb_height)
		x_end = fb_height;
	if (y_end > fb_width)
		y_end = fb_width;
	if (x_start >= x_end || y_start >= y_end)
		return ;

	/*
	 * Logical rows run backwards inside each physical framebuffer column.
	 * Fill each column as one contiguous BGR8 run instead of calling the
	 * bounds-checking pixel routine for every pixel.
	 */
	for (px = x_start; px < x_end; px++)
	{
		u32 offset = ((u32)px * fb_width + (fb_width - (u32)y_end)) * 3;
		u8 *pixel = fb + offset;

		for (py = y_end; py > y_start; py--)
		{
			pixel[0] = b;
			pixel[1] = g;
			pixel[2] = r;
			pixel += 3;
		}
	}
}


/*
 * Compact controller illustration for the top LCD. It is rasterised directly
 * into the 3DS framebuffer, so it needs no large texture or image decoder.
 */
static void draw_ui_disc(gfxScreen_t screen, int cx, int cy, int radius,
	u8 r, u8 g, u8 b)
{
	int y;

	for (y = -radius; y <= radius; y++)
	{
		int x = radius;

		while (x > 0 && x * x + y * y > radius * radius)
			x--;
		drawBoxScreen(screen, cx - x, cy + y, x * 2 + 1, 1, r, g, b);
	}
}

static void draw_ui_face_button(gfxScreen_t screen, int cx, int cy,
	int radius, const padlink_color_t *outer,
	const padlink_color_t *inner, bool highlighted,
	const padlink_color_t *accent)
{
	if (highlighted)
		draw_ui_disc(screen, cx, cy, radius + 3,
			accent->r, accent->g, accent->b);
	draw_ui_disc(screen, cx, cy, radius, outer->r, outer->g, outer->b);
	draw_ui_disc(screen, cx, cy, radius - 3, inner->r, inner->g, inner->b);
}


#define PADLINK_CONTROLLER_THUMB_WIDTH  160
#define PADLINK_CONTROLLER_THUMB_HEIGHT 112

static void draw_controller_photo(gfxScreen_t screen, int x, int y,
	const u8 *image_bgra)
{
	u16 fb_width = 0;
	u16 fb_height = 0;
	u8 *fb = get_screen_framebuffer(screen, &fb_width, &fb_height);
	int px;
	int py;

	if (fb == NULL || image_bgra == NULL)
		return ;

	/* Transparent pixels reveal the actual themed card below. */
	drawBoxScreen(screen, x - 3, y - 3,
		PADLINK_CONTROLLER_THUMB_WIDTH + 6, 2, 76, 84, 98);
	drawBoxScreen(screen, x - 3, y + PADLINK_CONTROLLER_THUMB_HEIGHT + 1,
		PADLINK_CONTROLLER_THUMB_WIDTH + 6, 2, 76, 84, 98);
	drawBoxScreen(screen, x - 3, y - 1, 2,
		PADLINK_CONTROLLER_THUMB_HEIGHT + 2, 76, 84, 98);
	drawBoxScreen(screen, x + PADLINK_CONTROLLER_THUMB_WIDTH + 1, y - 1, 2,
		PADLINK_CONTROLLER_THUMB_HEIGHT + 2, 76, 84, 98);

	/* Alpha-composite BGRA pixels into the column-major BGR8 framebuffer. */
	for (px = 0; px < PADLINK_CONTROLLER_THUMB_WIDTH; px++)
	{
		int screen_x = x + px;
		if (screen_x < 0 || screen_x >= fb_height)
			continue ;
		for (py = 0; py < PADLINK_CONTROLLER_THUMB_HEIGHT; py++)
		{
			int screen_y = y + py;
			u32 dst_offset;
			u32 src_offset;
			u32 alpha;
			u32 inverse_alpha;

			if (screen_y < 0 || screen_y >= fb_width)
				continue ;
			dst_offset = ((u32)screen_x * fb_width
				+ (fb_width - 1 - (u32)screen_y)) * 3;
			src_offset = ((u32)py * PADLINK_CONTROLLER_THUMB_WIDTH
				+ (u32)px) * 4;
			alpha = image_bgra[src_offset + 3];
			if (alpha == 0)
				continue ;
			if (alpha == 255)
			{
				fb[dst_offset] = image_bgra[src_offset];
				fb[dst_offset + 1] = image_bgra[src_offset + 1];
				fb[dst_offset + 2] = image_bgra[src_offset + 2];
				continue ;
			}
			inverse_alpha = 255 - alpha;
			fb[dst_offset] = (u8)((image_bgra[src_offset] * alpha
				+ fb[dst_offset] * inverse_alpha + 127) / 255);
			fb[dst_offset + 1] = (u8)((image_bgra[src_offset + 1] * alpha
				+ fb[dst_offset + 1] * inverse_alpha + 127) / 255);
			fb[dst_offset + 2] = (u8)((image_bgra[src_offset + 2] * alpha
				+ fb[dst_offset + 2] * inverse_alpha + 127) / 255);
		}
	}

	/* Small accent edge also indicates the currently selected controller. */
	drawBoxScreen(screen, x - 3, y - 3,
		PADLINK_CONTROLLER_THUMB_WIDTH + 6, 2, 230, 0, 18);
}

static const u8 *controller_photo_for_skin(u8 skin)
{
	static const u8 *const photos[PADLINK_CONTROLLER_SKIN_COUNT] =
	{
		switchpro_bgra,
		joycon_bgra,
		dualsense_bgra,
		xbox_bgra,
		steam_bgra,
		retro_bgra,
		joycon_left_bgra,
		joycon_right_bgra
	};

	if (skin >= PADLINK_CONTROLLER_SKIN_COUNT)
		return NULL;
	return photos[skin];
}

void drawControllerScreen(gfxScreen_t screen, int x, int y,
	u8 skin, u8 profile)
{
	padlink_color_t shell, edge, detail, button, face_a, face_b, face_x, face_y;
	padlink_color_t accent = { 230, 0, 18 };
	padlink_color_t red = { 232, 48, 58 };
	padlink_color_t green = { 65, 190, 110 };
	padlink_color_t yellow = { 236, 190, 48 };
	padlink_color_t blue = { 65, 130, 220 };
	const u8 *photo;
	int ax, ay, bx, by, xx, xy, yx, yy;

	if (skin >= PADLINK_CONTROLLER_SKIN_COUNT)
		skin = 0;

	/*
	 * Each selectable profile has transparent artwork. The original vector
	 * illustration below remains a defensive fallback only.
	 */
	photo = controller_photo_for_skin(skin);
	if (photo != NULL)
	{
		draw_controller_photo(screen, x, y, photo);
		if (profile == 1)
			drawBoxScreen(screen, x - 3, y + 111, 160, 2, 57, 211, 163);
		else if (profile == 2)
			drawBoxScreen(screen, x - 3, y + 111, 160, 2, 66, 170, 232);
		return ;
	}

	shell = (padlink_color_t){ 43, 47, 56 };
	edge = (padlink_color_t){ 91, 99, 112 };
	detail = (padlink_color_t){ 22, 25, 31 };
	button = (padlink_color_t){ 120, 127, 139 };
	face_a = face_b = face_x = face_y = button;
	/* Switch Pro: original compact vector rendering. */
	draw_ui_disc(screen, x + 43, y + 57, 34, edge.r, edge.g, edge.b);
	draw_ui_disc(screen, x + 147, y + 57, 34, edge.r, edge.g, edge.b);
	drawBoxScreen(screen, x + 43, y + 16, 104, 74,
		edge.r, edge.g, edge.b);
	draw_ui_disc(screen, x + 43, y + 55, 30, shell.r, shell.g, shell.b);
	draw_ui_disc(screen, x + 147, y + 55, 30, shell.r, shell.g, shell.b);
	drawBoxScreen(screen, x + 43, y + 18, 104, 70,
		shell.r, shell.g, shell.b);
	drawBoxScreen(screen, x + 29, y + 29, 132, 42,
		shell.r, shell.g, shell.b);
	drawBoxScreen(screen, x + 25, y + 12, 44, 8,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 121, y + 12, 44, 8,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 84, y + 27, 20, 5,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 88, y + 36, 12, 3,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 28, y + 46, 29, 9,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 38, y + 36, 9, 29,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 31, y + 49, 23, 3,
		button.r, button.g, button.b);
	drawBoxScreen(screen, x + 41, y + 39, 3, 23,
		button.r, button.g, button.b);
	draw_ui_disc(screen, x + 68, y + 38, 14,
		detail.r, detail.g, detail.b);
	draw_ui_disc(screen, x + 68, y + 38, 9,
		button.r, button.g, button.b);
	draw_ui_disc(screen, x + 116, y + 59, 14,
		detail.r, detail.g, detail.b);
	draw_ui_disc(screen, x + 116, y + 59, 9,
		button.r, button.g, button.b);

	/* Face buttons: X top, A right, B bottom, Y left. */
	if (profile == 1)
	{
		face_a = green;
		face_b = red;
	}
	else if (profile == 2)
	{
		face_x = blue;
		face_y = yellow;
	}
	ax = x + 151; ay = y + 42;
	bx = x + 137; by = y + 56;
	xx = x + 137; xy = y + 28;
	yx = x + 123; yy = y + 42;
	draw_ui_face_button(screen, xx, xy, 8, &detail, &face_x,
		profile == 2, &accent);
	draw_ui_face_button(screen, ax, ay, 8, &detail, &face_a,
		profile == 1, &accent);
	draw_ui_face_button(screen, bx, by, 8, &detail, &face_b,
		profile == 1, &accent);
	draw_ui_face_button(screen, yx, yy, 8, &detail, &face_y,
		profile == 2, &accent);
	drawBoxScreen(screen, x + 101, y + 25, 8, 2,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 104, y + 22, 2, 8,
		detail.r, detail.g, detail.b);
	drawBoxScreen(screen, x + 79, y + 25, 8, 2,
		detail.r, detail.g, detail.b);
}

static const u8 glyph_Aacute[8] = { 0x18, 0x38, 0x6c, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6 };
static const u8 glyph_Atilde[8] = { 0x36, 0x38, 0x6c, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6 };
static const u8 glyph_Eacute[8] = { 0x18, 0xfe, 0xc0, 0xc0, 0xf8, 0xc0, 0xc0, 0xfe };
static const u8 glyph_Iacute[8] = { 0x18, 0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e };
static const u8 glyph_Oacute[8] = { 0x18, 0x7c, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c };
static const u8 glyph_Otilde[8] = { 0x36, 0x7c, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c };
static const u8 glyph_Uacute[8] = { 0x18, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7e };
static const u8 glyph_Ccedilla[8] = { 0x7c, 0xc6, 0xc0, 0xc0, 0xc0, 0xc6, 0x7c, 0x18 };

static const u8 *get_font_glyph(const unsigned char *text, size_t *bytes_used)
{
	unsigned char first = text[0];

	*bytes_used = 1;
	if (first == 0xC3 && text[1] != '\0')
	{
		*bytes_used = 2;
		switch (text[1])
		{
			case 0x81: return glyph_Aacute;  /* Á */
			case 0x83: return glyph_Atilde;  /* Ã */
			case 0x87: return glyph_Ccedilla;/* Ç */
			case 0x89: return glyph_Eacute;  /* É */
			case 0x8D: return glyph_Iacute;  /* Í */
			case 0x93: return glyph_Oacute;  /* Ó */
			case 0x95: return glyph_Otilde;  /* Õ */
			case 0x9A: return glyph_Uacute;  /* Ú */
			default: return fonts + ('?' - 32) * 8;
		}
	}
	if (first < 32 || first > 127)
		return fonts + ('?' - 32) * 8;
	return fonts + (first - 32) * 8;
}

static void draw_string_to_framebuffer(u8 *fb, u16 width, u16 height,
	int sx, int sy, const char *str,
	u8 r, u8 g, u8 b, u8 shadow_r, u8 shadow_g, u8 shadow_b,
	int max_width)
{
	size_t offset = 0;
	int drawn_width = 0;

	if (fb == NULL || str == NULL)
		return ;
	while (str[offset] != '\0')
	{
		const u8 *glyph;
		size_t bytes_used;
		int row;

		if (max_width > 0 && drawn_width + 8 > max_width)
			break ;
		glyph = get_font_glyph((const unsigned char *)str + offset, &bytes_used);
		for (row = 0; row < 8; row++)
		{
			int bits = glyph[row];
			int col;
			int mask = 0x80;

			for (col = 0; col < 8; col++)
			{
				if (bits & mask)
				{
					draw_pixel_to_framebuffer(fb, width, height,
						sx + col, sy + row, r, g, b);
					draw_pixel_to_framebuffer(fb, width, height,
						sx + col, sy + row + 1, shadow_r, shadow_g, shadow_b);
				}
				mask >>= 1;
			}
		}
		offset += bytes_used;
		sx += 8;
		drawn_width += 8;
	}
}

void drawStringScreen(gfxScreen_t screen, int sx, int sy,
	const char *format, ...)
{
	u16 width = 0;
	u16 height = 0;
	u8 *fb = get_screen_framebuffer(screen, &width, &height);
	char str[1024];
	va_list args;

	va_start(args, format);
	vsnprintf(str, sizeof(str), format, args);
	va_end(args);
	draw_string_to_framebuffer(fb, width, height, sx, sy, str,
		255, 255, 255, 0, 0, 0, 0);
}

void drawStringScreenColor(gfxScreen_t screen, int sx, int sy,
	u8 r, u8 g, u8 b, u8 shadow_r, u8 shadow_g, u8 shadow_b,
	const char *format, ...)
{
	u16 width = 0;
	u16 height = 0;
	u8 *fb = get_screen_framebuffer(screen, &width, &height);
	char str[1024];
	va_list args;

	va_start(args, format);
	vsnprintf(str, sizeof(str), format, args);
	va_end(args);
	draw_string_to_framebuffer(fb, width, height, sx, sy, str,
		r, g, b, shadow_r, shadow_g, shadow_b, 0);
}

void drawStringScreenColorLimited(gfxScreen_t screen, int sx, int sy,
	int max_width, u8 r, u8 g, u8 b,
	u8 shadow_r, u8 shadow_g, u8 shadow_b,
	const char *format, ...)
{
	u16 width = 0;
	u16 height = 0;
	u8 *fb = get_screen_framebuffer(screen, &width, &height);
	char str[1024];
	va_list args;

	va_start(args, format);
	vsnprintf(str, sizeof(str), format, args);
	va_end(args);
	draw_string_to_framebuffer(fb, width, height, sx, sy, str,
		r, g, b, shadow_r, shadow_g, shadow_b, max_width);
}

/* Compatibility helpers: a supplied framebuffer is the 400x240 top screen. */
void drawPixelRGBFramebuffer(u8 *fb, int x, int y, u8 r, u8 g, u8 b)
{
	u16 width = 320;
	u16 height = 240;

	if (fb == NULL)
		fb = get_screen_framebuffer(GFX_BOTTOM, &width, &height);
	else
	{
		width = 240;
		height = 400;
	}
	draw_pixel_to_framebuffer(fb, width, height, x, y, r, g, b);
}

void drawBoxFramebuffer(u8 *fb, int x, int y, int box_width,
	int box_height, u8 r, u8 g, u8 b)
{
	u16 width = 320;
	u16 height = 240;
	int px;
	int py;

	if (fb == NULL)
		fb = get_screen_framebuffer(GFX_BOTTOM, &width, &height);
	else
	{
		width = 240;
		height = 400;
	}
	for (px = x; px < x + box_width; px++)
		for (py = y; py < y + box_height; py++)
			draw_pixel_to_framebuffer(fb, width, height, px, py, r, g, b);
}

void drawStringFramebuffer(u8 *fb, int sx, int sy, char *format, ...)
{
	u16 width = 320;
	u16 height = 240;
	char str[1024];
	va_list args;

	if (fb == NULL)
		fb = get_screen_framebuffer(GFX_BOTTOM, &width, &height);
	else
	{
		width = 240;
		height = 400;
	}
	va_start(args, format);
	vsnprintf(str, sizeof(str), format, args);
	va_end(args);
	draw_string_to_framebuffer(fb, width, height, sx, sy, str,
		255, 255, 255, 0, 0, 0, 0);
}

static u32 brightnessMain;
static u32 brightnessSub;

void disableBacklight() {
	u32 off = 0;

	GSPGPU_ReadHWRegs(REG_LCDBACKLIGHTMAIN, &brightnessMain, 4);
	GSPGPU_ReadHWRegs(REG_LCDBACKLIGHTSUB, &brightnessSub, 4);

	GSPGPU_WriteHWRegs(REG_LCDBACKLIGHTMAIN, &off, 4);
	GSPGPU_WriteHWRegs(REG_LCDBACKLIGHTSUB, &off, 4);
}

void enableBacklight() {
	GSPGPU_WriteHWRegs(REG_LCDBACKLIGHTMAIN, &brightnessMain, 4);
	GSPGPU_WriteHWRegs(REG_LCDBACKLIGHTSUB, &brightnessSub, 4);
}
