#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__

#include "../../Screen.h"
#include "../../components/Button.h"

#include <vector>

class ItemInstance;

namespace Touch {

class IngameBlockSelectionScreen: public Screen
{
public:
	IngameBlockSelectionScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void removed();
	virtual void render(int xm, int ym, float a);
	virtual bool handleBackEvent(bool isDown);
	virtual bool renderGameBehind() { return true; }

protected:
	virtual void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	void updateSlots();
	void drawSlot(int x, int y, int size, const ItemInstance* item, bool active, bool picked);
	void renderArmorPanel();
	void renderPlayer(float x, float feetY, float scale);
	void tapArmor(int slot);
	bool equip(int inventorySlot);
	void tapGrid(int slot);
	void tapHotbar(int hotbar);
	int findSlot(const ItemInstance* item);
	void playPop();

	TButton bTabA, bTabB, bClose;

	std::vector<int> _slots; // inventory slot shown in each grid cell
	int _tab;                // creative: 0 blocks, 1 items
	int _picked;             // -1 none, < 7 hotbar, otherwise inventory slot

	int _size, _gridX, _gridY;
	int _armorX, _armorY, _armorSize;
	int _winX, _winY, _winW, _winH;
	int _playerW;
	int _row;                // first visible grid row
	bool _pressed, _scrolled;
	int _pressY, _pressRow;
};

}

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__*/
