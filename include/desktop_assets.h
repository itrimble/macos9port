#ifndef OS999_DESKTOP_ASSETS_H
#define OS999_DESKTOP_ASSETS_H

#include "draw.h"
#include "ospi.h"

/* Logical 32-point icons. At scale 1 the pixel set is drawn; on a HiDPI buffer
 * the smooth @2x/@4x sets beside it are used, or the pixels are replicated when
 * those files or that icon are missing. */
int desktop_assets_load(const char *path);
void desktop_assets_reset(void);
int desktop_asset_draw(Fb *fb, int x, int y, const char *name);
/* desktop_assets_hd.c: forget the HD sets and look for them beside icl8_path. */
void desktop_assets_hd_reset(const char *icl8_path);
int desktop_asset_draw_hd(Fb *fb, int x, int y, const char *name);

/* Semantic fallback artwork only; caller must prefer a real guest icon. */
const char *desktop_asset_name(const Item *item, const char *parent_rel);

#endif
