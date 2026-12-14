#ifndef PADLINK_VIRTUAL_PAD_H
# define PADLINK_VIRTUAL_PAD_H

#include <3ds.h>
#include "buttons.h"

typedef struct
{
    u16 x;
    u16 y;
    u16 width;
    u16 height;
    u32 mask;
    const char *label;
} padlink_virtual_pad_button_t;

/* One touch point can activate one control at a time on the 3DS. */
static const padlink_virtual_pad_button_t padlink_virtual_pad_buttons[] =
{
    {  10,  18, 36, 26, SW_L,          "L"  },
    {  50,  18, 42, 26, SW_ZL,         "ZL" },
    { 106,  18, 40, 26, SW_MINUS,      "-"  },
    { 174,  18, 40, 26, SW_PLUS,       "+"  },
    { 234,  18, 36, 26, SW_R,          "R"  },
    { 274,  18, 36, 26, SW_ZR,         "ZR" },

    {  33,  60, 30, 28, SW_DPAD_UP,    "U"  },
    {   3,  90, 30, 28, SW_DPAD_LEFT,  "L"  },
    {  63,  90, 30, 28, SW_DPAD_RIGHT, "R"  },
    {  33, 120, 30, 28, SW_DPAD_DOWN,  "D"  },

    { 257,  60, 30, 28, SW_X,          "X"  },
    { 225,  90, 30, 28, SW_Y,          "Y"  },
    { 289,  90, 30, 28, SW_A,          "A"  },
    { 257, 120, 30, 28, SW_B,          "B"  }
};

#define PADLINK_VPAD_BUTTON_COUNT     (sizeof(padlink_virtual_pad_buttons) / sizeof(padlink_virtual_pad_buttons[0]))

static inline u32 padlink_virtual_pad_key_at(u16 x, u16 y)
{
    unsigned int i;

    for (i = 0; i < PADLINK_VPAD_BUTTON_COUNT; i++)
    {
        const padlink_virtual_pad_button_t *button =
            &padlink_virtual_pad_buttons[i];

        if (x >= button->x && x < button->x + button->width
            && y >= button->y && y < button->y + button->height)
            return button->mask;
    }
    return 0;
}

#endif
