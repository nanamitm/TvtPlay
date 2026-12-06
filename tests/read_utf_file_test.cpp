// ReadUtfFileToEnd(), which reads chapter files, playlists and the caption
// blacklist: the text encodings it accepts, and the 64 MiB limit checked
// against the full 64-bit file size.
#include <Windows.h>
#include <winioctl.h>
#include <cstdio>
#include <string>
#include <vector>
#include "../src/Util.h"

namespace {
int fails;
#define CHECK(c, msg) do { if (!(c)) { ++fails; std::printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

// Writes bytes, then extends the file to totalSize as a sparse file when given.
bool WriteBytes(const std::wstring &path, const void *data, DWORD size, LONGLONG totalSize = 0)
{
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n;
    bool ok = true;
    if (totalSize) ok = ::DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &n, nullptr) && ok;
    ok = (size == 0 || ::WriteFile(h, data, size, &n, nullptr)) && ok;
    if (totalSize) {
        LARGE_INTEGER li;
        li.QuadPart = totalSize;
        ok = ::SetFilePointerEx(h, li, nullptr, FILE_BEGIN) && ::SetEndOfFile(h) && ok;
    }
    ::CloseHandle(h);
    return ok;
}

std::wstring Read(const std::wstring &path)
{
    std::vector<WCHAR> text = ReadUtfFileToEnd(path.c_str(), FILE_SHARE_READ);
    return text.empty() ? L"<empty>" : std::wstring(text.data());
}
}

int main()
{
    WCHAR tmp[MAX_PATH];
    ::GetTempPathW(MAX_PATH, tmp);
    const std::wstring dir = std::wstring(tmp) + L"tvtplay_read_utf_file_test_" + std::to_wstring(::GetCurrentProcessId());
    ::CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring path = dir + L"\\a.txt";

    const BYTE utf8Bom[] = {0xEF, 0xBB, 0xBF, 'c', '-', 0xE3, 0x81, 0x82, 'c'};
    CHECK(WriteBytes(path, utf8Bom, sizeof(utf8Bom)) && Read(path) == L"c-\x3042" L"c", "UTF-8 with BOM");
    const BYTE utf8[] = {'c', '-', 0xE3, 0x81, 0x82, 'c'};
    CHECK(WriteBytes(path, utf8, sizeof(utf8)) && Read(path) == L"c-\x3042" L"c", "UTF-8 without BOM");
    const BYTE utf16le[] = {0xFF, 0xFE, 'c', 0, '-', 0, 0x42, 0x30, 'c', 0};
    CHECK(WriteBytes(path, utf16le, sizeof(utf16le)) && Read(path) == L"c-\x3042" L"c", "UTF-16LE");
    const BYTE utf16be[] = {0xFE, 0xFF, 0, 'c', 0, '-', 0x30, 0x42, 0, 'c'};
    CHECK(WriteBytes(path, utf16be, sizeof(utf16be)) && Read(path) == L"c-\x3042" L"c", "UTF-16BE");
    CHECK(WriteBytes(path, nullptr, 0) && Read(path) == L"", "empty file");
    CHECK(Read(dir + L"\\missing.txt") == L"<empty>", "missing file");

    // 64 MiB is the limit; just over it is refused.
    CHECK(WriteBytes(path, "c-c", 3, 64 * 1024 * 1024) && Read(path) == L"<empty>", "64 MiB file refused");

    // The low 32 bits of 4 GiB + 3 are 3, the length of the text. The file
    // must be refused, not read as a 3-byte file.
    CHECK(WriteBytes(path, "c-c", 3, 0x100000000LL + 3), "sparse 4 GiB file written");
    CHECK(Read(path) == L"<empty>", "file over 4 GiB refused");

    ::DeleteFileW(path.c_str());
    ::RemoveDirectoryW(dir.c_str());
    if (fails) return 1;
    std::printf("ReadUtfFileToEnd tests passed\n");
    return 0;
}
