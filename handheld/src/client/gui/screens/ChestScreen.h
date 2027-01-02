#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__ChestScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__ChestScreen_H__

#include "BaseContainerScreen.h"
#include "../components/Button.h"
#include "../components/ContainerWindow.h"
#include "../../../world/item/ItemInstance.h"

#include <vector>

class Player;
class FillingContainer;
class ChestTileEntity;

class ChestScreen: public BaseContainerScreen
{
	typedef BaseContainerScreen super;
public:
	ChestScreen(Player* player, ChestTileEntity* chest);
	~ChestScreen();

	void init();
	void setupPositions();
	void removed();
	void render(int xm, int ym, float a);
	bool renderGameBehind();
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);

private:
	struct FlyingItem {
		ItemInstance item;
		float startTime, sx, sy, dx, dy;
	};

	FillingContainer* container(bool fromChest);
	float renderPane(bool isChest);
	void transfer(bool fromChest, int index, float share);

	Touch::TButton btnClose;
	ContainerWindow window;
	SlotGrid inventoryGrid;
	SlotGrid chestGrid;
	std::vector<FlyingItem> flying;

	Player* player;
	ChestTileEntity* chest;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__ChestScreen_H__*/
