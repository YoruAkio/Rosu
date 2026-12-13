#include "hooks.h"
#include "factory.h"
#include "ui.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>

static DWORD WINAPI InitThread(LPVOID lpParam) {
	HMODULE hModule = static_cast<HMODULE>(lpParam);

	srand(static_cast<unsigned int>(time(NULL)));

	Initialize_Factory();

	wchar_t skipUiBuf[8] = L"";
	DWORD skipUiLen = GetEnvironmentVariableW(L"RELIFE_SKIP_UI", skipUiBuf, 8);
	if (!(skipUiLen > 0 && wcscmp(skipUiBuf, L"1") == 0)) {
		Initialize_UI(hModule);
	}

	Initialize_Hooks();
	MAC_Hook();
	WMIGet_Hook();
	RegQuery_Hook();

	char eventName[64];
	snprintf(eventName, sizeof(eventName), "Local\\OsuRelifeReady_%lu", GetCurrentProcessId());
	HANDLE hReadyEvent = OpenEventA(EVENT_MODIFY_STATE, FALSE, eventName);
	if (hReadyEvent) {
		SetEvent(hReadyEvent);
		CloseHandle(hReadyEvent);
	}

	return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
	if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(hModule);
		HANDLE hThread = CreateThread(NULL, 0, InitThread, hModule, 0, NULL);
		if (hThread)
			CloseHandle(hThread);
	}
	else if (ul_reason_for_call == DLL_PROCESS_DETACH && lpReserved == NULL) {
		Cleanup_Hooks();
		Cleanup_Factory();
	}

	return TRUE;
}
