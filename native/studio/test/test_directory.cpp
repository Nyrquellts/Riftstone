// Local filesystem unit, without Studio, a game, UI, or process launch.
#include "../src/test_directory.h"
#include <aclapi.h>
#include <cstdio>

namespace fs = std::filesystem;

static bool touch(const fs::path& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

int wmain() {
    studio::TestDirectory a, b;
    if (!a.create() || !b.create() || a.path() == b.path()) return 1;
    fs::path root(a.path());
    PSECURITY_DESCRIPTOR sd{};
    PACL acl{};
    DWORD rc = GetNamedSecurityInfoW(a.path().data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                                      nullptr, nullptr, &acl, nullptr, &sd);
    SECURITY_DESCRIPTOR_CONTROL control{};
    DWORD revision{};
    bool privateDir = rc == ERROR_SUCCESS && acl && acl->AceCount == 2 &&
                      GetSecurityDescriptorControl(sd, &control, &revision) && (control & SE_DACL_PROTECTED);
    if (sd) LocalFree(sd);
    if (!privateDir) return 2;
    if (!a.add(L"files") || a.add(L"files") || a.add(L"..") || a.add(L"..\\outside")) return 3;
    fs::path sentinel=root/L"files"/L"unexpected.txt";
    if (!studio::WriteNewTestFile((root/L"files"/L"owned.txt").wstring(), "fixture") ||
        !studio::WriteNewTestFile(sentinel.wstring(),"keep") ||
        studio::WriteNewTestFile(sentinel.wstring(),"replacement") || fs::file_size(sentinel)!=4) return 4;
    if (a.cleanup({L"files\\owned.txt"}) || !fs::exists(sentinel) || fs::exists(root/L"files"/L"owned.txt")) return 5;
    if (!DeleteFileW(sentinel.c_str()) || !RemoveDirectoryW((root/L"files").c_str()) ||
        !RemoveDirectoryW(root.c_str())) return 6;
    auto clean = fs::path(b.path());
    if (!b.add(L"child") || !touch(clean/L"child"/L"only.txt") ||
        !b.cleanup({L"child\\only.txt",L"child\\optional.txt"}) || fs::exists(clean)) return 7;
    std::puts("private DACL, unique roots, collisions, traversal refusal, explicit files and unexpected-content preservation passed");
    return 0;
}
