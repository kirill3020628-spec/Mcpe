#include "TouchIngameBlockSelectionScreen.h"
#include "../crafting/WorkbenchScreen.h"
#include "../ArmorScreen.h"
#include "../../Font.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/gles.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../Minecraft.h"
#include "../../../sound/SoundEngine.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/item/ItemInstance.h"
#include "../../../../world/item/crafting/Recipe.h"
#include "../../../../platform/input/Mouse.h"
#include "../../../../util/Mth.h"

#include <cstdio>

namespace {
const int COLS = 7;
const int ROWS = 3;
const int HOTBAR = 7;
const int HEADER = 24;
}

namespace Touch {

IngameBlockSelectionScreen::IngameBlockSelectionScreen()
:	bBack(1, "Back"),
	bTabA(2, "Inv"),
	bTabB(3, "Craft"),
	bClose(4, "X"),
	_tab(0),
	_picked(-1),
	_size(24), _gridX(0), _gridY(0), _hotX(0), _hotY(0),
	_row(0),
	_pressed(false), _scrolled(false),
	_pressY(0), _pressRow(0)
{
}

void IngameBlockSelectionScreen::init()
{
	if (minecraft->isCreativeMode()) {
		bTabA.msg = "Blocks";
		bTabB.msg = "Items";
	}
	buttons.push_back(&bBack);
	buttons.push_back(&bTabA);
	buttons.push_back(&bTabB);
	buttons.push_back(&bClose);
	updateSlots();
}

void IngameBlockSelectionScreen::setupPositions()
{
	_size = Mth::Min(26, (height - HEADER - 14) / (ROWS + 1));
	_size = Mth::Min(_size, (width - 84) / COLS);

	_gridX = 6;
	_gridY = HEADER + 3;
	_hotX = (width - (HOTBAR + 1) * _size) / 2;
	_hotY = height - _size - 3;

	bBack.x = 2;   bBack.y = 2;  bBack.width = 44;
	bTabA.x = 50;  bTabA.y = 2;  bTabA.width = 52;
	bTabB.x = 104; bTabB.y = 2;  bTabB.width = 52;
	bClose.width = 22;
	bClose.x = width - bClose.width - 2; bClose.y = 2;
	bBack.height = bTabA.height = bTabB.height = bClose.height = 20;

	bTabA.selected = !minecraft->isCreativeMode() || _tab == 0;
	bTabB.selected = minecraft->isCreativeMode() && _tab == 1;
}

void IngameBlockSelectionScreen::removed()
{
	minecraft->gui.inventoryUpdated();
}

void IngameBlockSelectionScreen::updateSlots()
{
	Inventory* inventory = minecraft->player->inventory;
	const bool creative = minecraft->isCreativeMode();

	_slots.clear();
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inventory->getContainerSize(); ++i) {
		if (creative) {
			const ItemInstance* item = inventory->getItem(i);
			if (!item || (item->id < 256) != (_tab == 0)) continue;
		}
		_slots.push_back(i);
	}
}

void IngameBlockSelectionScreen::drawSlot(int x, int y, const ItemInstance* item, bool active, bool picked)
{
	const int s = _size;
	const int border = picked ? 0xffffff55 : (active ? 0xffffffff : 0xff373737);
	fill(x, y, x + s, y + s, border);
	const int b = (picked || active) ? 2 : 1;
	fill(x + b, y + b, x + s - b, y + s - b, 0xff8b8b8b);
	if (!item) return;

	const float ix = (float)(x + (s - 16) / 2), iy = (float)(y + (s - 16) / 2);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(font, minecraft->textures, item, ix, iy, true);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItemDecorations(item, ix, iy);

	if (!minecraft->isCreativeMode() && item->count > 1) {
		char count[12];
		snprintf(count, sizeof(count), "%d", (int)item->count);
		drawString(font, count, x + s - 1 - font->width(count), y + s - 9, 0xffffffff);
	}
}

// Four armour slots and the player figure; tapping opens the armour screen
void IngameBlockSelectionScreen::renderArmorPanel()
{
	const int x = _gridX + COLS * _size + 6;
	const int h = ROWS * _size;
	const int slot = h / 4;
	fill(x, _gridY, width - 6, _gridY + h, 0xff555555);
	for (int i = 0; i < 4; ++i) {
		const int y = _gridY + i * slot;
		fill(x + 2, y + 1, x + 2 + slot - 2, y + slot - 1, 0xff373737);
		fill(x + 3, y + 2, x + slot - 1, y + slot - 2, 0xff8b8b8b);
	}
	const int cx = (x + slot + width - 6) / 2;
	const int u = Mth::Max(1, h / 36);
	const int top = _gridY + (h - 32 * u) / 2;
	fill(cx - 4 * u, top,          cx + 4 * u, top + 8 * u,  0xffb08060); // head
	fill(cx - 8 * u, top + 8 * u,  cx + 8 * u, top + 20 * u, 0xff2a9d9d); // body, arms
	fill(cx - 4 * u, top + 20 * u, cx + 4 * u, top + 32 * u, 0xff3b3b9d); // legs
}

void IngameBlockSelectionScreen::render(int xm, int ym, float a)
{
	Inventory* inventory = minecraft->player->inventory;

	if (_pressed && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		if (Mth::abs((float)(my - _pressY)) > 6) _scrolled = true;
		if (_scrolled) _row = _pressRow - (my - _pressY) / _size;
	}
	const int rows = ((int)_slots.size() + COLS - 1) / COLS;
	_row = Mth::Max(0, Mth::Min(_row, rows - ROWS));

	glDisable2(GL_DEPTH_TEST);
	renderBackground();
	// Opaque, so the HUD hotbar does not show through
	fill(0, 0, width, _gridY + ROWS * _size + 3, 0xff2b2b2b);
	fill(_hotX - 3, _hotY - 3, _hotX + (HOTBAR + 1) * _size + 3, height, 0xff2b2b2b);

	for (int i = 0; i < COLS * ROWS; ++i) {
		const int index = _row * COLS + i;
		const int slot = index < (int)_slots.size() ? _slots[index] : -1;
		drawSlot(_gridX + (i % COLS) * _size, _gridY + (i / COLS) * _size,
			slot >= 0 ? inventory->getItem(slot) : NULL, false, slot >= 0 && slot == _picked);
	}
	if (rows > ROWS) { // scroll bar
		const int x = _gridX + COLS * _size + 1, h = ROWS * _size;
		const int knob = h * ROWS / rows;
		const int y = _gridY + (h - knob) * _row / (rows - ROWS);
		fill(x, y, x + 3, y + knob, 0xffc0c0c0);
	}

	if (!minecraft->isCreativeMode())
		renderArmorPanel();

	for (int i = 0; i < HOTBAR; ++i)
		drawSlot(_hotX + i * _size, _hotY, inventory->getLinked(i),
			inventory->selected == i, _picked == i);
	// "..." closes the inventory, as it opened it
	const int mx = _hotX + HOTBAR * _size;
	drawSlot(mx, _hotY, NULL, false, false);
	drawCenteredString(font, "...", mx + _size / 2, _hotY + _size / 2 - 5, 0xffffffff);

	Screen::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

void IngameBlockSelectionScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = true;
		_scrolled = false;
		_pressY = y;
		_pressRow = _row;
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void IngameBlockSelectionScreen::mouseReleased(int x, int y, int buttonNum)
{
	// The finger that opened this screen must not count as a tap
	if (_pressed && buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = false;
		if (!_scrolled) {
			if (x >= _gridX && x < _gridX + COLS * _size
					&& y >= _gridY && y < _gridY + ROWS * _size) {
				const int index = (_row + (y - _gridY) / _size) * COLS + (x - _gridX) / _size;
				if (index < (int)_slots.size()) tapGrid(_slots[index]);
			}
			else if (y >= _hotY && x >= _hotX && x < _hotX + (HOTBAR + 1) * _size) {
				const int i = (x - _hotX) / _size;
				if (i == HOTBAR) { minecraft->setScreen(NULL); return; }
				tapHotbar(i);
			}
			else if (!minecraft->isCreativeMode() && x > _gridX + COLS * _size + 4
					&& y >= _gridY && y < _gridY + ROWS * _size) {
				minecraft->setScreen(new ArmorScreen());
				return;
			}
		}
	}
	Screen::mouseReleased(x, y, buttonNum);
}

int IngameBlockSelectionScreen::findSlot(const ItemInstance* item)
{
	Inventory* inventory = minecraft->player->inventory;
	if (!item) return -1;
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inventory->getContainerSize(); ++i)
		if (inventory->getItem(i) == item) return i;
	return -1;
}

void IngameBlockSelectionScreen::tapGrid(int slot)
{
	Inventory* inventory = minecraft->player->inventory;

	if (minecraft->isCreativeMode()) { // straight into the active slot
		inventory->moveToSelectionSlot(inventory->selected, slot, true);
		minecraft->gui.flashSlot(inventory->selected);
		_picked = -1;
		playPop();
		return;
	}

	if (_picked < 0) {
		if (inventory->getItem(slot)) _picked = slot;
		return;
	}
	if (_picked >= HOTBAR) {
		inventory->moveStack(_picked, slot);
	} else if (inventory->getItem(slot)) {
		inventory->moveToSelectionSlot(_picked, slot, true);
	} else {
		inventory->moveStack(findSlot(inventory->getLinked(_picked)), slot);
	}
	_picked = -1;
	playPop();
}

void IngameBlockSelectionScreen::tapHotbar(int hotbar)
{
	Inventory* inventory = minecraft->player->inventory;
	inventory->selectSlot(hotbar);

	if (_picked < 0) {
		if (!minecraft->isCreativeMode() && inventory->getLinked(hotbar)) _picked = hotbar;
		return;
	}
	if (_picked >= HOTBAR) {
		inventory->moveToSelectionSlot(hotbar, _picked, true);
	} else if (_picked != hotbar) {
		const int from = findSlot(inventory->getLinked(_picked));
		const int to = findSlot(inventory->getLinked(hotbar));
		if (from >= 0) inventory->moveToSelectionSlot(hotbar, from, to < 0);
		if (to >= 0) inventory->moveToSelectionSlot(_picked, to, false);
	}
	_picked = -1;
	playPop();
}

void IngameBlockSelectionScreen::playPop()
{
	minecraft->soundEngine->playUI("random.pop2", 1.0f, 0.3f);
}

void IngameBlockSelectionScreen::buttonClicked(Button* button)
{
	if (button->id == bBack.id || button->id == bClose.id) {
		minecraft->setScreen(NULL);
		return;
	}
	if (minecraft->isCreativeMode()) {
		_tab = button->id == bTabB.id ? 1 : 0;
		_row = 0;
		updateSlots();
		setupPositions();
	}
	else if (button->id == bTabB.id) {
		minecraft->setScreen(new WorkbenchScreen(Recipe::SIZE_2X2));
	}
}

bool IngameBlockSelectionScreen::handleBackEvent(bool isDown)
{
	if (!isDown) minecraft->setScreen(NULL);
	return true;
}

}
