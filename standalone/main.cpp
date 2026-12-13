#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
#include <iphlpapi.h>
#include <objbase.h>
#include <setupapi.h>
#include <devguid.h>
#include <cfgmgr32.h>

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

#define ID_ADAPTER_COMBO  6001
#define ID_MAC_INPUT      6002
#define ID_UNINSTALL_IN   6003
#define ID_GUID_INPUT     6004
#define ID_RANDOM_BTN     6005
#define ID_APPLY_BTN      6006
#define ID_RESTORE_BTN    6007
#define ID_STATUS_LABEL   6008

static const wchar_t* NET_CLASS_KEY = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002BE10318}";
static const wchar_t* CRYPTO_KEY = L"SOFTWARE\\Microsoft\\Cryptography";
static const wchar_t* OSU_HKCU_KEY = L"Software\\osu!";

struct NetAdapter {
	std::wstring subKeyName;      // e.g. "0001"
	std::wstring fullRegPath;     // NET_CLASS_KEY + "\\" + subKeyName
	std::wstring driverDesc;      // friendly name
	std::wstring netCfgInstanceId;
	std::wstring currentMac;      // 12 hex chars
	bool hasRegNetworkAddress = false;
	std::wstring regNetworkAddress;
};

static HFONT g_hFont = NULL;
static HWND g_mainHwnd = NULL;
static HWND g_adapterCombo = NULL;
static HWND g_macInput = NULL;
static HWND g_uninstallInput = NULL;
static HWND g_guidInput = NULL;
static HWND g_statusLabel = NULL;

static fs::path g_backupPath;
static std::vector<NetAdapter> g_adapters;

static std::wstring AnsiToWide(const std::string& str) {
	if (str.empty()) return L"";
	int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
	std::wstring result(len > 0 ? len - 1 : 0, L'\0');
	if (len > 1)
		MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &result[0], len);
	return result;
}

static std::string WideToAnsi(const std::wstring& str) {
	if (str.empty()) return "";
	int len = WideCharToMultiByte(CP_UTF8, 0, str.c_str(), -1, NULL, 0, NULL, NULL);
	std::string result(len > 0 ? len - 1 : 0, '\0');
	if (len > 1)
		WideCharToMultiByte(CP_UTF8, 0, str.c_str(), -1, &result[0], len, NULL, NULL);
	return result;
}

static bool ReadRegString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, REGSAM samExtra, std::wstring& out) {
	HKEY hKey = NULL;
	if (RegOpenKeyExW(root, subKey, 0, KEY_READ | samExtra, &hKey) != ERROR_SUCCESS)
		return false;

	wchar_t buf[512] = L"";
	DWORD size = sizeof(buf) - sizeof(wchar_t);
	DWORD type = 0;
	LONG res = RegQueryValueExW(hKey, valueName, NULL, &type, reinterpret_cast<LPBYTE>(buf), &size);
	RegCloseKey(hKey);

	if (res != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
		return false;

	out = buf;
	return true;
}

static bool WriteRegString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, REGSAM samExtra, const std::wstring& val) {
	HKEY hKey = NULL;
	if (RegCreateKeyExW(root, subKey, 0, NULL, 0, KEY_WRITE | samExtra, NULL, &hKey, NULL) != ERROR_SUCCESS)
		return false;

	DWORD bytes = static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t));
	LONG res = RegSetValueExW(hKey, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()), bytes);
	RegCloseKey(hKey);
	return res == ERROR_SUCCESS;
}

static bool DeleteRegValue(HKEY root, const wchar_t* subKey, const wchar_t* valueName, REGSAM samExtra) {
	HKEY hKey = NULL;
	if (RegOpenKeyExW(root, subKey, 0, KEY_WRITE | samExtra, &hKey) != ERROR_SUCCESS)
		return false;

	LONG res = RegDeleteValueW(hKey, valueName);
	RegCloseKey(hKey);
	return res == ERROR_SUCCESS || res == ERROR_FILE_NOT_FOUND;
}

static std::wstring RandomHexW(int length) {
	static const wchar_t* HEX = L"0123456789ABCDEF";
	std::wstring s;
	s.reserve(length);
	for (int i = 0; i < length; i++)
		s.push_back(HEX[rand() % 16]);
	return s;
}

// Locally administered unicast MAC (second hex digit in {2, 6, A, E}) so Wi-Fi & Ethernet drivers accept it
static std::wstring RandomMacW() {
	static const wchar_t LAA_NIBBLES[4] = { L'2', L'6', L'A', L'E' };
	std::wstring mac = RandomHexW(12);
	mac[1] = LAA_NIBBLES[rand() % 4];
	return mac;
}

static std::wstring RandomGuidNoBracesW() {
	GUID guid{};
	CoCreateGuid(&guid);
	OLECHAR* guidStr = NULL;
	if (FAILED(StringFromCLSID(guid, &guidStr)) || !guidStr)
		return L"00000000-0000-0000-0000-000000000000";

	std::wstring res(guidStr);
	CoTaskMemFree(guidStr);
	if (res.size() >= 2 && res.front() == L'{' && res.back() == L'}')
		res = res.substr(1, res.size() - 2);
	std::transform(res.begin(), res.end(), res.begin(),
		[](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
	return res;
}

static std::wstring CleanMacHex(const std::wstring& raw) {
	std::wstring clean;
	for (wchar_t c : raw) {
		if (std::iswxdigit(c))
			clean.push_back(static_cast<wchar_t>(std::towupper(c)));
	}
	return clean;
}

static std::wstring LookupLiveMacByInstanceId(const std::wstring& instanceId) {
	std::string targetId = WideToAnsi(instanceId);
	ULONG bufSize = 15000;
	std::vector<BYTE> buffer(bufSize);
	PIP_ADAPTER_ADDRESSES addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());

	if (GetAdaptersAddresses(AF_UNSPEC, 0, NULL, addrs, &bufSize) == ERROR_BUFFER_OVERFLOW) {
		buffer.resize(bufSize);
		addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
	}

	if (GetAdaptersAddresses(AF_UNSPEC, 0, NULL, addrs, &bufSize) != NO_ERROR)
		return L"";

	for (PIP_ADAPTER_ADDRESSES cur = addrs; cur != NULL; cur = cur->Next) {
		if (cur->AdapterName && _stricmp(cur->AdapterName, targetId.c_str()) == 0 && cur->PhysicalAddressLength == 6) {
			wchar_t macBuf[16];
			swprintf(macBuf, 16, L"%02X%02X%02X%02X%02X%02X",
				cur->PhysicalAddress[0], cur->PhysicalAddress[1], cur->PhysicalAddress[2],
				cur->PhysicalAddress[3], cur->PhysicalAddress[4], cur->PhysicalAddress[5]);
			return macBuf;
		}
	}
	return L"";
}

static void EnumerateAdapters() {
	g_adapters.clear();

	HKEY hClassKey = NULL;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, NET_CLASS_KEY, 0, KEY_READ, &hClassKey) != ERROR_SUCCESS)
		return;

	DWORD idx = 0;
	wchar_t subName[64];
	DWORD subLen = 64;

	while (RegEnumKeyExW(hClassKey, idx++, subName, &subLen, NULL, NULL, NULL, NULL) == ERROR_SUCCESS) {
		std::wstring subStr(subName);
		subLen = 64;

		if (subStr.size() != 4 || !std::iswdigit(subStr[0]))
			continue;

		std::wstring fullPath = std::wstring(NET_CLASS_KEY) + L"\\" + subStr;
		HKEY hSub = NULL;
		if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, fullPath.c_str(), 0, KEY_READ, &hSub) != ERROR_SUCCESS)
			continue;

		DWORD characteristics = 0;
		DWORD charSize = sizeof(characteristics);
		DWORD type = 0;
		bool isPhysical = (RegQueryValueExW(hSub, L"Characteristics", NULL, &type, reinterpret_cast<LPBYTE>(&characteristics), &charSize) == ERROR_SUCCESS)
			&& ((characteristics & 0x4) != 0); // NCF_PHYSICAL

		RegCloseKey(hSub);
		if (!isPhysical)
			continue;

		NetAdapter ad;
		ad.subKeyName = subStr;
		ad.fullRegPath = fullPath;
		ReadRegString(HKEY_LOCAL_MACHINE, fullPath.c_str(), L"DriverDesc", 0, ad.driverDesc);
		ReadRegString(HKEY_LOCAL_MACHINE, fullPath.c_str(), L"NetCfgInstanceId", 0, ad.netCfgInstanceId);
		ad.hasRegNetworkAddress = ReadRegString(HKEY_LOCAL_MACHINE, fullPath.c_str(), L"NetworkAddress", 0, ad.regNetworkAddress);

		std::wstring liveMac = LookupLiveMacByInstanceId(ad.netCfgInstanceId);
		ad.currentMac = !liveMac.empty() ? liveMac : ad.regNetworkAddress;

		if (!ad.driverDesc.empty() && !ad.netCfgInstanceId.empty())
			g_adapters.push_back(ad);
	}

	RegCloseKey(hClassKey);
}

static bool RestartNetworkAdapter(const std::wstring& subKeyName) {
	std::wstring expectedDriver = L"{4d36e972-e325-11ce-bfc1-08002be10318}\\" + subKeyName;

	HDEVINFO devInfo = SetupDiGetClassDevsW(&GUID_DEVCLASS_NET, NULL, NULL, DIGCF_PRESENT);
	if (devInfo == INVALID_HANDLE_VALUE)
		return false;

	bool restarted = false;
	SP_DEVINFO_DATA devData{};
	devData.cbSize = sizeof(devData);

	for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &devData); i++) {
		wchar_t driverVal[256] = L"";
		if (!SetupDiGetDeviceRegistryPropertyW(devInfo, &devData, SPDRP_DRIVER, NULL, reinterpret_cast<PBYTE>(driverVal), sizeof(driverVal), NULL))
			continue;

		if (_wcsicmp(driverVal, expectedDriver.c_str()) != 0)
			continue;

		SP_PROPCHANGE_PARAMS params{};
		params.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
		params.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
		params.Scope = DICS_FLAG_CONFIGSPECIFIC;
		params.HwProfile = 0;

		params.StateChange = DICS_DISABLE;
		if (SetupDiSetClassInstallParamsW(devInfo, &devData, &params.ClassInstallHeader, sizeof(params)))
			SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, devInfo, &devData);

		Sleep(300);

		params.StateChange = DICS_ENABLE;
		if (SetupDiSetClassInstallParamsW(devInfo, &devData, &params.ClassInstallHeader, sizeof(params)))
			restarted = SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, devInfo, &devData) != FALSE;

		break;
	}

	SetupDiDestroyDeviceInfoList(devInfo);
	return restarted;
}

static std::wstring ReadCurrentMachineGuid() {
	std::wstring val;
	ReadRegString(HKEY_LOCAL_MACHINE, CRYPTO_KEY, L"MachineGuid", KEY_WOW64_64KEY, val);
	return val;
}

static std::wstring ReadCurrentUninstallId() {
	std::wstring val;
	ReadRegString(HKEY_CURRENT_USER, OSU_HKCU_KEY, L"UninstallID", 0, val);
	return val;
}

static void EnsureBackupExists() {
	if (fs::exists(g_backupPath))
		return;

	std::ofstream out(g_backupPath);
	if (!out.is_open()) return;

	out << "machine_guid=" << WideToAnsi(ReadCurrentMachineGuid()) << "\n";
	out << "uninstall_id=" << WideToAnsi(ReadCurrentUninstallId()) << "\n";
	for (const auto& ad : g_adapters) {
		out << "adapter_" << WideToAnsi(ad.subKeyName) << "_had_val=" << (ad.hasRegNetworkAddress ? "1" : "0") << "\n";
		out << "adapter_" << WideToAnsi(ad.subKeyName) << "_mac=" << WideToAnsi(ad.regNetworkAddress) << "\n";
	}
}

static void SetStatus(const std::wstring& msg) {
	if (g_statusLabel)
		SetWindowTextW(g_statusLabel, msg.c_str());
}

static void RefreshUI() {
	int prevSel = static_cast<int>(SendMessageW(g_adapterCombo, CB_GETCURSEL, 0, 0));
	if (prevSel < 0) prevSel = 0;

	EnumerateAdapters();
	SendMessageW(g_adapterCombo, CB_RESETCONTENT, 0, 0);
	for (const auto& ad : g_adapters)
		SendMessageW(g_adapterCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ad.driverDesc.c_str()));

	if (!g_adapters.empty()) {
		if (prevSel >= static_cast<int>(g_adapters.size()))
			prevSel = 0;
		SendMessageW(g_adapterCombo, CB_SETCURSEL, static_cast<WPARAM>(prevSel), 0);
		SetWindowTextW(g_macInput, g_adapters[prevSel].currentMac.c_str());
	}
	else {
		SetWindowTextW(g_macInput, L"");
	}

	SetWindowTextW(g_uninstallInput, ReadCurrentUninstallId().c_str());
	SetWindowTextW(g_guidInput, ReadCurrentMachineGuid().c_str());
}

static void OnApplyChanges() {
	wchar_t macBuf[64] = L"";
	wchar_t uninstBuf[128] = L"";
	wchar_t guidBuf[128] = L"";

	GetWindowTextW(g_macInput, macBuf, 64);
	GetWindowTextW(g_uninstallInput, uninstBuf, 128);
	GetWindowTextW(g_guidInput, guidBuf, 128);

	std::wstring macClean = CleanMacHex(macBuf);
	std::wstring uninstStr(uninstBuf);
	std::wstring guidStr(guidBuf);

	int sel = static_cast<int>(SendMessageW(g_adapterCombo, CB_GETCURSEL, 0, 0));
	bool updateMac = (sel >= 0 && sel < static_cast<int>(g_adapters.size()) && !macClean.empty());
	if (updateMac && macClean.size() != 12) {
		MessageBoxW(g_mainHwnd, L"MAC address must be exactly 12 hex characters (e.g. 02A1B2C3D4E5).", L"Invalid MAC", MB_OK | MB_ICONWARNING);
		return;
	}

	int confirm = MessageBoxW(
		g_mainHwnd,
		L"This will modify your Windows Registry (MachineGuid, osu! UninstallID, and Network Adapter MAC) and briefly restart the selected network adapter.\n\nA backup of original values will be saved to relife_standalone_backup.ini.\n\nContinue?",
		L"Confirm machine changes",
		MB_YESNO | MB_ICONWARNING);
	if (confirm != IDYES)
		return;

	EnsureBackupExists();

	std::wstring report;
	if (!uninstStr.empty()) {
		if (WriteRegString(HKEY_CURRENT_USER, OSU_HKCU_KEY, L"UninstallID", 0, uninstStr))
			report += L"UninstallID updated. ";
	}

	if (!guidStr.empty()) {
		if (WriteRegString(HKEY_LOCAL_MACHINE, CRYPTO_KEY, L"MachineGuid", KEY_WOW64_64KEY, guidStr))
			report += L"MachineGuid updated. ";
	}

	if (updateMac) {
		const NetAdapter& ad = g_adapters[sel];
		if (WriteRegString(HKEY_LOCAL_MACHINE, ad.fullRegPath.c_str(), L"NetworkAddress", 0, macClean)) {
			SetStatus(L"Restarting network adapter...");
			if (RestartNetworkAdapter(ad.subKeyName))
				report += L"MAC updated & adapter restarted.";
			else
				report += L"MAC written (restart adapter manually).";
		}
	}

	RefreshUI();
	SetStatus(report.empty() ? L"No changes applied." : report);
}

static void OnRestoreOriginal() {
	if (!fs::exists(g_backupPath)) {
		MessageBoxW(g_mainHwnd, L"No backup file (relife_standalone_backup.ini) was found yet.", L"No backup found", MB_OK | MB_ICONINFORMATION);
		return;
	}

	int confirm = MessageBoxW(
		g_mainHwnd,
		L"Restore original MachineGuid, osu! UninstallID, and Network Adapter MAC from relife_standalone_backup.ini?",
		L"Restore original values",
		MB_YESNO | MB_ICONQUESTION);
	if (confirm != IDYES)
		return;

	std::ifstream in(g_backupPath);
	std::string line;
	std::wstring origGuid;
	std::wstring origUninst;
	struct AdapterBackup { std::wstring subKey; bool hadVal = false; std::wstring mac; };
	std::vector<AdapterBackup> adBackups;

	auto findOrAdd = [&](const std::wstring& sk) -> AdapterBackup& {
		for (auto& b : adBackups) {
			if (b.subKey == sk) return b;
		}
		adBackups.push_back({ sk, false, L"" });
		return adBackups.back();
	};

	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		size_t eq = line.find('=');
		if (eq == std::string::npos) continue;
		std::string k = line.substr(0, eq);
		std::string v = line.substr(eq + 1);

		if (k == "machine_guid") origGuid = AnsiToWide(v);
		else if (k == "uninstall_id") origUninst = AnsiToWide(v);
		else if (k.rfind("adapter_", 0) == 0) {
			size_t nextUnderscore = k.find('_', 8);
			if (nextUnderscore != std::string::npos) {
				std::wstring sk = AnsiToWide(k.substr(8, nextUnderscore - 8));
				std::string field = k.substr(nextUnderscore + 1);
				auto& b = findOrAdd(sk);
				if (field == "had_val") b.hadVal = (v == "1");
				else if (field == "mac") b.mac = AnsiToWide(v);
			}
		}
	}

	if (!origGuid.empty())
		WriteRegString(HKEY_LOCAL_MACHINE, CRYPTO_KEY, L"MachineGuid", KEY_WOW64_64KEY, origGuid);
	if (!origUninst.empty())
		WriteRegString(HKEY_CURRENT_USER, OSU_HKCU_KEY, L"UninstallID", 0, origUninst);
	else
		DeleteRegValue(HKEY_CURRENT_USER, OSU_HKCU_KEY, L"UninstallID", 0);

	for (const auto& b : adBackups) {
		std::wstring fullPath = std::wstring(NET_CLASS_KEY) + L"\\" + b.subKey;
		if (b.hadVal)
			WriteRegString(HKEY_LOCAL_MACHINE, fullPath.c_str(), L"NetworkAddress", 0, b.mac);
		else
			DeleteRegValue(HKEY_LOCAL_MACHINE, fullPath.c_str(), L"NetworkAddress", 0);
		RestartNetworkAdapter(b.subKey);
	}

	RefreshUI();
	SetStatus(L"Original values restored from backup.");
}

static void SetControlFont(HWND hwnd) {
	if (g_hFont && hwnd)
		SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_hFont), TRUE);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
	case WM_COMMAND:
		if (HIWORD(wParam) == CBN_SELCHANGE && LOWORD(wParam) == ID_ADAPTER_COMBO) {
			int sel = static_cast<int>(SendMessageW(g_adapterCombo, CB_GETCURSEL, 0, 0));
			if (sel >= 0 && sel < static_cast<int>(g_adapters.size()))
				SetWindowTextW(g_macInput, g_adapters[sel].currentMac.c_str());
			return 0;
		}
		switch (LOWORD(wParam)) {
		case ID_RANDOM_BTN:
			SetWindowTextW(g_macInput, RandomMacW().c_str());
			SetWindowTextW(g_uninstallInput, RandomGuidNoBracesW().c_str());
			SetWindowTextW(g_guidInput, RandomGuidNoBracesW().c_str());
			SetStatus(L"Generated random values (click Apply Changes to write).");
			return 0;
		case ID_APPLY_BTN:
			OnApplyChanges();
			return 0;
		case ID_RESTORE_BTN:
			OnRestoreOriginal();
			return 0;
		}
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(hwnd, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
	SetProcessDPIAware();
	CoInitialize(NULL);
	srand(static_cast<unsigned int>(time(NULL)));

	wchar_t exeBuf[MAX_PATH] = L"";
	GetModuleFileNameW(NULL, exeBuf, MAX_PATH);
	g_backupPath = fs::path(exeBuf).parent_path() / L"relife_standalone_backup.ini";

	NONCLIENTMETRICSW ncm{};
	ncm.cbSize = sizeof(ncm);
	if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
		g_hFont = CreateFontIndirectW(&ncm.lfMessageFont);
	else
		g_hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.hInstance = hInstance;
	wc.lpszClassName = L"RelifeStandaloneWindow";
	wc.lpfnWndProc = MainWndProc;
	wc.style = CS_DBLCLKS;
	wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON1));
	wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON2));
	wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
	wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
	RegisterClassExW(&wc);

	g_mainHwnd = CreateWindowExW(
		0, L"RelifeStandaloneWindow",
		L"Osu-Relife Standalone v" APP_VERSION_W,
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
		CW_USEDEFAULT, CW_USEDEFAULT, 460, 265,
		NULL, NULL, hInstance, NULL);

	auto makeLabel = [&](const wchar_t* text, int y) {
		HWND h = CreateWindowW(WC_STATICW, text, WS_CHILD | WS_VISIBLE, 14, y, 95, 20, g_mainHwnd, NULL, hInstance, NULL);
		SetControlFont(h);
	};

	makeLabel(L"Adapter :", 20);
	makeLabel(L"MAC :", 54);
	makeLabel(L"UninstallID :", 86);
	makeLabel(L"MachineGuid :", 118);

	g_adapterCombo = CreateWindowW(WC_COMBOBOXW, NULL, CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_CHILD | WS_VISIBLE | WS_VSCROLL, 115, 16, 316, 200, g_mainHwnd, reinterpret_cast<HMENU>(ID_ADAPTER_COMBO), hInstance, NULL);
	g_macInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 115, 50, 316, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_MAC_INPUT), hInstance, NULL);
	g_uninstallInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 115, 82, 316, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_UNINSTALL_IN), hInstance, NULL);
	g_guidInput = CreateWindowW(WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 115, 114, 316, 24, g_mainHwnd, reinterpret_cast<HMENU>(ID_GUID_INPUT), hInstance, NULL);

	HWND randomBtn = CreateWindowW(WC_BUTTONW, L"Randomize", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 14, 154, 125, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_RANDOM_BTN), hInstance, NULL);
	HWND applyBtn = CreateWindowW(WC_BUTTONW, L"Apply Changes", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 150, 154, 140, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_APPLY_BTN), hInstance, NULL);
	HWND restoreBtn = CreateWindowW(WC_BUTTONW, L"Restore Original", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 301, 154, 130, 32, g_mainHwnd, reinterpret_cast<HMENU>(ID_RESTORE_BTN), hInstance, NULL);

	g_statusLabel = CreateWindowW(WC_STATICW, L"Ready. Original values are backed up automatically before applying.", WS_CHILD | WS_VISIBLE, 14, 198, 418, 22, g_mainHwnd, reinterpret_cast<HMENU>(ID_STATUS_LABEL), hInstance, NULL);

	for (HWND h : { g_adapterCombo, g_macInput, g_uninstallInput, g_guidInput, randomBtn, applyBtn, restoreBtn, g_statusLabel })
		SetControlFont(h);

	RefreshUI();
	ShowWindow(g_mainHwnd, nCmdShow);
	UpdateWindow(g_mainHwnd);

	MSG msg{};
	while (GetMessageW(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	if (g_hFont && g_hFont != GetStockObject(DEFAULT_GUI_FONT))
		DeleteObject(g_hFont);
	CoUninitialize();
	return 0;
}
