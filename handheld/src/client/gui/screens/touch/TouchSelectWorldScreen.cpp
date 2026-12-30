#include "TouchSelectWorldScreen.h"
#include "../../../../world/level/LevelConstants.h"
#include "../ProgressScreen.h"
#include "../OptionsScreen.h"
#include "../../Font.h"
#include "../../../renderer/Textures.h"
#include "../../../renderer/Tesselator.h"
#include "../../../../world/level/LevelSettings.h"
#include "../../../../util/StringUtils.h"
#include "../../../../util/Mth.h"
#include "../../../../platform/input/Mouse.h"

#include <SDL.h>
#include <algorithm>
#include <set>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>

namespace {

const int ROW_H = 46;
const int ICON = 40;
const int OFFSCREEN = -2000;

const int SIZE_COUNT = 4;
const int WORLD_SIZES[SIZE_COUNT] = { 256, 512, 1024, 2048 };

// Same layout ExternalFileLevelStorageSource uses.
std::string worldDir(Minecraft* minecraft, const std::string& levelId) {
	return minecraft->externalStoragePath + "/games/com.mojang/minecraftWorlds/" + levelId;
}

unsigned long long folderSize(const std::string& path) {
	DIR* dir = opendir(path.c_str());
	if (!dir) return 0;
	unsigned long long total = 0;
	while (dirent* e = readdir(dir)) {
		const std::string name = e->d_name;
		if (name == "." || name == "..") continue;
		const std::string full = path + "/" + name;
		struct stat st;
		if (lstat(full.c_str(), &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) total += folderSize(full);
		else if (S_ISREG(st.st_mode)) total += st.st_size;
	}
	closedir(dir);
	return total;
}

std::string formatSize(unsigned long long bytes) {
	char buf[32];
	if (bytes < 1024ULL * 1024)
		snprintf(buf, sizeof(buf), "%.0f KB", bytes / 1024.0);
	else if (bytes < 1024ULL * 1024 * 1024)
		snprintf(buf, sizeof(buf), "%.1f MB", bytes / (1024.0 * 1024));
	else
		snprintf(buf, sizeof(buf), "%.2f GB", bytes / (1024.0 * 1024 * 1024));
	return buf;
}

std::string formatDate(time_t seconds) {
	char buf[16] = "--/--/----";
	struct tm tmv;
	if (seconds > 0 && localtime_r(&seconds, &tmv))
		strftime(buf, sizeof(buf), "%d/%m/%Y", &tmv);
	return buf;
}

void place(::Button& b, int x, int y, int w, int h) {
	b.x = x; b.y = y; b.width = w; b.height = h;
	b.active = true;
}

// A hidden button is moved away, so it is neither seen nor hit.
void hide(::Button& b) {
	b.x = b.y = OFFSCREEN;
	b.active = false;
}

}

namespace Touch {

//
// World list
//
SelectWorldScreen::SelectWorldScreen()
:	bBack(1, "Back"),
	bDelete(2, "Delete"),
	bSettings(3, "Settings"),
	bNew(4, "New"),
	bYes(5, "Delete"),
	bNo(6, "Cancel"),
	_selected(-1),
	_confirm(false),
	_started(false),
	_divider(0),
	_listTop(30),
	_scroll(0),
	_dragging(false),
	_moved(false),
	_dragY(0),
	_dragScroll(0)
{
}

void SelectWorldScreen::init()
{
	::Button* all[] = { &bBack, &bDelete, &bSettings, &bNew, &bYes, &bNo };
	for (int i = 0; i < 6; ++i) buttons.push_back(all[i]);
	reload();
}

void SelectWorldScreen::reload()
{
	LevelSummaryList levels;
	minecraft->getLevelSource()->getLevelList(levels);
	std::sort(levels.begin(), levels.end());

	_worlds.clear();
	for (unsigned int i = 0; i < levels.size(); ++i) {
		if (levels[i].id == LevelStorageSource::TempLevelId) continue;
		Entry e;
		e.level = levels[i];
		e.date = formatDate((time_t)levels[i].lastPlayed);
		e.size = formatSize(folderSize(worldDir(minecraft, levels[i].id)));
		_worlds.push_back(e);
	}
	_selected = _worlds.empty() ? -1 : 0;
	_scroll = 0;
}

void SelectWorldScreen::setupPositions()
{
	_divider = width * 2 / 3;

	if (_confirm) {
		hide(bBack); hide(bDelete); hide(bSettings); hide(bNew);
		const int w = Mth::Min(120, width / 2 - 12);
		place(bYes, width / 2 - w - 4, height / 2 + 10, w, 32);
		place(bNo,  width / 2 + 4,     height / 2 + 10, w, 32);
		return;
	}
	hide(bYes); hide(bNo);

	place(bBack, 4, 3, 60, 24);

	const int x = _divider + 6;
	const int w = width - x - 6;
	const int usable = height - 6 * 2 - 6 * 2;
	const int h1 = usable * 22 / 100;
	const int h2 = usable * 30 / 100;
	place(bDelete,   x, 6,           w, h1);
	place(bSettings, x, 12 + h1,     w, h2);
	place(bNew,      x, 18 + h1 + h2, w, usable - h1 - h2);
}

void SelectWorldScreen::tick()
{
	bDelete.active = !_confirm && _selected >= 0;
}

void SelectWorldScreen::buttonClicked(::Button* button)
{
	if (button->id == bBack.id) {
		minecraft->cancelLocateMultiplayer();
		minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
	}
	else if (button->id == bSettings.id) {
		minecraft->setScreen(new OptionsScreen());
	}
	else if (button->id == bNew.id) {
		minecraft->setScreen(new CreateWorldScreen());
	}
	else if (button->id == bDelete.id && _selected >= 0) {
		_confirm = true;
		setupPositions();
	}
	else if (button->id == bNo.id) {
		_confirm = false;
		setupPositions();
	}
	else if (button->id == bYes.id && _selected >= 0) {
		minecraft->getLevelSource()->deleteLevel(_worlds[_selected].level.id);
		_confirm = false;
		reload();
		setupPositions();
	}
}

void SelectWorldScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (!_confirm && buttonNum == MouseAction::ACTION_LEFT && x < _divider && y >= _listTop) {
		_dragging = true;
		_moved = false;
		_dragY = y;
		_dragScroll = _scroll;
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void SelectWorldScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (_dragging && buttonNum == MouseAction::ACTION_LEFT) {
		_dragging = false;
		if (Mth::abs((float)(y - _dragY)) > 6) _moved = true;
		if (!_moved && x < _divider && y >= _listTop) {
			const int index = (int)((y - _listTop + _scroll) / ROW_H);
			if (index >= 0 && index < (int)_worlds.size()) {
				// First tap selects, a tap on the selected world plays it.
				if (index == _selected) { playSelected(); return; }
				_selected = index;
			}
		}
	}
	Screen::mouseReleased(x, y, buttonNum);
}

void SelectWorldScreen::playSelected()
{
	if (_started || _selected < 0) return;
	_started = true;
	const LevelSummary level = _worlds[_selected].level;
	{
        int wSize = 256;
        std::string sp = worldDir(minecraft, level.id) + "/worldsize.txt";
        if (FILE* sf = fopen(sp.c_str(), "r")) {
            int w = 0;
            if (fscanf(sf, "%d", &w) == 1 && (w == 256 || w == 512 || w == 1024 || w == 2048)) wSize = w;
            fclose(sf);
        }
        CHUNK_CACHE_WIDTH = wSize / 16;
        LEVEL_WIDTH = wSize;
        LEVEL_DEPTH = wSize;
    }
    minecraft->selectLevel(level.id, level.name, LevelSettings::None());
	minecraft->hostMultiplayer();
	minecraft->setScreen(new ProgressScreen());
}

void SelectWorldScreen::updateDrag()
{
	if (!_dragging || !Mouse::isButtonDown(MouseAction::ACTION_LEFT)) return;
	int mx = Mouse::getX();
	int my = Mouse::getY();
	toGUICoordinate(mx, my);
	if (Mth::abs((float)(my - _dragY)) > 6) _moved = true;
	if (_moved) _scroll = _dragScroll - (my - _dragY);
}

void SelectWorldScreen::clampScroll()
{
	const float max = (float)Mth::Max(0, (int)_worlds.size() * ROW_H - (height - _listTop));
	if (_scroll > max) _scroll = max;
	if (_scroll < 0) _scroll = 0;
}

void SelectWorldScreen::renderList()
{
	if (_worlds.empty()) {
		drawCenteredString(font, "No worlds yet", _divider / 2, height / 2, 0xffa0a0a0);
		return;
	}

	const int mw = minecraft->width, mh = minecraft->height;
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, 0, _divider * mw / width, mh - _listTop * mh / height);

	for (unsigned int i = 0; i < _worlds.size(); ++i) {
		const int y = _listTop + (int)i * ROW_H - (int)_scroll;
		if (y + ROW_H < _listTop || y > height) continue;

		const Entry& e = _worlds[i];
		if ((int)i == _selected) {
			fill(3, y, _divider - 3, y + ROW_H, 0xffffffff);
			fill(4, y + 1, _divider - 4, y + ROW_H - 1, 0xff202020);
		}

		const float ix = 7, iy = (float)y + 3;
		minecraft->textures->loadAndBindTexture("gui/default_world.png");
		glColor4f2(1, 1, 1, 1);
		Tesselator& t = Tesselator::instance;
		t.begin();
			t.color(0xffffffff);
			t.vertexUV(ix,        iy,        blitOffset, 0, 0);
			t.vertexUV(ix,        iy + ICON, blitOffset, 0, 1);
			t.vertexUV(ix + ICON, iy + ICON, blitOffset, 1, 1);
			t.vertexUV(ix + ICON, iy,        blitOffset, 1, 0);
		t.draw();

		const int tx = 7 + ICON + 6;
		std::string name = e.level.name;
		while (name.length() > 1 && font->width(name) > _divider - tx - 6)
			name.erase(name.length() - 1);

		drawString(font, name, tx, y + 4, 0xffffffff);
		drawString(font, LevelSettings::gameTypeToString(e.level.gameType), tx, y + 14, 0xffa0a0a0);
		drawString(font, e.date, tx, y + 24, 0xffa0a0a0);
		drawString(font, e.size, tx, y + 34, 0xffa0a0a0);
	}

	glDisable(GL_SCISSOR_TEST);
}

void SelectWorldScreen::render(int xm, int ym, float a)
{
	renderBackground();

	if (_confirm && _selected >= 0) {
		drawCenteredString(font, "Delete this world?", width / 2, height / 2 - 28, 0xffffffff);
		drawCenteredString(font, "'" + _worlds[_selected].level.name + "' will be lost forever!",
			width / 2, height / 2 - 12, 0xffff5555);
	} else {
		updateDrag();
		clampScroll();
		renderList();
		fill(0, _listTop - 1, _divider, _listTop, 0xff808080);
		fill(_divider, 0, _divider + 2, height, 0xff808080);
	}

	Screen::render(xm, ym, a);
}

bool SelectWorldScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (_confirm) {
			_confirm = false;
			setupPositions();
		} else {
			minecraft->cancelLocateMultiplayer();
			minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
		}
	}
	return true;
}

bool SelectWorldScreen::isInGameScreen() { return true; }

//
// Create world
//
CreateWorldScreen::CreateWorldScreen()
:	bBack(1, "Back"),
	bSurvival(2, ""),
	bCreative(3, ""),
	bMods(4, "Mods"),
	bSize(5, ""),
	bCreate(6, "Create World"),
	bOk(7, "OK"),
	tName(8, "New World"),
	tSeed(9, ""),
	_isCreative(false),
	_showMods(false),
	_started(false),
	_sizeIndex(0)
{
	tName.placeholder = "World name";
	tSeed.placeholder = "Seed";
}

void CreateWorldScreen::init()
{
	::Button* all[] = { &bBack, &bSurvival, &bCreative, &bMods, &bSize, &bCreate, &bOk };
	for (int i = 0; i < 7; ++i) buttons.push_back(all[i]);
	textBoxes.push_back(&tName);
	textBoxes.push_back(&tSeed);
}

void CreateWorldScreen::setupPositions()
{
	char label[32];
	const int n = WORLD_SIZES[_sizeIndex];
	snprintf(label, sizeof(label), "%dx%dx128", n, n);
	bSize.msg = label;

	if (_showMods) {
		hide(bBack); hide(bSurvival); hide(bCreative);
		hide(bMods); hide(bSize); hide(bCreate);
		tName.x = tSeed.x = OFFSCREEN;
		place(bOk, width / 2 - 50, height / 2 + 10, 100, 30);
		return;
	}
	hide(bOk);

	const int m = 8, gap = 8, top = 42;
	const int s = Mth::Min(32, (height - top - 2 * gap - 4) / 3);

	place(bBack, 4, 3, 60, 24);

	// The soft keyboard covers the lower half: lift SEED while typing in it.
	const bool lifted = tSeed.focused;
	const int seedY = lifted ? top : top + s + gap;

	tName.x = lifted ? OFFSCREEN : m;
	tName.y = top;
	tName.w = width - 3 * m - (2 * s + 4);
	tName.h = s;

	if (lifted) {
		hide(bSurvival); hide(bCreative);
	} else {
		place(bSurvival, width - m - 2 * s - 4, top, s, s);
		place(bCreative, width - m - s,         top, s, s);
	}

	tSeed.x = m;
	tSeed.y = seedY;
	tSeed.w = width * 48 / 100;
	tSeed.h = s;
	place(bMods, m + tSeed.w + m, seedY, width * 28 / 100, s);

	const int y3 = seedY + s + gap;
	place(bSize, m, y3, width * 36 / 100, s);
	place(bCreate, m + bSize.width + m, y3, width - bSize.width - 3 * m, s);
}

void CreateWorldScreen::tick()
{
	// Never move buttons between a press and its release.
	if (!Mouse::isButtonDown(MouseAction::ACTION_LEFT))
		setupPositions();
}

void CreateWorldScreen::mouseClicked(int x, int y, int buttonNum)
{
	Screen::mouseClicked(x, y, buttonNum); // focuses or blurs the fields
	if (focusedTextBox()) SDL_StartTextInput();
	else SDL_StopTextInput();
}

void CreateWorldScreen::buttonClicked(::Button* button)
{
	if (button->id == bBack.id) {
		minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
		return;
	}
	if (button->id == bCreate.id) {
		createWorld();
		return;
	}
	if (button->id == bSurvival.id) _isCreative = false;
	if (button->id == bCreative.id) _isCreative = true;
	if (button->id == bSize.id)     _sizeIndex = (_sizeIndex + 1) % SIZE_COUNT;
	if (button->id == bMods.id)     _showMods = true;
	if (button->id == bOk.id)       _showMods = false;
	setupPositions();
}

void CreateWorldScreen::createWorld()
{
	if (_started) return;
	_started = true;
	lostFocus();
	SDL_StopTextInput();

	std::string levelName = Util::stringTrim(tName.text);
	if (levelName.empty()) levelName = "New World";

	// The folder name: no characters that are illegal in a path.
	std::string levelId;
	const std::string illegal = "/\n\r\t\f`?*\\<>|\":";
	for (unsigned int i = 0; i < levelName.length(); ++i)
		if (illegal.find(levelName[i]) == std::string::npos)
			levelId += levelName[i];
	while (!levelId.empty() && levelId[0] == '.') levelId.erase(0, 1);
	if (levelId.empty()) levelId = "no_name";

	LevelSummaryList levels;
	minecraft->getLevelSource()->getLevelList(levels);
	std::set<std::string> used;
	for (unsigned int i = 0; i < levels.size(); ++i)
		used.insert(levels[i].id);
	while (used.count(levelId)) levelId += "-";

	int seed = getEpochTimeS();
	const std::string seedString = Util::stringTrim(tSeed.text);
	if (!seedString.empty()) {
		int number;
		if (sscanf(seedString.c_str(), "%d", &number) > 0) seed = number;
		else seed = Util::hashCode(seedString);
	}

	LevelSettings settings(seed, _isCreative ? GameType::Creative : GameType::Survival);
	{
        int chosen = WORLD_SIZES[_sizeIndex];
        CHUNK_CACHE_WIDTH = chosen / 16;
        LEVEL_WIDTH = chosen;
        LEVEL_DEPTH = chosen;
        const std::string dir = worldDir(minecraft, levelId);
        mkdir(dir.c_str(), 0755);
        if (FILE* f = fopen((dir + "/worldsize.txt").c_str(), "w")) {
            fprintf(f, "%d %d 128\n", chosen, chosen);
            fclose(f);
        }
    }
    minecraft->selectLevel(levelId, levelName, settings);

	// The chosen size is stored beside the world for the generator to read.
	const std::string dir = worldDir(minecraft, levelId);
	mkdir(dir.c_str(), 0755);
	if (FILE* f = fopen((dir + "/worldsize.txt").c_str(), "w")) {
		fprintf(f, "%d %d 128\n", WORLD_SIZES[_sizeIndex], WORLD_SIZES[_sizeIndex]);
		fclose(f);
	}

	minecraft->hostMultiplayer();
	minecraft->setScreen(new ProgressScreen());
}

void CreateWorldScreen::render(int xm, int ym, float a)
{
	renderBackground();

	if (_showMods) {
		drawCenteredString(font, "No mods installed", width / 2, height / 2 - 14, 0xffffffff);
		Screen::render(xm, ym, a);
		return;
	}

	drawCenteredString(font, "Create World", width / 2, 11, 0xffffffff);
	fill(0, 29, width, 30, 0xff808080);

	::Button& sel = _isCreative ? (::Button&)bCreative : (::Button&)bSurvival;
	if (sel.active)
		fill(sel.x - 2, sel.y - 2, sel.x + sel.width + 2, sel.y + sel.height + 2, 0xff55ff55);

	Screen::render(xm, ym, a);

	if (!bSurvival.active) return; // hidden while the seed field is lifted

	const int mid = (bSurvival.x + bCreative.x + bCreative.width) / 2;
	drawCenteredString(font, "GAMEMODE", mid, bSurvival.y - 11, 0xffffffff);

	// Heart, 9x8 pixel art
	static const char* HEART[8] = {
		".XX...XX.", "XXXX.XXXX", "XXXXXXXXX", "XXXXXXXXX",
		".XXXXXXX.", "..XXXXX..", "...XXX...", "....X...." };
	// Sword, 9x9: blade, guard, handle
	static const char* SWORD[9] = {
		".......WW", "......WWW", ".....WWW.", "B...WWW..", ".B.WWW...",
		"..BWW....", "..BB.....", ".bb.B....", "bb......." };

	const int p = Mth::Max(1, bSurvival.width / 13);
	int ox = bSurvival.x + (bSurvival.width - 9 * p) / 2;
	int oy = bSurvival.y + (bSurvival.height - 8 * p) / 2;
	for (int r = 0; r < 8; ++r)
		for (int c = 0; c < 9; ++c)
			if (HEART[r][c] == 'X')
				fill(ox + c * p, oy + r * p, ox + (c + 1) * p, oy + (r + 1) * p, 0xffff3030);

	ox = bCreative.x + (bCreative.width - 9 * p) / 2;
	oy = bCreative.y + (bCreative.height - 9 * p) / 2;
	for (int r = 0; r < 9; ++r)
		for (int c = 0; c < 9; ++c) {
			const char k = SWORD[r][c];
			if (k == '.') continue;
			const int color = k == 'W' ? 0xff70e0e0 : (k == 'B' ? 0xff303030 : 0xff8b5a2b);
			fill(ox + c * p, oy + r * p, ox + (c + 1) * p, oy + (r + 1) * p, color);
		}
}

void CreateWorldScreen::removed()
{
	lostFocus();
	SDL_StopTextInput();
}

bool CreateWorldScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (_showMods) {
			_showMods = false;
			setupPositions();
		} else if (focusedTextBox()) {
			lostFocus();
			SDL_StopTextInput();
		} else {
			minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
		}
	}
	return true;
}

bool CreateWorldScreen::isInGameScreen() { return true; }

}
