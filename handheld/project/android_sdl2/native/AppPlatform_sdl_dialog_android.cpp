#include "AppPlatform_sdl.h"
#include "client/gui/screens/DialogDefinitions.h"

#include <SDL.h>
#include <jni.h>
#include <string>

/** Android counterpart of AppPlatform_sdl_dialog_web.cpp.

    Text dialogs are native AlertDialogs in MainActivity and answer
    asynchronously: the screens poll getUserInputStatus() every tick and treat
    USERINPUT_NOTINITED as "keep waiting". The soft keyboard is plain SDL text
    input. The server manager and accounts were web-page services, so here they
    report "not available" and the game hides their buttons. */

namespace {

/// The activity plus one of its methods; releases the local refs on scope exit.
struct ActivityCall {
	JNIEnv*   env;
	jobject   activity;
	jclass    cls;
	jmethodID method;

	ActivityCall(const char* name, const char* signature)
	:	env((JNIEnv*)SDL_AndroidGetJNIEnv()),
		activity((jobject)SDL_AndroidGetActivity()),
		cls(env->GetObjectClass(activity)),
		method(env->GetMethodID(cls, name, signature))
	{
		if (!method) {
			env->ExceptionDescribe();
			env->ExceptionClear();
		}
	}

	~ActivityCall() {
		env->DeleteLocalRef(cls);
		env->DeleteLocalRef(activity);
	}
};

jobjectArray toJavaStrings(JNIEnv* env, const char* const* strings, int count)
{
	jclass stringClass = env->FindClass("java/lang/String");
	jobjectArray array = env->NewObjectArray(count, stringClass, NULL);
	for (int i = 0; i < count; ++i) {
		jstring s = env->NewStringUTF(strings[i]);
		env->SetObjectArrayElement(array, i, s);
		env->DeleteLocalRef(s);
	}
	env->DeleteLocalRef(stringClass);
	return array;
}

bool openDialog(const char* title, const char* ok,
                const char* const* labels, const char* const* values, int count)
{
	ActivityCall call("showTextDialog",
		"(Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;[Ljava/lang/String;)V");
	if (!call.method)
		return false;

	JNIEnv* env = call.env;
	jstring jTitle = env->NewStringUTF(title);
	jstring jOk = env->NewStringUTF(ok);
	jobjectArray jLabels = toJavaStrings(env, labels, count);
	jobjectArray jValues = toJavaStrings(env, values, count);
	env->CallVoidMethod(call.activity, call.method, jTitle, jOk, jLabels, jValues);
	env->DeleteLocalRef(jValues);
	env->DeleteLocalRef(jLabels);
	env->DeleteLocalRef(jOk);
	env->DeleteLocalRef(jTitle);
	return true;
}

int dialogStatus()
{
	ActivityCall call("dialogStatus", "()I");
	return call.method ? call.env->CallIntMethod(call.activity, call.method)
	                   : AppPlatform_sdl::USERINPUT_CANCEL;
}

std::string dialogValue(int index)
{
	ActivityCall call("dialogValue", "(I)[B");
	if (!call.method)
		return std::string();

	JNIEnv* env = call.env;
	jbyteArray bytes = (jbyteArray)env->CallObjectMethod(call.activity, call.method, index);
	if (!bytes)
		return std::string();

	const jsize length = env->GetArrayLength(bytes);
	std::string out(length, '\0');
	if (length > 0)
		env->GetByteArrayRegion(bytes, 0, length, (jbyte*)&out[0]);
	env->DeleteLocalRef(bytes);
	return out;
}

} // namespace

void AppPlatform_sdl::showDialog(int dialogId)
{
	_userInput.clear();
	_userInputStatus = USERINPUT_NOTINITED;
	_dialogFields = 0;

	bool opened = false;
	switch (dialogId) {
	case DialogDefinitions::DIALOG_CREATE_NEW_WORLD: {
		const char* labels[] = { "World name", "Seed (blank for random)" };
		const char* values[] = { "World", "" };
		opened = openDialog("Create world", "Create", labels, values, 2);
		if (opened) _dialogFields = 2;
		break;
	}
	case DialogDefinitions::DIALOG_RENAME_MP_WORLD: {
		const char* labels[] = { "New name" };
		const char* values[] = { "" };
		opened = openDialog("Rename world", "Rename", labels, values, 1);
		if (opened) _dialogFields = 1;
		break;
	}
	case DialogDefinitions::DIALOG_NEW_CHAT_MESSAGE: {
		const char* labels[] = { "Message" };
		const char* values[] = { "" };
		opened = openDialog("Chat", "Send", labels, values, 1);
		if (opened) _dialogFields = 1;
		break;
	}
	default:
		break;
	}

	if (!opened)
		_userInputStatus = USERINPUT_CANCEL;
}

int AppPlatform_sdl::getUserInputStatus()
{
	if (_dialogFields > 0) {
		const int status = dialogStatus();
		if (status == USERINPUT_NOTINITED)
			return USERINPUT_NOTINITED;

		if (status == USERINPUT_OK) {
			for (int i = 0; i < _dialogFields; ++i)
				_userInput.push_back(dialogValue(i));
		}
		_dialogFields = 0;
		return status;
	}

	const int status = _userInputStatus;
	_userInputStatus = USERINPUT_NOTINITED;
	return status;
}

StringVector AppPlatform_sdl::getUserInput()
{
	return _userInput;
}

void AppPlatform_sdl::showKeyboard()
{
	SDL_StartTextInput();
	AppPlatform::showKeyboard();
}

void AppPlatform_sdl::hideKeyboard()
{
	SDL_StopTextInput();
	AppPlatform::hideKeyboard();
}

/* Web-only services: not available on Android. */

bool AppPlatform_sdl::canCreateServers() { return false; }
void AppPlatform_sdl::createServer(const std::string&, const std::string&,
                                   const std::string&, const std::string&) {}
int  AppPlatform_sdl::createServerStatus() { return USERINPUT_CANCEL; }

bool AppPlatform_sdl::canManageServer(unsigned int) { return false; }
void AppPlatform_sdl::deleteServer(unsigned int) {}
void AppPlatform_sdl::configureServer(unsigned int, const std::string&,
                                      const std::string&, bool) {}

bool AppPlatform_sdl::hasAccounts() { return false; }
std::string AppPlatform_sdl::accountName() { return std::string(); }
void AppPlatform_sdl::logIn(const std::string&, const std::string&, bool) {}
int  AppPlatform_sdl::logInStatus() { return USERINPUT_CANCEL; }
std::string AppPlatform_sdl::logInError() { return std::string(); }
void AppPlatform_sdl::logOut() {}

void AppPlatform_sdl::unlockServer(unsigned int, const std::string&) {}
bool AppPlatform_sdl::hasServerPassword(unsigned int) { return false; }

void AppPlatform_sdl::startListingPlayers() {}
void AppPlatform_sdl::stopListingPlayers() {}
std::string AppPlatform_sdl::playerRecords() { return std::string(); }
