#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__ContainerWindow_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__ContainerWindow_H__

// Common look of the windowed container screens (as the Crafting Table)

#include "HotbarView.h"
#include "Button.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/Mth.h"

#include <cstdio>
#include <string>

// Scrollable grid of square cells with tap / drag / hold tracking
struct SlotGrid {
	int x, y, cols, rows, size, count, row;
	bool down, scrolled;
	int pressY, pressRow, pressIndex;
	float pressTime;

	SlotGrid()
	:	x(0), y(0), cols(7), rows(3), size(22), count(0), row(0),
		down(false), scrolled(false), pressY(0), pressRow(0), pressIndex(-1), pressTime(0)
	{}

	int totalRows() const { return (count + cols - 1) / cols; }
	int width() const { return cols * size; }
	int height() const { return rows * size; }
	bool inside(int px, int py) const { return px >= x && px < x + width() && py >= y && py < y + height(); }

	int indexAt(int px, int py) const {
		if (!inside(px, py)) return -1;
		const int i = (row + (py - y) / size) * cols + (px - x) / size;
		return i < count ? i : -1;
	}
	/** false if the item is scrolled out of view */
	bool cellPos(int index, int& cx, int& cy) const {
		const int r = index / cols - row;
		cx = x + (index % cols) * size;
		cy = y + r * size;
		return r >= 0 && r < rows;
	}
	void press(int px, int py) {
		if (!inside(px, py)) return;
		down = true;
		scrolled = false;
		pressY = py;
		pressRow = row;
		pressIndex = indexAt(px, py);
		pressTime = getTimeS();
	}
	/** Call every frame with the pointer's GUI y */
	void update(int py) {
		if (down && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
			if (Mth::abs((float)(py - pressY)) > 6) scrolled = true;
			if (scrolled) row = pressRow - (py - pressY) / size;
		}
		row = Mth::Max(0, Mth::Min(row, totalRows() - rows));
	}
	/** 0..1 while a cell is held, negative otherwise */
	float holdShare(int itemCount) const {
		if (!down || scrolled || pressIndex < 0) return -1;
		return (getTimeS() - pressTime - 0.2f) / (0.7f + 0.01f * itemCount);
	}
	/** Tapped index or -1 */
	int release(int px, int py) {
		const bool tap = down && !scrolled && pressIndex >= 0 && indexAt(px, py) == pressIndex;
		down = false;
		return tap ? pressIndex : -1;
	}
};

class ContainerWindow: public GuiComponent
{
public:
	static const int HEADER = 24;
	static const int PAD = 5;
	static const int LABEL = 11;
	static const int BOTTOM = 34; // hotbar and hearts

	int x, y, w, h;

	ContainerWindow(): x(0), y(0), w(0), h(0) {}

	static int cellSize(int screenW, int screenH, int rows, int columns, int extraW, int maxSize) {
		const int byH = (screenH - BOTTOM - HEADER - LABEL - PAD) / rows;
		const int byW = (screenW - 2 * PAD - extraW - 4) / columns;
		return Mth::Max(18, Mth::Min(maxSize, Mth::Min(byH, byW)));
	}

	void layout(int screenW, int screenH, int contentW, int contentH, Button& close) {
		w = contentW + 2 * PAD;
		h = HEADER + contentH + PAD;
		x = (screenW - w) / 2;
		y = Mth::Max(0, (screenH - BOTTOM - h) / 2);
		close.width = 22;
		close.height = 20;
		close.x = x + w - close.width - PAD;
		close.y = y + 2;
	}

	void drawFrame(Minecraft* minecraft, int screenW, int screenH, const char* title) {
		fill(0, 0, screenW, screenH, 0x90000000);
		fill(x, y, x + w, y + h, 0xffc6c6c6);
		fill(x + 2, y + 2, x + w - 2, y + h - 2, 0xff4a4a4a);
		drawString(minecraft->font, title, x + PAD + 2, y + 8, 0xffffffff);
	}

	void label(Minecraft* minecraft, const std::string& text, int px, int py) {
		drawString(minecraft->font, text, px, py, 0xffffffff);
	}

	/** `share`: hold progress, negative for none */
	void drawSlot(Minecraft* minecraft, int px, int py, int s, const ItemInstance* item,
			int color = 0xff8b8b8b, bool selected = false, float share = -1) {
		const int b = selected ? 2 : 1;
		fill(px, py, px + s, py + s, selected ? 0xffffffff : 0xff373737);
		fill(px + b, py + b, px + s - b, py + s - b, color);
		if (share > 0) {
			const int bar = (int)((s - 2) * Mth::Min(share, 1.0f));
			fill(px + 1, py + s - 1 - bar, px + s - 1, py + s - 1, 0xff4f8f4f);
		}
		if (!item || item->isNull()) return;

		ItemInstance shown = *item;
		if (shown.getAuxValue() == -1) shown.setAuxValue(0);
		const float ix = (float)(px + (s - 16) / 2), iy = (float)(py + (s - 16) / 2);
		glColor4f2(1, 1, 1, 1);
		ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &shown, ix, iy, true);
		glColor4f2(1, 1, 1, 1);
		ItemRenderer::renderGuiItemDecorations(&shown, ix, iy);
		if (item->count > 1) {
			char text[12];
			snprintf(text, sizeof(text), "%d", (int)item->count);
			drawString(minecraft->font, text, px + s - 1 - minecraft->font->width(text), py + s - 9, 0xffffffff);
		}
	}

	void drawScrollBar(const SlotGrid& g) {
		const int total = g.totalRows();
		if (total <= g.rows) return;
		const int knob = g.height() * g.rows / total;
		const int top = g.y + (g.height() - knob) * g.row / (total - g.rows);
		fill(g.x + g.width() + 1, top, g.x + g.width() + 4, top + knob, 0xffc0c0c0);
	}
};

#endif
