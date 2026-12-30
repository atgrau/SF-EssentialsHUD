@echo off
rem Builds build\EssentialsHUD.dll (SFSE plugin) and runs the tests.
rem The first time it downloads CommonLibSF, spdlog and the header of OSF Settings into ext\ and compiles them.
setlocal
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`vswhere.exe -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with C++ not found & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

if not exist ext mkdir ext
if not exist ext\CommonLibSF (
    git clone https://github.com/libxse/commonlibsf.git ext\CommonLibSF || exit /b 1
    git -C ext\CommonLibSF checkout -q c5600e7816b89b6a6592394e23f8b2050c32fe7e || exit /b 1
    git -C ext\CommonLibSF submodule update --init --recursive || exit /b 1
)
if not exist ext\OSFSettings mkdir ext\OSFSettings
if not exist ext\OSFSettings\OSFSettings.h curl -sfL -o ext\OSFSettings\OSFSettings.h https://raw.githubusercontent.com/ozooma10/osf-settings/v1.4.0/sdk/OSFSettings.h || exit /b 1
if not exist ext\spdlog git clone -q --depth 1 -b v1.16.0 https://github.com/gabime/spdlog.git ext\spdlog || exit /b 1

set "COMMON=/nologo /MP /std:c++latest /utf-8 /EHsc /O2 /MT /Zc:preprocessor /permissive- /bigobj /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_UNICODE /DUNICODE"
set "CLIB=%COMMON% /DSPDLOG_USE_STD_FORMAT /DSPDLOG_WCHAR_TO_UTF8_SUPPORT /external:W0 /external:I ext\CommonLibSF\include /external:I ext\CommonLibSF\lib\commonlib-shared\include /external:I ext\spdlog\include /external:I ext\OSFSettings /FISFSE\Impl\PCH.h"

if not exist build\lib mkdir build\lib
if not exist build\commonlibsf.lib (
    del build\lib\files.txt 2>nul
    for /f "delims=" %%f in ('dir /s /b ext\CommonLibSF\src\*.cpp ext\CommonLibSF\lib\commonlib-shared\src\*.cpp') do if /i not "%%~nxf"=="API.cpp" echo "%%f">> build\lib\files.txt
    cl %CLIB% /w /c /Fobuild\lib\ @build\lib\files.txt || exit /b 1
    cl %CLIB% /w /c /Iext\CommonLibSF\src /Fobuild\lib\ src\commonlib_api.cpp || exit /b 1
    lib /nologo /out:build\commonlibsf.lib build\lib\*.obj || exit /b 1
)

rc /nologo /fo build\version.res src\version.rc || exit /b 1
cl %COMMON% /W4 /c /Fobuild\ src\settings.cpp || exit /b 1
cl %CLIB% /W4 /c /Fobuild\ src\main.cpp || exit /b 1
link /nologo /dll /out:build\EssentialsHUD.dll /implib:build\EssentialsHUD.lib build\main.obj build\settings.obj build\version.res build\commonlibsf.lib advapi32.lib bcrypt.lib d3d11.lib d3dcompiler.lib dbghelp.lib dxgi.lib ole32.lib shell32.lib user32.lib version.lib ws2_32.lib || exit /b 1

cl %COMMON% /W4 /Fobuild\ /Febuild\test.exe test\test.cpp build\settings.obj ole32.lib shell32.lib || exit /b 1
build\test.exe build || exit /b 1
