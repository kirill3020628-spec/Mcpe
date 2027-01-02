#include "FurnaceScreen.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../../world/item/Item.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../world/level/Level.h"
#include "../../../world/item/crafting/FurnaceRecipes.h"
#include "../../../world/level/tile/entity/FurnaceTileEntity.h"
#include "../../../world/inventory/FurnaceMenu.h"
#include "../../../network/packet/ContainerSetSlotPacket.h"
#include "../../../network/RakNetInstance.h"

FurnaceScreen::FurnaceScreen(Player* player, FurnaceTileEntity* furnace)
:	super(new FurnaceMenu(furnace)),
	btnClose(4, "X"),
	slotX(0), ingredientY(0), fuelY(0), resultX(0), resultY(0), slotSize(24),
	selectedSlot(FurnaceTileEntity::SLOT_INGREDIENT),
	player(player),
	furnace(furnace)
{
}

FurnaceScreen::~FurnaceScreen() {
	delete menu;
	if (furnace->clientSideOnly)
		delete furnace;
}

void FurnaceScreen::init() {
	super::init();
	buttons.push_back(&btnClose);
}

void FurnaceScreen::setupPositions() {
	const int S = ContainerWindow::cellSize(width, height, 3, 9, 45, 24);
	slotSize = S;
	grid.size = S;
	const int contentH = ContainerWindow::LABEL + 3 * S;
	const int contentW = grid.width() + 13 + 2 * S + 32;
	window.layout(width, height, contentW, contentH, btnClose);

	const int top = window.y + ContainerWindow::HEADER;
	grid.x = window.x + ContainerWindow::PAD;
	grid.y = top + ContainerWindow::LABEL;

	slotX = grid.x + grid.width() + 13;
	ingredientY = top + (contentH - (2 * S + 20)) / 2;
	fuelY = ingredientY + S + 20;
	resultX = slotX + S + 32;
	resultY = (ingredientY + fuelY) / 2;
}

void FurnaceScreen::removed() {
	minecraft->gui.inventoryUpdated();
}

bool FurnaceScreen::renderGameBehind() {
	return true;
}

void FurnaceScreen::render(int xm, int ym, float a) {
	Inventory* inventory = minecraft->player->inventory;
	grid.count = inventory->getContainerSize() - Inventory::MAX_SELECTION_SIZE;

	int mx = Mouse::getX(), my = Mouse::getY();
	toGUICoordinate(mx, my);
	grid.update(my);

	// Holding a cell moves a growing part of the stack
	float share = -1;
	if (grid.down && grid.pressIndex >= 0) {
		const ItemInstance* held = inventory->getItem(Inventory::MAX_SELECTION_SIZE + grid.pressIndex);
		if (held && !held->isNull() && held->count > 1 && targetSlot(held) >= 0) {
			share = grid.holdShare(held->count);
			if (share >= 1) {
				moveToFurnace(grid.pressIndex, 1);
				grid.down = false;
				share = -1;
			}
		}
	}

	glDisable2(GL_DEPTH_TEST);
	window.drawFrame(minecraft, width, height, "Furnace");
	window.label(minecraft, "Inventory", grid.x, window.y + ContainerWindow::HEADER);

	for (int i = 0; i < grid.cols * grid.rows; ++i) {
		const int index = grid.row * grid.cols + i;
		const ItemInstance* item = index < grid.count
			? inventory->getItem(Inventory::MAX_SELECTION_SIZE + index) : NULL;
		// Items the furnace can't take are darker
		const bool usable = !item || item->isNull()
			|| accepts(FurnaceTileEntity::SLOT_INGREDIENT, item)
			|| accepts(FurnaceTileEntity::SLOT_FUEL, item);
		window.drawSlot(minecraft, grid.x + (i % grid.cols) * grid.size, grid.y + (i / grid.cols) * grid.size,
			grid.size, item, usable ? 0xff8b8b8b : 0xff606060, false,
			index == grid.pressIndex ? share : -1);
	}
	window.drawScrollBar(grid);

	const int S = slotSize;
	window.drawSlot(minecraft, slotX, ingredientY, S, furnace->getItem(FurnaceTileEntity::SLOT_INGREDIENT),
		0xff8b8b8b, selectedSlot == FurnaceTileEntity::SLOT_INGREDIENT);
	window.drawSlot(minecraft, slotX, fuelY, S, furnace->getItem(FurnaceTileEntity::SLOT_FUEL),
		0xff8b8b8b, selectedSlot == FurnaceTileEntity::SLOT_FUEL);

	const ItemInstance* result = furnace->getItem(FurnaceTileEntity::SLOT_RESULT);
	window.drawSlot(minecraft, resultX, resultY, S, result);

	// Faint preview of what the ingredient will become
	const ItemInstance* source = furnace->getItem(FurnaceTileEntity::SLOT_INGREDIENT);
	if ((!result || result->isNull()) && source && !source->isNull()) {
		ItemInstance preview = FurnaceRecipes::getInstance()->getResult(source->id);
		if (!preview.isNull()) {
			Tesselator& t = Tesselator::instance;
			glEnable2(GL_BLEND);
			t.beginOverride();
			t.colorABGR(0x33ffffff);
			t.noColor();
			ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &preview,
				(float)(resultX + (S - 16) / 2), (float)(resultY + (S - 16) / 2), true);
			t.endOverrideAndDraw();
		}
	}

	// Flame between the slots, arrow towards the result
	glColor4f2(1, 1, 1, 1);
	glEnable2(GL_BLEND);
	minecraft->textures->loadAndBindTexture("gui/spritesheet.png");
	const int fx = slotX + (S - 16) / 2, fy = ingredientY + S + 2;
	blit(fx, fy, 80, 40, 16, 16, 32, 32);
	const int lit = furnace->getLitProgress(14);
	if (lit > 0) {
		const int fpx = lit + 2;
		blit(fx, fy + 16 - fpx, 112, 40 + 32 - fpx - fpx, 16, fpx, 32, fpx + fpx);
	}
	const int ax = slotX + S + 4, ay = resultY + (S - 16) / 2;
	blit(ax, ay, 144, 40, 24, 16, 48, 32);
	const int bpx = furnace->getBurnProgress(24);
	blit(ax, ay, 144, 72, bpx, 16, bpx + bpx, 32);

	HotbarView().draw(minecraft, width, height);
	super::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

void FurnaceScreen::mouseClicked(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT)
		grid.press(x, y);
	super::mouseClicked(x, y, buttonNum);
}

void FurnaceScreen::mouseReleased(int x, int y, int buttonNum) {
	if (buttonNum == MouseAction::ACTION_LEFT) {
		const int pressed = grid.pressIndex;
		const bool wasDown = grid.down;
		float share = 0;
		if (wasDown && pressed >= 0) {
			const ItemInstance* item = minecraft->player->inventory->getItem(Inventory::MAX_SELECTION_SIZE + pressed);
			if (item && !item->isNull() && item->count > 1)
				share = Mth::clamp(grid.holdShare(item->count), 0.0f, 1.0f);
		}
		const int index = grid.release(x, y);
		const int S = slotSize;
		if (index >= 0)
			moveToFurnace(index, share);
		else if (x >= slotX && x < slotX + S && y >= ingredientY && y < ingredientY + S)
			tapFurnaceSlot(FurnaceTileEntity::SLOT_INGREDIENT);
		else if (x >= slotX && x < slotX + S && y >= fuelY && y < fuelY + S)
			tapFurnaceSlot(FurnaceTileEntity::SLOT_FUEL);
		else if (x >= resultX && x < resultX + S && y >= resultY && y < resultY + S)
			takeAndClearSlot(FurnaceTileEntity::SLOT_RESULT);
	}
	super::mouseReleased(x, y, buttonNum);
}

void FurnaceScreen::buttonClicked(Button* button) {
	if (button == &btnClose)
		minecraft->player->closeContainer();
}

// First tap selects a slot, the second takes its content
void FurnaceScreen::tapFurnaceSlot(int slot) {
	if (selectedSlot == slot)
		takeAndClearSlot(slot);
	else
		selectedSlot = slot;
}

bool FurnaceScreen::accepts(int slot, const ItemInstance* item) {
	if (!item || item->isNull()) return false;
	if (slot == FurnaceTileEntity::SLOT_FUEL)
		return FurnaceTileEntity::getBurnDuration(*item) > 0;
	return !FurnaceRecipes::getInstance()->getResult(item->id).isNull();
}

// The selected slot if the item fits there, else the other one; -1 if neither
int FurnaceScreen::targetSlot(const ItemInstance* item) {
	const int other = selectedSlot == FurnaceTileEntity::SLOT_FUEL
		? FurnaceTileEntity::SLOT_INGREDIENT : FurnaceTileEntity::SLOT_FUEL;
	const int slots[2] = { selectedSlot, other };
	for (int i = 0; i < 2; ++i) {
		if (!accepts(slots[i], item)) continue;
		ItemInstance* there = furnace->getItem(slots[i]);
		if (!there || there->isNull()
				|| (ItemInstance::isStackable(item, there) && there->count < there->getMaxStackSize()))
			return slots[i];
	}
	return -1;
}

void FurnaceScreen::moveToFurnace(int index, float share) {
	Inventory* inventory = minecraft->player->inventory;
	const int from = Inventory::MAX_SELECTION_SIZE + index;
	ItemInstance* item = inventory->getItem(from);
	if (!item || item->isNull()) return;

	const int slot = targetSlot(item);
	if (slot < 0) return;
	selectedSlot = slot;

	ItemInstance* there = furnace->getItem(slot);
	const bool empty = furnace->isSlotEmpty(slot);
	const int room = empty ? item->getMaxStackSize() : there->getMaxStackSize() - there->count;
	const int n = Mth::Min(room, Mth::Max(1, (int)(item->count * share)));
	if (n <= 0) return;

	ItemInstance moved(item->id, n, item->getAuxValue());
	item->count -= n;
	if (item->count <= 0)
		inventory->clearSlot(from);

	if (empty)
		player->containerMenu->setSlot(slot, &moved);
	else
		there->count += n;

	if (minecraft->level->isClientSide) {
		ContainerSetSlotPacket p(menu->containerId, slot, *furnace->getItem(slot));
		minecraft->raknetInstance->send(p);
	}
}

void FurnaceScreen::takeAndClearSlot(int slot) {
	if (furnace->isSlotEmpty(slot)) return;

	ItemInstance oldItem = *furnace->getItem(slot);
	ItemInstance blank;
	furnace->setItem(slot, &blank);
	if (minecraft->level->isClientSide) {
		ContainerSetSlotPacket p(menu->containerId, slot, blank);
		minecraft->raknetInstance->send(p);
	}
	if (!minecraft->player->inventory->add(&oldItem))
		minecraft->player->drop(new ItemInstance(oldItem), false);
}
