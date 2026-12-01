#pragma once

// The receipt lives in a named stream on a newly created save. On filesystems
// without named streams, the copy still succeeds and is preserved indefinitely.
#include <windows.h>
#include <wincrypt.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace save_retention {

class File {
public:
    explicit File(HANDLE h) : h_(h) {}
    ~File() { if (*this) CloseHandle(h_); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    explicit operator bool() const { return h_ != INVALID_HANDLE_VALUE; }
    HANDLE get() const { return h_; }
private:
    HANDLE h_;
};

using Digest = std::array<BYTE, 32>;
inline bool Fingerprint(const BYTE* data, DWORD size, Digest& digest) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    DWORD length = static_cast<DWORD>(digest.size());
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    const bool ok = CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash) &&
                    CryptHashData(hash, data, size, 0) &&
                    CryptGetHashParam(hash, HP_HASHVAL, digest.data(), &length, 0) && length == digest.size();
    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    return ok;
}

struct Receipt {
    DWORD version, volume, fileHigh, fileLow, createdHigh, createdLow;
    Digest digest;
    wchar_t name[64];
};
static_assert(sizeof(Receipt) == 184);
constexpr wchar_t streamName[] = L":Riftstone.SaveBackup.v1";
constexpr DWORD snapshotSize = 524288;

inline bool Identify(HANDLE file, const std::wstring& name, Receipt& receipt) {
    BY_HANDLE_FILE_INFORMATION info{};
    if (name.empty() || name.size() >= 64 || !GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        info.nNumberOfLinks != 1 || (!info.nFileIndexHigh && !info.nFileIndexLow) ||
        !info.dwVolumeSerialNumber || info.nFileSizeHigh || info.nFileSizeLow != snapshotSize) return false;
    receipt.version = 1;
    receipt.volume = info.dwVolumeSerialNumber;
    receipt.fileHigh = info.nFileIndexHigh;
    receipt.fileLow = info.nFileIndexLow;
    receipt.createdHigh = info.ftCreationTime.dwHighDateTime;
    receipt.createdLow = info.ftCreationTime.dwLowDateTime;
    name.copy(receipt.name, name.size());
    return true;
}

inline bool CreationReceipt(HANDLE file, const std::wstring& tempPath, const std::wstring& name,
                            const std::vector<BYTE>& data) {
    Receipt receipt{};
    if (!Identify(file, name, receipt) || !Fingerprint(data.data(), static_cast<DWORD>(data.size()), receipt.digest))
        return false;
    File stream(CreateFileW((tempPath + streamName).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE |
                            FILE_SHARE_DELETE, nullptr, CREATE_NEW, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    DWORD written = 0;
    return stream && WriteFile(stream.get(), &receipt, sizeof(receipt), &written, nullptr) &&
           written == sizeof(receipt) && FlushFileBuffers(stream.get());
}

inline bool MarkForDeletion(HANDLE file) {
    FILE_DISPOSITION_INFO remove{TRUE};
    return SetFileInformationByHandle(file, FileDispositionInfo, &remove, sizeof(remove)) != FALSE;
}

inline DWORD Publish(HANDLE file, const std::wstring& finalPath) {
    DWORD capacity = GetFullPathNameW(finalPath.c_str(), 0, nullptr, nullptr);
    if (!capacity) return GetLastError();
    std::wstring full(capacity, L'\0');
    DWORD size = GetFullPathNameW(finalPath.c_str(), capacity, full.data(), nullptr);
    if (!size || size >= capacity) return ERROR_INVALID_NAME;
    const auto bytes = size * sizeof(wchar_t);
    std::vector<BYTE> storage(sizeof(FILE_RENAME_INFO) + bytes, 0);
    auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
    rename->FileNameLength = static_cast<DWORD>(bytes);
    std::memcpy(rename->FileName, full.data(), bytes);
    // ReplaceIfExists is false. Rename the handle we created, never a reopened pathname.
    return SetFileInformationByHandle(file, FileRenameInfo, rename, static_cast<DWORD>(storage.size()))
        ? ERROR_SUCCESS : GetLastError();
}

inline DWORD WriteCopy(const std::wstring& dir, const std::wstring& name, const std::vector<BYTE>& data,
                       const FILETIME& written, bool& tracked) {
    tracked = false;
    const auto finalPath = dir + L"\\" + name;
    const auto tempPath = finalPath + L".tmp";
    File file(CreateFileW(tempPath.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES | DELETE, 0, nullptr,
                          CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!file) return GetLastError();
    DWORD count = 0, err = ERROR_SUCCESS;
    if (!WriteFile(file.get(), data.data(), static_cast<DWORD>(data.size()), &count, nullptr)) err = GetLastError();
    else if (count != data.size()) err = ERROR_WRITE_FAULT;
    else if (!SetFileTime(file.get(), nullptr, nullptr, &written) || !FlushFileBuffers(file.get())) err = GetLastError();
    if (!err) {
        tracked = CreationReceipt(file.get(), tempPath, name, data);
        err = Publish(file.get(), finalPath);
    }
    if (err) MarkForDeletion(file.get());
    return err;
}

// Verify the receipt and all bytes while this same primary stream denies writes,
// renames and deletion. Use the held handle for deletion. No path-based retry.
inline bool Verified(HANDLE file, const std::wstring& path, const std::wstring& name) {
    Receipt actual{}, expected{};
    if (!Identify(file, name, actual)) return false;
    File stream(CreateFileW((path + streamName).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                            FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    LARGE_INTEGER length{};
    DWORD count = 0;
    if (!stream || !GetFileSizeEx(stream.get(), &length) || length.QuadPart != sizeof(expected) ||
        !ReadFile(stream.get(), &expected, sizeof(expected), &count, nullptr) || count != sizeof(expected)) return false;
    std::vector<BYTE> data(snapshotSize);
    if (!ReadFile(file, data.data(), snapshotSize, &count, nullptr) || count != snapshotSize ||
        !Fingerprint(data.data(), count, actual.digest)) return false;
    return std::memcmp(&actual, &expected, sizeof(actual)) == 0;
}

struct FileNameLess {
    bool operator()(const std::wstring& a, const std::wstring& b) const {
        return _wcsicmp(a.c_str(), b.c_str()) < 0;
    }
};
using Pins = std::set<std::wstring, FileNameLess>;

inline bool SessionName(const std::string& name) {
    if (name.size() <= 9 || _strnicmp(name.c_str(), "DDDA_", 5) || _stricmp(name.c_str()+name.size()-4, ".sav"))
        return false;
    for (unsigned char c : name)
        if (c < 32 || c >= 127 || std::strchr("<>:\"/\\|?*", c)) return false;
    return true;
}

// sessions.txt is written as complete timestamp + two spaces + basename + newline records.
inline bool ReadSessions(HANDLE file, size_t keep, Pins& pins) {
    BY_HANDLE_FILE_INFORMATION info{};
    LARGE_INTEGER size{};
    if (!GetFileInformationByHandle(file, &info) || info.nNumberOfLinks != 1 ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        !GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > (1 << 20)) return false;
    if (!size.QuadPart) return true; // A real, readable empty index has no pins.
    std::string text(static_cast<size_t>(size.QuadPart), '\0');
    DWORD count = 0;
    if (!ReadFile(file, text.data(), static_cast<DWORD>(text.size()), &count, nullptr) ||
        count != text.size() || text.back() != '\n') return false;
    std::vector<std::wstring> names;
    const std::string format = "0000-00-00 00:00:00";
    for (size_t start = 0; start < text.size();) {
        size_t stop = text.find('\n', start);
        size_t end = stop;
        if (end > start && text[end - 1] == '\r') --end;
        if (end - start <= 21 || text.compare(start + 19, 2, "  ") != 0) return false;
        for (size_t i = 0; i < format.size(); ++i) {
            const char c = text[start + i];
            if (format[i] == '0' ? (c < '0' || c > '9') : c != format[i]) return false;
        }
        const auto name = text.substr(start + 21, end - start - 21);
        if (!SessionName(name)) return false;
        names.emplace_back(name.begin(), name.end());
        start = stop + 1;
    }
    auto first = names.size() > keep ? names.size() - keep : 0;
    pins.insert(names.begin() + first, names.end());
    return true;
}

inline bool AppendSession(const std::wstring& dir, const std::wstring& name) {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[512];
    const int length = _snprintf_s(line, sizeof(line), _TRUNCATE, "%04u-%02u-%02u %02u:%02u:%02u  %S\r\n",
                                   t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, name.c_str());
    if (length <= 23 || !SessionName(std::string(line + 21, length - 23))) return false;
    File index(CreateFileW((dir + L"\\sessions.txt").c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    Pins ignored;
    // The locked read ends at EOF. Never append to a partial/corrupt record.
    if (!index || !ReadSessions(index.get(), 0, ignored)) return false;
    DWORD written = 0;
    return WriteFile(index.get(), line, static_cast<DWORD>(length), &written, nullptr) &&
           written == static_cast<DWORD>(length) && FlushFileBuffers(index.get());
}

inline size_t Prune(const std::wstring& dir, const std::vector<std::wstring>& oldestFirst,
                    size_t keep, size_t keepSessions) {
    Pins sessionStarts;
    // Hold the index read lock through deletion, so a concurrent session cannot change pins mid-rotation.
    File index(keepSessions ? CreateFileW((dir + L"\\sessions.txt").c_str(), GENERIC_READ, FILE_SHARE_READ,
                                          nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)
                            : INVALID_HANDLE_VALUE);
    if (keepSessions && (!index || !ReadSessions(index.get(), keepSessions, sessionStarts))) return 0;
    size_t verified = 0, removed = 0;
    for (auto it = oldestFirst.rbegin(); it != oldestFirst.rend(); ++it) {
        const auto path = dir + L"\\" + *it;
        File file(CreateFileW(path.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (!file || !Verified(file.get(), path, *it)) continue;
        ++verified;
        if (verified > keep && !sessionStarts.count(*it) && MarkForDeletion(file.get())) ++removed;
    }
    return removed;
}
} // namespace save_retention
