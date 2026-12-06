# The chapter file watch (CChapterMap) and ReadUtfFileToEnd(), built
# standalone with clang++ from the production sources. They need only a
# writable %TEMP% on NTFS (for one sparse file of about 4 GiB that takes no
# space).
param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot '..\src'
$outputDir = Join-Path $src 'x64\FileUtilTests'
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
$flags = @('-std=c++17', '-DUNICODE', '-D_UNICODE')
$libs = @('-lshlwapi', '-luser32', '-lgdi32', '-ladvapi32')

$exe = Join-Path $outputDir 'read_utf_file_test.exe'
& $Compiler @flags (Join-Path $PSScriptRoot 'read_utf_file_test.cpp') (Join-Path $src 'Util.cpp') @libs -o $exe
if ($LASTEXITCODE -ne 0) { throw 'ReadUtfFileToEnd test build failed' }
& $exe
if ($LASTEXITCODE -ne 0) { throw 'ReadUtfFileToEnd tests failed' }

$exe = Join-Path $outputDir 'chapter_map_test.exe'
& $Compiler @flags -fno-access-control (Join-Path $PSScriptRoot 'chapter_map_test.cpp') `
    (Join-Path $src 'ChapterMap.cpp') (Join-Path $src 'Util.cpp') @libs -o $exe
if ($LASTEXITCODE -ne 0) { throw 'Chapter map test build failed' }
& $exe
if ($LASTEXITCODE -ne 0) { throw 'Chapter map tests failed' }
