#include "OptionsScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../User.h"
#include "../../../util/Mth.h"
#include "../../../util/StringUtils.h"
#include "../../../platform/input/Mouse.h"

#include <SDL.h>
#include <cctype>
#include <cstdio>

namespace {

const int TOP = 48;          // first row under the tabs
const int ROW = 12;          // friend list row
const int OFFSCREEN = -2000;

// Slider stops in chunks, 0 = whole world
const int CHUNK_STOPS[] = { 2, 4, 6, 8, 10, 12, 14, 0 };
const int SIM_STOPS[]   = { 2, 4, 6, 8, 10, 0 };

int stopIndex(const int* stops, int count, int value) {
	for (int i = 0; i < count; ++i)
		if (stops[i] == value) return i;
	return 1;
}

std::string lower(std::string s) {
	for (unsigned int i = 0; i < s.length(); ++i)
		s[i] = (char)std::tolower((unsigned char)s[i]);
	return s;
}

}

OptionsScreen::OptionsScreen(ScreenId returnTo)
:	bBack(1, "Back"),
	bRender(2, "Render"),
	bMultiplayer(3, "Multiplayer"),
	bTouch(4, "Touch"),
	tName(5, ""),
	tSearch(6, ""),
	returnTo(returnTo),
	_tab(0),
	_dragging(false),
	_dragStop(0),
	_listOpen(true),
	_listPressed(false),
	_listMoved(false),
	_listX(0), _listY(0), _listW(0), _listH(0),
	_scroll(0), _pressY(0), _pressScroll(0)
{
	tName.placeholder = "Steve";
	tSearch.placeholder = "Search / add";
}

void OptionsScreen::init()
{
	Button* all[] = { &bBack, &bRender, &bMultiplayer, &bTouch };
	for (int i = 0; i < 4; ++i) buttons.push_back(all[i]);
	textBoxes.push_back(&tName);
	textBoxes.push_back(&tSearch);
	tName.text = minecraft->options.username;
}

void OptionsScreen::setupPositions()
{
	bBack.x = 2; bBack.y = 1; bBack.width = 54; bBack.height = 20;

	Button* tabs[] = { &bRender, &bMultiplayer, &bTouch };
	const int w = (width - 16) / 3;
	for (int i = 0; i < 3; ++i) {
		tabs[i]->x = 4 + i * (w + 4);
		tabs[i]->y = 24;
		tabs[i]->width = w;
		tabs[i]->height = 20;
	}
	bRender.selected = _tab == 0;
	bMultiplayer.selected = _tab == 1;
	bTouch.selected = _tab == 2;

	// The keyboard covers the lower half: lift the search field while typing.
	const bool lifted = tSearch.focused;
	const int fieldX = width * 30 / 100;
	tName.x = (_tab == 1 && !lifted) ? fieldX : OFFSCREEN;
	tName.y = TOP;
	tName.w = width * 45 / 100;
	tName.h = 20;
	tSearch.x = _tab == 1 ? fieldX : OFFSCREEN;
	tSearch.y = lifted ? TOP : TOP + 26;
	tSearch.w = width * 60 / 100 - 22;
	tSearch.h = 18;
}

void OptionsScreen::tick()
{
	Screen::tick();
	applyName();
	// Do not move controls between a press and its release
	if (!Mouse::isButtonDown(MouseAction::ACTION_LEFT))
		setupPositions();
}

void OptionsScreen::applyName()
{
	const std::string name = Util::stringTrim(tName.text);
	const std::string final = name.empty() ? "Steve" : name;
	if (final == minecraft->options.username) return;
	minecraft->options.username = final;
	if (minecraft->user) minecraft->user->name = final;
}

void OptionsScreen::addZone(int x, int y, int w, int h, Action action, int value)
{
	Zone z = { x, y, w, h, action, value };
	_zones.push_back(z);
}

void OptionsScreen::choice(int x, int y, int w, const char* const* names, int count, int selected, Action action)
{
	const int cw = w / count;
	for (int i = 0; i < count; ++i) {
		const int cx = x + i * cw;
		fill(cx, y, cx + cw - 2, y + 18, i == selected ? 0xffffffff : 0xff000000);
		fill(cx + 1, y + 1, cx + cw - 3, y + 17, i == selected ? 0xff4a7a3a : 0xff606060);
		drawCenteredString(font, names[i], cx + cw / 2 - 1, y + 5, 0xffffffff);
		addZone(cx, y - 3, cw, 24, action, i);
	}
}

void OptionsScreen::slider(int x, int y, int w, int stops, int selected, Action action)
{
	const int lineY = y + 16;
	fill(x, lineY, x + w, lineY + 2, 0xffa0a0a0);
	for (int i = 0; i < stops; ++i) {
		const int tx = x + i * w / (stops - 1);
		fill(tx, lineY - 3, tx + 1, lineY + 5, 0xffa0a0a0);
		char label[8];
		if (i == stops - 1) snprintf(label, sizeof(label), "all");
		else snprintf(label, sizeof(label), "%d", (i + 1) * 2);
		drawCenteredString(font, label, tx, y, i == selected ? 0xffffff55 : 0xffc0c0c0);
	}
	const int kx = x + selected * w / (stops - 1);
	fill(kx - 3, lineY - 5, kx + 4, lineY + 7, 0xffffffff);
	Zone z = { x, y, w, 26, action, stops };
	_zones.push_back(z);
}

void OptionsScreen::checkbox(int x, int y, bool checked, const char* label)
{
	fill(x, y, x + 9, y + 9, 0xffffffff);
	fill(x + 1, y + 1, x + 8, y + 8, 0xff000000);
	if (checked) fill(x + 2, y + 2, x + 7, y + 7, 0xff55ff55);
	drawString(font, label, x + 13, y + 1, 0xffffffff);
}

void OptionsScreen::renderRender()
{
	Options& o = minecraft->options;
	const int x = width * 40 / 100, w = width - x - 14;
	const int rowH = (height - TOP) / 4;

	const bool dragChunks = _dragging && _drag.action == CHUNKS;
	const bool dragSim = _dragging && _drag.action == SIM;
	const int chunks = dragChunks ? _dragStop : stopIndex(CHUNK_STOPS, 8, o.chunkDistance);
	const int sim = dragSim ? _dragStop : stopIndex(SIM_STOPS, 6, o.simulationDistance);

	drawString(font, "chunk distance", 6, TOP + 6, 0xffffffff);
	if (CHUNK_STOPS[chunks] == 0) drawString(font, "whole world", 6, TOP + 16, 0xffffff55);
	slider(x, TOP, w, 8, chunks, CHUNKS);

	static const char* LIGHT[] = { "min.", "medium", "high" };
	drawString(font, "dynamic lights", 6, TOP + rowH + 5, 0xffffffff);
	choice(x, TOP + rowH, w, LIGHT, 3, o.lightQuality, LIGHTS);

	static const char* CLOUD[] = { "2D", "3D", "off" };
	drawString(font, "clouds", 6, TOP + 2 * rowH + 5, 0xffffffff);
	choice(x, TOP + 2 * rowH, w, CLOUD, 3, o.cloudMode, CLOUDS);

	const int simY = TOP + 3 * rowH;
	drawString(font, "simulation (ch)", 6, simY + 6, 0xffffffff);
	if (SIM_STOPS[sim] == 0) drawString(font, "whole world", 6, simY + 16, 0xffffff55);
	slider(x, simY, w, 6, sim, SIM);
}

void OptionsScreen::renderMultiplayer()
{
	const std::vector<std::string>& friends = minecraft->options.friends;
	const bool lifted = tSearch.focused;
	const int x = width * 30 / 100, w = width * 60 / 100;
	const int searchY = lifted ? TOP : TOP + 26;

	if (!lifted) drawString(font, "nickname", 6, TOP + 6, 0xffffffff);
	drawString(font, "friends", 6, searchY + 5, 0xffffffff);

	// Magnifying glass
	const int gx = x - 14, gy = searchY + 3;
	fill(gx, gy, gx + 7, gy + 1, 0xffffffff);
	fill(gx, gy + 6, gx + 7, gy + 7, 0xffffffff);
	fill(gx, gy, gx + 1, gy + 7, 0xffffffff);
	fill(gx + 6, gy, gx + 7, gy + 7, 0xffffffff);
	for (int i = 0; i < 4; ++i)
		fill(gx + 6 + i, gy + 6 + i, gx + 8 + i, gy + 8 + i, 0xffffffff);

	// "+" saves what is typed
	const int ax = x + w - 18;
	fill(ax, searchY, ax + 18, searchY + 18, 0xff606060);
	drawCenteredString(font, "+", ax + 9, searchY + 5, 0xffffffff);
	addZone(ax, searchY, 18, 18, ADD_FRIEND, 0);

	// "list" header with a triangle
	const int headY = searchY + 21;
	fill(x, headY, x + w, headY + 14, 0xff505050);
	drawString(font, "list", x + 4, headY + 3, 0xffffffff);
	for (int i = 0; i < 4; ++i) {
		const int ty = _listOpen ? headY + 5 + i : headY + 8 - i;
		fill(x + w - 14 + i, ty, x + w - 7 - i, ty + 1, 0xffffffff);
	}
	addZone(x, headY, w, 14, TOGGLE_LIST, 0);

	_shown.clear();
	const std::string query = lower(Util::stringTrim(tSearch.text));
	for (unsigned int i = 0; i < friends.size(); ++i)
		if (query.empty() || lower(friends[i]).find(query) != std::string::npos)
			_shown.push_back(i);

	_listX = x; _listY = headY + 15; _listW = w;
	_listH = _listOpen ? Mth::Max(0, (height - 4 - _listY) / ROW * ROW) : 0;
	if (!_listOpen) return;

	_scroll = Mth::Max(0, Mth::Min(_scroll, (int)_shown.size() * ROW - _listH));
	fill(x, _listY, x + w, _listY + _listH, 0x90000000);
	if (_shown.empty())
		drawString(font, friends.empty() ? "Nothing saved yet" : "No matches", x + 4, _listY + 2, 0xffa0a0a0);

	const int first = _scroll / ROW;
	for (int i = first; i < (int)_shown.size() && (i - first + 1) * ROW <= _listH; ++i) {
		const int y = _listY + (i - first) * ROW;
		drawString(font, friends[_shown[i]], x + 4, y + 2, 0xffffffff);
		drawString(font, "x", x + w - 10, y + 2, 0xffff5555);
	}
}

void OptionsScreen::renderTouch()
{
	Options& o = minecraft->options;
	const int x = width * 30 / 100;
	const int colW = (width - x - 4) / 2;

	drawString(font, "buttons", 6, TOP + 2, 0xffffffff);
	for (int layout = 0; layout < 2; ++layout) {
		const int cx = x + layout * colW;
		checkbox(cx, TOP, o.touchLayout == layout, layout == 0 ? "D-pad" : "normal");
		addZone(cx, TOP - 2, colW, 46, LAYOUT, layout);

		// Mini diagram of the layout
		static const char* ARROW[] = { "\\", "^", "/", "<", "", ">", "/", "v", "\\" };
		for (int i = 0; i < 9; ++i) {
			if (i == 4 && layout == 1) continue;
			const int bx = cx + (i % 3) * 11, by = TOP + 12 + (i / 3) * 11;
			fill(bx, by, bx + 10, by + 10, 0xff808080);
			drawCenteredString(font, ARROW[i], bx + 5, by + 1, 0xffffffff);
			if (i == 4) fill(bx + 3, by + 3, bx + 7, by + 7, 0xffffffff); // jump
		}
		if (layout == 1) {
			const int jx = cx + colW - 18;
			fill(jx, TOP + 23, jx + 10, TOP + 33, 0xff808080);
			fill(jx + 3, TOP + 26, jx + 7, TOP + 30, 0xffffffff);
			drawString(font, "left side", cx + 35, TOP + 13, 0xffa0a0a0);
			drawString(font, "right side", cx + colW - 56, TOP + 36, 0xffa0a0a0);
		}
	}

	const int sy = TOP + Mth::Min(58, (height - TOP) / 2);
	const int sw = width - x - 14;
	const float value = o.sensitivityRaw;
	drawString(font, "sensitivity", 6, sy, 0xffffffff);
	fill(x, sy + 3, x + sw, sy + 5, 0xffa0a0a0);
	const int kx = x + (int)(value * sw);
	fill(kx - 3, sy - 2, kx + 4, sy + 10, 0xffffffff);
	addZone(x, sy - 6, sw, 20, SENSITIVITY, 0);

	const int ty = Mth::Min(sy + 24, height - 24);
	drawString(font, "touch", 6, ty + 6, 0xffffffff);
	for (int plus = 0; plus < 2; ++plus) {
		const int cx = x + plus * colW;
		checkbox(cx, ty + 5, o.isJoyTouchArea == (plus == 1), plus ? "+" : "circle");
		addZone(cx, ty - 2, colW, 24, TOUCHMODE, plus);

		const int ix = cx + 60, iy = ty + 10;
		if (plus) {
			fill(ix - 7, iy, ix + 8, iy + 1, 0xffffffff);
			fill(ix, iy - 7, ix + 1, iy + 8, 0xffffffff);
		} else {
			static const int DX[] = { 8, 7, 6, 3, 0 }, DY[] = { 0, 3, 6, 7, 8 };
			for (int i = 0; i < 5; ++i)
				for (int q = 0; q < 4; ++q) {
					const int px = ix + (q & 1 ? -DX[i] : DX[i]);
					const int py = iy + (q & 2 ? -DY[i] : DY[i]);
					fill(px, py, px + 2, py + 2, 0xffffffff);
				}
		}
	}
}

void OptionsScreen::render(int xm, int ym, float a)
{
	if (_dragging && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		updateDrag(mx);
	}
	if (_listPressed && Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		if (Mth::abs((float)(my - _pressY)) > 6) _listMoved = true;
		if (_listMoved) _scroll = _pressScroll - (my - _pressY);
	}

	renderBackground();
	_zones.clear();
	if (_tab == 0) renderRender();
	else if (_tab == 1) renderMultiplayer();
	else renderTouch();

	drawCenteredString(font, "Options", width / 2, 7, 0xffffffff);
	fill(0, 22, width, 23, 0xff808080);
	Screen::render(xm, ym, a);
}

void OptionsScreen::updateDrag(int x)
{
	float f = (float)(x - _drag.x) / _drag.w;
	if (f < 0) f = 0;
	if (f > 1) f = 1;
	if (_drag.action == SENSITIVITY)
		minecraft->options.setSensitivity(f);
	else
		_dragStop = (int)(f * (_drag.value - 1) + 0.5f);
}

void OptionsScreen::mouseClicked(int x, int y, int buttonNum)
{
	Screen::mouseClicked(x, y, buttonNum); // focuses or blurs the fields
	if (focusedTextBox()) SDL_StartTextInput();
	else SDL_StopTextInput();
	if (buttonNum != MouseAction::ACTION_LEFT) return;

	Options& o = minecraft->options;
	if (_tab == 1 && x >= _listX && x < _listX + _listW && y >= _listY && y < _listY + _listH) {
		_listPressed = true;
		_listMoved = false;
		_pressY = y;
		_pressScroll = _scroll;
		return;
	}

	for (unsigned int i = 0; i < _zones.size(); ++i) {
		const Zone z = _zones[i];
		if (x < z.x - 4 || x >= z.x + z.w + 4 || y < z.y || y >= z.y + z.h) continue;

		switch (z.action) {
		case CHUNKS:
		case SIM:
		case SENSITIVITY:
			_dragging = true;
			_drag = z;
			updateDrag(x);
			return;
		case LIGHTS:
			o.lightQuality = z.value;
			o.ambientOcclusion = z.value > 0;
			o.rebuildChunks();
			break;
		case CLOUDS:      o.cloudMode = z.value; break;
		case LAYOUT:      o.touchLayout = z.value; break;
		case TOUCHMODE:
			o.useTouchScreen = true;
			o.isJoyTouchArea = z.value == 1;
			break;
		case ADD_FRIEND:  addFriend(); break;
		case TOGGLE_LIST: _listOpen = !_listOpen; break;
		}
		o.save();
		return;
	}
}

void OptionsScreen::mouseReleased(int x, int y, int buttonNum)
{
	Options& o = minecraft->options;
	if (_dragging && buttonNum == MouseAction::ACTION_LEFT) {
		_dragging = false;
		// Chunks are only rebuilt once the finger is lifted
		if (_drag.action == CHUNKS) o.setChunkDistance(CHUNK_STOPS[_dragStop]);
		if (_drag.action == SIM) o.simulationDistance = SIM_STOPS[_dragStop];
		o.save();
	}
	if (_listPressed && buttonNum == MouseAction::ACTION_LEFT) {
		_listPressed = false;
		const int index = _scroll / ROW + (y - _listY) / ROW;
		if (!_listMoved && y >= _listY && x >= _listX + _listW - 20 && x < _listX + _listW
				&& index < (int)_shown.size()) {
			o.friends.erase(o.friends.begin() + _shown[index]);
			o.save();
		}
	}
	Screen::mouseReleased(x, y, buttonNum);
}

void OptionsScreen::addFriend()
{
	const std::string name = Util::stringTrim(tSearch.text);
	if (name.empty()) return;
	std::vector<std::string>& friends = minecraft->options.friends;
	for (unsigned int i = 0; i < friends.size(); ++i)
		if (friends[i] == name) return;
	friends.push_back(name);
	tSearch.text = "";
	_listOpen = true;
}

void OptionsScreen::buttonClicked(Button* button)
{
	if (button->id == bBack.id) {
		close();
		return;
	}
	_tab = button->id - bRender.id;
	lostFocus();
	SDL_StopTextInput();
	_scroll = 0;
	_zones.clear();
	setupPositions();
}

void OptionsScreen::close()
{
	applyName();
	minecraft->options.save(); // reloadOptions() reads the file back
	minecraft->reloadOptions();
	minecraft->screenChooser.setScreen(returnTo);
}

bool OptionsScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (focusedTextBox()) {
			lostFocus();
			SDL_StopTextInput();
		} else {
			close();
		}
	}
	return true;
}

void OptionsScreen::removed()
{
	lostFocus();
	SDL_StopTextInput();
}
