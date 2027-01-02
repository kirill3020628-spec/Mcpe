#include "ResourcePacksScreen.h"
#include "OptionsScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../renderer/Textures.h"
#include "../../../util/Mth.h"
#include "../../../platform/input/Mouse.h"

#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#endif

namespace {

const int TOP = 32;
const int ROW = 22;

std::string readState() {
	std::string text;
	if (FILE* f = fopen((Textures::packsDir() + "active_pack.txt").c_str(), "rb")) {
		char buf[320];
		text.assign(buf, fread(buf, 1, sizeof(buf), f));
		fclose(f);
	}
	return text;
}

void pickPack() {
#ifdef __ANDROID__
	JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
	jobject activity = (jobject)SDL_AndroidGetActivity();
	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "pickResourcePack", "()V");
	if (method) env->CallVoidMethod(activity, method);
	else env->ExceptionClear();
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
#endif
}

}

ResourcePacksScreen::ResourcePacksScreen(ScreenId returnTo)
:	bBack(1, "Back"),
	bApply(2, "Apply"),
	bDefault(3, "Default"),
	bImport(4, "Import ZIP"),
	_returnTo(returnTo),
	_scroll(0), _pressScroll(0), _pressY(0),
	_pressed(false), _moved(false)
{
}

void ResourcePacksScreen::init()
{
	Button* all[] = { &bBack, &bApply, &bDefault, &bImport };
	for (int i = 0; i < 4; ++i) buttons.push_back(all[i]);
	_state = readState();
	_active = _selected = Textures::activePack();
	scan();
}

void ResourcePacksScreen::setupPositions()
{
	bBack.x = 4; bBack.y = 3; bBack.width = 60; bBack.height = 22;

	const int w = (width - 16) / 3;
	Button* row[] = { &bApply, &bDefault, &bImport };
	for (int i = 0; i < 3; ++i) {
		row[i]->x = 4 + i * (w + 4);
		row[i]->y = height - 28;
		row[i]->width = w;
		row[i]->height = 24;
	}
}

void ResourcePacksScreen::scan()
{
	_packs.clear();
	const std::string root = Textures::packsDir();
	mkdir(root.c_str(), 0755);
	if (DIR* dir = opendir(root.c_str())) {
		while (dirent* e = readdir(dir)) {
			const std::string name = e->d_name;
			if (name.empty() || name[0] == '.') continue;
			struct stat st;
			if (stat((root + name).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
				_packs.push_back(name);
		}
		closedir(dir);
	}
	std::sort(_packs.begin(), _packs.end());
}

void ResourcePacksScreen::tick()
{
	bApply.active = !_selected.empty() && _selected != _active;

	// An import finishes in the background and rewrites the file
	const std::string state = readState();
	if (state != _state) {
		_state = state;
		_active = _selected = Textures::activePack();
		scan();
		minecraft->textures->reloadAllTextures();
	}
}

void ResourcePacksScreen::setActive(const std::string& name)
{
	mkdir(Textures::packsDir().c_str(), 0755);
	if (FILE* f = fopen((Textures::packsDir() + "active_pack.txt").c_str(), "wb")) {
		fprintf(f, "%s\n", name.c_str());
		fclose(f);
	}
	_state = readState();
	_active = _selected = name;
	minecraft->textures->reloadAllTextures();
}

void ResourcePacksScreen::render(int xm, int ym, float a)
{
	const int bottom = height - 32;
	if (_pressed && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		if (Mth::abs((float)(my - _pressY)) > 6) _moved = true;
		if (_moved) _scroll = _pressScroll - (my - _pressY) / ROW;
	}
	const int rows = Mth::Max(1, (bottom - TOP) / ROW);
	_scroll = Mth::Max(0, Mth::Min(_scroll, (int)_packs.size() - rows));

	renderBackground();
	drawCenteredString(font, "Resource Packs", width / 2, 10, 0xffffffff);
	fill(0, 28, width, 29, 0xff808080);

	if (_packs.empty())
		drawCenteredString(font, "No packs yet: use Import ZIP", width / 2, height / 2 - 4, 0xffa0a0a0);

	for (int i = 0; i < rows && _scroll + i < (int)_packs.size(); ++i) {
		const std::string& name = _packs[_scroll + i];
		const int y = TOP + i * ROW;
		fill(6, y, width - 6, y + ROW - 2, name == _selected ? 0xffffffff : 0xff808080);
		fill(7, y + 1, width - 7, y + ROW - 3, 0xff202020);
		drawString(font, name, 12, y + 6, 0xffffffff);
		if (name == _active)
			drawString(font, "active", width - 12 - font->width("active"), y + 6, 0xff55ff55);
	}

	Screen::render(xm, ym, a);
}

void ResourcePacksScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT && y >= TOP && y < height - 32) {
		_pressed = true;
		_moved = false;
		_pressY = y;
		_pressScroll = _scroll;
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void ResourcePacksScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (_pressed && buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = false;
		const int index = _scroll + (y - TOP) / ROW;
		if (!_moved && y >= TOP && y < height - 32 && index < (int)_packs.size())
			_selected = _packs[index];
	}
	Screen::mouseReleased(x, y, buttonNum);
}

void ResourcePacksScreen::buttonClicked(Button* button)
{
	if (button->id == bBack.id) leave();
	else if (button->id == bApply.id && !_selected.empty()) setActive(_selected);
	else if (button->id == bDefault.id) setActive("");
	else if (button->id == bImport.id) pickPack();
}

void ResourcePacksScreen::leave()
{
	minecraft->setScreen(new OptionsScreen(_returnTo));
}

bool ResourcePacksScreen::handleBackEvent(bool isDown)
{
	if (!isDown) leave();
	return true;
}
