#include "modes.h"

int SwitchMode(int argc, char* argv[]) {
	EnsureAdmin(argc, argv);

	if (KeyExists()) {
		if (MessageBoxA(NULL, "Osu-Relife is already enabled, would you like to temporarily disable it ?", "Disable Osu-Relife", MB_YESNO | MB_ICONWARNING) != IDYES)
			return 0;

		RemoveKey();
		MessageBoxA(NULL, "Successfully disabled (relaunch to re-enable)", "Success", MB_OK | MB_ICONINFORMATION);
		return 0;
	}

	CreateKey();
	MessageBoxA(NULL, "Successfully enabled", "Success", MB_OK | MB_ICONINFORMATION);

	return 0;
}

int InstallMode(int argc, char* argv[]) {
	CreateKey();
	MessageBoxA(NULL, "Successfully installed, enjoy !", "Success", MB_OK | MB_ICONINFORMATION);

	return 0;
}

int UninstallMode(int argc, char* argv[]) {
	RemoveKey();

	return 0;
}


int PrepareInjectMode(int argc, char* argv[]) {
	EnsureAdmin(argc, argv);

	// Compatibilty
	std::string real_path(GetPathOfExe());
	real_path = real_path.substr(0, real_path.rfind('\\'));

	std::string oldP;
	oldP += real_path;
	oldP += "\\profiles.ini";

	std::string newP;
	newP += getenv("LOCALAPPDATA");
	newP += "\\relife_profiles.ini";

	std::ifstream source(oldP, std::ios::binary);

	if (source.is_open()) {
		std::ofstream dest(newP, std::ios::binary);
		dest << source.rdbuf();
		source.close();
		dest.close();

		remove(oldP.c_str());
	}

	RemoveKey();

	std::string file;
	std::string args;

	file += argv[0];
	args += "/inject ";

	for (int i = 1; i < argc; i++) {
		args += argv[i];
		args += " ";
	}


	std::wstring sargs = std::wstring(args.begin(), args.end());
	std::wstring sfile = std::wstring(file.begin(), file.end());

	ShellExecuteFromExplorer(sfile.c_str(), sargs.c_str(), nullptr, nullptr, SW_SHOWNORMAL);

	auto time = std::chrono::milliseconds(50);

	while (!GetProcessByName("osu!.exe"))
		std::this_thread::sleep_for(time);

	CreateKey();

	return 0;
}

int InjectMode(int argc, char* argv[]) {

	std::string cmd;

	for (int i = 2; i < argc; i++) {
		cmd += argv[i];
		cmd += " ";
	}

	PROCESS_INFORMATION pi{};
	STARTUPINFOA si{};
	si.cb = sizeof(STARTUPINFOA);

	if (!CreateProcessA(
		0,
		(LPSTR)cmd.c_str(),
		0,
		0,
		false,
		CREATE_SUSPENDED,
		0,
		0,
		&si,
		&pi))
		return 1;

	// Create synchronization event so osu! stays suspended until pill UI & hooks finish outside DllMain loader lock
	char eventName[64];
	snprintf(eventName, sizeof(eventName), "Local\\OsuRelifeReady_%lu", pi.dwProcessId);
	HANDLE hReadyEvent = CreateEventA(NULL, TRUE, FALSE, eventName);

	// Injecting
	std::string lib_str(GetPathOfExe());
	size_t slash = lib_str.rfind('\\');
	if (slash != std::string::npos)
		lib_str = lib_str.substr(0, slash + 1) + "pill.dll";
	else
		lib_str = "pill.dll";

	const char* lib = lib_str.c_str();
	size_t libSize = lib_str.size() + 1;

	LPVOID addr = reinterpret_cast<LPVOID>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"));
	LPVOID arg = VirtualAllocEx(pi.hProcess, NULL, libSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (arg && addr) {
		WriteProcessMemory(pi.hProcess, arg, lib, libSize, NULL);
		HANDLE hRemoteThread = CreateRemoteThread(pi.hProcess, NULL, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(addr), arg, 0, NULL);
		if (hRemoteThread) {
			WaitForSingleObject(hRemoteThread, INFINITE);
			CloseHandle(hRemoteThread);
		}
		VirtualFreeEx(pi.hProcess, arg, 0, MEM_RELEASE);
	}

	if (hReadyEvent) {
		HANDLE waitHandles[2] = { hReadyEvent, pi.hProcess };
		WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);
		CloseHandle(hReadyEvent);
	}

	ResumeThread(pi.hThread);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);

	return 0;
}

int ForwardToOsuMode(int argc, char* argv[]) {

	std::string cmd;

	for (int i = 1; i < argc; i++) {
		cmd += argv[i];
		cmd += " ";
	}

	PROCESS_INFORMATION pi;
	STARTUPINFOA si{};
	si.cb = sizeof(STARTUPINFOA);

	CreateProcessA(
		0,
		(LPSTR)cmd.c_str(),
		0,
		0,
		false,
		DEBUG_ONLY_THIS_PROCESS,
		0,
		0,
		&si,
		&pi);

	DEBUG_EVENT evnt;
	ZeroMemory(&evnt, sizeof(DEBUG_EVENT));

	for (;;) {
		if (!WaitForDebugEvent(&evnt, INFINITE))
			return 1;

		if (evnt.dwDebugEventCode == 5)
			_exit(0);

		ContinueDebugEvent(evnt.dwProcessId, evnt.dwThreadId, DBG_CONTINUE);
	}

	return 0;
}
