@echo off
chcp 65001 >nul
setlocal

echo [한영 바로쓰기 v6] 기존 실행 중인 프로세스 종료 중...
taskkill /F /IM hanyoung.exe >nul 2>nul

echo [한영 바로쓰기 v6] 초경량 Win32 빌드 시작...

where g++ >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    echo [MinGW-w64 g++] 컴파일러 감지됨. hanyoung.exe 생성 중...
    g++ -std=c++17 -Os -s -flto -static -municode -mwindows main.cpp -limm32 -lshell32 -lgdi32 -ladvapi32 -o hanyoung.exe
    if %ERRORLEVEL% EQU 0 (
        echo [완료] hanyoung.exe 빌드에 성공했습니다!
        for %%I in (hanyoung.exe) do echo 파일 크기: %%~zI bytes
        exit /b 0
    ) else (
        echo [오류] g++ 컴파일 실패.
        exit /b 1
    )
)

where cl >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    echo [MSVC cl.exe] 컴파일러 감지됨. hanyoung.exe 생성 중...
    cl /nologo /std:c++17 /utf-8 /O1 /Os /GL /EHsc /MT main.cpp /link /LTCG /SUBSYSTEM:WINDOWS /OUT:hanyoung.exe
    if exist main.obj del /q main.obj
    if %ERRORLEVEL% EQU 0 (
        echo [완료] hanyoung.exe 빌드에 성공했습니다!
        for %%I in (hanyoung.exe) do echo 파일 크기: %%~zI bytes
        exit /b 0
    ) else (
        echo [오류] MSVC 컴파일 실패.
        exit /b 1
    )
)

echo [안내] C++ 컴파일러(g++ 또는 cl.exe)를 찾을 수 없습니다.
echo PowerShell에서 아래 명령어를 1회 실행해 경량 컴파일러를 설치한 뒤 터미널을 재시작하세요:
echo.
echo   winget install BrechtSanders.WinLibs.POSIX.UCRT
echo.
pause
exit /b 1
