#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JoinGameScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JoinGameScreen_H__

#include "../Screen.h"
#include "../components/Button.h"
#include "../components/TextBox.h"
#include "../../Minecraft.h"
#include "../../../network/RakNetInstance.h"

#include <string>

class JoinGameScreen: public Screen
{
public:
	JoinGameScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual void removed();
	virtual bool handleBackEvent(bool isDown);
	virtual bool isInGameScreen();

protected:
	virtual void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	enum Overlay { NONE, DIRECT, MODS };

	void updateServers();
	void updateDrag();
	void renderList();
	void openOverlay(Overlay overlay);
	void connectDirect();
	void leave();
	int overlayTop() const;

	Touch::TButton bBack, bDirect, bRefresh, bMods, bConnect, bCancel, bClose, bCreate;
	TextBox tAddress, tPort;

	ServerList _servers;
	Overlay _overlay;
	std::string _error;
	bool _canCreate;
	bool _connecting;

	int _listTop, _listBottom;
	float _scroll, _dragScroll;
	bool _pressed, _moved;
	int _pressY;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JoinGameScreen_H__*/
