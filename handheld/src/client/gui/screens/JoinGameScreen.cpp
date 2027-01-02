#include "JoinGameScreen.h"
#include "ProgressScreen.h"
#include "CreateServerScreen.h"
#include "../Font.h"
#include "../../renderer/Textures.h"
#include "../../renderer/Tesselator.h"
#include "../../../util/Mth.h"
#include "../../../util/StringUtils.h"
#include "../../../platform/input/Mouse.h"

#include <SDL.h>
#include <cstdlib>

namespace {

const int LAN_PORT = 19132;
const int CARD_H = 44;
const int ICON = 36;
const int OFFSCREEN = -2000;
const int DIALOG_W = 220;
const int DIALOG_H = 100;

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

JoinGameScreen::JoinGameScreen()
:	bBack(1, "Back"),
	bDirect(2, "Direct"),
	bRefresh(3, "Refresh"),
	bMods(4, "Mods"),
	bConnect(5, "Connect"),
	bCancel(6, "Cancel"),
	bClose(7, "Close"),
	bCreate(8, "New Server"),
	tAddress(9, ""),
	tPort(10, "19132"),
	_overlay(NONE),
	_canCreate(false),
	_connecting(false),
	_listTop(30), _listBottom(0),
	_scroll(0), _dragScroll(0),
	_pressed(false), _moved(false),
	_pressY(0)
{
	tAddress.placeholder = "IP address";
	tPort.placeholder = "Port";
}

void JoinGameScreen::init()
{
	::Button* all[] = { &bBack, &bDirect, &bRefresh, &bMods,
	                    &bConnect, &bCancel, &bClose, &bCreate };
	for (int i = 0; i < 8; ++i) buttons.push_back(all[i]);
	textBoxes.push_back(&tAddress);
	textBoxes.push_back(&tPort);

	_canCreate = minecraft->platform()->canCreateServers();

	minecraft->raknetInstance->clearServerList();
	minecraft->raknetInstance->pingForHosts(LAN_PORT);
}

int JoinGameScreen::overlayTop() const
{
	// The keyboard covers the lower half: move the dialog up while typing.
	if (tAddress.focused || tPort.focused) return 2;
	return (height - DIALOG_H) / 2;
}

void JoinGameScreen::setupPositions()
{
	_listTop = 30;
	_listBottom = height - 34;

	::Button* all[] = { &bBack, &bDirect, &bRefresh, &bMods,
	                    &bConnect, &bCancel, &bClose, &bCreate };
	for (int i = 0; i < 8; ++i) hide(*all[i]);
	tAddress.x = tPort.x = OFFSCREEN;

	const int dw = Mth::Min(DIALOG_W, width - 8);
	const int dx = (width - dw) / 2;

	if (_overlay == NONE) {
		place(bBack, 4, 3, 60, 22);
		if (_canCreate) place(bCreate, width - 84, 3, 80, 22);

		const int w = Mth::Min(110, (width - 16) / 3);
		place(bDirect,  4,                 height - 29, w, 25);
		place(bRefresh, (width - w) / 2,   height - 29, w, 25);
		place(bMods,    width - w - 4,     height - 29, w, 25);
	}
	else if (_overlay == DIRECT) {
		const int y = overlayTop();
		tAddress.x = tPort.x = dx + 44;
		tAddress.y = y + 18; tAddress.w = dw - 52; tAddress.h = 20;
		tPort.y = y + 42;    tPort.w = 60;         tPort.h = 20;
		const int w = (dw - 24) / 2;
		place(bConnect, dx + 8,      y + 72, w, 22);
		place(bCancel,  dx + 16 + w, y + 72, w, 22);
	}
	else {
		place(bClose, width / 2 - 45, (height - DIALOG_H) / 2 + 72, 90, 22);
	}
}

void JoinGameScreen::updateServers()
{
	const ServerList& found = minecraft->raknetInstance->getServerList();
	_servers.clear();
	for (unsigned int i = 0; i < found.size(); ++i)
		if (found[i].name.GetLength() > 0)
			_servers.push_back(found[i]);
}

void JoinGameScreen::tick()
{
	Screen::tick();
	updateServers();
	// Never move controls between a press and its release.
	if (!Mouse::isButtonDown(MouseAction::ACTION_LEFT))
		setupPositions();
}

void JoinGameScreen::updateDrag()
{
	if (!_pressed || !Mouse::isButtonDown(MouseAction::ACTION_LEFT)) return;
	int mx = Mouse::getX(), my = Mouse::getY();
	toGUICoordinate(mx, my);
	if (Mth::abs((float)(my - _pressY)) > 6) _moved = true;
	if (_moved) _scroll = _dragScroll - (my - _pressY);
}

void JoinGameScreen::renderList()
{
	if (!minecraft->platform()->isNetworkEnabled(true)) {
		drawCenteredString(font, "WiFi is disabled", width / 2, height / 2 - 4, 0xffffffff);
		return;
	}
	if (_servers.empty()) {
		drawCenteredString(font, "Searching for LAN games...", width / 2, height / 2 - 4, 0xffa0a0a0);
		return;
	}

	const float max = (float)Mth::Max(0, (int)_servers.size() * CARD_H - (_listBottom - _listTop));
	if (_scroll > max) _scroll = max;
	if (_scroll < 0) _scroll = 0;

	const int mh = minecraft->height;
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, mh - _listBottom * mh / height,
		minecraft->width, (_listBottom - _listTop) * mh / height);

	for (unsigned int i = 0; i < _servers.size(); ++i) {
		const int y = _listTop + 2 + (int)i * CARD_H - (int)_scroll;
		if (y + CARD_H < _listTop || y > _listBottom) continue;
		const PingedCompatibleServer& s = _servers[i];

		fill(6, y, width - 6, y + CARD_H - 3, 0xff808080);
		fill(7, y + 1, width - 7, y + CARD_H - 4, 0xff202020);

		const float ix = 9, iy = (float)y + 2;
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

		// "Host - World" if the announcement has both, else one name for both
		std::string world = s.name.C_String();
		std::string host = world;
		const std::string::size_type split = world.find(" - ");
		if (split != std::string::npos) {
			host = world.substr(0, split);
			world = world.substr(split + 3);
		}

		const int tx = 9 + ICON + 7;
		glPushMatrix();
		glTranslatef((float)tx, (float)y + 3, 0);
		glScalef(1.25f, 1.25f, 1);
		drawString(font, world, 0, 0, 0xffffffff);
		glPopMatrix();

		drawString(font, host, tx, y + 17, 0xffc0c0c0);
		drawString(font, std::string("LAN ") + s.address.ToString(false), tx, y + 28, 0xff55c055);
	}

	glDisable(GL_SCISSOR_TEST);
}

void JoinGameScreen::render(int xm, int ym, float a)
{
	if (_overlay == MODS) {
		renderDirtBackground(0);
		drawCenteredString(font, "No mods installed", width / 2, height / 2 - 22, 0xffffffff);
		bClose.msg = "OK";
		bClose.width = 100;
		bClose.height = 22;
		bClose.x = (width - bClose.width) / 2;
		bClose.y = height / 2 - 2;
		Screen::render(xm, ym, a);
		return;
	}
	updateDrag();
	renderBackground();
	renderList();

	drawCenteredString(font, "Multiplayer", width / 2, 10, 0xffffffff);
	fill(0, 28, width, 29, 0xff808080);
	fill(0, height - 33, width, height - 32, 0xff808080);

	if (_overlay != NONE) {
		const int dw = Mth::Min(DIALOG_W, width - 8);
		const int dx = (width - dw) / 2;
		const int y = _overlay == DIRECT ? overlayTop() : (height - DIALOG_H) / 2;

		fill(0, 0, width, height, 0xa0000000);
		fill(dx, y, dx + dw, y + DIALOG_H, 0xffc6c6c6);
		fill(dx + 2, y + 2, dx + dw - 2, y + DIALOG_H - 2, 0xff3a3a3a);

		if (_overlay == DIRECT) {
			drawCenteredString(font, _error.empty() ? "Direct connect" : _error,
				width / 2, y + 6, _error.empty() ? 0xffffffff : 0xffff5555);
			drawString(font, "IP", dx + 10, y + 24, 0xffffffff);
			drawString(font, "Port", dx + 10, y + 48, 0xffffffff);
		} else {
			static const char* MODULES[] = {
				"Large Worlds 2048", "Zlib Compression", "Legacy UI", "Custom Textures" };
			drawCenteredString(font, "MODS & ADDONS", width / 2, y + 7, 0xffffff55);
			for (int i = 0; i < 4; ++i)
				drawString(font, MODULES[i], dx + 16, y + 22 + i * 12, 0xffffffff);
		}
	}

	Screen::render(xm, ym, a);
}

void JoinGameScreen::mouseClicked(int x, int y, int buttonNum)
{
	Screen::mouseClicked(x, y, buttonNum); // focuses or blurs the fields
	if (focusedTextBox()) SDL_StartTextInput();
	else SDL_StopTextInput();

	if (buttonNum == MouseAction::ACTION_LEFT && _overlay == NONE
			&& y >= _listTop && y < _listBottom) {
		_pressed = true;
		_moved = false;
		_pressY = y;
		_dragScroll = _scroll;
	}
}

void JoinGameScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (_pressed && buttonNum == MouseAction::ACTION_LEFT) {
		_pressed = false;
		if (!_moved && !_connecting && x >= 6 && x < width - 6
				&& y >= _listTop && y < _listBottom) {
			const int index = (int)((y - _listTop - 2 + _scroll) / CARD_H);
			if (index >= 0 && index < (int)_servers.size()) {
				const PingedCompatibleServer server = _servers[index];
				_connecting = true;
				minecraft->joinMultiplayer(server);
				minecraft->setScreen(new ProgressScreen());
				return;
			}
		}
	}
	Screen::mouseReleased(x, y, buttonNum);
}

void JoinGameScreen::openOverlay(Overlay overlay)
{
	_overlay = overlay;
	_error.clear();
	_pressed = false;
	lostFocus();
	SDL_StopTextInput();
	setupPositions();
}

void JoinGameScreen::connectDirect()
{
	if (_connecting) return;
	const std::string address = Util::stringTrim(tAddress.text);
	const int port = std::atoi(Util::stringTrim(tPort.text).c_str());
	if (address.empty()) { _error = "Enter an IP address"; return; }
	if (port < 1 || port > 65535) { _error = "Wrong port"; return; }

	lostFocus();
	SDL_StopTextInput();

	// The ClientSideNetworkHandler is set up by locateMultiplayer()
	minecraft->raknetInstance->stopPingForHosts();
	if (!minecraft->raknetInstance->connect(address.c_str(), port)) {
		_error = "Could not connect";
		minecraft->raknetInstance->pingForHosts(LAN_PORT);
		return;
	}
	_connecting = true;
	minecraft->setScreen(new ProgressScreen());
}

void JoinGameScreen::buttonClicked(Button* button)
{
	if (button->id == bBack.id) {
		leave();
	}
	else if (button->id == bDirect.id) {
		openOverlay(DIRECT);
	}
	else if (button->id == bMods.id) {
		openOverlay(MODS);
	}
	else if (button->id == bCancel.id || button->id == bClose.id) {
		openOverlay(NONE);
	}
	else if (button->id == bConnect.id) {
		connectDirect();
	}
	else if (button->id == bRefresh.id) {
		_servers.clear();
		_scroll = 0;
		minecraft->raknetInstance->clearServerList();
		minecraft->raknetInstance->pingForHosts(LAN_PORT);
	}
	else if (button->id == bCreate.id) {
		minecraft->setScreen(new CreateServerScreen());
	}
}

void JoinGameScreen::leave()
{
	minecraft->cancelLocateMultiplayer();
	minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
}

bool JoinGameScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (focusedTextBox()) {
			lostFocus();
			SDL_StopTextInput();
		}
		else if (_overlay != NONE) openOverlay(NONE);
		else leave();
	}
	return true;
}

void JoinGameScreen::removed()
{
	lostFocus();
	SDL_StopTextInput();
}

bool JoinGameScreen::isInGameScreen() { return false; }
