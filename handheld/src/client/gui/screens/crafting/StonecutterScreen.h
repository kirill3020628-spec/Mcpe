#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_StonecutterScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_StonecutterScreen_H__

#include "PaneCraftingScreen.h" // CItem
#include "../../Screen.h"
#include "../../components/Button.h"
#include "../../components/ContainerWindow.h"

#include <vector>

class StonecutterScreen: public Screen
{
	typedef Screen super;
public:
	StonecutterScreen();
	~StonecutterScreen();

	void init();
	void setupPositions();
	void removed();
	void render(int xm, int ym, float a);
	bool renderGameBehind();
	bool closeOnPlayerHurt();
	bool handleBackEvent(bool isDown);
	void keyPressed(int eventKey);
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);

private:
	void recheckRecipes();
	void craft();

	Touch::TButton btnClose;
	ContainerWindow window;
	SlotGrid grid;
	std::vector<CItem*> _list;
	CItem* current;
	int slotX, inputY, resultY, slotSize;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_StonecutterScreen_H__*/
