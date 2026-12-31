#include "PauseScreen.h"
#include "OptionsScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../../world/Difficulty.h"
#include "../../../world/level/Level.h"
#include "../../../world/entity/player/Player.h"
#include "../../../util/Mth.h"

#include <cstdio>

PauseScreen::PauseScreen(bool wasBackPaused)
:	bResume(1, "Resume"),
	bOptions(2, "Options"),
	bDifficulty(3, ""),
	bQuit(4, "Save and quit"),
	bPause(5, ""),
	_quitting(false)
{
}

void PauseScreen::init()
{
	Button* all[] = { &bResume, &bOptions, &bDifficulty, &bQuit, &bPause };
	for (int i = 0; i < 5; ++i) {
		buttons.push_back(all[i]);
		tabButtons.push_back(all[i]);
	}
	updateDifficultyText();
	updatePlayers();
}

void PauseScreen::setupPositions()
{
	const int gap = 6;
	const int top = height * 18 / 100;
	const int w = width * 38 / 100;
	const int h = Mth::Min(32, (height - top - gap - 3 * gap) / 4);

	Button* column[] = { &bResume, &bOptions, &bDifficulty, &bQuit };
	for (int i = 0; i < 4; ++i) {
		column[i]->x = width * 36 / 100;
		column[i]->y = top + i * (h + gap);
		column[i]->width = w;
		column[i]->height = h;
	}

	bPause.width = bPause.height = 26;
	bPause.x = width - bPause.width - 4;
	bPause.y = 4;
}

void PauseScreen::tick()
{
	updatePlayers(); // players may join or leave while the menu is open
}

void PauseScreen::updateDifficultyText()
{
	const int difficulty = minecraft->options.difficulty;
	const char* name = "Peaceful";
	if (difficulty == Difficulty::EASY)   name = "Easy";
	if (difficulty == Difficulty::NORMAL) name = "Normal";
	if (difficulty == Difficulty::HARD)   name = "Hard";
	bDifficulty.msg = std::string("Difficulty: ") + name;
}

void PauseScreen::updatePlayers()
{
	_players.clear();

	std::string local;
	if (minecraft->player) local = minecraft->player->name;
	if (local.empty()) local = minecraft->options.username;
	_players.push_back(local);

	if (!minecraft->level) return;
	for (unsigned int i = 0; i < minecraft->level->players.size(); ++i) {
		Player* player = minecraft->level->players[i];
		if (player && player != minecraft->player)
			_players.push_back(player->name);
	}
}

void PauseScreen::buttonClicked(Button* button)
{
	if (_quitting) return;

	if (button->id == bResume.id || button->id == bPause.id) {
		minecraft->setScreen(NULL);
	}
	else if (button->id == bOptions.id) {
		// Closing the options comes back here, not to the title screen.
		minecraft->setScreen(new OptionsScreen(SCREEN_PAUSE));
	}
	else if (button->id == bDifficulty.id) {
		int next = minecraft->options.difficulty + 1;
		if (next < Difficulty::EASY || next > Difficulty::HARD)
			next = Difficulty::EASY;
		minecraft->options.set(&Options::Option::DIFFICULTY, next); // also saves
		if (minecraft->level)
			minecraft->level->difficulty = next;
		updateDifficultyText();
	}
	else if (button->id == bQuit.id) {
		_quitting = true;
		minecraft->leaveGame();
	}
}

bool PauseScreen::handleBackEvent(bool isDown)
{
	if (!isDown && !_quitting)
		minecraft->setScreen(NULL);
	return true;
}

void PauseScreen::renderPlayerList()
{
	const int x = 4, y = 4;
	const int w = width * 28 / 100;
	const int header = 22;
	const int rowH = 12;
	const int bottom = height * 68 / 100;

	// Framed "TAB" header
	fill(x, y, x + w, y + header, 0xffa0a0a0);
	fill(x + 1, y + 1, x + w - 1, y + header - 1, 0xc0000000);
	drawCenteredString(font, "TAB", x + w / 2, y + 7, 0xffffffff);

	// Translucent list
	const int listTop = y + header + 2;
	fill(x, listTop, x + w, bottom, 0x80000000);

	const int rows = Mth::Max(1, (bottom - listTop - 4) / rowH);
	const int count = (int)_players.size();
	const int shown = count > rows ? rows - 1 : count;

	for (int i = 0; i < shown; ++i) {
		std::string name = _players[i];
		while (name.length() > 1 && font->width(name) > w - 8)
			name.erase(name.length() - 1);
		drawString(font, name, x + 4, listTop + 4 + i * rowH, 0xffffffff);
	}
	if (shown < count) {
		char more[24];
		snprintf(more, sizeof(more), "+%d more", count - shown);
		drawString(font, more, x + 4, listTop + 4 + shown * rowH, 0xffa0a0a0);
	}
}

void PauseScreen::render(int xm, int ym, float a)
{
	renderBackground();
	renderPlayerList();
	Screen::render(xm, ym, a);

	// The "||" icon on the square button
	const int cx = bPause.x + bPause.width / 2;
	const int cy = bPause.y + bPause.height / 2;
	fill(cx - 5, cy - 6, cx - 2, cy + 6, 0xffffffff);
	fill(cx + 2, cy - 6, cx + 5, cy + 6, 0xffffffff);
}
