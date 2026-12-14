#ifndef PADLINK_THEME_H
# define PADLINK_THEME_H

#include "settings.h"

typedef struct
{
	u8 r;
	u8 g;
	u8 b;
} padlink_color_t;

typedef struct
{
	padlink_color_t background;
	padlink_color_t panel;
	padlink_color_t header;
	padlink_color_t border;
	padlink_color_t text;
	padlink_color_t muted;
	padlink_color_t accent;
	padlink_color_t selected_text;
	padlink_color_t selection;
	padlink_color_t positive;
	padlink_color_t info;
	padlink_color_t shadow;
} padlink_palette_t;

const padlink_palette_t *padlink_theme_get(u8 theme);
const char *padlink_theme_name(u8 theme);

#endif
