#ifndef DRAWING_H
# define DRAWING_H

//----------------------------------------------------------------------------//
//                      defines                      //
//----------------------------------------------------------------------------//

# ifndef REG_LCDBACKLIGHTMAIN
#  define REG_LCDBACKLIGHTMAIN (u32)(0x1ED02240 - 0x1EB00000)
# endif

# ifndef REG_LCDBACKLIGHTSUB
#  define REG_LCDBACKLIGHTSUB (u32)(0x1ED02A40 - 0x1EB00000)
# endif

# define drawPixelRGB(x, y, r, g, b) drawPixelRGBFramebuffer(0, x, y, r, g, b)
# define drawBox(x, y, width, height, r, g, b) drawBoxFramebuffer(0, x, y, width, height, r, g, b)
# define drawString(sx, sy, text, ...) drawStringFramebuffer(0, sx, sy, text, ##__VA_ARGS__)

//----------------------------------------------------------------------------//
//                     functions                     //
//----------------------------------------------------------------------------//

void clearScreen(void);
void clearScreenOn(gfxScreen_t screen);
void clearScreenColorOn(gfxScreen_t screen, u8 r, u8 g, u8 b);
void drawPixelRGBScreen(gfxScreen_t screen, int x, int y, u8 r, u8 g, u8 b);
void drawBoxScreen(gfxScreen_t screen, int x, int y, int width, int height, u8 r, u8 g, u8 b);
void drawControllerScreen(gfxScreen_t screen, int x, int y, u8 skin, u8 profile);
void drawStringScreen(gfxScreen_t screen, int sx, int sy, const char *format, ...);
void drawStringScreenColor(gfxScreen_t screen, int sx, int sy,
	u8 r, u8 g, u8 b, u8 shadow_r, u8 shadow_g, u8 shadow_b,
	const char *format, ...);
void drawStringScreenColorLimited(gfxScreen_t screen, int sx, int sy,
	int max_width, u8 r, u8 g, u8 b,
	u8 shadow_r, u8 shadow_g, u8 shadow_b,
	const char *format, ...);
void drawPixelRGBFramebuffer(u8 *fb, int x, int y, u8 r, u8 g, u8 b);
void drawBoxFramebuffer(u8 *fb, int x, int y, int width, int height, u8 r, u8 g, u8 b);
void drawStringFramebuffer(u8 *fb, int sx, int sy, char *text, ...);

void disableBacklight();
void enableBacklight();

#endif
