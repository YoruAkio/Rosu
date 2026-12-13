#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../osu-relife/resource.h"
#include "../osu-relife/version.h"

namespace fs = std::filesystem;

#define ID_LAUNCH_BTN   5000
#define ID_SAVE_BTN     5001
#define ID_RANDOM_BTN   5002
#define ID_ADD_BTN      5003
#define ID_DEL_BTN      5004
#define ID_PICKER_COMBO 5005
#define ID_SERV_INPUT   5006
#define ID_OSU_INPUT    5007
#define ID_BROWSE_BTN   5008
#define ID_NAME_INPUT   5009
#define ID_NAME_OK_BTN  5010

struct Profile {
	bool selected = false;
	std::string name;
	std::string mac;
	std::string hwid;
	std::string uninstallID;
	std::string server;
};

static HINSTANCE g_hInst = NULL;
static HFONT g_hFont = NULL;
static HWND g_mainHwnd = NULL;
static HWND g_addDialog = NULL;
static HWND g_pickerCombo = NULL;
static HWND g_macInput = NULL;
static HWND g_hwidInput = NULL;
static HWND g_uninstallInput = NULL;
static HWND g_servInput = NULL;
static HWND g_osuInput = NULL;
static HWND g_nameInput = NULL;

static fs::path g_exeDir;
static fs::path g_profilesPath;
static fs::path g_portableCfgPath;
static std::wstring g_osuPath;
static std::vector<Profile> g_profiles;

static std::wstring AnsiToWide(const std::string& str) {
	if (str.empty()) return L"";
	int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
	std::wstring result(len > 0 ? len - 1 : 0, L'\0');
	if (len > 1)
		MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, &result[0], len);
	return result;
}

static std::string WideToAnsi(const std::wstring& str) {
	if (str.empty()) return "";
	int len = WideCharToMultiByte(CP_ACP, 0, str.c_str(), -1, NULL, 0, NULL, NULL);
	std::string result(len > 0 ? len - 1 : 0, '\0');
	if (len > 1)
		WideCharToMultiByte(CP_ACP, 0, str.c_str(), -1, &result[0], len, NULL, NULL);
	return result;
}

static std::string NormalizeServerHost(const std::string& input) {
	size_t start = 0;
	while (start < input.size() && std::isspace(static_cast<unsigned char>(input[start])))
		start++;
	size_t end = input.size();
	while (end > start && std::isspace(static_cast<unsigned char>(input[end - 1])))
		end--;
	std::string s = input.substr(start, end - start);
	if (s.empty())
		return "";

	size_t schemePos = s.find("://");
	if (schemePos != std::string::npos)
		s = s.substr(schemePos + 3);

	size_t pathPos = s.find_first_of("/?#");
	if (pathPos != std::string::npos)
		s = s.substr(0, pathPos);

	size_t colonPos = s.find(':');
	if (colonPos != std::string::npos)
		s = s.substr(0, colonPos);

	std::string lower = s;
	std::transform(lower.begin(), lower.end(), lower.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	if (lower == "bancho" || lower == "ppy.sh" || lower == "osu.ppy.sh")
		return "";

	return s;
}

static std::string RandomHEX(int length) {
	std::string hex;
	hex.reserve(length);
	for (int i = 0; i < length; i++) {
		int x = rand() % 16;
		hex.push_back(x > 9 ? static_cast<char>('A' + (x - 10)) : static_cast<char>('0' + x));
	}
	return hex;
}

static std::string RandomMAC() {
	int count = rand() % 4 + 1;
	int emptyCount = rand() % 3;
	std::string mac;
	for (int i = 0; i < count + emptyCount; i++) {
		if (i < count)
			mac += RandomHEX(12);
		mac += '.';
	}
	return mac;
}

static std::string RandomSerial() {
	return RandomHEX(rand() % 7 + 8);
}

static std::string RandomUninstallID() {
	GUID guid{};
	CoCreateGuid(&guid);
	OLECHAR* guidString = NULL;
	if (FAILED(StringFromCLSID(guid, &guidString)) || !guidString)
		return "00000000-0000-0000-0000-000000000000";

	std::string res = WideToAnsi(guidString);
	CoTaskMemFree(guidString);
	if (res.size() >= 2 && res.front() == '{' && res.back() == '}')
		return res.substr(1, res.size() - 2);
	return res;
}

static void RandomizeProfile(Profile& p) {
	p.mac = RandomMAC();
	p.hwid = RandomSerial();
	p.uninstallID = RandomUninstallID();
}

static int GetSelectedIndex() {
	for (size_t i = 0; i < g_profiles.size(); i++) {
		if (g_profiles[i].selected)
			return static_cast<int>(i);
	}
	if (!g_profiles.empty()) {
		g_profiles[0].selected = true;
		return 0;
	}
	return -1;
}

static void SetSelectedIndex(int idx) {
	if (idx < 0 || idx >= static_cast<int>(g_profiles.size()))
		return;
	for (size_t i = 0; i < g_profiles.size(); i++)
		g_profiles[i].selected = (static_cast<int>(i) == idx);
}

static void SaveProfiles() {
	std::ofstream out(g_profilesPath);
	if (!out.is_open()) return;

	for (const auto& p : g_profiles) {
		out << (p.selected ? ">" : "") << '[' << p.name << "]\n"
			<< "m_" << p.mac << "\n"
			<< "h_" << p.hwid << "\n"
			<< "u_" << p.uninstallID << "\n"
			<< "s_" << p.server << "\n\n";
	}
}

static void LoadProfiles() {
	g_profiles.clear();

	if (!fs::exists(g_profilesPath)) {
		Profile p;
		p.name = "profile1";
		p.selected = true;
		RandomizeProfile(p);
		g_profiles.push_back(p);
		SaveProfiles();
		return;
	}

	std::ifstream in(g_profilesPath);
	std::string line;
	Profile* curr = nullptr;

	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;

		if (line[0] == '>' || line[0] == '[') {
			Profile p;
			p.selected = (line[0] == '>');
			size_t nameStart = p.selected ? 2 : 1;
			size_t closeBracket = line.rfind(']');
			if (closeBracket != std::string::npos && closeBracket > nameStart)
				p.name = line.substr(nameStart, closeBracket - nameStart);
			else
				p.name = "profile";
			g_profiles.push_back(p);
			curr = &g_profiles.back();
		}
		else if (curr && line.size() >= 2 && line[1] == '_') {
			std::string val = line.substr(2);
			if (line[0] == 'm') curr->mac = val;
			else if (line[0] == 'h') curr->hwid = val;
			else if (line[0] == 'u') curr->uninstallID = val;
			else if (line[0] == 's') curr->server = NormalizeServerHost(val);
		}
	}

	if (g_profiles.empty()) {
		Profile p;
		p.name = "profile1";
		p.selected = true;
		RandomizeProfile(p);
		g_profiles.push_back(p);
		SaveProfiles();
	}
	else if (GetSelectedIndex() < 0) {
		g_profiles[0].selected = true;
	}
}

static void SavePortableConfig() {
	std::ofstream out(g_portableCfgPath);
	if (!out.is_open()) return;
	out << "osu_path=" << WideToAnsi(g_osuPath) << "\n";
}

static std::wstring TryReadOsuPathFromRegCommand(HKEY root, const wchar_t* subKey) {
	HKEY hKey = NULL;
	if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
		return L"";

	wchar_t buf[1024] = L"";
	DWORD size = sizeof(buf) - sizeof(wchar_t);
	DWORD type = 0;
	LONG res = RegQueryValueExW(hKey, NULL, NULL, &type, reinterpret_cast<LPBYTE>(buf), &size);
	RegCloseKey(hKey);

	if (res != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
		return L"";

	std::wstring cmd(buf);
	std::wstring exePath;
	if (!cmd.empty() && cmd.front() == L'"') {
		size_t endQuote = cmd.find(L'"', 1);
		if (endQuote != std::wstring::npos)
			exePath = cmd.substr(1, endQuote - 1);
	}
	else {
		size_t spacePos = cmd.find(L' ');
		exePath = (spacePos != std::wstring::npos) ? cmd.substr(0, spacePos) : cmd;
	}

	if (!exePath.empty() && fs::exists(exePath))
		return exePath;
	return L"";
}

static void DetectOsuPath(const std::wstring& cliArg) {
	if (!cliArg.empty() && fs::exists(cliArg)) {
		g_osuPath = cliArg;
		return;
	}

	if (fs::exists(g_portableCfgPath)) {
		std::ifstream in(g_portableCfgPath);
		std::string line;
		while (std::getline(in, line)) {
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			const std::string prefix = "osu_path=";
			if (line.rfind(prefix, 0) == 0) {
				std::wstring saved = AnsiToWide(line.substr(prefix.size()));
				if (!saved.empty() && fs::exists(saved)) {
					g_osuPath = saved;
					return;
				}
			}
		}
	}

	fs::path localOsu = g_exeDir / L"osu!.exe";
	if (fs::exists(localOsu)) {
		g_osuPath = localOsu.wstring();
		return;
	}

	// Check Windows Registry protocol & file associations registered by osu!
	const struct { HKEY root; const wchar_t* subKey; } regChecks[] = {
		{ HKEY_CURRENT_USER,  L"Software\\Classes\\osu\\shell\\open\\command" },
		{ HKEY_CURRENT_USER,  L"Software\\Classes\\osu!\\shell\\open\\command" },
		{ HKEY_CLASSES_ROOT,  L"osu\\shell\\open\\command" },
		{ HKEY_CLASSES_ROOT,  L"osu!\\shell\\open\\command" },
	};
	for (const auto& check : regChecks) {
		std::wstring regPath = TryReadOsuPathFromRegCommand(check.root, check.subKey);
		if (!regPath.empty()) {
			g_osuPath = regPath;
			return;
		}
	}

	// Check common default installation directories
	std::wstring defaultLocalPath;
	wchar_t envBuf[MAX_PATH] = L"";
	DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", envBuf, MAX_PATH);
	if (len > 0 && len < MAX_PATH) {
		fs::path defaultOsu = fs::path(envBuf) / L"osu!" / L"osu!.exe";
		defaultLocalPath = defaultOsu.wstring();
		if (fs::exists(defaultOsu)) {
			g_osuPath = defaultLocalPath;
			return;
		}
	}

	const wchar_t* fallbackPaths[] = {
		L"C:\\osu!\\osu!.exe",
		L"C:\\Program Files (x86)\\osu!\\osu!.exe",
		L"C:\\Program Files\\osu!\\osu!.exe",
	};
	for (const wchar_t* p : fallbackPaths) {
		if (fs::exists(p)) {
			g_osuPath = p;
			return;
		}
	}

	// Pre-fill default %LOCALAPPDATA%\osu!\osu!.exe path if not found
	if (!defaultLocalPath.empty())
		g_osuPath = defaultLocalPath;
}

static void SyncInputsToState() {
	int idx = GetSelectedIndex();
	if (idx >= 0 && g_servInput) {
		wchar_t buf[256] = L"";
		GetWindowTextW(g_servInput, buf, 256);
		g_profiles[idx].server = NormalizeServerHost(WideToAnsi(buf));
	}
	if (g_osuInput) {
		wchar_t buf[MAX_PATH] = L"";
		GetWindowTextW(g_osuInput, buf, MAX_PATH);
		g_osuPath = buf;
	}
}

static void RefreshUI() {
	SendMessageW(g_pickerCombo, CB_RESETCONTENT, 0, 0);
	for (const auto& p : g_profiles) {
		std::wstring wName = AnsiToWide(p.name);
		SendMessageW(g_pickerCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wName.c_str()));
	}

	int idx = GetSelectedIndex();
	if (idx < 0) return;

	SendMessageW(g_pickerCombo, CB_SETCURSEL, static_cast<WPARAM>(idx), 0);

	const Profile& sel = g_profiles[idx];
	SetWindowTextW(g_macInput, AnsiToWide(sel.mac).c_str());
	SetWindowTextW(g_hwidInput, AnsiToWide(sel.hwid).c_str());
	SetWindowTextW(g_uninstallInput, AnsiToWide(sel.uninstallID).c_str());
	SetWindowTextW(g_servInput, AnsiToWide(sel.server).c_str());
	SetWindowTextW(g_osuInput, g_osuPath.c_str());
}

static void BrowseForOsu() {
	wchar_t fileBuf[MAX_PATH] = L"";
	if (!g_osuPath.empty()) {
		wcsncpy(fileBuf, g_osuPath.c_str(), MAX_PATH - 1);
		fileBuf[MAX_PATH - 1] = L'\0';
	}

	OPENFILENAMEW ofn{};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = g_mainHwnd;
	ofn.lpstrFilter = L"osu! Executable (osu!.exe)\0osu!.exe\0Executable Files (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
	ofn.lpstrFile = fileBuf;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
	ofn.lpstrTitle = L"Select osu!.exe";

	if (GetOpenFileNameW(&ofn)) {
		g_osuPath = fileBuf;
		SetWindowTextW(g_osuInput, g_osuPath.c_str());
		SavePortableConfig();
	}
}

static bool LaunchOsuWithPill() {
	SyncInputsToState();
	SaveProfiles();
	SavePortableConfig();

	if (g_osuPath.empty() || !fs::exists(g_osuPath)) {
		MessageBoxW(g_mainHwnd, L"Please select a valid osu!.exe path first.", L"osu!.exe not found", MB_OK | MB_ICONWARNING);
		return false;
	}

	fs::path pillPath = g_exeDir / L"pill.dll";
	if (!fs::exists(pillPath)) {
		MessageBoxW(g_mainHwnd, L"pill.dll was not found in the same folder as osu-relife-portable.exe.", L"pill.dll not found", MB_OK | MB_ICONERROR);
		return false;
	}

	std::wstring osuDir = fs::path(g_osuPath).parent_path().wstring();
	std::wstring cmdLine = L"\"" + g_osuPath + L"\"";
	int selIdx = GetSelectedIndex();
	if (selIdx >= 0 && !g_profiles[selIdx].server.empty()) {
		cmdLine += L" -devserver ";
		cmdLine += AnsiToWide(g_profiles[selIdx].server);
	}
	std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
	cmdBuf.push_back(L'\0');

	SetEnvironmentVariableW(L"RELIFE_SKIP_UI", L"1");
	SetEnvironmentVariableW(L"RELIFE_PROFILES_PATH", g_profilesPath.wstring().c_str());

	PROCESS_INFORMATION pi{};
	STARTUPINFOW si{};
	si.cb = sizeof(si);

	BOOL created = CreateProcessW(
		g_osuPath.c_str(),
		cmdBuf.data(),
		NULL,
		NULL,
		FALSE,
		CREATE_SUSPENDED,
		NULL,
		osuDir.empty() ? NULL : osuDir.c_str(),
		&si,
		&pi);

	SetEnvironmentVariableW(L"RELIFE_SKIP_UI", NULL);
	SetEnvironmentVariableW(L"RELIFE_PROFILES_PATH", NULL);

	if (!created) {
		MessageBoxW(g_mainHwnd, L"Failed to start osu!.exe.", L"Launch error", MB_OK | MB_ICONERROR);
		return false;
	}

	char eventName[64];
	snprintf(eventName, sizeof(eventName), "Local\\OsuRelifeReady_%lu", pi.dwProcessId);
	HANDLE hReadyEvent = CreateEventA(NULL, TRUE, FALSE, eventName);

	std::wstring pillStr = pillPath.wstring();
	size_t pillBytes = (pillStr.size() + 1) * sizeof(wchar_t);

	LPVOID loadLibAddr = reinterpret_cast<LPVOID>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
	LPVOID remoteMem = VirtualAllocEx(pi.hProcess, NULL, pillBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (remoteMem && loadLibAddr) {
		WriteProcessMemory(pi.hProcess, remoteMem, pillStr.c_str(), pillBytes, NULL);
		HANDLE hRemote = CreateRemoteThread(pi.hProcess, NULL, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(loadLibAddr), remoteMem, 0, NULL);
		if (hRemote) {
			WaitForSingleObject(hRemote, INFINITE);
			CloseHandle(hRemote);
		}
		VirtualFreeEx(pi.hProcess, remoteMem, 0, MEM_RELEASE);
	}

	if (hReadyEvent) {
		HANDLE waitHandles[2] = { hReadyEvent, pi.hProcess };
		WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);
		CloseHandle(hReadyEvent);
	}

	ResumeThread(pi.hThread);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return true;
}

static void SetControlFont(HWND hwnd) {
	if (g_hFont && hwnd)
		SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_hFont), TRUE);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
	case WM_COMMAND:
		if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == ID_PICKER_COMBO) {
			SyncInputsToState();
			int sel = static_cast<int>(SendMessageW(g_pickerCombo, CB_GETCURSEL, 0, 0));
			if (sel >= 0) {
				SetSelectedIndex(sel);
				RefreshUI();
			}
			return 0;
		}

		switch (LOWORD(wParam)) {
		case ID_LAUNCH_BTN:
			if (LaunchOsuWithPill())
				PostQuitMessage(0);
			return 0;
		case ID_SAVE_BTN:
			SyncInputsToState();
			SaveProfiles();
			SavePortableConfig();
			RefreshUI();
			return 0;
		case ID_RANDOM_BTN: {
			SyncInputsToState();
			int idx = GetSelectedIndex();
			if (idx >= 0) {
				RandomizeProfile(g_profiles[idx]);
				RefreshUI();
			}
			return 0;
		}
		case ID_ADD_BTN:
			SetWindowTextW(g_nameInput, L"custom");
			ShowWindow(g_addDialog, SW_SHOW);
			SetForegroundWindow(g_addDialog);
			SetFocus(g_nameInput);
			return 0;
		case ID_DEL_BTN: {
			int idx = GetSelectedIndex();
			if (idx >= 0) {
				if (g_profiles.size() <= 1) {
					g_profiles[0].name = "profile1";
					g_profiles[0].server.clear();
					RandomizeProfile(g_profiles[0]);
				}
				else {
					g_profiles.erase(g_profiles.begin() + idx);
					int nextIdx = idx > 0 ? idx - 1 : 0;
					SetSelectedIndex(nextIdx);
				}
				SaveProfiles();
				RefreshUI();
			}
			return 0;
		}
		case ID_BROWSE_BTN:
			BrowseForOsu();
			return 0;
		case ID_NAME_OK_BTN: {
			wchar_t nameBuf[128] = L"";
			GetWindowTextW(g_nameInput, nameBuf, 128);
			std::string nameStr = WideToAnsi(nameBuf);
			if (nameStr.empty()) nameStr = "custom";

			SyncInputsToState();
			for (auto& p : g_profiles) p.selected = false;

			Profile p;
			p.name = nameStr;
			p.selected = true;
			RandomizeProfile(p);
			g_profiles.insert(g_profiles.begin(), p);

			SaveProfiles();
			RefreshUI();
			ShowWindow(g_addDialog, SW_HIDE);
			return 0;
		}
		}
		break;

	case WM_CLOSE:
		if (hwnd == g_addDialog) {
			ShowWindow(g_addDialog, SW_HIDE);
			return 0;
		}
		SyncInputsToState();
		SaveProfiles();
		SavePortableConfig();
		DestroyWindow(hwnd);
		return 0;

	case WM_DESTROY:
		if (hwnd == g_mainHwnd)
			PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(hwnd, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
	g_hInst = hInstance;
	SetProcessDPIAware();
	CoInitialize(NULL);
	srand(static_cast<unsigned int>(time(NULL)));

	wchar_t exeBuf[MAX_PATH] = L"";
	GetModuleFileNameW(NULL, exeBuf, MAX_PATH);
	g_exeDir = fs::path(exeBuf).parent_path();
	g_profilesPath = g_exeDir / L"relife_profiles.ini";
	g_portableCfgPath = g_exeDir / L"relife_portable.ini";

	std::wstring cliArg;
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (argv) {
		if (argc >= 2)
			cliArg = argv[1];
		LocalFree(argv);
	}

	DetectOsuPath(cliArg);
	LoadProfiles();

	NONCLIENTMETRICSW ncm{};
	ncm.cbSize = sizeof(ncm);
	if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
		g_hFont = CreateFontIndirectW(&ncm.lfMessageFont);
	else
		g_hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.hInstance = hInstance;
	wc.lpszClassName = L"RelifePortableWindow";
	wc.lpfnWndProc = MainWndProc;
	wc.style = CS_DBLCLKS;
	wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON1));
	wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON2));
	wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
	wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
	RegisterClassExW(&wc);

	g_mainHwnd = CreateWindowExW(
		0, L"RelifePortableWindow",
		L"Osu-Relife Portable v" APP_VERSION_W,
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
		CW_USEDEFAULT, CW_USEDEFAULT, 440, 315,
		NULL, NULL, hInstance, NULL);

	g_addDialog = CreateWindowExW(
		WS_EX_TOOLWINDOW, L"RelifePortableWindow",
		L"Add profile",
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
		CW_USEDEFAULT, CW_USEDEFAULT, 300, 145,
		g_mainHwnd, NULL, hInstance, NULL);

	g_nameInput = CreateWindowW(WC_EDITW, L"custom", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 12, 18, 260, 24, g_addDialog, reinterpret_cast<HMENU>(ID_NAME_INPUT), hInstance, NULL);
	HWND nameOkBtn = CreateWindowW(WC_BUTTONW, L"Add", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 172, 62, 100, 28, g_addDialog, reinterpret_cast<HMENU>(ID_NAME_OK_BTN), hInstance, NULL);
	SetControlFont(g_nameInput);
	SetControlFont(nameOkBtn);

	auto makeLabel = [&](const wchar_t* text, int y) {
		HWND h = CreateWindowW(WC_STATICW, text, WS_CHILD | WS_VISIBLE, 14, y, 95, 20, g_mainHwnd, NULL, hInstance, NULL);
		SetControlFont(h);
	};

	makeLabel(L"Profile :", 20);
	makeLabel(L"MAC :", 60);
	makeLabel(L"HWID :", 90);
	makeLabel(L"UninstallID :", 120);
	makeLabel(L"Server URL :", 150);
	makeLabel(L"osu!.exe :", 180);

	g_pickerCombo = CreateWindowW(WC_COMBOBOXW, NULL, CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_CHILD | WS_VISIBLE | WS_VSCROLL, 115, 16, 210, 200, g_mainHwnd, reinterpret_cast<HMENU>(ID_PICKER_COMBO), hInstance, NULL);
	HWND addBtn = CreateWindowW(WC_BUTTONW, L"+", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 333, 16, 36, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_ADD_BTN), hInstance, NULL);
	HWND delBtn = CreateWindowW(WC_BUTTONW, L"x", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 375, 16, 36, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_DEL_BTN), hInstance, NULL);

	g_macInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_READONLY, 115, 56, 296, 24, g_mainHwnd, NULL, hInstance, NULL);
	g_hwidInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_READONLY, 115, 86, 296, 24, g_mainHwnd, NULL, hInstance, NULL);
	g_uninstallInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_READONLY, 115, 116, 296, 24, g_mainHwnd, NULL, hInstance, NULL);
	g_servInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 115, 146, 296, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_SERV_INPUT), hInstance, NULL);
	SendMessageW(g_servInput, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Empty for Bancho (passes -devserver)"));

	g_osuInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 115, 176, 254, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_OSU_INPUT), hInstance, NULL);
	SendMessageW(g_osuInput, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Path to osu!.exe"));
	HWND browseBtn = CreateWindowW(WC_BUTTONW, L"...", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 375, 176, 36, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_BROWSE_BTN), hInstance, NULL);

	HWND randomBtn = CreateWindowW(WC_BUTTONW, L"Random", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 14, 224, 110, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_RANDOM_BTN), hInstance, NULL);
	HWND saveBtn = CreateWindowW(WC_BUTTONW, L"Save", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 134, 224, 100, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_SAVE_BTN), hInstance, NULL);
	HWND launchBtn = CreateWindowW(WC_BUTTONW, L"Launch osu!", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 244, 224, 167, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_LAUNCH_BTN), hInstance, NULL);

	for (HWND h : { g_pickerCombo, addBtn, delBtn, g_macInput, g_hwidInput, g_uninstallInput, g_servInput, g_osuInput, browseBtn, randomBtn, saveBtn, launchBtn })
		SetControlFont(h);

	RefreshUI();
	ShowWindow(g_mainHwnd, nCmdShow);
	UpdateWindow(g_mainHwnd);

	MSG msg{};
	while (GetMessageW(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	if (g_hFont && g_hFont != GetStockObject(DEFAULT_GUI_FONT))
		DeleteObject(g_hFont);
	CoUninitialize();
	return 0;
}
