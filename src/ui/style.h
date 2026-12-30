/* The look: T-Code's (palette.h's colors, flat panels, a thin title bar), and its interface font. */
#pragma once

#include "app.h"

/* The colors of the settings' theme, the CSS and the fonts; once, before the window. */
void style_init(App *app);
/* The settings' fonts for the windows and the answers. */
void style_set_fonts(App *app);
/* Another color theme while the window is open; the previews take it with preview_restyle_all. */
void style_set_theme(App *app, const char *id);
