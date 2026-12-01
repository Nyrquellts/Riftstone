// Scratch space for Studio's explicit diagnostics. Never enumerate a directory for deletion.
#pragma once
#include <windows.h>
#include <objbase.h>
#include <sddl.h>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

namespace studio {
inline bool WriteNewTestFile(const std::wstring& path, const std::string& text) {
    if (text.size() > MAXDWORD) return false;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(h, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    return CloseHandle(h) != 0 && ok;
}

class TestDirectory {
    using Path = std::filesystem::path;
    struct Dir { Path path; HANDLE handle; bool owned; };
    std::vector<Dir> dirs;
    Path root;

    static bool ordinary(HANDLE h, bool directory) {
        BY_HANDLE_FILE_INFORMATION info{};
        return GetFileInformationByHandle(h, &info) &&
               !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
               bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == directory;
    }
    static bool markForRemoval(HANDLE h) {
        FILE_DISPOSITION_INFO remove{TRUE};
        return SetFileInformationByHandle(h, FileDispositionInfo, &remove, sizeof(remove)) != 0;
    }
    bool pin(const Path& path, bool owned) {
        HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | (owned ? DELETE : 0),
                               owned ? FILE_SHARE_READ : FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        if (!ordinary(h, true)) { CloseHandle(h); return false; }
        dirs.push_back({path, h, owned});
        return true;
    }
    bool knownParent(const Path& name) const {
        if (name.empty() || name.is_absolute() || name.has_root_name() ||
            name.native().find(L':') != std::wstring::npos) return false;
        for (const auto& part : name)
            if (part.empty() || part == L"." || part == L"..") return false;
        const auto parent = (root / name).parent_path();
        for (const auto& dir : dirs)
            if (!ordinary(dir.handle, true)) return false;
        for (const auto& dir : dirs)
            if (dir.owned && dir.path == parent) return true;
        return false;
    }
public:
    TestDirectory() = default;
    TestDirectory(const TestDirectory&) = delete;
    TestDirectory& operator=(const TestDirectory&) = delete;
    ~TestDirectory() {
        for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) CloseHandle(it->handle);
    }
    std::wstring path() const { return root.wstring(); }

    bool create() {
        wchar_t tmp[32768], id[40];
        DWORD n = GetTempPathW(DWORD(std::size(tmp)), tmp);
        GUID guid{};
        if (!n || n >= std::size(tmp) || FAILED(CoCreateGuid(&guid)) ||
            !StringFromGUID2(guid, id, int(std::size(id)))) return false;
        Path parent(tmp);
        if (!parent.is_absolute() || parent.root_name().native().size() != 2) return false;
        Path p = parent.root_path();
        if (!pin(p, false)) return false;
        for (const auto& part : parent.relative_path()) {
            if (part.empty()) continue;
            if (part == L".." || part == L".") return false;
            p /= part;
            if (!pin(p, false)) return false;
        }
        // Owner and SYSTEM only, inherited by files and child directories.
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:P(A;OICI;FA;;;OW)(A;OICI;FA;;;SY)", SDDL_REVISION_1, &descriptor, nullptr)) return false;
        SECURITY_ATTRIBUTES security{sizeof(security), descriptor, FALSE};
        root = p / (std::wstring(L"RiftstoneStudio-test-") + id);
        bool created = CreateDirectoryW(root.c_str(), &security) != 0;
        LocalFree(descriptor);
        return created && pin(root, true);
    }
    bool add(const Path& name) {
        if (!knownParent(name)) return false;
        auto p = root / name;
        return CreateDirectoryW(p.c_str(), nullptr) && pin(p, true);
    }
    bool cleanup(std::initializer_list<const wchar_t*> files) {
        for (const auto& dir : dirs)
            if (!ordinary(dir.handle, true)) return false;
        bool ok = true;
        for (const wchar_t* name : files) {
            if (!knownParent(name)) { ok = false; continue; }
            HANDLE h = CreateFileW((root / name).c_str(), DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                                   nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            if (h == INVALID_HANDLE_VALUE) {
                if (GetLastError() != ERROR_FILE_NOT_FOUND) ok = false;
                continue;
            }
            if (!ordinary(h, false) || !markForRemoval(h)) ok = false;
            CloseHandle(h);
        }
        while (!dirs.empty() && dirs.back().owned) {
            auto dir = dirs.back();
            dirs.pop_back();
            // Windows refuses a nonempty directory. Keep any unexpected contents for inspection.
            if (!ordinary(dir.handle, true) || !markForRemoval(dir.handle)) ok = false;
            CloseHandle(dir.handle);
        }
        return ok;
    }
};
}
