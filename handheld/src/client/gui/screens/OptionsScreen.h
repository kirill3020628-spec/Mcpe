#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__OptionsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__OptionsScreen_H__

#include "../Screen.h"
#include "../components/Button.h"
#include "../components/TextBox.h"
#include "ScreenChooser.h"

#include <string>
#include <vector>

class OptionsScreen: public Screen
{
public:
	/** `returnTo` is where BACK goes. */
	OptionsScreen(ScreenId returnTo = SCREEN_STARTMENU);

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual void removed();
	virtual bool handleBackEvent(bool isDown);

protected:
	virtual void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	enum Action { LIGHTS, CLOUDS, CHUNKS, SIM, LAYOUT, SENSITIVITY,
	              TOUCHMODE, ADD_FRIEND, TOGGLE_LIST };

	// A tappable area of the custom-drawn controls, rebuilt every frame
	struct Zone { int x, y, w, h; Action action; int value; };

	void addZone(int x, int y, int w, int h, Action action, int value);
	void choice(int x, int y, int w, const char* const* names, int count, int selected, Action action);
	void slider(int x, int y, int w, int stops, int selected, Action action);
	void checkbox(int x, int y, bool checked, const char* label);
	void renderRender();
	void renderMultiplayer();
	void renderTouch();
	void updateDrag(int x);
	void applyName();
	void addFriend();
	void close();

	Touch::TButton bBack, bRender, bMultiplayer, bTouch, bPacks;
	TextBox tName, tSearch;
	ScreenId returnTo;

	int _tab;
	std::vector<Zone> _zones;

	bool _dragging;
	Zone _drag;
	int _dragStop; // slider position while the finger is down

	bool _listOpen, _listPressed, _listMoved;
	int _listX, _listY, _listW, _listH, _scroll, _pressY, _pressScroll;
	std::vector<int> _shown; // indices into options.friends
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__OptionsScreen_H__*/
