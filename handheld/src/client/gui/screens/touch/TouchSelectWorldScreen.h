#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchSelectWorldScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchSelectWorldScreen_H__

#include "../../Screen.h"
#include "../../components/Button.h"
#include "../../components/TextBox.h"
#include "../../../Minecraft.h"
#include "../../../../world/level/storage/LevelStorageSource.h"

#include <string>
#include <vector>

namespace Touch {

//
// World list: BACK + scrolling list | DELETE, SETTINGS, NEW
//
class SelectWorldScreen: public Screen
{
public:
	SelectWorldScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual bool handleBackEvent(bool isDown);
	virtual bool isInGameScreen();

protected:
	virtual void buttonClicked(::Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	struct Entry {
		LevelSummary level;
		std::string date;
		std::string size;
	};

	void reload();
	void updateDrag();
	void clampScroll();
	void renderList();
	void playSelected();

	TButton bBack, bDelete, bSettings, bNew, bYes, bNo;

	std::vector<Entry> _worlds;
	int _selected;
	bool _confirm;
	bool _started;

	int _divider, _listTop;
	float _scroll;
	bool _dragging, _moved;
	int _dragY;
	float _dragScroll;
};

//
// Create world form
//
class CreateWorldScreen: public Screen
{
public:
	CreateWorldScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual void removed();
	virtual bool handleBackEvent(bool isDown);
	virtual bool isInGameScreen();

protected:
	virtual void buttonClicked(::Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);

private:
	void createWorld();

	TButton bBack, bSurvival, bCreative, bMods, bSize, bCreate, bOk;
	TextBox tName, tSeed;

	bool _isCreative;
	bool _showMods;
	bool _started;
	int _sizeIndex;
};

}

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchSelectWorldScreen_H__*/
