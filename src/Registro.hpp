// Registro.hpp - El registro de Windows (solo lectura y copias), los programas instalados y el historial.
#pragma once

#include "Base.hpp"

namespace opt {
wstring hiveName(HKEY h);
wstring regDisplay(HKEY h, REGSAM view, const wstring& sub);
WVec regEnumKeys(HKEY root, const wstring& sub, REGSAM view);
wstring regStr(HKEY h, const wchar_t* val);
DWORD regDword(HKEY h, const wchar_t* val);
bool regKeyExists(HKEY root, const wstring& sub, REGSAM view);
bool regBackup(HKEY hive, const wstring& sub, REGSAM view, wstring& file);
std::vector<Uninst> readUninstall();
wstring exeFromCommand(wstring cmd);
bool uninstallerExists(const Uninst& u);
std::vector<std::pair<wstring, wstring>> serviciosConRuta();  // nombre y ejecutable, controladores incluidos
bool servicioHuerfano(const wstring& sub);                    // su programa ya no existe y no es de arranque

bool runHidden(const wstring& cmd, DWORD timeoutMs, DWORD& code);
bool runCapture(const wstring& cmd, std::string& out, DWORD timeoutMs);
void logLine(const wstring& s);
wstring stamp(bool compact);
wstring logPath();
wstring backupDir();

struct LogEntry { wstring when, action, size, path, copia; };
std::vector<LogEntry> readLog(std::size_t maxLines);
struct Total { std::uint64_t freed = 0, cleanups = 0, items = 0; std::vector<std::pair<wstring, std::uint64_t>> meses; };  // «2026-12» y lo liberado
Total historyStats();
}  // namespace opt
