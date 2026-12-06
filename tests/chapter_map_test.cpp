// The chapter file watch of the production CChapterMap: a pending
// ReadDirectoryChangesW request must be finished when Close() returns, and
// changes must still be picked up after reopening. Built with
// -fno-access-control to look at the request's OVERLAPPED.
#include <Windows.h>
#include <tchar.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "../src/Util.h"
#include "../src/ChapterMap.h"

namespace {
int fails;
#define CHECK(c, msg) do { if (!(c)) { ++fails; std::printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

void WriteText(const std::wstring &path, const char *text)
{
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written;
    ::WriteFile(h, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
    ::CloseHandle(h);
}

bool IsPending(const CChapterMap &map) { return map.m_ol.Internal == STATUS_PENDING; }

struct OpenThreadArg {
    CChapterMap *map;
    std::wstring video;
    HANDLE opened, quit;
};

// Starts the watch, then stays alive in a non-alertable wait, so the request
// belongs to a thread other than the one that closes it.
DWORD WINAPI OpenOnOtherThread(LPVOID param)
{
    OpenThreadArg *arg = static_cast<OpenThreadArg*>(param);
    arg->map->Open(arg->video.c_str(), TEXT(""), nullptr);
    ::SetEvent(arg->opened);
    ::WaitForSingleObject(arg->quit, INFINITE);
    return 0;
}
}

int main()
{
    WCHAR tmp[MAX_PATH];
    ::GetTempPathW(MAX_PATH, tmp);
    const std::wstring dir = std::wstring(tmp) + L"tvtplay_chapter_map_test_" + std::to_wstring(::GetCurrentProcessId());
    ::CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring video = dir + L"\\v.ts", chapter = dir + L"\\v.chapter";
    WriteText(video, "x");
    WriteText(chapter, "c-1234cA-c");

    {
        CChapterMap map;
        CHECK(map.Open(video.c_str(), TEXT(""), nullptr), "open");
        CHECK(map.Get().size() == 1 && map.Get().count(1234), "chapter read");
        CHECK(map.m_hEvent && IsPending(map), "watch pending after open");
        map.Close();
        CHECK(!IsPending(map), "watch finished after close");
    }
    {
        CChapterMap map;
        OpenThreadArg arg = {&map, video, ::CreateEvent(nullptr, TRUE, FALSE, nullptr),
                             ::CreateEvent(nullptr, TRUE, FALSE, nullptr)};
        HANDLE thread = ::CreateThread(nullptr, 0, OpenOnOtherThread, &arg, 0, nullptr);
        ::WaitForSingleObject(arg.opened, INFINITE);
        CHECK(IsPending(map), "watch from another thread pending");
        map.Close();
        CHECK(!IsPending(map), "watch from another thread finished after close");
        ::SetEvent(arg.quit);
        ::WaitForSingleObject(thread, INFINITE);
        ::CloseHandle(thread);
        ::CloseHandle(arg.opened);
        ::CloseHandle(arg.quit);
    }
    {
        CChapterMap map;
        bool ok = true;
        for (int i = 0; i < 200; ++i) {
            ok = map.Open(video.c_str(), TEXT(""), nullptr) && ok;
            map.Close();
            ok = !IsPending(map) && ok;
        }
        CHECK(ok, "repeated open and close");
    }
    {
        CChapterMap map;
        CHECK(map.Open(video.c_str(), TEXT(""), nullptr), "reopen");
        ::Sleep(50);
        WriteText(chapter, "c-1234cA-3456cB-c");
        bool changed = false;
        for (int i = 0; i < 50 && !changed; ++i) {
            ::Sleep(100);
            changed = map.Sync() && map.Get().size() == 2;
        }
        CHECK(changed, "change detected after reopen");
    }

    ::DeleteFileW(chapter.c_str());
    ::DeleteFileW(video.c_str());
    ::RemoveDirectoryW(dir.c_str());
    if (fails) return 1;
    std::printf("Chapter map tests passed\n");
    return 0;
}
