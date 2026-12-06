// Royal — window chrome: sidebar, top bar, content frame, toasts.
#ifndef ROYAL_UI_SHELL_H
#define ROYAL_UI_SHELL_H

#include "ui.h"

// Draws the full app for one frame inside `fb`.
void shell_frame(DrawCtx *ctx, Rect window);

// Exposed so main can pick a sensible minimum window size.
float shell_min_width(void);
float shell_min_height(void);

#endif
