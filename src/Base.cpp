// Base.cpp - Texto, archivos y recorridos: lo que usan todas las piezas del motor.
#include "Base.hpp"

#include <shlobj.h>
#include <knownfolders.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <set>
#include <thread>
#include <unordered_map>

namespace opt {
Paths P;
Settings g_set;
WorkState g_work;
bool g_admin = false;


// ===================================================================
//  Texto
// ===================================================================
std::string toUtf8(const wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
wstring fromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
wstring lower(wstring s) { if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size()); return s; }
wstring upper(wstring s) { if (!s.empty()) CharUpperBuffW(&s[0], (DWORD)s.size()); return s; }
wstring trim(const wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}
bool startsWith(const wstring& s, const wstring& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
bool endsWith(const wstring& s, const wstring& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }
bool contains(const wstring& s, const wstring& p) { return s.find(p) != wstring::npos; }
wstring alnum(const wstring& s) { wstring r; for (wchar_t c : lower(s)) if (iswalnum(c)) r += c; return r; }
WVec words(const wstring& s) {
    WVec v; wstring cur;
    for (wchar_t c : lower(s)) { if (iswalnum(c)) cur += c; else { if (!cur.empty()) v.push_back(cur); cur.clear(); } }
    if (!cur.empty()) v.push_back(cur);
    return v;
}
wstring fmtSize(uint64_t b) {
    const wchar_t* u[] = {L"B", L"KB", L"MB", L"GB", L"TB"};
    double v = (double)b; int i = 0;
    while (v >= 1024.0 && i < 4) { v /= 1024.0; ++i; }
    wchar_t buf[48];
    swprintf(buf, 48, i == 0 ? L"%.0f %ls" : (v >= 100 ? L"%.0f %ls" : L"%.1f %ls"), v, u[i]);
    wstring s = buf;
    const std::size_t cero = s.find(L".0 ");  // «13 GB», no «13,0 GB»
    if (cero != wstring::npos) s.erase(cero, 2);
    for (auto& c : s) if (c == L'.') c = L',';
    return s;
}
wstring fmtNum(uint64_t n) {
    wstring s = std::to_wstring(n), r;
    int k = 0;
    for (int i = (int)s.size() - 1; i >= 0; --i) { r.insert(r.begin(), s[i]); if (++k % 3 == 0 && i > 0) r.insert(r.begin(), L'.'); }
    return r;
}
wstring num(uint64_t n) { return std::to_wstring(n); }
wstring shorten(const wstring& s, size_t n) {
    if (s.size() <= n) return s;
    size_t head = n / 3, tail = n - head - 1;
    return s.substr(0, head) + L"…" + s.substr(s.size() - tail);
}

// ===================================================================
//  Sistema de archivos
// ===================================================================
wstring lp(const wstring& p) {
    if (startsWith(p, L"\\\\?\\")) return p;
    if (startsWith(p, L"\\\\")) return L"\\\\?\\UNC\\" + p.substr(2);
    return L"\\\\?\\" + p;
}
wstring join(const wstring& a, const wstring& b) {
    if (a.empty()) return b;
    wchar_t c = a.back();
    if (c == L'\\' || c == L'/') return a + b;
    return a + L"\\" + b;
}
wstring parentOf(const wstring& p) {
    size_t k = p.find_last_of(L"\\/");
    if (k == wstring::npos) return L"";
    if (k == 2 && p.size() > 2 && p[1] == L':') return p.substr(0, 3);
    return p.substr(0, k);
}
wstring nameOf(const wstring& p) { size_t k = p.find_last_of(L"\\/"); return k == wstring::npos ? p : p.substr(k + 1); }
wstring extOf(const wstring& p) {
    wstring n = nameOf(p);
    size_t k = n.find_last_of(L'.');
    return k == wstring::npos ? L"" : lower(n.substr(k));
}
// Vídeos, audios y fotos: Optimizalis NUNCA los elimina, estén donde estén.
// (.ts no se incluye porque casi siempre es código TypeScript)
static const std::set<wstring>& mediaExts() {
    static const std::set<wstring> s = {
        // vídeo
        L".mp4", L".m4v", L".mov", L".mkv", L".avi", L".wmv", L".webm", L".flv", L".f4v", L".mpg", L".mpeg",
        L".mpe", L".m2ts", L".mts", L".m2v", L".3gp", L".3g2", L".vob", L".ogv", L".mxf", L".hevc", L".h264",
        L".h265", L".divx", L".xvid", L".rm", L".rmvb", L".asf", L".dv", L".braw", L".r3d", L".insv", L".lrv",
        // audio
        L".mp3", L".wav", L".flac", L".m4a", L".aac", L".ogg", L".oga", L".opus", L".wma", L".aiff", L".aif",
        L".alac", L".ape", L".amr", L".m4b", L".mka", L".dsf", L".dff",
        // fotos
        L".jpg", L".jpeg", L".jfif", L".heic", L".heif", L".avif", L".dng", L".raw", L".cr2", L".cr3", L".crw",
        L".nef", L".nrw", L".arw", L".srf", L".sr2", L".orf", L".rw2", L".raf", L".pef", L".srw", L".x3f",
        L".tif", L".tiff", L".psd", L".psb"};
    return s;
}
bool isMediaFile(const wstring& path) { return mediaExts().count(extOf(path)) > 0; }
bool esImagen(const wstring& path) {
    static const std::set<wstring> s = {L".png", L".webp", L".gif", L".bmp", L".svg", L".ai", L".eps", L".indd", L".kra", L".xcf", L".clip", L".blend", L".afphoto", L".afdesign", L".procreate"};
    return s.count(extOf(path)) > 0;
}
bool intocable(const wstring& path, Modo m) {
    if (isMediaFile(path)) return true;
    static const std::set<wstring> siempre = {  // contraseñas, correo, discos virtuales y monederos: perderlos no tiene arreglo
        L".kdbx", L".kdb", L".pst", L".ost", L".vhdx", L".vhd", L".avhdx", L".vdi", L".vmdk", L".qcow2", L".opvault", L".agilekeychain", L".wallet", L".ppk", L".pfx", L".p12", L".jks", L".keystore"};
    static const std::set<wstring> nombres = {L"wallet.dat", L"login data", L"cookies", L"bookmarks", L"history", L"web data", L"logins.json", L"key4.db", L"places.sqlite", L"id_rsa", L"id_ed25519", L"id_ecdsa", L"known_hosts", L"authorized_keys", L".env"};
    const wstring e = extOf(path);
    const bool rehace = m == Modo::PROYECTO;  // en node_modules hay certificados de prueba e imagenes: vuelven al instalar
    if (siempre.count(e) && !(rehace && (e == L".pfx" || e == L".p12" || e == L".jks" || e == L".ppk"))) return true;
    if (rehace) return false;
    if (nombres.count(lower(nameOf(path)))) return true;
    if (m != Modo::CACHE) return esImagen(path);
    // Un documento abierto desde un correo o un comprimido se edita en Temp: puede ser la unica copia
    static const std::set<wstring> documentos = {L".doc", L".docx", L".docm", L".xls", L".xlsx", L".xlsm", L".ppt", L".pptx", L".odt", L".ods", L".odp", L".rtf", L".pdf", L".psd", L".ai", L".kra", L".xcf", L".blend", L".aep", L".prproj",
        L".indd", L".afdesign", L".afphoto", L".fig", L".dwg", L".rbxl", L".rbxlx", L".als", L".flp", L".tex", L".ipynb"};
    return documentos.count(e) && enTemporales(path);
}
bool enTemporales(const wstring& p) {
    const wstring n = norm(p);
    return (!P.temp.empty() && insideStrict(n, norm(P.temp))) || (!P.windir.empty() && insideStrict(n, norm(join(P.windir, L"Temp"))));
}

DWORD attrsOf(const wstring& p) { return GetFileAttributesW(lp(p).c_str()); }
bool exists(const wstring& p) { return attrsOf(p) != INVALID_FILE_ATTRIBUTES; }
bool isDirPath(const wstring& p) { DWORD a = attrsOf(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
wstring norm(wstring p) {
    if (startsWith(p, L"\\\\?\\")) p = p.substr(4);
    for (auto& c : p) if (c == L'/') c = L'\\';
    p = lower(p);
    while (p.size() > 1 && p.back() == L'\\') p.pop_back();
    return p;
}
bool inside(const wstring& n, const wstring& root) {
    if (root.empty() || n.size() < root.size()) return false;
    if (n.compare(0, root.size(), root) != 0) return false;
    return n.size() == root.size() || n[root.size()] == L'\\';
}
bool insideStrict(const wstring& n, const wstring& root) { return n.size() > root.size() && inside(n, root); }
uint64_t ftToU(const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
uint64_t nowFT() { FILETIME f; GetSystemTimeAsFileTime(&f); return ftToU(f); }
int daysSince(uint64_t ft) { uint64_t n = nowFT(); if (ft == 0 || ft >= n) return 0; return int((n - ft) / 864000000000ULL); }
wstring fmtDate(uint64_t ft) {
    if (!ft) return L"?";
    FILETIME f{DWORD(ft & 0xFFFFFFFF), DWORD(ft >> 32)}, lf; SYSTEMTIME st;
    FileTimeToLocalFileTime(&f, &lf); FileTimeToSystemTime(&lf, &st);
    wchar_t b[32]; swprintf(b, 32, L"%02u/%02u/%04u", (unsigned)st.wDay, (unsigned)st.wMonth, (unsigned)st.wYear);
    return b;
}
uint64_t fdSize(const WIN32_FIND_DATAW& fd) { return (uint64_t(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow; }
bool cloudOnly(DWORD a) { return (a & (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_OFFLINE)) != 0; }
bool isDots(const wchar_t* n) { return n[0] == L'.' && (n[1] == 0 || (n[1] == L'.' && n[2] == 0)); }
bool fileInfo(const wstring& p, uint64_t& size, uint64_t& mtime, DWORD& attrs) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(lp(p).c_str(), GetFileExInfoStandard, &d)) return false;
    size = (uint64_t(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    mtime = ftToU(d.ftLastWriteTime);
    attrs = d.dwFileAttributes;
    return true;
}
wstring expandEnv(const wstring& s) {
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
    if (!n) return s;
    std::vector<wchar_t> b(n + 1);
    ExpandEnvironmentStringsW(s.c_str(), b.data(), n);
    return b.data();
}
static wstring envv(const wchar_t* n) {
    std::vector<wchar_t> b(32768);
    DWORD k = GetEnvironmentVariableW(n, b.data(), 32768);
    return (k && k < 32768) ? wstring(b.data(), k) : L"";
}
static wstring known(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr; wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) r = p;
    if (p) CoTaskMemFree(p);
    return r;
}
wstring errMsg(DWORD e) {
    wchar_t* buf = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, e, 0, (LPWSTR)&buf, 0, nullptr);
    wstring s = (n && buf) ? trim(wstring(buf, n)) : L"Error " + std::to_wstring(e);
    if (buf) LocalFree(buf);
    return s;
}
void listDir(const wstring& dir, WVec& out, bool dirsOnly) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(lp(join(dir, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (isDots(fd.cFileName)) continue;
        bool d = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (dirsOnly && (!d || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        out.push_back(join(dir, fd.cFileName));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
bool hasGlob(const wstring& dir, const wchar_t* pattern) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(lp(join(dir, pattern)).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    return true;
}
WVec fixedDrives() {
    if (!P.unidades.empty()) return P.unidades;
    WVec v; wchar_t buf[512];
    DWORD n = GetLogicalDriveStringsW(511, buf);
    if (!n || n > 511) return v;
    for (wchar_t* p = buf; *p; p += wcslen(p) + 1)
        if (GetDriveTypeW(p) == DRIVE_FIXED) v.push_back(p);
    return v;
}

// ===================================================================
//  Progreso y recorrido (nunca sigue enlaces/junctions)
// ===================================================================
void tick(const wstring& where) {
    g_work.count.fetch_add(1, std::memory_order_relaxed);
    static thread_local ULONGLONG last = 0;
    ULONGLONG t = GetTickCount64();
    if (t - last >= 70) {
        last = t;
        std::lock_guard<std::mutex> l(g_work.m);
        g_work.current = where;
    }
}
void walk(const wstring& dir, const WalkFn& fn, int depth) {
    if (g_work.stop || depth > 300) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(lp(join(dir, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch,
                                nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    WVec subs;
    do {
        if (isDots(fd.cFileName)) continue;
        wstring p = join(dir, fd.cFileName);
        tick(p);
        bool d = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        bool rp = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        bool go = fn(p, fd, depth);
        if (d && !rp && go) subs.push_back(p);
        if (g_work.stop) break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    for (auto& s : subs) walk(s, fn, depth + 1);
}

void medirArchivo(const wstring& p, uint64_t sz, uint64_t mt, DWORD a, SizeInfo& si, Modo m) {
    si.newest = std::max<uint64_t>(si.newest, mt);
    if (intocable(p, m)) { si.keptFiles++; if (!cloudOnly(a)) si.keptBytes += sz; return; }
    if (!cloudOnly(a)) si.bytes += sz;
    si.files++;
    const wstring e = extOf(p);
    if (e == L".exe" || e == L".dll") si.hasExe = true;
}
void measure(const wstring& p, SizeInfo& si, Modo m) {
    uint64_t sz, mt; DWORD a;
    if (!fileInfo(p, sz, mt, a)) return;
    // La fecha que cuenta es la de los archivos: la de una carpeta cambia con solo mirar dentro
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return medirArchivo(p, sz, mt, a, si, m);
    if (a & FILE_ATTRIBUTE_REPARSE_POINT) { si.newest = std::max<uint64_t>(si.newest, mt); return; }
    walk(p, [&](const wstring& q, const WIN32_FIND_DATAW& fd, int) {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            si.newest = std::max<uint64_t>(si.newest, ftToU(fd.ftLastWriteTime));
            if (intocable(q, m)) { si.keptFiles++; if (!cloudOnly(fd.dwFileAttributes)) si.keptBytes += fdSize(fd); return true; }
            if (!cloudOnly(fd.dwFileAttributes)) si.bytes += fdSize(fd);
            si.files++;
            if (!si.hasExe) { wstring e = extOf(q); if (e == L".exe" || e == L".dll") si.hasExe = true; }
        }
        return true;
    });
}

// ===================================================================
//  Rutas del sistema
// ===================================================================
wstring longName(const wstring& p) {
    std::vector<wchar_t> b(32768);
    DWORD n = GetLongPathNameW(p.c_str(), b.data(), 32768);
    return (n && n < 32768) ? wstring(b.data(), n) : p;
}
wstring stripSlash(wstring p) { while (p.size() > 3 && (p.back() == L'\\' || p.back() == L'/')) p.pop_back(); return p; }

// La carpeta que lo contiene, resuelta por Windows, y su nombre completo: C:\PROGRA~1 y un enlace a C:\Windows dejan de engañar
static int g_recordar = 0;
static std::unordered_map<wstring, wstring> g_reales;
static std::mutex g_mxReales;
RecordarRutas::RecordarRutas() { std::lock_guard<std::mutex> l(g_mxReales); ++g_recordar; }
RecordarRutas::~RecordarRutas() { std::lock_guard<std::mutex> l(g_mxReales); if (!--g_recordar) g_reales.clear(); }
void enParalelo(std::size_t n, const std::function<void(std::size_t)>& haz) {
    std::atomic<std::size_t> i{0};
    std::vector<std::thread> v;
    const auto hilo = [&] { for (std::size_t k; (k = i++) < n;) haz(k); };
    for (std::size_t k = 0; k < std::min<std::size_t>(n / 8, 15); ++k) v.emplace_back(hilo);
    hilo();
    for (auto& h : v) h.join();
}
wstring rutaReal(const wstring& p) {
    const wstring padre = parentOf(stripSlash(p));
    if (padre.empty()) return p;
    bool recuerda;
    {
        std::lock_guard<std::mutex> l(g_mxReales);
        recuerda = g_recordar > 0;
        if (recuerda) {
            const auto q = g_reales.find(padre);
            const wstring nombre = nameOf(stripSlash(p));
            if (q != g_reales.end() && nombre.find(L'~') == wstring::npos) return join(q->second, nombre);
        }
    }
    HANDLE h = CreateFileW(lp(padre).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return p;
    std::vector<wchar_t> b(32768);
    const DWORD n = GetFinalPathNameByHandleW(h, b.data(), (DWORD)b.size(), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(h);
    if (!n || n >= b.size()) return p;
    wstring r(b.data(), n);
    if (startsWith(r, L"\\\\?\\UNC\\")) r = L"\\\\" + r.substr(8);
    else if (startsWith(r, L"\\\\?\\")) r = r.substr(4);
    if (recuerda) { std::lock_guard<std::mutex> l(g_mxReales); g_reales[padre] = r; }
    WIN32_FIND_DATAW fd;
    wstring nombre = nameOf(stripSlash(p));
    if (nombre.find_first_of(L"*?") == wstring::npos) {
        HANDLE f = FindFirstFileW(lp(stripSlash(p)).c_str(), &fd);
        if (f != INVALID_HANDLE_VALUE) { nombre = fd.cFileName; FindClose(f); }
    }
    return join(r, nombre);
}
wstring cuantos(std::uint64_t n, const wchar_t* uno, const wchar_t* varios) { return fmtNum(n) + L" " + (n == 1 ? uno : varios); }

void rutasDelEquipo() {
    P.windir = envv(L"SystemRoot");
    if (P.windir.empty()) { wchar_t b[MAX_PATH]; GetWindowsDirectoryW(b, MAX_PATH); P.windir = b; }
    P.sysdrive = P.windir.substr(0, 2) + L"\\";
    P.profile = known(FOLDERID_Profile);
    P.local = known(FOLDERID_LocalAppData);
    P.roaming = known(FOLDERID_RoamingAppData);
    P.localLow = known(FOLDERID_LocalAppDataLow);
    P.programData = known(FOLDERID_ProgramData);
    P.pf = known(FOLDERID_ProgramFiles);
    P.pf86 = known(FOLDERID_ProgramFilesX86);
    P.desktop = known(FOLDERID_Desktop);
    P.documents = known(FOLDERID_Documents);
    P.downloads = known(FOLDERID_Downloads);
    P.pictures = known(FOLDERID_Pictures);
    P.music = known(FOLDERID_Music);
    P.videos = known(FOLDERID_Videos);
    P.publicDir = known(FOLDERID_Public);
    P.onedrive = envv(L"OneDrive");
    P.appdata = join(P.profile, L"AppData");
    P.users = parentOf(P.profile);
    wchar_t t[MAX_PATH + 2];
    DWORD n = GetTempPathW(MAX_PATH + 1, t);
    P.temp = n ? stripSlash(longName(wstring(t, n))) : join(P.local, L"Temp");
    std::vector<wchar_t> b(32768);
    DWORD k = GetModuleFileNameW(nullptr, b.data(), 32768);
    P.exePath = wstring(b.data(), k);
    P.exeDir = parentOf(P.exePath);
    P.smUser = join(P.roaming, L"Microsoft\\Windows\\Start Menu\\Programs");
    P.smAll = join(P.programData, L"Microsoft\\Windows\\Start Menu\\Programs");
    P.datos = P.exeDir;
}

}  // namespace opt
