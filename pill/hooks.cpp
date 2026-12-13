#include "hooks.h"
#include "factory.h"
#include <cwchar>

GETADAPTERSADDRESSES fpsGetAdaptersAddresses = NULL;
WMIGET fpsWMIGet = NULL;
REGQUERYVALUEEXW fpsRegQuery = NULL;

void Initialize_Hooks() {
	MH_Initialize();
}

void Cleanup_Hooks() {
	MH_DisableHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}

void MAC_Hook() {
	HMODULE hMod = LoadLibraryW(L"IPHLPAPI.DLL");
	if (!hMod) return;
	auto target = reinterpret_cast<LPVOID>(GetProcAddress(hMod, "GetAdaptersAddresses"));
	if (!target) return;

	MH_CreateHook(target, reinterpret_cast<LPVOID>(&DetourGetAdaptersAddresses), reinterpret_cast<LPVOID*>(&fpsGetAdaptersAddresses));
	MH_EnableHook(target);
}

ULONG __stdcall DetourGetAdaptersAddresses(
	ULONG                 Family,
	ULONG                 Flags,
	PVOID                 Reserved,
	PIP_ADAPTER_ADDRESSES AdapterAddresses,
	PULONG                SizePointer) {

	auto hRet = fpsGetAdaptersAddresses(Family, Flags, Reserved, AdapterAddresses, SizePointer);

	if (AdapterAddresses != NULL) {
		PIP_ADAPTER_ADDRESSES mac = GetMAC();
		if (mac != NULL)
			*AdapterAddresses = *mac;
	}

	return hRet;
}

void WMIGet_Hook() {
	HMODULE hMod = LoadLibraryW(L"fastprox.dll");
	if (!hMod) return;
	auto target = reinterpret_cast<LPVOID>(GetProcAddress(hMod, "?Get@CWbemObject@@UAGJPBGJPAUtagVARIANT@@PAJ2@Z"));
	if (!target) return;

	MH_CreateHook(target, reinterpret_cast<LPVOID>(&DetourWMIGet), reinterpret_cast<LPVOID*>(&fpsWMIGet));
	MH_EnableHook(target);
}

HRESULT __stdcall DetourWMIGet(
	void* pThis,
	LPCWSTR wszName,
	LONG lFlags,
	VARIANTARG *pVal,
	CIMTYPE pvtType,
	LONG plFlavor) {

	auto hRet = fpsWMIGet(pThis, wszName, lFlags, pVal, pvtType, plFlavor);

	if (wszName && pVal) {
		if (wcscmp(wszName, L"Signature") == 0) {
			VariantClear(pVal);
		}
		else if (wcscmp(wszName, L"SerialNumber") == 0) {
			VariantClear(pVal);
			pVal->vt = VT_BSTR;
			pVal->bstrVal = SysAllocString(GetSerialNumber());
		}
	}

	return hRet;
}

void RegQuery_Hook() {
	HMODULE hMod = LoadLibraryW(L"ADVAPI32.DLL");
	if (!hMod) return;
	auto target = reinterpret_cast<LPVOID>(GetProcAddress(hMod, "RegQueryValueExW"));
	if (!target) return;

	MH_CreateHook(target, reinterpret_cast<LPVOID>(&DetourRegQueryValueExW), reinterpret_cast<LPVOID*>(&fpsRegQuery));
	MH_EnableHook(target);
}

LSTATUS __stdcall DetourRegQueryValueExW(
	HKEY    hKey,
	LPCSTR  lpValueName,
	LPDWORD lpReserved,
	LPDWORD lpType,
	LPBYTE  lpData,
	LPDWORD lpcbData
) {
	auto hRet = fpsRegQuery(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData);

	if (lpValueName != NULL && lstrcmpW(reinterpret_cast<LPCWSTR>(lpValueName), L"UninstallID") == 0 && lpData != NULL) {
		BYTE* tab = GetUninstallID();
		if (tab != NULL) {
			int i = 0;
			while (lpData[i] != 0 && tab[i / 2] != 0) {
				lpData[i] = tab[i / 2];
				i += 2;
			}
		}
	}

	return hRet;
}
