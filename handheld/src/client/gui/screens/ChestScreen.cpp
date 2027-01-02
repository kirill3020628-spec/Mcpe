#include "ChestScreen.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../../world/item/Item.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../world/level/Level.h"
#include "../../../network/packet/ContainerSetSlotPacket.h"
#include "../../../network/RakNetInstance.h"
#include "../../../world/level/tile/entity/TileEntity.h"
#include "../../../world/level/tile/entity/ChestTileEntity.h"
#include "../../../world/inventory/ContainerMenu.h"

ChestScreen::ChestScreen(Player* player, ChestTileEntity* chest)
:	super(new ContainerMenu(chest, chest->runningId)),
	btnClose(4, "X"),
	player(player),
	chest(chest)
{
	chestGrid.rows = 4; // a single chest (27) fits without scrolling
}

ChestScreen::~ChestScreen() {
	delete menu;
	if (chest->clientSideOnly)
		delete chest;
}

void ChestScreen::init() {
	super::init();
	buttons.push_back(&btnClose);
}

void ChestScreen::setupPositions() {
	const int S = ContainerWindow::cellSize(width, height, 4, 14, 18, 22);
	inventoryGrid.size = chestGrid.size = S;
	const int contentW = inventoryGrid.width() + 13 + chestGrid.width() + 5;
	window.layout(width, height, contentW, ContainerWindow::LABEL + chestGrid.height(), btnClose);

	inventoryGrid.x = window.x + ContainerWindow::PAD;
	chestGrid.x = inventoryGrid.x + inventoryGrid.width() + 13;
	chestGrid.y = window.y + ContainerWindow::HEADER + ContainerWindow::LABEL;
	inventoryGrid.y = chestGrid.y + (chestGrid.height() - inventoryGrid.height()) / 2;
}

void ChestScreen::removed() {
	minecraft->gui.inventoryUpdated();
}

bool ChestScreen::renderGameBehind() {
	return true;
}

FillingContainer* ChestScreen::container(bool fromChest) {
	if (fromChest) return chest;
	return minecraft->player->inventory;
}

// Draws one grid; returns the hold progress of the pressed cell
float ChestScreen::renderPane(bool isChest) {
	SlotGrid& g = isChest ? chestGrid : inventoryGrid;
	FillingContainer* c = container(isChest);
	const int offset = c->getNumLinkedSlots();
	g.count = c->getContainerSize() - offset;

	int mx = Mouse::getX(), my = Mouse::getY();
	toGUICoordinate(mx, my);
	g.update(my);

	float share = -1;
	if (g.down && g.pressIndex >= 0) {
		ItemInstance* held = c->getItem(offset + g.pressIndex);
		if (held && !held->isNull() && held->count > 1) {
			share = g.holdShare(held->count);
			if (share >= 1) {
				transfer(isChest, g.pressIndex, 1);
				g.down = false;
				share = -1;
			}
		}
	}

	for (int i = 0; i < g.cols * g.rows; ++i) {
		const int index = g.row * g.cols + i;
		window.drawSlot(minecraft, g.x + (i % g.cols) * g.size, g.y + (i / g.cols) * g.size, g.size,
			index < g.count ? c->getItem(offset + index) : NULL,
			index < g.count ? 0xff8b8b8b : 0xff555555, false,
			index == g.pressIndex ? share : -1);
	}
	window.drawScrollBar(g);
	return share;
}

void ChestScreen::render(int xm, int ym, float a) {
	glDisable2(GL_DEPTH_TEST);
	window.drawFrame(minecraft, width, height, "Chest");
	window.label(minecraft, "Inventory", inventoryGrid.x, inventoryGrid.y - ContainerWindow::LABEL);
	window.label(minecraft, "Chest", chestGrid.x, chestGrid.y - ContainerWindow::LABEL);

	renderPane(false);
	renderPane(true);

	// Items on their way to the other side
	const float now = getTimeS();
	std::vector<FlyingItem> left;
	for (unsigned int i = 0; i < flying.size(); ++i) {
		FlyingItem& f = flying[i];
		float k = (now - f.startTime) / 0.3f;
		if (k > 1) continue;
		k *= k;
		glColor4f2(1, 1, 1, 1);
		ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &f.item,
			Mth::lerp(f.sx, f.dx, k), Mth::lerp(f.sy, f.dy, k), true);
		left.push_back(f);
	}
	flying.swap(left);
	glColor4f2(1, 1, 1, 1);

	HotbarView().draw(minecraft, width, height);
	super::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

void ChestScreen::mouseClicked(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT) {
		inventoryGrid.press(x, y);
		chestGrid.press(x, y);
	}
	super::mouseClicked(x, y, buttonNum);
}

void ChestScreen::mouseReleased(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT) {
		for (int side = 0; side < 2; ++side) {
			SlotGrid& g = side ? chestGrid : inventoryGrid;
			float share = 0;
			if (g.down && g.pressIndex >= 0) {
				FillingContainer* c = container(side != 0);
				ItemInstance* item = c->getItem(c->getNumLinkedSlots() + g.pressIndex);
				if (item && !item->isNull() && item->count > 1)
					share = Mth::clamp(g.holdShare(item->count), 0.0f, 1.0f);
			}
			const int index = g.release(x, y);
			if (index >= 0) transfer(side != 0, index, share);
		}
	}
	super::mouseReleased(x, y, buttonNum);
}

void ChestScreen::buttonClicked(Button* button) {
	if (button == &btnClose)
		minecraft->player->closeContainer();
}

void ChestScreen::transfer(bool fromChest, int index, float share) {
	FillingContainer* from = container(fromChest);
	FillingContainer* to = container(!fromChest);
	const int slotIndex = index + from->getNumLinkedSlots();
	ItemInstance* item = from->getItem(slotIndex);
	if (!item || item->isNull()) return;

	const int wanted = Mth::Max(1, (int)(item->count * share));
	ItemInstance taken(*item);
	taken.count = wanted;

	const int offset = to->getNumLinkedSlots();
	const int toCount = to->getContainerSize() - offset;
	std::vector<ItemInstance> before(toCount);
	for (int i = 0; i < toCount; ++i) {
		if (ItemInstance* it = to->getItem(offset + i)) before[i] = *it;
		else before[i].setNull();
	}

	to->add(&taken);
	if (taken.count == wanted) return; // no room

	const ItemInstance moving = *item;
	item->count -= wanted - taken.count;

	SlotGrid& src = fromChest ? chestGrid : inventoryGrid;
	SlotGrid& dst = fromChest ? inventoryGrid : chestGrid;
	int sx, sy, dx, dy;
	src.cellPos(index, sx, sy);

	for (int i = 0; i < toCount; ++i) {
		ItemInstance* it = to->getItem(offset + i);
		if (ItemInstance::matchesNulls(&before[i], it)) continue;

		if (dst.cellPos(i, dx, dy)) {
			const int pad = (src.size - 16) / 2;
			FlyingItem f = { moving, getTimeS(),
				(float)(sx + pad), (float)(sy + pad), (float)(dx + pad), (float)(dy + pad) };
			flying.push_back(f);
		}
		if (!fromChest && minecraft->level->isClientSide) {
			ContainerSetSlotPacket p(menu->containerId, i, it ? *it : ItemInstance());
			minecraft->raknetInstance->send(p);
		}
	}

	if (fromChest) {
		ItemInstance rest(item->count <= 0 ? ItemInstance() : *item);
		ContainerSetSlotPacket p(menu->containerId, slotIndex, rest);
		minecraft->raknetInstance->send(p);
	}
	if (item->count <= 0)
		from->clearSlot(slotIndex);
}
