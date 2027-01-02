#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__HotbarView_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__HotbarView_H__

#include "../GuiComponent.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/Textures.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../world/item/ItemInstance.h"

#include <cstdio>

// The HUD hotbar (gui/gui.png) for use inside screens: 7 items and "...".
// Same position as Gui::renderToolBar, so it sits exactly over the HUD one.
class HotbarView: public GuiComponent
{
public:
	static const int ITEMS = 7;
	static const int HEIGHT = 23;

	static int left(int width) { return width / 2 - (ITEMS + 1) * 10; }

	/** 0..6 item slot, ITEMS for "...", -1 outside. */
	static int slotAt(int x, int y, int width, int height) {
		const int rel = x - left(width);
		if (y < height - HEIGHT || rel < 0 || rel >= (ITEMS + 1) * 20) return -1;
		return rel / 20;
	}

	/** `picked`: slot being moved, or -1. */
	void draw(Minecraft* minecraft, int width, int height, int picked = -1) {
		Inventory* inventory = minecraft->player->inventory;
		const int x = left(width), y = height - 22;
		const int w = (ITEMS + 1) * 20;

		glColor4f2(1, 1, 1, 1);
		minecraft->textures->loadAndBindTexture("gui/gui.png");
		blit(x, y, 0, 0, w, 22);
		blit(x + w, y, 180, 0, 2, 22);
		blit(x - 1 + 20 * inventory->selected, y - 1, 0, 22, 24, 24);
		blit(x + ITEMS * 20 + 4, y + 9, 242, 252, 14, 4, 14, 4); // "..."

		if (picked >= 0 && picked < ITEMS) // yellow underline on the moved slot
			fill(x + picked * 20 + 3, y + 19, x + picked * 20 + 19, y + 21, 0xffffff55);

		for (int i = 0; i < ITEMS; ++i) {
			const ItemInstance* item = inventory->getLinked(i);
			if (!item) continue;
			const float ix = (float)(x + 3 + i * 20), iy = (float)(y + 3);
			glColor4f2(1, 1, 1, 1);
			ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, item, ix, iy, true);
			glColor4f2(1, 1, 1, 1);
			ItemRenderer::renderGuiItemDecorations(item, ix, iy);
			if (!minecraft->isCreativeMode() && item->count > 1) {
				char count[12];
				snprintf(count, sizeof(count), "%d", (int)item->count);
				drawString(minecraft->font, count,
					(int)ix + 17 - minecraft->font->width(count), (int)iy + 9, 0xffffffff);
			}
		}
		glColor4f2(1, 1, 1, 1);
	}
};

#endif /*NET_MINECRAFT_CLIENT_GUI_COMPONENTS__HotbarView_H__*/
