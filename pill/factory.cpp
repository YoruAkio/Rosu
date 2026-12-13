#define _CRT_SECURE_NO_WARNINGS
#include "factory.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdlib.h>
#include <time.h>

std::vector<std::string> mac_addresses;
char* serial_number = NULL;
char* uninstallid = NULL;
BSTR serial_number_bstr = NULL;
int profilesCount = 0;
std::wstring real_path;
wchar_t server_host[MAX_HOST] = L"";

profile* first_profile = NULL;
profile* last_selected = NULL;

static PIP_ADAPTER_ADDRESSES cached_adapters = NULL;

static void FreeAdapters(PIP_ADAPTER_ADDRESSES head) {
	while (head) {
		PIP_ADAPTER_ADDRESSES next = head->Next;
		delete[] head->AdapterName;
		delete head;
		head = next;
	}
}

static int hex2int(char ch1) {
	if (ch1 >= '0' && ch1 <= '9')
		return ch1 - '0';
	if (ch1 >= 'A' && ch1 <= 'F')
		return ch1 - 'A' + 10;
	if (ch1 >= 'a' && ch1 <= 'f')
		return ch1 - 'a' + 10;
	return 0;
}

static int hex2int(char ch1, char ch2) {
	return hex2int(ch1) * 16 + hex2int(ch2);
}

static std::string RandomGUIDString() {
	GUID guid{};
	CoCreateGuid(&guid);

	OLECHAR* guidString = NULL;
	if (FAILED(StringFromCLSID(guid, &guidString)) || !guidString)
		return "{00000000-0000-0000-0000-000000000000}";

	std::string result = WideToAnsi(guidString);
	CoTaskMemFree(guidString);
	return result;
}

static PIP_ADAPTER_ADDRESSES CreateAdapter(const char* physicalAddr) {
	IP_ADAPTER_ADDRESSES_LH* clone = new IP_ADAPTER_ADDRESSES_LH();

	std::string guid = RandomGUIDString();
	clone->AdapterName = new char[guid.size() + 1];
	memcpy(clone->AdapterName, guid.c_str(), guid.size() + 1);

	if (physicalAddr == NULL || physicalAddr[0] == '\0') {
		clone->PhysicalAddressLength = 0;
	}
	else {
		size_t len = strlen(physicalAddr);
		size_t byteLen = len / 2;
		if (byteLen > MAX_ADAPTER_ADDRESS_LENGTH)
			byteLen = MAX_ADAPTER_ADDRESS_LENGTH;
		clone->PhysicalAddressLength = static_cast<ULONG>(byteLen);
		for (size_t i = 0; i < byteLen * 2; i += 2)
			clone->PhysicalAddress[i / 2] = static_cast<BYTE>(hex2int(physicalAddr[i], physicalAddr[i + 1]));
	}

	return clone;
}

static void RebuildCachedAdapters() {
	FreeAdapters(cached_adapters);
	cached_adapters = NULL;

	if (mac_addresses.empty()) {
		cached_adapters = CreateAdapter(NULL);
		return;
	}

	cached_adapters = CreateAdapter(mac_addresses[0].empty() ? NULL : mac_addresses[0].c_str());
	PIP_ADAPTER_ADDRESSES current = cached_adapters;
	for (size_t i = 1; i < mac_addresses.size(); i++) {
		current->Next = CreateAdapter(mac_addresses[i].empty() ? NULL : mac_addresses[i].c_str());
		current = current->Next;
	}
}

std::string NormalizeServerHost(const char* input) {
	if (!input) return "";

	std::string s(input);
	// Trim leading/trailing whitespace
	size_t start = 0;
	while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
		start++;
	size_t end = s.size();
	while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
		end--;
	s = s.substr(start, end - start);

	if (s.empty())
		return "";

	// Strip scheme (http:// or https://)
	size_t schemePos = s.find("://");
	if (schemePos != std::string::npos)
		s = s.substr(schemePos + 3);

	// Strip path/query/fragment
	size_t pathPos = s.find_first_of("/?#");
	if (pathPos != std::string::npos)
		s = s.substr(0, pathPos);

	// Strip port
	size_t colonPos = s.find(':');
	if (colonPos != std::string::npos)
		s = s.substr(0, colonPos);

	// Lowercase check for official Bancho
	std::string lower = s;
	std::transform(lower.begin(), lower.end(), lower.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	if (lower == "bancho" || lower == "ppy.sh" || lower == "osu.ppy.sh")
		return "";

	return s;
}

profile* GetProfiles() {
	return first_profile;
}

profile* GetSelectedProfile() {
	profile* curr = first_profile;
	while (curr) {
		if (curr->selected) {
			last_selected = curr;
			return curr;
		}
		curr = curr->next;
	}

	return NULL;
}

void RefreshSelected() {
	profile* selected = GetSelectedProfile();
	if (!selected) return;

	ParseMAC(selected);
	RebuildCachedAdapters();

	serial_number = selected->hwid;
	if (serial_number_bstr) {
		SysFreeString(serial_number_bstr);
		serial_number_bstr = NULL;
	}
	serial_number_bstr = SysAllocString(AnsiToWide(serial_number).c_str());
	uninstallid = selected->uninstallID;

	std::string host = NormalizeServerHost(selected->server);
	std::wstring wHost = AnsiToWide(host.c_str());
	wcsncpy(server_host, wHost.c_str(), MAX_HOST - 1);
	server_host[MAX_HOST - 1] = L'\0';
}

void SetSelected(int index) {
	profile* curr = first_profile;
	int i = 0;
	while (curr) {
		if (i == index)
			curr->selected = true;
		else if (curr->selected)
			curr->selected = false;
		curr = curr->next;
		i++;
	}

	RefreshSelected();
}

int GetSelectedProfileIndex() {
	profile* curr = first_profile;
	int i = 0;
	while (curr) {
		if (curr->selected)
			return i;
		curr = curr->next;
		i++;
	}

	return 0;
}

void ParseMAC(profile* selected) {
	mac_addresses.clear();
	if (!selected) return;

	const char* mac = selected->mac;
	std::string current;
	for (size_t i = 0; mac[i] != '\0'; i++) {
		if (mac[i] == '.') {
			if (mac_addresses.size() < MAX_MAC_COUNT)
				mac_addresses.push_back(current);
			current.clear();
		}
		else if (current.size() < MAX_MAC_CHARS - 1) {
			current.push_back(mac[i]);
		}
	}
}

PIP_ADAPTER_ADDRESSES GetMAC() {
	if (!cached_adapters)
		RebuildCachedAdapters();
	return cached_adapters;
}

BSTR GetSerialNumber() {
	return serial_number_bstr;
}

BYTE* GetUninstallID() {
	return reinterpret_cast<BYTE*>(uninstallid);
}

static void FreeProfiles() {
	profile* curr = first_profile;
	while (curr) {
		profile* next = curr->next;
		free(curr);
		curr = next;
	}
	first_profile = NULL;
	last_selected = NULL;
	profilesCount = 0;
}

void Cleanup_Factory() {
	FreeProfiles();
	FreeAdapters(cached_adapters);
	cached_adapters = NULL;
	mac_addresses.clear();
	if (serial_number_bstr) {
		SysFreeString(serial_number_bstr);
		serial_number_bstr = NULL;
	}
	serial_number = NULL;
	uninstallid = NULL;
	server_host[0] = L'\0';
}

void Initialize_Factory() {
	wchar_t envBuf[MAX_PATH] = L"";
	DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", envBuf, MAX_PATH);
	if (len == 0 || len >= MAX_PATH)
		return;

	real_path = std::wstring(envBuf) + L"\\relife_profiles.ini";
	std::filesystem::path profile_path(real_path);

	if (!std::filesystem::exists(profile_path)) {
		first_profile = static_cast<profile*>(calloc(1, sizeof(profile)));
		if (!first_profile) return;

		CopyStr(first_profile->name, sizeof(first_profile->name), "profile1");
		first_profile->selected = true;
		first_profile->server[0] = '\0';
		first_profile->next = NULL;
		profilesCount = 1;
		RandomizeSelected();
		SaveToDisk();
	}

	std::ifstream infile(profile_path);
	if (!infile.is_open())
		return;

	FreeProfiles();
	profile* current_profile = NULL;

	std::string line;
	while (std::getline(infile, line)) {
		// Strip trailing CR if present
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;

		if (line[0] == '>' || line[0] == '[') {
			profile* node = static_cast<profile*>(calloc(1, sizeof(profile)));
			if (!node) break;

			profilesCount++;
			if (first_profile == NULL) {
				first_profile = node;
				current_profile = first_profile;
			}
			else {
				current_profile->next = node;
				current_profile = current_profile->next;
			}

			bool isSelected = (line[0] == '>');
			current_profile->selected = isSelected;
			current_profile->next = NULL;

			size_t nameStart = isSelected ? 2 : 1;
			size_t closeBracket = line.rfind(']');
			if (closeBracket != std::string::npos && closeBracket > nameStart) {
				std::string parsedName = line.substr(nameStart, closeBracket - nameStart);
				CopyStr(current_profile->name, sizeof(current_profile->name), parsedName.c_str());
			}
		}
		else if (current_profile && line.length() >= 2 && line[1] == '_') {
			std::string val = line.substr(2);
			if (line[0] == 'm')
				CopyStr(current_profile->mac, sizeof(current_profile->mac), val.c_str());
			else if (line[0] == 'h')
				CopyStr(current_profile->hwid, sizeof(current_profile->hwid), val.c_str());
			else if (line[0] == 'u')
				CopyStr(current_profile->uninstallID, sizeof(current_profile->uninstallID), val.c_str());
			else if (line[0] == 's') {
				std::string normalized = NormalizeServerHost(val.c_str());
				CopyStr(current_profile->server, sizeof(current_profile->server), normalized.c_str());
			}
		}
	}

	infile.close();

	if (first_profile && !GetSelectedProfile())
		first_profile->selected = true;

	RefreshSelected();
}

std::string RandomMAC() {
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

std::string RandomUninstallID() {
	std::string res = RandomGUIDString();
	if (res.size() >= 2 && res.front() == '{' && res.back() == '}')
		return res.substr(1, res.size() - 2);
	return res;
}

std::string RandomSerial() {
	return RandomHEX(rand() % 7 + 8);
}

std::string RandomHEX(int length) {
	std::string hex;
	hex.reserve(length);

	for (int i = 0; i < length; i++) {
		int x = rand() % 16;
		hex.push_back(x > 9 ? static_cast<char>('A' + (x - 10)) : static_cast<char>('0' + x));
	}
	return hex;
}

void RandomizeSelected() {
	profile* selected = GetSelectedProfile();
	if (!selected) return;

	CopyStr(selected->mac, sizeof(selected->mac), RandomMAC().c_str());
	CopyStr(selected->hwid, sizeof(selected->hwid), RandomSerial().c_str());
	CopyStr(selected->uninstallID, sizeof(selected->uninstallID), RandomUninstallID().c_str());

	RefreshSelected();
}

void SaveToDisk() {
	if (real_path.empty()) return;

	std::ofstream profiles{ std::filesystem::path(real_path) };
	if (profiles) {
		profile* curr = first_profile;
		while (curr) {
			profiles << (curr->selected ? ">" : "") << '[' << curr->name << ']' << std::endl
				<< "m_" << curr->mac << std::endl
				<< "h_" << curr->hwid << std::endl
				<< "u_" << curr->uninstallID << std::endl
				<< "s_" << curr->server << std::endl << std::endl;

			curr = curr->next;
		}
		profiles.close();
	}
}

void DeleteSelected() {
	if (profilesCount <= 1 && first_profile) {
		CopyStr(first_profile->name, sizeof(first_profile->name), "profile1");
		first_profile->server[0] = '\0';
		RandomizeSelected();
		return;
	}

	int sindex = GetSelectedProfileIndex();
	profile* sprofile = GetSelectedProfile();
	if (!sprofile) return;

	if (sindex == 0) {
		first_profile = sprofile->next;
		if (first_profile)
			first_profile->selected = true;
		free(sprofile);
	}
	else {
		int i = 0;
		profile* predec = first_profile;
		while (predec && i < sindex - 1) {
			predec = predec->next;
			i++;
		}

		if (predec && predec->next) {
			profile* toDelete = predec->next;
			predec->next = toDelete->next;
			predec->selected = true;
			free(toDelete);
		}
	}

	profilesCount--;
	RefreshSelected();
}

void AddProfile(const char* name) {
	profile* newp = static_cast<profile*>(calloc(1, sizeof(profile)));
	if (!newp) return;

	CopyStr(newp->name, sizeof(newp->name), (name && name[0]) ? name : "custom");
	newp->server[0] = '\0';
	newp->next = first_profile;
	first_profile = newp;

	profile* selec;
	while ((selec = GetSelectedProfile()) != NULL) {
		selec->selected = false;
	}

	newp->selected = true;
	profilesCount++;
	RandomizeSelected();
}

void SetServer(const char* serverUrl) {
	profile* selected = GetSelectedProfile();
	if (!selected) return;

	std::string host = NormalizeServerHost(serverUrl);
	CopyStr(selected->server, sizeof(selected->server), host.c_str());

	std::wstring wHost = AnsiToWide(host.c_str());
	wcsncpy(server_host, wHost.c_str(), MAX_HOST - 1);
	server_host[MAX_HOST - 1] = L'\0';
}
