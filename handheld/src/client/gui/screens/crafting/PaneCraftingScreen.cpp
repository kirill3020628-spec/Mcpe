#include "PaneCraftingScreen.h"
#include "../../Font.h"
#include "../../components/NinePatch.h"
#include "../../components/HotbarView.h"
#include "../../../Minecraft.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/Tesselator.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../../world/item/Item.h"
#include "../../../../world/item/crafting/Recipes.h"
#include "../../../../world/item/ItemCategory.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/entity/item/ItemEntity.h"
#include "../../../../world/level/Level.h"
#include "../../../../world/item/DyePowderItem.h"
#include "../../../../world/item/crafting/Recipe.h"
#include "../../../../platform/input/Mouse.h"
#include "../../../../util/Mth.h"

#include <algorithm>
#include <cstdio>

namespace {
const int ROW_H = 18;
const int LIST_HEADER = 14;
const int HEADER = 24;
const int PAD = 5;
const int SIDE_W = 64; // result and CRAFT button

bool craftableFirst(CItem* a, CItem* b) {
	if (a->canCraft() != b->canCraft()) return a->canCraft();
	return a->sortText < b->sortText;
}
}

PaneCraftingScreen::PaneCraftingScreen(int craftingSize)
:	currentItem(NULL),
	btnInv(1, "Inv"),
	btnCraftTab(2, "Craft"),
	btnClose(3, "X"),
	btnCraft(4, "CRAFT"),
	craftingSize(craftingSize),
	numCategories(4),
	categoryMask(15),
	_winX(0), _winY(0), _winW(0), _winH(0),
	_listX(0), _listY(0), _listW(0), _rows(1),
	_gridX(0), _gridY(0), _cell(24),
	_scroll(0), _pressScroll(0), _pressY(0),
	_pressed(false), _scrolled(false)
{
}

PaneCraftingScreen::~PaneCraftingScreen() {
	for (unsigned int i = 0; i < _items.size(); ++i)
		delete _items[i];
}

// Only the hand-held 2x2 screen has the Inv / Craft tabs.
int PaneCraftingScreen::gridSize() const {
	return craftingSize == Recipe::SIZE_2X2 ? 2 : 3;
}

void PaneCraftingScreen::init() {
	if (gridSize() == 2) {
		buttons.push_back(&btnInv);
		buttons.push_back(&btnCraftTab);
		btnCraftTab.selected = true;
	}
	buttons.push_back(&btnClose);
	buttons.push_back(&btnCraft);

	const RecipeList& all = Recipes::getInstance()->getRecipes();
	RecipeList filtered;
	filtered.reserve(all.size());
	for (unsigned int i = 0; i < all.size(); ++i)
		if (craftingSize >= all[i]->getCraftingSize())
			filtered.push_back(all[i]);
	filterRecipes(filtered);

	for (unsigned int i = 0; i < filtered.size(); ++i)
		addItem(filtered[i]);

	recheckRecipes();
	currentItem = _list.empty() ? NULL : _list[0];
}

void PaneCraftingScreen::setupPositions() {
	const int n = gridSize();
	const int freeH = height - HotbarView::HEIGHT - 3;
	const int maxH = freeH - HEADER - PAD;

	_listW = Mth::Min(130, width * 36 / 100);
	_cell = Mth::Min(26, Mth::Min((maxH - 12) / n,
		(width - _listW - SIDE_W - 12 - 2 * PAD - 4) / n));
	// Four list rows if they fit, and never less than the grid needs
	const int contentH = Mth::Min(maxH, Mth::Max(n * _cell + 12, LIST_HEADER + 4 * ROW_H + 1));
	_rows = Mth::Max(1, (contentH - LIST_HEADER - 1) / ROW_H);

	_winW = 2 * PAD + _listW + 6 + n * _cell + 6 + SIDE_W;
	_winH = HEADER + contentH + PAD;
	_winX = (width - _winW) / 2;
	_winY = Mth::Max(0, (freeH - _winH) / 2);

	_listX = _winX + PAD;
	_listY = _winY + HEADER;
	_gridX = _listX + _listW + 6;
	_gridY = _listY + (contentH - 12 - n * _cell) / 2;

	btnInv.x = _winX + PAD;           btnInv.width = 48;
	btnCraftTab.x = _winX + PAD + 50; btnCraftTab.width = 52;
	btnClose.width = 22;
	btnClose.x = _winX + _winW - btnClose.width - PAD;
	btnInv.y = btnCraftTab.y = btnClose.y = _winY + 2;
	btnInv.height = btnCraftTab.height = btnClose.height = 20;

	btnCraft.x = _gridX + n * _cell + 6;
	btnCraft.width = SIDE_W;
	btnCraft.height = 28;
	btnCraft.y = _listY + 34;
}

void PaneCraftingScreen::removed() {
	minecraft->gui.inventoryUpdated();
}

void PaneCraftingScreen::drawBox(int x, int y, int w, int h, int color) {
	fill(x, y, x + w, y + h, 0xff373737);
	fill(x + 1, y + 1, x + w - 1, y + h - 1, color);
}

void PaneCraftingScreen::drawItem(const ItemInstance& item, int x, int y) {
	ItemInstance shown = item;
	if (shown.getAuxValue() == -1) shown.setAuxValue(0);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(font, minecraft->textures, &shown, (float)x, (float)y, true);
	glColor4f2(1, 1, 1, 1);
}

void PaneCraftingScreen::render(int xm, int ym, float a) {
	if (_pressed && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		if (Mth::abs((float)(my - _pressY)) > 6) _scrolled = true;
		if (_scrolled) _scroll = _pressScroll - (my - _pressY) / ROW_H;
	}
	_scroll = Mth::Max(0, Mth::Min(_scroll, (int)_list.size() - _rows));

	glDisable2(GL_DEPTH_TEST);
	fill(0, 0, width, height, 0x65000000); // the world stays visible
	fill(_winX, _winY, _winX + _winW, _winY + _winH, 0xffc6c6c6);
	fill(_winX + 2, _winY + 2, _winX + _winW - 2, _winY + _winH - 2, 0xff4a4a4a);

	if (gridSize() == 3)
		drawString(font, numCategories == 1 ? "Stonecutter" : "Crafting Table",
			_winX + PAD + 2, _winY + 8, 0xffffffff);

	// "Available" list
	drawBox(_listX, _listY, _listW, LIST_HEADER + _rows * ROW_H + 1, 0xff555555);
	drawString(font, "Available", _listX + 5, _listY + 3, 0xffffffff);
	fill(_listX, _listY + LIST_HEADER - 1, _listX + _listW, _listY + LIST_HEADER, 0xff373737);
	for (int i = 0; i < _rows && _scroll + i < (int)_list.size(); ++i) {
		CItem* item = _list[_scroll + i];
		const int y = _listY + LIST_HEADER + i * ROW_H;
		if (item == currentItem)
			fill(_listX + 1, y, _listX + _listW - 1, y + ROW_H, 0xff4a7a3a);
		drawItem(item->item, _listX + 3, y + 1);

		std::string name = item->text;
		while (name.length() > 1 && font->width(name) > _listW - 24)
			name.erase(name.length() - 1);
		drawString(font, name, _listX + 22, y + 5, item->canCraft() ? 0xffffffff : 0xff909090);
	}

	// Ingredients: one cell per kind, green if there is enough of it
	const int n = gridSize();
	for (int i = 0; i < n * n; ++i) {
		const int x = _gridX + (i % n) * _cell;
		const int y = _gridY + (i / n) * _cell;
		if (!currentItem || i >= (int)currentItem->neededItems.size()) {
			drawBox(x, y, _cell, _cell, 0xff8b8b8b);
			continue;
		}
		CItem::ReqItem& req = currentItem->neededItems[i];
		drawBox(x, y, _cell, _cell, req.enough() ? 0xff4f8f4f : 0xff9a4545);
		drawItem(req.item, x + (_cell - 16) / 2, y + (_cell - 16) / 2 - 2);

		char count[24];
		snprintf(count, sizeof(count), "%d/%d", Mth::Min(99, req.has), (int)req.item.count);
		drawString(font, count, x + _cell - 1 - font->width(count), y + _cell - 9, 0xffffffff);
	}

	btnCraft.active = currentItem && currentItem->canCraft();
	if (currentItem) {
		// Result above the button, its name under the grid
		const int rx = btnCraft.x + btnCraft.width / 2 - 13;
		const int ry = btnCraft.y - 30;
		drawBox(rx, ry, 26, 26, 0xff8b8b8b);
		drawItem(currentItem->item, rx + 5, ry + 5);
		if (currentItem->item.count > 1) {
			char count[12];
			snprintf(count, sizeof(count), "%d", (int)currentItem->item.count);
			drawString(font, count, rx + 25 - font->width(count), ry + 17, 0xffffffff);
		}
		// Full name, centred under the grid and button, kept inside the window
		const int nameW = font->width(currentItem->text);
		const int right = _winX + _winW - PAD;
		int nameX = (_gridX + right - nameW) / 2;
		nameX = Mth::Max(_winX + PAD, Mth::Min(nameX, right - nameW));
		const int nameY = Mth::Max(_gridY + n * _cell, btnCraft.y + btnCraft.height) + 2;
		drawString(font, currentItem->text, nameX, nameY, 0xffffffff);
	}

	HotbarView().draw(minecraft, width, height);
	super::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

void PaneCraftingScreen::mouseClicked(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = true;
		_scrolled = false;
		_pressY = y;
		_pressScroll = _scroll;
	}
	super::mouseClicked(x, y, buttonNum);
}

void PaneCraftingScreen::mouseReleased(int x, int y, int buttonNum) {
	if (_pressed && buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = false;
		if (!_scrolled) {
			const int top = _listY + LIST_HEADER;
			if (x >= _listX && x < _listX + _listW && y >= top && y < top + _rows * ROW_H) {
				const int index = _scroll + (y - top) / ROW_H;
				if (index < (int)_list.size()) currentItem = _list[index];
			}
			const int slot = HotbarView::slotAt(x, y, width, height);
			if (slot == HotbarView::ITEMS) { minecraft->setScreen(NULL); return; }
			if (slot >= 0) minecraft->player->inventory->selectSlot(slot);
		}
	}
	super::mouseReleased(x, y, buttonNum);
}

void PaneCraftingScreen::buttonClicked(Button* button) {
	if (button == &btnCraft)
		craftSelectedItem();
	else if (button == &btnClose)
		minecraft->setScreen(NULL);
	else if (button == &btnInv)
		minecraft->screenChooser.setScreen(SCREEN_BLOCKSELECTION);
}

void PaneCraftingScreen::recheckRecipes() {
	ItemPack ip;

	Inventory* inv = minecraft->player->inventory;
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inv->getContainerSize(); ++i) {
		if (ItemInstance* item = inv->getItem(i))
			ip.add(ItemPack::getIdForItemInstance(item), item->count);
	}

	for (unsigned int i = 0; i < _items.size(); ++i) {
		CItem* item = _items[i];
		item->neededItems.clear();
		item->setCanCraft(true);

		Recipe* recipe = item->recipe;
		item->inventoryCount = ip.getCount(ItemPack::getIdForItemInstance(&item->item));
		//item->maxBuildCount = recipe->getMaxCraftCount(ip);
		// Override the canCraft thing, since I'm too lazy
		// to fix the above (commented out) function
		std::vector<ItemInstance> items = recipe->getItemPack().getItemInstances();
		for (unsigned int j = 0; j < items.size(); ++j) {
			ItemInstance& jtem = items[j];
			int has = 0;
			if (!Recipe::isAnyAuxValue(&jtem) && (jtem.getAuxValue() == Recipe::ANY_AUX_VALUE)) {
				// If the aux value on the item matters, but the recipe says it doesn't,
				// use this override (by fetching all items with aux-ids 0-15)
				ItemInstance aux(jtem);
				for (int i = 0; i < 16; ++i) {
					aux.setAuxValue(i);
					has += ip.getCount(ItemPack::getIdForItemInstance(&aux));
				}
			} else {
				// Else just use the normal aux-value rules
				has = ip.getCount(ItemPack::getIdForItemInstance(&jtem));
			}
			CItem::ReqItem req(jtem, has);
			item->neededItems.push_back(req);
			item->setCanCraft(item->canCraft() && req.enough());
		}
	}
	std::stable_sort(_list.begin(), _list.end(), craftableFirst);
}

void PaneCraftingScreen::addItem( Recipe* recipe )
{
	ItemInstance instance = recipe->getResultItem();
	Item* item = instance.getItem();
	CItem* ci = new CItem(instance, recipe, instance.getName());
	if (item->id == Tile::cloth->id)
		ci->sortText = "Wool " + ci->text;
	if (item->id == Item::dye_powder->id)
		ci->sortText = "ZDye " + ci->text;
	_items.push_back(ci);

	if (item->category >= 0 && (item->category & categoryMask) != 0)
		_list.push_back(ci);
}

void PaneCraftingScreen::keyPressed( int eventKey )
{
	if (eventKey == Keyboard::KEY_ESCAPE)
		minecraft->setScreen(NULL);
	else
		super::keyPressed(eventKey);
}

bool PaneCraftingScreen::handleBackEvent(bool isDown)
{
	if (!isDown) minecraft->setScreen(NULL);
	return true;
}

void PaneCraftingScreen::craftSelectedItem()
{
	if (!currentItem)
		return;
    if (!currentItem->canCraft())
        return;

	ItemInstance resultItem = currentItem->item;

	if (minecraft->player) {
		// Remove all items required for the recipe and ...
		for (unsigned int i = 0; i < currentItem->neededItems.size(); ++i) {
			CItem::ReqItem& req = currentItem->neededItems[i];

            // If the recipe allows any aux-value as ingredients, first deplete
            // aux == 0 from inventory. Since I'm not sure if this always is
            // correct, let's only do it for ingredient sandstone for now.
            ItemInstance toRemove = req.item;

            if (Tile::sandStone->id == req.item.id
             && Recipe::ANY_AUX_VALUE == req.item.getAuxValue()) {
                 toRemove.setAuxValue(0);
                 toRemove.count = minecraft->player->inventory->removeResource(toRemove, true);
                 toRemove.setAuxValue(Recipe::ANY_AUX_VALUE);
            }

            if (toRemove.count > 0) {
                minecraft->player->inventory->removeResource(toRemove);
            }
		}
		// ... add the new one! (in this order, to fill empty slots better)
		// if it doesn't fit, throw it on the ground!
		if (!minecraft->player->inventory->add(&resultItem)) {
			minecraft->player->drop(new ItemInstance(resultItem), false);
		}

		recheckRecipes();
	}
}

bool PaneCraftingScreen::renderGameBehind()
{
	return true;
}

bool PaneCraftingScreen::closeOnPlayerHurt() {
	return true;
}

void PaneCraftingScreen::filterRecipes(RecipeList& recipes) {
	for (int i = recipes.size() - 1; i >= 0; --i) {
		if (!filterRecipe(*recipes[i]))
			recipes.erase(recipes.begin() + i);
	}
}

void PaneCraftingScreen::setSingleCategoryAndIcon(int categoryBitmask, int categoryIcon) {
	assert(!minecraft && "setSingleCategoryAndIcon needs to be called from subclass constructor!\n");
	numCategories = 1;
	categoryMask = categoryBitmask;
}

//
// Craft button
//
CraftButton::CraftButton( int id)
:	super(id, ""),
	bg(NULL),
	bgSelected(NULL),
	numItems(0)
{
}

CraftButton::~CraftButton()
{
	delete bg;
	delete bgSelected;
}

void CraftButton::setSize(float w, float h ) {
	this->width = (int)w;
	this->height = (int)h;

	if (bg && bgSelected) {
		bg->setSize(w, h);
		bgSelected->setSize(w, h);
	}
}

void CraftButton::init( Textures* textures)
{
	NinePatchFactory builder(textures, "gui/spritesheet.png");
	bg = builder.createSymmetrical(IntRectangle(112, 0, 8, 67), 2, 2);
	bgSelected = builder.createSymmetrical(IntRectangle(120, 0, 8, 67), 2, 2);
}

IntRectangle CraftButton::getItemPos( int i )
{
	return IntRectangle();
}

void CraftButton::renderBg(Minecraft* minecraft, int xm, int ym) {
	if (!bg || !bgSelected)
		return;
	//fill(x+1, y+1, x+w-1, y+h-1, 0xff999999);

	bool hovered = active && (minecraft->useTouchscreen()?
		(_currentlyDown && xm >= x && ym >= y && xm < x + width && ym < y + height) : false);

	if (hovered || selected)
		bgSelected->draw(Tesselator::instance, (float)x, (float)y);
	else
		bg->draw(Tesselator::instance, (float)x, (float)y);
}
