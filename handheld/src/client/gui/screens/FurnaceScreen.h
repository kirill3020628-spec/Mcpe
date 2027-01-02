#ifndef _FURNACESCREEN_H__
#define _FURNACESCREEN_H__

#include "BaseContainerScreen.h"
#include "../components/Button.h"
#include "../components/ContainerWindow.h"
#include "../../../world/item/ItemInstance.h"

class Player;
class FurnaceTileEntity;

class FurnaceScreen: public BaseContainerScreen
{
	typedef BaseContainerScreen super;
public:
	FurnaceScreen(Player* player, FurnaceTileEntity* furnace);
	~FurnaceScreen();

	void init();
	void setupPositions();
	void removed();
	void render(int xm, int ym, float a);
	bool renderGameBehind();
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);

private:
	bool accepts(int slot, const ItemInstance* item);
	int targetSlot(const ItemInstance* item);
	void moveToFurnace(int index, float share);
	void takeAndClearSlot(int slot);
	void tapFurnaceSlot(int slot);

	Touch::TButton btnClose;
	ContainerWindow window;
	SlotGrid grid;
	int slotX, ingredientY, fuelY, resultX, resultY, slotSize;
	int selectedSlot;

	Player* player;
	FurnaceTileEntity* furnace;
};

#endif /*_FURNACESCREEN_H__*/
