#include "StonecutterScreen.h"
#include "CraftingFilters.h"
#include "../../../Minecraft.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../../world/item/Item.h"
#include "../../../../world/item/ItemCategory.h"
#include "../../../../world/item/crafting/Recipes.h"
#include "../../../../world/item/crafting/Recipe.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/level/tile/Tile.h"

#include <algorithm>
#include <cstdio>

namespace {
bool craftableFirst(CItem* a, CItem* b) {
	if (a->canCraft() != b->canCraft()) return a->canCraft();
	return a->sortText < b->sortText;
}
}

StonecutterScreen::StonecutterScreen()
:	btnClose(3, "X"),
	current(NULL),
	slotX(0), inputY(0), resultY(0), slotSize(26)
{
}

StonecutterScreen::~StonecutterScreen() {
	for (unsigned int i = 0; i < _list.size(); ++i)
		delete _list[i];
}

void StonecutterScreen::init() {
	buttons.push_back(&btnClose);

	const RecipeList& all = Recipes::getInstance()->getRecipes();
	for (unsigned int i = 0; i < all.size(); ++i) {
		if (Recipe::SIZE_3X3 < all[i]->getCraftingSize()) continue;
		if (!CraftingFilters::isStonecutterItem(all[i]->getResultItem())) continue;
		ItemInstance instance = all[i]->getResultItem();
		Item* item = instance.getItem();
		if (item->category < 0 || !(item->category & ItemCategory::Structures)) continue;
		_list.push_back(new CItem(instance, all[i], instance.getName()));
	}
	recheckRecipes();
	current = _list.empty() ? NULL : _list[0];
}

void StonecutterScreen::setupPositions() {
	grid.size = ContainerWindow::cellSize(width, height, 3, 7, 52, 24);
	slotSize = grid.size + 2;
	const int side = 40;
	const int contentH = ContainerWindow::LABEL + grid.height() + 12;
	window.layout(width, height, grid.width() + 12 + side, contentH, btnClose);

	const int top = window.y + ContainerWindow::HEADER;
	grid.x = window.x + ContainerWindow::PAD;
	grid.y = top + ContainerWindow::LABEL;

	slotX = grid.x + grid.width() + 12 + (side - slotSize) / 2;
	inputY = top + Mth::Max(0, (contentH - (2 * slotSize + 18)) / 2);
	resultY = inputY + slotSize + 18;
}

void StonecutterScreen::removed() {
	minecraft->gui.inventoryUpdated();
}

void StonecutterScreen::render(int xm, int ym, float a) {
	grid.count = (int)_list.size();
	int mx = Mouse::getX(), my = Mouse::getY();
	toGUICoordinate(mx, my);
	grid.update(my);

	glDisable2(GL_DEPTH_TEST);
	window.drawFrame(minecraft, width, height, "Stonecutter");
	window.label(minecraft, "Available", grid.x, window.y + ContainerWindow::HEADER);

	for (int i = 0; i < grid.cols * grid.rows; ++i) {
		const int index = grid.row * grid.cols + i;
		CItem* ci = index < grid.count ? _list[index] : NULL;
		ItemInstance icon;
		if (ci) {
			icon = ci->item;
			icon.count = 1; // amounts are shown on the result slot only
		}
		window.drawSlot(minecraft, grid.x + (i % grid.cols) * grid.size, grid.y + (i / grid.cols) * grid.size,
			grid.size, ci ? &icon : NULL,
			!ci ? 0xff555555 : (ci->canCraft() ? 0xff8b8b8b : 0xff505050),
			ci && ci == current);
	}
	window.drawScrollBar(grid);

	const int S = slotSize;
	if (current && !current->neededItems.empty()) {
		// The first missing ingredient, else the first one
		unsigned int shown = 0;
		for (unsigned int i = 0; i < current->neededItems.size(); ++i) {
			if (!current->neededItems[i].enough()) { shown = i; break; }
		}
		CItem::ReqItem& req = current->neededItems[shown];
		ItemInstance input = req.item;
		input.count = 1;
		window.drawSlot(minecraft, slotX, inputY, S, &input, req.enough() ? 0xff4f8f4f : 0xff9a4545);

		char text[24];
		snprintf(text, sizeof(text), "%d/%d", Mth::Min(99, req.has), (int)req.item.count);
		drawString(font, text, slotX + S - 1 - font->width(text), inputY + S - 9, 0xffffffff);
	} else {
		window.drawSlot(minecraft, slotX, inputY, S, NULL);
	}

	// Arrow down
	const int cx = slotX + S / 2, ay = inputY + S + 3;
	fill(cx - 2, ay, cx + 2, ay + 6, 0xffc6c6c6);
	for (int i = 0; i < 6; ++i)
		fill(cx - 6 + i, ay + 6 + i, cx + 6 - i, ay + 7 + i, 0xffc6c6c6);

	window.drawSlot(minecraft, slotX, resultY, S, current ? &current->item : NULL,
		current && current->canCraft() ? 0xff4f8f4f : 0xff8b8b8b);

	if (current)
		drawString(font, current->text, grid.x, grid.y + grid.height() + 3, 0xffffffff);

	HotbarView().draw(minecraft, width, height);
	super::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

void StonecutterScreen::mouseClicked(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT)
		grid.press(x, y);
	super::mouseClicked(x, y, buttonNum);
}

void StonecutterScreen::mouseReleased(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT) {
		const int index = grid.release(x, y);
		if (index >= 0 && index < (int)_list.size())
			current = _list[index];
		else if (x >= slotX && x < slotX + slotSize && y >= resultY && y < resultY + slotSize)
			craft();

		const int slot = HotbarView::slotAt(x, y, width, height);
		if (slot == HotbarView::ITEMS) { minecraft->setScreen(NULL); return; }
		if (slot >= 0) minecraft->player->inventory->selectSlot(slot);
	}
	super::mouseReleased(x, y, buttonNum);
}

void StonecutterScreen::recheckRecipes() {
	ItemPack ip;
	Inventory* inv = minecraft->player->inventory;
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inv->getContainerSize(); ++i) {
		if (ItemInstance* item = inv->getItem(i))
			ip.add(ItemPack::getIdForItemInstance(item), item->count);
	}

	for (unsigned int i = 0; i < _list.size(); ++i) {
		CItem* ci = _list[i];
		ci->neededItems.clear();
		ci->setCanCraft(true);
		ci->inventoryCount = ip.getCount(ItemPack::getIdForItemInstance(&ci->item));

		std::vector<ItemInstance> items = ci->recipe->getItemPack().getItemInstances();
		for (unsigned int j = 0; j < items.size(); ++j) {
			ItemInstance& jtem = items[j];
			int has = 0;
			if (!Recipe::isAnyAuxValue(&jtem) && jtem.getAuxValue() == Recipe::ANY_AUX_VALUE) {
				ItemInstance aux(jtem);
				for (int v = 0; v < 16; ++v) {
					aux.setAuxValue(v);
					has += ip.getCount(ItemPack::getIdForItemInstance(&aux));
				}
			} else {
				has = ip.getCount(ItemPack::getIdForItemInstance(&jtem));
			}
			CItem::ReqItem req(jtem, has);
			ci->neededItems.push_back(req);
			ci->setCanCraft(ci->canCraft() && req.enough());
		}
	}
	std::stable_sort(_list.begin(), _list.end(), craftableFirst);
}

void StonecutterScreen::craft() {
	if (!current || !current->canCraft()) return;

	Inventory* inventory = minecraft->player->inventory;
	ItemInstance result = current->item;

	for (unsigned int i = 0; i < current->neededItems.size(); ++i) {
		ItemInstance toRemove = current->neededItems[i].item;
		// As in PaneCraftingScreen: plain sandstone goes first
		if (Tile::sandStone->id == toRemove.id && Recipe::ANY_AUX_VALUE == toRemove.getAuxValue()) {
			toRemove.setAuxValue(0);
			toRemove.count = inventory->removeResource(toRemove, true);
			toRemove.setAuxValue(Recipe::ANY_AUX_VALUE);
		}
		if (toRemove.count > 0)
			inventory->removeResource(toRemove);
	}
	if (!inventory->add(&result))
		minecraft->player->drop(new ItemInstance(result), false);

	recheckRecipes();
}

bool StonecutterScreen::renderGameBehind() { return true; }

bool StonecutterScreen::closeOnPlayerHurt() { return true; }

void StonecutterScreen::buttonClicked(Button* button) {
	if (button == &btnClose)
		minecraft->setScreen(NULL);
}

void StonecutterScreen::keyPressed(int eventKey) {
	if (eventKey == Keyboard::KEY_ESCAPE)
		minecraft->setScreen(NULL);
	else
		super::keyPressed(eventKey);
}

bool StonecutterScreen::handleBackEvent(bool isDown) {
	if (!isDown) minecraft->setScreen(NULL);
	return true;
}
