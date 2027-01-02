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
	// A place in the creative "Inventory" tab
	enum RefType { REF_NONE, REF_STASH, REF_HOTBAR, REF_ARMOR, REF_TRASH };
	struct Ref {
		RefType type;
		int index;
		Ref(RefType t = REF_NONE, int i = 0): type(t), index(i) {}
		bool operator==(const Ref& o) const { return type == o.type && index == o.index; }
	};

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

	bool inventoryTab() const;
	Ref refAt(int x, int y) const;
	ItemInstance itemAt(const Ref& ref);
	void moveItem(const Ref& from, const Ref& to);
	void deleteItem(const Ref& ref);
	bool setHotbar(int hotbar, ItemInstance item);
	bool clearHotbar(int hotbar);

	TButton bTabA, bTabB, bTabC, bClose;

	std::vector<int> _slots; // inventory slot shown in each grid cell
	int _tab;                // creative: 0 blocks, 1 items, 2 inventory
	int _picked;             // survival: -1 none, < 7 hotbar, otherwise inventory slot

	int _size, _gridX, _gridY;
	int _armorX, _armorY, _armorSize;
	int _winX, _winY, _winW, _winH;
	int _playerW;
	int _row;                // first visible grid row
	bool _pressed, _scrolled;
	int _pressX, _pressY, _pressRow;

	Ref _down;               // where the finger went down (creative inventory)
	Ref _sel;                // selected by a tap (creative inventory)
};

}

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__*/
