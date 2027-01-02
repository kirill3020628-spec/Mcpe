#include "TouchIngameBlockSelectionScreen.h"
#include "../crafting/WorkbenchScreen.h"
#include "../../components/HotbarView.h"
#include "../../Font.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/gles.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../renderer/entity/EntityRenderDispatcher.h"
#include "../../../renderer/Tesselator.h"
#include "../../../Minecraft.h"
#include "../../../sound/SoundEngine.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/item/ItemInstance.h"
#include "../../../../world/item/ArmorItem.h"
#include "../../../../world/entity/item/ItemEntity.h"
#include "../../../../world/level/Level.h"
#include "../../../../world/item/crafting/Recipe.h"
#include "../../../../platform/input/Mouse.h"
#include "../../../../util/Mth.h"

#include <cstdio>

namespace {
const int COLS = 7;
const int ROWS = 3;
const int HOTBAR = HotbarView::ITEMS;
const int HEADER = 24;
const int PAD = 5;
}

namespace Touch {

IngameBlockSelectionScreen::IngameBlockSelectionScreen()
:	bTabA(2, "Inv"),
	bTabB(3, "Craft"),
	bClose(4, "X"),
	_tab(0),
	_picked(-1),
	_size(24), _gridX(0), _gridY(0),
	_armorX(0), _armorY(0), _armorSize(22),
	_winX(0), _winY(0), _winW(0), _winH(0),
	_playerW(0),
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
	buttons.push_back(&bTabA);
	buttons.push_back(&bTabB);
	buttons.push_back(&bClose);
	updateSlots();
}

void IngameBlockSelectionScreen::setupPositions()
{
	const bool creative = minecraft->isCreativeMode();
	// Room for the window's content: above the hotbar, under the tab row
	const int freeH = height - HotbarView::HEIGHT - 3;
	const int maxH = freeH - HEADER - PAD;

	_armorSize = Mth::Min(22, maxH / 4);
	_size = Mth::Min(24, maxH / ROWS);
	_size = Mth::Min(_size, (width - (creative ? 0 : _armorSize + 60) - 2 * PAD - 8) / COLS);

	const int gridW = COLS * _size;
	const int gridH = ROWS * _size;
	const int contentH = creative ? gridH : Mth::Max(gridH, 4 * _armorSize);
	_playerW = creative ? 0 : Mth::Min(64, width - 2 * PAD - gridW - _armorSize - 14);

	// 5 px right of the grid hold the scroll bar
	_winW = 2 * PAD + gridW + 5 + (creative ? 0 : 1 + _armorSize + 4 + _playerW);
	_winH = HEADER + contentH + PAD;
	_winX = (width - _winW) / 2;
	_winY = Mth::Max(0, (freeH - _winH) / 2);

	_gridX = _winX + PAD;
	_gridY = _winY + HEADER + (contentH - gridH) / 2;
	_armorX = _gridX + gridW + 6;
	_armorY = _winY + HEADER + (contentH - 4 * _armorSize) / 2;

	// Tabs and X sit on the window's top edge
	bTabA.x = _winX + PAD;      bTabA.width = 52;
	bTabB.x = _winX + PAD + 54; bTabB.width = 52;
	bClose.width = 22;
	bClose.x = _winX + _winW - bClose.width - PAD;
	bTabA.y = bTabB.y = bClose.y = _winY + 2;
	bTabA.height = bTabB.height = bClose.height = 20;

	bTabA.selected = !creative || _tab == 0;
	bTabB.selected = creative && _tab == 1;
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

void IngameBlockSelectionScreen::drawSlot(int x, int y, int s, const ItemInstance* item, bool active, bool picked)
{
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

// Worn armour in a column, then the 3D player
void IngameBlockSelectionScreen::renderArmorPanel()
{
	Player* player = (Player*)minecraft->player;
	for (int i = 0; i < 4; ++i) {
		const int y = _armorY + i * _armorSize;
		const ItemInstance* item = player->getArmor(i);
		if (item && !item->isNull()) {
			drawSlot(_armorX, y, _armorSize, item, false, false);
		} else {
			drawSlot(_armorX, y, _armorSize, NULL, false, false);
			glColor4f2(1, 1, 1, 1);
			minecraft->textures->loadAndBindTexture("gui/items.png");
			blit(_armorX + (_armorSize - 16) / 2, y + (_armorSize - 16) / 2,
				15 * 16, i * 16, 16, 16, 16, 16);
		}
	}

	const int x = _armorX + _armorSize + 4;
	const int w = _playerW;
	const int y = _winY + HEADER;
	const int h = _winH - HEADER - PAD;
	fill(x, y, x + w, y + h, 0xff101010);

	const float scale = Mth::Min((h - 8) / 2.1f, w / 1.3f);
	glClear(GL_DEPTH_BUFFER_BIT); // the model needs a clean depth buffer
	glEnable2(GL_DEPTH_TEST);
	renderPlayer(x + w * 0.5f, y + (h + 2.0f * scale) * 0.5f, scale);
	glDisable2(GL_DEPTH_TEST);
	glEnable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glColor4f2(1, 1, 1, 1);
}

// As ArmorScreen::renderPlayer, scaled to the panel
void IngameBlockSelectionScreen::renderPlayer(float x, float feetY, float scale)
{
	glPushMatrix();
	glTranslatef(x, feetY, -200);
	glScalef(-scale, scale, scale);
	glRotatef(180, 0, 0, 1);

	Player* player = (Player*)minecraft->player;
	const float oybr = player->yBodyRot, oyr = player->yRot, oxr = player->xRot;

	const float t = getTimeS();
	const float xtan = Mth::atan(10 * Mth::sin(t) / 40.0f) * +20;
	const float ytan = Mth::atan(10 * Mth::cos(t * 0.05f) / 40.0f) * -20;
	glRotatef(ytan, 1, 0, 0);

	player->yBodyRot = xtan;
	player->yRot = xtan + xtan;
	player->xRot = ytan;
	glTranslatef(0, player->heightOffset, 0);

	const float oldPos = player->walkAnimPos;
	const float oldSpeed = player->walkAnimSpeed;
	const float oldSpeedO = player->walkAnimSpeedO;
	player->walkAnimSpeedO = player->walkAnimSpeed = 0.25f;
	player->walkAnimPos = getTimeS() * 0.25f * 20; // 20 ticks per second

	EntityRenderDispatcher* rd = EntityRenderDispatcher::getInstance();
	rd->playerRotY = 180;
	rd->render(player, 0, 0, 0, 0, 1);

	player->walkAnimPos = oldPos;
	player->walkAnimSpeed = oldSpeed;
	player->walkAnimSpeedO = oldSpeedO;
	player->yBodyRot = oybr;
	player->yRot = oyr;
	player->xRot = oxr;
	glPopMatrix();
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
	fill(0, 0, width, height, 0x65000000); // the world stays visible
	fill(_winX, _winY, _winX + _winW, _winY + _winH, 0xffc6c6c6);
	fill(_winX + 2, _winY + 2, _winX + _winW - 2, _winY + _winH - 2, 0xff4a4a4a);

	for (int i = 0; i < COLS * ROWS; ++i) {
		const int index = _row * COLS + i;
		const int slot = index < (int)_slots.size() ? _slots[index] : -1;
		drawSlot(_gridX + (i % COLS) * _size, _gridY + (i / COLS) * _size, _size,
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

	HotbarView().draw(minecraft, width, height, _picked < HOTBAR ? _picked : -1);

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
			else if (HotbarView::slotAt(x, y, width, height) >= 0) {
				const int i = HotbarView::slotAt(x, y, width, height);
				if (i == HOTBAR) { minecraft->setScreen(NULL); return; }
				tapHotbar(i);
			}
			else if (!minecraft->isCreativeMode() && x >= _armorX && x < _armorX + _armorSize
					&& y >= _armorY && y < _armorY + 4 * _armorSize) {
				tapArmor((y - _armorY) / _armorSize);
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

bool IngameBlockSelectionScreen::equip(int inventorySlot)
{
	Player* player = (Player*)minecraft->player;
	const ItemInstance* item = minecraft->player->inventory->getItem(inventorySlot);
	if (!item || !ItemInstance::isArmorItem(item)) return false;

	ArmorItem* armor = (ArmorItem*)item->getItem();
	const int slot = armor->slot;
	ItemInstance oldArmor;
	ItemInstance* old = player->getArmor(slot);
	if (old && ItemInstance::isArmorItem(old)) oldArmor = *old;

	player->setArmor(slot, item);
	minecraft->player->inventory->removeItem(item);

	if (!oldArmor.isNull() && !minecraft->player->inventory->add(&oldArmor))
		player->drop(new ItemInstance(oldArmor), false);
	return true;
}

void IngameBlockSelectionScreen::tapArmor(int slot)
{
	Player* player = (Player*)minecraft->player;
	Inventory* inventory = minecraft->player->inventory;

	// A picked piece that belongs here is put on (swapping with the worn one)
	if (_picked >= 0) {
		const int from = _picked < HOTBAR ? findSlot(inventory->getLinked(_picked)) : _picked;
		const ItemInstance* item = from >= 0 ? inventory->getItem(from) : NULL;
		_picked = -1;
		if (item && ItemInstance::isArmorItem(item)
				&& ((ArmorItem*)item->getItem())->slot == slot && equip(from))
			playPop();
		return;
	}

	// Tap on worn armour takes it off
	ItemInstance* worn = player->getArmor(slot);
	if (worn && !worn->isNull()) {
		ItemInstance copy = *worn;
		player->setArmor(slot, NULL);
		if (!inventory->add(&copy))
			player->drop(new ItemInstance(copy), false);
		playPop();
		return;
	}

	// Tap on an empty slot puts on the first piece that fits
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inventory->getContainerSize(); ++i) {
		const ItemInstance* item = inventory->getItem(i);
		if (item && ItemInstance::isArmorItem(item)
				&& ((ArmorItem*)item->getItem())->slot == slot) {
			if (equip(i)) playPop();
			return;
		}
	}
}

void IngameBlockSelectionScreen::playPop()
{
	minecraft->soundEngine->playUI("random.pop2", 1.0f, 0.3f);
}

void IngameBlockSelectionScreen::buttonClicked(Button* button)
{
	if (button->id == bClose.id) {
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
