#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__ResourcePacksScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__ResourcePacksScreen_H__

#include "../Screen.h"
#include "../components/Button.h"
#include "ScreenChooser.h"

#include <string>
#include <vector>

class ResourcePacksScreen: public Screen
{
public:
	/** `returnTo` is handed back to the options screen. */
	ResourcePacksScreen(ScreenId returnTo);

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual bool handleBackEvent(bool isDown);

protected:
	virtual void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	void scan();
	void setActive(const std::string& name);
	void leave();

	Touch::TButton bBack, bApply, bDefault, bImport;
	ScreenId _returnTo;

	std::vector<std::string> _packs;
	std::string _selected, _active, _state; // _state: contents of active_pack.txt
	int _scroll, _pressScroll, _pressY;
	bool _pressed, _moved;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__ResourcePacksScreen_H__*/
