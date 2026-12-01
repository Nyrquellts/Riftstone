// Standalone regression for the production retention code. Run "write" then
// "prune" as separate processes with the same empty, disposable NTFS directory.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/save_retention.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;
namespace retention = save_retention;
const std::vector<BYTE> payload(retention::snapshotSize, 0x36);
const std::string foreign = "existing player file";
const std::string fixtureMarker = "Riftstone standalone retention regression: disposable files only";

void Check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
void Put(const fs::path& path, const std::string& value) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    Check(bool(f.write(value.data(), value.size())), "write disposable fixture");
}
std::string Get(const fs::path& path) {
    std::ifstream f(path, std::ios::binary);
    Check(bool(f), "read disposable fixture");
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
std::wstring Name(int n) {
    wchar_t text[64];
    swprintf_s(text, L"DDDA_2026-01-01_00-00-%02d.sav", n);
    return text;
}
DWORD Write(const fs::path& dir, int n, bool& tracked) {
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    return retention::WriteCopy(dir.wstring(), Name(n), payload, ft, tracked);
}
void CreateFixtures(const fs::path& dir) {
    Check(fs::is_empty(dir), "expected empty disposable directory");
    // 00, 02, 03 etc. precede the newest two verified backups.
    for (int n : {0,2,3,4,5,6,7,8,9,10,11,12,13,14}) {
        bool tracked = false;
        Check(Write(dir,n,tracked) == ERROR_SUCCESS && tracked, "create owned snapshot and receipt on NTFS");
    }
    Put(dir / Name(1), std::string(payload.begin(),payload.end())); // old backup with perfect bytes
    Put(dir / L"DDDA_handmade.sav", foreign);
    Put(dir / (Name(54)+L".tmp"), foreign);
    bool tracked = false;
    Check(Write(dir,54,tracked) != ERROR_SUCCESS && Get(dir/(Name(54)+L".tmp")) == foreign, "temp collision");
    Check(Write(dir,1,tracked) != ERROR_SUCCESS && !fs::exists(dir/(Name(1)+L".tmp")), "final collision");
    Check(Get(dir/Name(1)) == std::string(payload.begin(),payload.end()), "foreign final preserved");
    auto originalReceipt = Get((dir/Name(3)).wstring()+retention::streamName);
    const auto time = fs::last_write_time(dir/Name(3));
    {
        std::fstream edit(dir/Name(3),std::ios::binary | std::ios::in | std::ios::out);
        edit.seekp(42);
        Check(bool(edit.put(0x37)), "edit one byte in place");
    }
    fs::last_write_time(dir/Name(3),time);
    Check(Get((dir/Name(3)).wstring()+retention::streamName) == originalReceipt, "edited file retained original receipt");
    Check(fs::remove((dir/Name(4)).wstring()+retention::streamName), "drop receipt");
    Put((dir/Name(5)).wstring()+retention::streamName, "damaged receipt");
    fs::create_hard_link(dir/Name(6),dir/L"held-link");
    fs::rename(dir/Name(7),dir/Name(17));
    // Put a complete copied receipt and the same bytes at a different file identity.
    auto receipt = Get((dir/Name(8)).wstring()+retention::streamName);
    Put(dir/Name(18),std::string(payload.begin(),payload.end()));
    Put((dir/Name(18)).wstring()+retention::streamName,receipt);
    auto oldReceipt = Get((dir/Name(14)).wstring()+retention::streamName);
    fs::rename(dir/Name(14),dir/L"original-identity");
    Put(dir/Name(14),std::string(payload.begin(),payload.end()));
    Put((dir/Name(14)).wstring()+retention::streamName,oldReceipt);
    Put(dir/L"retention-test-fixture.txt",fixtureMarker);
    std::cout << "prepared owned snapshots, unmarked legacy, collisions, changed bytes/time, "
                 "missing/corrupt/copied receipts, hard link and rename\n";
}
void VerifyAfterRestart(const fs::path& dir) {
    Check(Get(dir/L"retention-test-fixture.txt") == fixtureMarker, "expected fixture from write phase");
    std::vector<std::wstring> names;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.path().extension() == L".sav") names.push_back(e.path().filename().wstring());
    std::sort(names.begin(),names.end());
    retention::File locked(CreateFileW((dir/Name(11)).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                       OPEN_EXISTING, 0, nullptr));
    Check(bool(locked), "simulate player reading a backup");
    const fs::path index = dir / L"sessions.txt";
    // A missing index is not evidence that an established account has no pins.
    Check(retention::Prune(dir.wstring(),names,2,1) == 0 && !fs::exists(index), "missing index defers pruning");
    Check(retention::AppendSession(dir.wstring(),Name(0)), "initialize fresh session index");
    Check(retention::AppendSession(dir.wstring(),Name(2)), "persist second pin");
    const auto validIndex = Get(index);
    {
        retention::File busy(CreateFileW(index.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr));
        Check(bool(busy), "exclusive session-index lock");
        Check(retention::Prune(dir.wstring(),names,2,1) == 0, "locked index deferred pruning");
        Check(!retention::AppendSession(dir.wstring(),Name(3)), "locked index deferred pin registration");
        Check(fs::exists(dir/Name(0)) && fs::exists(dir/Name(2)), "oldest and pinned copies both preserved");
    }
    for (const auto& invalid : {validIndex + "2026-01", validIndex + "broken\r\n", std::string((1 << 20)+1, 'a')}) {
        Put(index,invalid);
        Check(retention::Prune(dir.wstring(),names,2,1) == 0, "incomplete/malformed/oversized index defers pruning");
        Check(!retention::AppendSession(dir.wstring(),Name(3)) && Get(index) == invalid, "damaged index unchanged");
    }
    Put(index,validIndex);
    Check(retention::Prune(dir.wstring(),names,2,1) == 4, "rotate exactly four owned files");
    for (int n : {0,8,9,10}) Check(!fs::exists(dir/Name(n)), "older owned snapshot rotated");
    for (int n : {1,2,3,4,5,6,11,12,13,14,17,18}) Check(fs::exists(dir/Name(n)), "protected snapshot preserved");
    Check(Get(dir/L"DDDA_handmade.sav") == foreign && Get(dir/(Name(54)+L".tmp")) == foreign,
          "foreign saves and temp bytes preserved after pruning");
    Check(Get(dir/Name(3)).at(42) == 0x37, "changed bytes preserved");
    Check(retention::Prune(dir.wstring(),names,2,1) == 0, "idempotent repeat");
    const auto empty = dir / L"empty-index";
    fs::create_directory(empty);
    bool tracked = false;
    for (int n : {0,1,2})
        Check(Write(empty,n,tracked) == ERROR_SUCCESS && tracked, "isolated empty-index fixture");
    const std::vector<std::wstring> three{Name(0),Name(1),Name(2)};
    Put(empty/L"sessions.txt","");
    Check(retention::Prune(empty.wstring(),three,2,1) == 1, "readable zero-length index holds no pins");
    retention::File busy(CreateFileW((empty/L"sessions.txt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr));
    Check(bool(busy) && retention::Prune(empty.wstring(),three,1,0) == 1, "zero configured pins bypass index");
    std::cout << "locked/missing/partial/malformed/oversize session index deferred; "
                 "new, empty and disabled pin policies verified\n";
    std::cout << "restart pruning, newest two, session pin, edited and ambiguous files, sharing lock, "
                 "foreign save/temp preservation and repeat verified\n";
}
int wmain(int argc, wchar_t** argv) {
    try {
        Check(argc == 3, "usage: retention_test write|prune EMPTY_TEST_DIRECTORY");
        const fs::path dir(argv[2]);
        if (std::wstring(argv[1]) == L"write") CreateFixtures(dir);
        else if (std::wstring(argv[1]) == L"prune") VerifyAfterRestart(dir);
        else throw std::runtime_error("unknown mode");
        return 0;
    } catch (const std::exception& err) {
        std::cerr << err.what() << " (Windows error " << GetLastError() << ")\n";
        return 1;
    }
}
