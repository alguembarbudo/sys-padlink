#include "theme.h"

/*
 * Palettes use RGB888 values; drawing.c converts them into the 3DS BGR8
 * framebuffer layout. Each theme changes all interface surfaces and text.
 */
static const padlink_palette_t palettes[PADLINK_THEME_COUNT] =
{
	/* Nintendo: signature red, dark graphite and clean white text. */
	{
		{ 7, 9, 14 }, { 22, 25, 32 }, { 230, 0, 18 }, { 67, 73, 85 },
		{ 246, 247, 250 }, { 164, 171, 184 }, { 230, 0, 18 }, { 255, 255, 255 },
		{ 91, 18, 29 }, { 57, 211, 163 }, { 66, 202, 232 }, { 0, 0, 0 }
	},
	/* GameCube: indigo shell, violet panels and lavender accents. */
	{
		{ 12, 10, 25 }, { 31, 26, 51 }, { 71, 48, 119 }, { 94, 79, 137 },
		{ 246, 241, 255 }, { 174, 164, 203 }, { 158, 132, 230 }, { 255, 255, 255 },
		{ 66, 48, 105 }, { 83, 220, 183 }, { 104, 190, 255 }, { 0, 0, 0 }
	},
	/* Light: soft console gray, dark text and restrained Nintendo red. */
	{
		{ 233, 236, 239 }, { 244, 246, 248 }, { 220, 225, 231 }, { 180, 188, 198 },
		{ 31, 36, 43 }, { 92, 102, 114 }, { 230, 0, 18 }, { 255, 255, 255 },
		{ 250, 218, 222 }, { 20, 139, 99 }, { 0, 115, 160 }, { 191, 198, 207 }
	},
	/* Dark: neutral graphite with blue interaction highlights. */
	{
		{ 18, 20, 23 }, { 28, 31, 36 }, { 39, 44, 52 }, { 58, 65, 75 },
		{ 239, 242, 246 }, { 166, 175, 187 }, { 82, 158, 255 }, { 255, 255, 255 },
		{ 37, 58, 84 }, { 63, 210, 158 }, { 83, 190, 225 }, { 0, 0, 0 }
	},
	/* OLED: absolute black background, near-black panels and red accents. */
	{
		{ 0, 0, 0 }, { 7, 7, 7 }, { 16, 16, 16 }, { 42, 42, 42 },
		{ 248, 248, 248 }, { 156, 156, 156 }, { 230, 0, 18 }, { 255, 255, 255 },
		{ 50, 0, 7 }, { 48, 219, 153 }, { 42, 196, 227 }, { 0, 0, 0 }
	}
};

static const char *theme_names[PADLINK_THEME_COUNT] =
{
	"NINTENDO", "GAMECUBE", "LIGHT", "DARK", "OLED"
};

const padlink_palette_t *padlink_theme_get(u8 theme)
{
	if (theme >= PADLINK_THEME_COUNT)
		theme = PADLINK_THEME_NINTENDO;
	return &palettes[theme];
}

const char *padlink_theme_name(u8 theme)
{
	if (theme >= PADLINK_THEME_COUNT)
		theme = PADLINK_THEME_NINTENDO;
	return theme_names[theme];
}
