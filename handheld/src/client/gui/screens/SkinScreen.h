#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__SkinScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__SkinScreen_H__

#include "../Screen.h"
#include "../components/Button.h"

#include <ctime>
#include <string>
#include <vector>

class SkinScreen: public Screen
{
public:
	SkinScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual bool handleBackEvent(bool isDown);

protected:
	virtual void buttonClicked(Button* button);
	virtual void mouseReleased(int x, int y, int buttonNum);

private:
	struct Slot {
		std::vector<unsigned char> pixels; // 64x32 RGBA, empty if unused
		time_t time;
	};

	bool refreshSlot(int slot);
	void apply(int slot);
	void openChooser(int slot);
	void scanFolders();
	void renderModel(float cx, float feetY, float scale);
	void leave();

	Touch::TButton bBack, bUpload1, bUpload2, bDefault, bGallery, bMore, bCancel;
	Slot _slots[2];
	std::vector<std::string> _files; // PNGs found in the skins folders
	int _choosing; // slot being filled, -1 when the chooser is closed
	int _page;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__SkinScreen_H__*/
