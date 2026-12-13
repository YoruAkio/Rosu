#ifndef ROSU_COMMON_UTILS_HPP
#define ROSU_COMMON_UTILS_HPP

#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <string>

namespace rosu {

inline void CopyStr(char* dest, size_t destSize, const char* src) {
	if (!dest || destSize == 0) return;
	if (!src) {
		dest[0] = '\0';
		return;
	}
	strncpy(dest, src, destSize - 1);
	dest[destSize - 1] = '\0';
}

inline std::wstring ToWide(const char* str, UINT codePage = CP_ACP) {
	if (!str || !str[0]) return L"";
	int len = MultiByteToWideChar(codePage, 0, str, -1, NULL, 0);
	std::wstring result(len > 0 ? len - 1 : 0, L'\0');
	if (len > 1)
		MultiByteToWideChar(codePage, 0, str, -1, &result[0], len);
	return result;
}

inline std::wstring ToWide(const std::string& str, UINT codePage = CP_ACP) {
	return ToWide(str.c_str(), codePage);
}

inline std::string ToNarrow(const wchar_t* str, UINT codePage = CP_ACP) {
	if (!str || !str[0]) return "";
	int len = WideCharToMultiByte(codePage, 0, str, -1, NULL, 0, NULL, NULL);
	std::string result(len > 0 ? len - 1 : 0, '\0');
	if (len > 1)
		WideCharToMultiByte(codePage, 0, str, -1, &result[0], len, NULL, NULL);
	return result;
}

inline std::string ToNarrow(const std::wstring& str, UINT codePage = CP_ACP) {
	return ToNarrow(str.c_str(), codePage);
}

inline std::string RandomHex(int length) {
	static const char* HEX = "0123456789ABCDEF";
	std::string hex;
	hex.reserve(length);
	for (int i = 0; i < length; i++)
		hex.push_back(HEX[rand() % 16]);
	return hex;
}

inline std::wstring RandomHexW(int length) {
	static const wchar_t* HEX = L"0123456789ABCDEF";
	std::wstring hex;
	hex.reserve(length);
	for (int i = 0; i < length; i++)
		hex.push_back(HEX[rand() % 16]);
	return hex;
}

inline std::wstring RandomLocalMacW() {
	static const wchar_t LAA_NIBBLES[4] = { L'2', L'6', L'A', L'E' };
	std::wstring mac = RandomHexW(12);
	mac[1] = LAA_NIBBLES[rand() % 4];
	return mac;
}

inline std::string RandomGuidNoBraces(bool lowercase = false) {
	GUID guid{};
	CoCreateGuid(&guid);
	OLECHAR* guidStr = NULL;
	if (FAILED(StringFromCLSID(guid, &guidStr)) || !guidStr)
		return "00000000-0000-0000-0000-000000000000";

	std::string res = ToNarrow(guidStr);
	CoTaskMemFree(guidStr);
	if (res.size() >= 2 && res.front() == '{' && res.back() == '}')
		res = res.substr(1, res.size() - 2);
	if (lowercase) {
		std::transform(res.begin(), res.end(), res.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	}
	return res;
}

inline std::string NormalizeServerHost(const std::string& input) {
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

} // namespace rosu

#endif
