#ifndef _H_FACTORY
#define _H_FACTORY
#include "hooks.h"
#include "common/utils.hpp"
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

using rosu::CopyStr;

inline std::wstring AnsiToWide(const char* str) { return rosu::ToWide(str); }
inline std::string WideToAnsi(const wchar_t* str) { return rosu::ToNarrow(str); }

PIP_ADAPTER_ADDRESSES GetMAC();
BSTR GetSerialNumber();
BYTE* GetUninstallID();
void Initialize_Factory();
void Cleanup_Factory();
void SetSelected(int index);
void DeleteSelected();
void RefreshSelected();

typedef struct profile {
	bool selected;
	char name[MAX_NAME];
	char mac[MAX_MAC];
	char hwid[MAX_HWID];
	char uninstallID[MAX_UNINSTALLID];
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

#endif
