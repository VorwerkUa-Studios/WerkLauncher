#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr char kMagic[8] = { 'W', 'E', 'R', 'K', 'S', 'F', 'X', '!' };

struct Footer {
    uint64_t payloadSize;
    char magic[8];
};

void removeDirRecursive(const std::wstring& dir)
{
    std::wstring search = dir + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(search.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removeDirRecursive(full);
            } else {
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full.c_str());
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(dir.c_str());
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    wchar_t selfPath[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, selfPath, MAX_PATH) == 0) {
        return 1;
    }

    HANDLE hSelf = CreateFileW(selfPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hSelf == INVALID_HANDLE_VALUE) {
        MessageBoxW(nullptr, L"Failed to open installer executable.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hSelf, &fileSize) || fileSize.QuadPart <= static_cast<LONGLONG>(sizeof(Footer))) {
        CloseHandle(hSelf);
        MessageBoxW(nullptr, L"Installer payload is missing.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    LARGE_INTEGER footerOffset{};
    footerOffset.QuadPart = fileSize.QuadPart - static_cast<LONGLONG>(sizeof(Footer));
    SetFilePointerEx(hSelf, footerOffset, nullptr, FILE_BEGIN);

    Footer footer{};
    DWORD readBytes = 0;
    if (!ReadFile(hSelf, &footer, sizeof(footer), &readBytes, nullptr) || readBytes != sizeof(footer) ||
        std::memcmp(footer.magic, kMagic, sizeof(kMagic)) != 0 ||
        footer.payloadSize == 0 ||
        footer.payloadSize > static_cast<uint64_t>(footerOffset.QuadPart)) {
        CloseHandle(hSelf);
        MessageBoxW(nullptr, L"Installer payload is corrupted.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    wchar_t tempBase[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tempBase);
    std::wstring tempDir = std::wstring(tempBase) + L"WerkSetup_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(tempDir.c_str(), nullptr);

    std::wstring archivePath = tempDir + L"\\bundle.tar.gz";
    HANDLE hArchive = CreateFileW(archivePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hArchive == INVALID_HANDLE_VALUE) {
        CloseHandle(hSelf);
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to write temporary setup files.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    LARGE_INTEGER payloadStart{};
    payloadStart.QuadPart = footerOffset.QuadPart - static_cast<LONGLONG>(footer.payloadSize);
    SetFilePointerEx(hSelf, payloadStart, nullptr, FILE_BEGIN);

    std::vector<char> buffer(1024 * 1024);
    uint64_t remaining = footer.payloadSize;
    while (remaining > 0) {
        DWORD toRead = static_cast<DWORD>(remaining < buffer.size() ? remaining : buffer.size());
        DWORD got = 0;
        if (!ReadFile(hSelf, buffer.data(), toRead, &got, nullptr) || got == 0) {
            break;
        }
        DWORD written = 0;
        WriteFile(hArchive, buffer.data(), got, &written, nullptr);
        remaining -= got;
    }
    CloseHandle(hArchive);
    CloseHandle(hSelf);

    // Extract bundle.tar.gz silently using built-in Windows tar.exe
    std::wstring tarCmd = L"tar.exe -xf \"" + archivePath + L"\" -C \"" + tempDir + L"\"";
    STARTUPINFOW siTar{};
    siTar.cb = sizeof(siTar);
    siTar.dwFlags = STARTF_USESHOWWINDOW;
    siTar.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION piTar{};
    if (!CreateProcessW(nullptr, tarCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, tempDir.c_str(), &siTar, &piTar)) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to extract setup archive.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }
    WaitForSingleObject(piTar.hProcess, INFINITE);
    DWORD tarExit = 1;
    GetExitCodeProcess(piTar.hProcess, &tarExit);
    CloseHandle(piTar.hProcess);
    CloseHandle(piTar.hThread);
    DeleteFileW(archivePath.c_str());

    if (tarExit != 0) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Setup archive extraction failed.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }

    std::wstring setupExe = tempDir + L"\\WerkSetup.exe";
    STARTUPINFOW siSetup{};
    siSetup.cb = sizeof(siSetup);
    PROCESS_INFORMATION piSetup{};
    if (!CreateProcessW(setupExe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, tempDir.c_str(), &siSetup, &piSetup)) {
        removeDirRecursive(tempDir);
        MessageBoxW(nullptr, L"Failed to launch WerkSetup.exe.", L"WerkLauncher Setup", MB_ICONERROR);
        return 1;
    }
    WaitForSingleObject(piSetup.hProcess, INFINITE);
    CloseHandle(piSetup.hProcess);
    CloseHandle(piSetup.hThread);

    removeDirRecursive(tempDir);
    return 0;
}
