// Only shipped in updates for clients through 1.0.4. They restart their old
// executable and only permit PK3 downloads into EternalJK or base.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

static bool Launch(LPWSTR args) {
	wchar_t path[MAX_PATH];
	DWORD size = GetModuleFileNameW(nullptr, path, MAX_PATH);
	if (!size || size >= MAX_PATH) return false;
	const std::wstring dir = std::wstring(path).substr(0, std::wstring(path).find_last_of(L'\\') + 1);
#ifdef _WIN64
	const std::wstring arch = L"x86_64";
#else
	const std::wstring arch = L"x86";
#endif
	const auto folder = dir + L"LugormodJK";
	if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
		return false;
	const std::wstring packs[] = {L"japro-assets.pk3", L"jofclient-assets.pk3", L"lmdclient-win-" + arch + L".pk3"};
	for (const auto &pack : packs) {
		const auto from = dir + L"EternalJK\\upgrade-" + arch + L"-" + pack;
		const auto to = folder + L"\\" + pack;
		if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) {
			const auto err = GetLastError();
			if ((err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND) ||
				GetFileAttributesW(to.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
		}
	}
	const auto exe = dir + L"lugormodjk." + arch + L".exe";
	auto line = L"\"" + exe + L"\" " + args;
	STARTUPINFOW startup = {};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process = {};
	if (!CreateProcessW(exe.c_str(), &line[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &startup, &process))
		return false;
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return true;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR args, int) {
	if (Launch(args)) return 0;
	MessageBoxW(nullptr, L"Could not start LugormodJK. Close other game windows and retry, or extract the latest Windows player ZIP into your Jedi Academy folder.", L"LugormodJK", MB_ICONERROR);
	return 1;
}
