#ifndef _H_FACTORY
#define _H_FACTORY
#include "hooks.h"
#include <shlwapi.h>
#include <cstring>
#include <string>
#include <vector>

#define MAX_NAME 128
#define MAX_MAC 512
#define MAX_MAC_CHARS 16
#define MAX_MAC_COUNT 20
#define MAX_HWID 128
#define MAX_UNINSTALLID 40
#define MAX_HOST 256

inline void CopyStr(char* dest, size_t destSize, const char* src) {
	if (!dest || destSize == 0) return;
	if (!src) {
		dest[0] = '\0';
		return;
	}
	strncpy(dest, src, destSize - 1);
	dest[destSize - 1] = '\0';
}

inline std::wstring AnsiToWide(const char* str) {
	if (!str || !str[0]) return L"";
	int len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
	std::wstring result(len > 0 ? len - 1 : 0, L'\0');
	if (len > 1)
		MultiByteToWideChar(CP_ACP, 0, str, -1, &result[0], len);
	return result;
}

inline std::string WideToAnsi(const wchar_t* str) {
	if (!str || !str[0]) return "";
	int len = WideCharToMultiByte(CP_ACP, 0, str, -1, NULL, 0, NULL, NULL);
	std::string result(len > 0 ? len - 1 : 0, '\0');
	if (len > 1)
		WideCharToMultiByte(CP_ACP, 0, str, -1, &result[0], len, NULL, NULL);
	return result;
}

PIP_ADAPTER_ADDRESSES GetMAC();
BSTR GetSerialNumber();
BYTE* GetUninstallID();
void Initialize_Factory();
void Cleanup_Factory();
void SetSelected(int index);
void DeleteSelected();
void RefreshSelected();
void SetServer(const char* serverUrl);
std::string NormalizeServerHost(const char* input);

typedef struct profile {
	bool selected;
	char name[MAX_NAME];
	char mac[MAX_MAC];
	char hwid[MAX_HWID];
	char uninstallID[MAX_UNINSTALLID];
	char server[MAX_HOST];
	profile* next;
} profile;

profile* GetProfiles();
profile* GetSelectedProfile();
int GetSelectedProfileIndex();
void ParseMAC(profile* selected);
std::string RandomMAC();
std::string RandomSerial();
std::string RandomUninstallID();
std::string RandomHEX(int length);
void RandomizeSelected();
void SaveToDisk();
void AddProfile(const char* name);

extern std::vector<std::string> mac_addresses;
extern char* serial_number;
extern char* uninstallid;
extern BSTR serial_number_bstr;
extern int profilesCount;
extern profile* first_profile;
extern profile* last_selected;
extern wchar_t server_host[MAX_HOST];

#endif
