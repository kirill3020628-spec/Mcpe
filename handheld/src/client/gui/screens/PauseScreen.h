#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__PauseScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__PauseScreen_H__

#include "../Screen.h"
#include "../components/Button.h"

#include <string>
#include <vector>

class PauseScreen: public Screen
{
public:
	PauseScreen(bool wasBackPaused);

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual bool handleBackEvent(bool isDown);

protected:
	virtual void buttonClicked(Button* button);

private:
	void updateDifficultyText();
	void updatePlayers();
	void renderPlayerList();

	Touch::TButton bResume;
	Touch::TButton bOptions;
	Touch::TButton bDifficulty;
	Touch::TButton bQuit;
	Touch::TButton bPause;

	std::vector<std::string> _players;
	bool _quitting;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__PauseScreen_H__*/
