#define _CRT_SECURE_NO_WARNINGS
#include "ui.h"
#include "factory.h"
#include "../osu-relife/version.h"
#include <CommCtrl.h>

#define HINST_THISCOMPONENT GetModuleHandle(NULL)
#define LOAD_BTN 4800
#define ADD_BTN 4801
#define DEL_BTN 4802
#define PICKER_COMBO 4803
#define GENERATE_BTN 4804
#define NAME_INPUT 4805
#define NAME_BTN 4806
#define SERV_INPUT 4807

HINSTANCE inj_hModule = NULL;
HWND prnt_hWnd = NULL;
HWND main_hwnd = NULL;
HWND picker_combo = NULL;
HWND mac_input = NULL;
HWND hwid_input = NULL;
HWND uninstall_input = NULL;
HWND messageBox = NULL;
HWND name_input = NULL;
HWND serv_input = NULL;

static void SyncServerFromInput() {
	if (!serv_input) return;

	wchar_t wServer[MAX_HOST] = L"";
	GetWindowTextW(serv_input, wServer, MAX_HOST);
	std::string serverUtf8 = WideToAnsi(wServer);
	SetServer(serverUtf8.c_str());
}

void RefreshUI() {
	SendMessageW(picker_combo, CB_RESETCONTENT, 0, 0);

	profile* curr = first_profile;
	while (curr) {
		std::wstring wName = AnsiToWide(curr->name);
		SendMessageW(picker_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wName.c_str()));
		curr = curr->next;
	}

	SendMessageW(picker_combo, CB_SETCURSEL, static_cast<WPARAM>(GetSelectedProfileIndex()), 0);
	SendMessageW(mac_input, EM_SETREADONLY, 1, 0);
	SendMessageW(hwid_input, EM_SETREADONLY, 1, 0);
	SendMessageW(uninstall_input, EM_SETREADONLY, 1, 0);

	profile* selected = GetSelectedProfile();
	if (!selected) return;

	std::wstring wMac = AnsiToWide(selected->mac);
	std::wstring wHwid = AnsiToWide(selected->hwid);
	std::wstring wUninstall = AnsiToWide(selected->uninstallID);
	std::wstring wServer = AnsiToWide(selected->server);

	SendMessageW(mac_input, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wMac.c_str()));
	SendMessageW(hwid_input, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wHwid.c_str()));
	SendMessageW(uninstall_input, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wUninstall.c_str()));
	SendMessageW(serv_input, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wServer.c_str()));
}

LRESULT CALLBACK DLLWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
	case WM_COMMAND:
		if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == PICKER_COMBO) {
			SyncServerFromInput();
			int ItemIndex = static_cast<int>(SendMessageW(reinterpret_cast<HWND>(lParam), CB_GETCURSEL, 0, 0));
			if (ItemIndex >= 0) {
				SetSelected(ItemIndex);
				RefreshUI();
			}
			break;
		}
		switch (LOWORD(wParam)) {
		case LOAD_BTN:
			SyncServerFromInput();
			SaveToDisk();
			PostQuitMessage(0);
			break;
		case GENERATE_BTN:
			SyncServerFromInput();
			RandomizeSelected();
			RefreshUI();
			break;
		case DEL_BTN:
			DeleteSelected();
			RefreshUI();
			break;
		case ADD_BTN:
			ShowWindow(messageBox, SW_SHOW);
			break;
		case NAME_BTN: {
			wchar_t wText[MAX_NAME] = L"";
			GetWindowTextW(name_input, wText, MAX_NAME);
			std::string nameStr = WideToAnsi(wText);
			SyncServerFromInput();
			AddProfile(nameStr.c_str());
			RefreshUI();
			ShowWindow(messageBox, SW_HIDE);
			break;
		}
		}
		break;
	case WM_CLOSE:
		if (hwnd == messageBox) {
			ShowWindow(messageBox, SW_HIDE);
			return 0;
		}
		SyncServerFromInput();
		SaveToDisk();
		DestroyWindow(hwnd);
		break;
	case WM_DESTROY:
		if (hwnd == main_hwnd)
			PostQuitMessage(0);
		break;
	default:
		return DefWindowProcW(hwnd, message, wParam, lParam);
	}
	return 0;
}

BOOL RegisterDLLWindowClass(const wchar_t szClassName[]) {
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(WNDCLASSEXW);
	wc.hInstance = inj_hModule;
	wc.lpszClassName = szClassName;
	wc.lpfnWndProc = DLLWindowProc;
	wc.style = CS_DBLCLKS;
	wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
	wc.hIconSm = LoadIconW(NULL, IDI_APPLICATION);
	wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
	wc.lpszMenuName = NULL;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW);
	if (!RegisterClassExW(&wc))
		return FALSE;
	return TRUE;
}

void Initialize_UI(HINSTANCE mod) {
	inj_hModule = mod;

	SetProcessDPIAware();
	MSG messages{};
	RegisterDLLWindowClass(L"RelifePill");
	prnt_hWnd = FindWindowW(L"Window Injected Into ClassName", L"Window Injected Into Caption");
	main_hwnd = CreateWindowExW(0, L"RelifePill", L"Osu-Relife v" APP_VERSION_W L" by hq.af <github.com/hq-af>", WS_EX_PALETTEWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 400, 275, prnt_hWnd, NULL, inj_hModule, NULL);
	ShowWindow(main_hwnd, SW_SHOWNORMAL);

	messageBox = CreateWindowExW(0, L"RelifePill", L"Add profile", WS_EX_PALETTEWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 300, 150, main_hwnd, NULL, inj_hModule, NULL);
	name_input = CreateWindowW(WC_EDITW, L"custom", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 10, 20, 275, 25, messageBox, reinterpret_cast<HMENU>(NAME_INPUT), HINST_THISCOMPONENT, 0);
	HWND name_btn = CreateWindowW(WC_BUTTONW, L"Add", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 185, 70, 100, 30, messageBox, reinterpret_cast<HMENU>(NAME_BTN), HINST_THISCOMPONENT, 0);
	ShowWindow(name_btn, SW_SHOW);

	HWND picker_label = CreateWindowW(WC_STATICW, L"Profile :", WS_CHILD | WS_VISIBLE, 10, 20, 100, 18, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	HWND mac_label = CreateWindowW(WC_STATICW, L"MAC :", WS_CHILD | WS_VISIBLE, 10, 70, 100, 18, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	HWND hwid_label = CreateWindowW(WC_STATICW, L"HWID :", WS_CHILD | WS_VISIBLE, 10, 98, 100, 18, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	HWND uninstall_label = CreateWindowW(WC_STATICW, L"UninstallID :", WS_CHILD | WS_VISIBLE, 10, 126, 100, 18, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	HWND server_label = CreateWindowW(WC_STATICW, L"Server URL :", WS_CHILD | WS_VISIBLE, 10, 156, 100, 18, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	(void)picker_label; (void)mac_label; (void)hwid_label; (void)uninstall_label; (void)server_label;

	mac_input = CreateWindowW(WC_EDITW, 0, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 120, 66, 250, 25, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	hwid_input = CreateWindowW(WC_EDITW, 0, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 120, 94, 250, 25, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	uninstall_input = CreateWindowW(WC_EDITW, 0, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 120, 124, 250, 25, main_hwnd, 0, HINST_THISCOMPONENT, 0);
	serv_input = CreateWindowW(WC_EDITW, 0, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 120, 154, 250, 25, main_hwnd, reinterpret_cast<HMENU>(SERV_INPUT), HINST_THISCOMPONENT, 0);
	SendMessageW(serv_input, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Empty for Bancho (e.g. ripple.moe)"));

	CreateWindowW(WC_BUTTONW, L"Random", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 13, 200, 120, 30, main_hwnd, reinterpret_cast<HMENU>(GENERATE_BTN), HINST_THISCOMPONENT, 0);
	CreateWindowW(WC_BUTTONW, L"Load/Save", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 220, 200, 160, 30, main_hwnd, reinterpret_cast<HMENU>(LOAD_BTN), HINST_THISCOMPONENT, 0);
	CreateWindowW(WC_BUTTONW, L"+", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 290, 17, 42, 25, main_hwnd, reinterpret_cast<HMENU>(ADD_BTN), HINST_THISCOMPONENT, 0);
	CreateWindowW(WC_BUTTONW, L"x", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 337, 17, 42, 25, main_hwnd, reinterpret_cast<HMENU>(DEL_BTN), HINST_THISCOMPONENT, 0);

	picker_combo = CreateWindowW(WC_COMBOBOXW, 0, CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_CHILD | WS_OVERLAPPED | WS_VISIBLE, 100, 16, 180, 200, main_hwnd, reinterpret_cast<HMENU>(PICKER_COMBO), HINST_THISCOMPONENT, NULL);

	RefreshUI();

	while (GetMessageW(&messages, NULL, 0, 0) > 0) {
		TranslateMessage(&messages);
		DispatchMessageW(&messages);
	}

	if (IsWindow(messageBox))
		DestroyWindow(messageBox);
	if (IsWindow(main_hwnd))
		DestroyWindow(main_hwnd);
	UnregisterClassW(L"RelifePill", inj_hModule);
}
