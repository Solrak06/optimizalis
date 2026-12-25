@echo off
REM ============================================================
REM  Compila Optimizalis y deja Optimizalis.exe en esta carpeta.
REM  Busca MinGW en el PATH y, si no, en las carpetas habituales
REM  (incluido el que trae Code::Blocks).
REM  Uso:  compilar.bat        -> se para al final para que leas
REM        compilar.bat auto   -> sin pausa
REM ============================================================
cd /d "%~dp0"
echo Compilando Optimizalis. La primera vez tarda un par de minutos...
echo.

set "HAY="
where g++ >nul 2>nul && where mingw32-make >nul 2>nul && set "HAY=1"
if not defined HAY (
    for %%D in (
        "%USERPROFILE%\Downloads\CodeBlocks\MinGW\bin"
        "C:\Program Files\CodeBlocks\MinGW\bin"
        "C:\Program Files (x86)\CodeBlocks\MinGW\bin"
        "C:\CodeBlocks\MinGW\bin"
        "C:\msys64\ucrt64\bin"
        "C:\msys64\mingw64\bin"
        "C:\mingw64\bin"
        "C:\MinGW\bin"
    ) do (
        if not defined HAY if exist "%%~D\mingw32-make.exe" (
            set "HAY=1"
            set "SITIO=%%~D"
        )
    )
)
if not defined HAY (
    echo [ERROR] No encuentro MinGW. Instala Code::Blocks con MinGW y vuelve a probar.
    if /i not "%~1"=="auto" pause
    exit /b 1
)
if defined SITIO set "PATH=%SITIO%;%PATH%"

REM Los archivos intermedios van fuera de OneDrive, salvo que la ruta tenga espacios
set "O=%LOCALAPPDATA:\=/%/LIS/Optimizalis/obj"
if not "%O: =%"=="%O%" set "O=obj"
if not exist "%O:/=\%" mkdir "%O:/=\%"

mingw32-make "O=%O%" -j%NUMBER_OF_PROCESSORS%
if errorlevel 1 (
    echo.
    echo [ERROR] No se ha podido compilar. Si Optimizalis esta abierto, cierralo y repite.
    if /i not "%~1"=="auto" pause
    exit /b 1
)
echo.
echo [OK] Optimizalis.exe
if /i not "%~1"=="auto" pause
