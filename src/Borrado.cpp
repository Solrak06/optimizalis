// Borrado.cpp - Lo unico del programa que borra. Todo pasa antes por la Guarda.
#include "Borrado.hpp"

#include "Comprimidos.hpp"
#include "Guarda.hpp"
#include "Programas.hpp"
#include "Registro.hpp"

#include <sddl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <algorithm>
#include <set>
#include <unordered_map>

namespace opt {
namespace {
// Windows borra del todo lo que no cabe en la Papelera, y sin avisar si no hay ventana. Con esto, si no cabe, no se toca
struct SoloPapelera : IFileOperationProgressSink {
    LONG n = 1;
    bool cabe = true;
    HRESULT como = E_FAIL;
    STDMETHODIMP QueryInterface(REFIID id, void** p) override {
        if (id == IID_IUnknown || id == IID_IFileOperationProgressSink) { *p = this; AddRef(); return S_OK; }
        *p = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&n); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&n); }  // vive en la pila
    STDMETHODIMP StartOperations() override { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT) override { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreDeleteItem(DWORD f, IShellItem*) override {
        if (f & 0x80 /* TSF_DELETE_RECYCLE_IF_POSSIBLE */) return S_OK;
        cabe = false;
        return E_ABORT;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT h, IShellItem* en) override {
        como = h;
        if (SUCCEEDED(h) && !en) cabe = false;
        return S_OK;
    }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) override { return S_OK; }
    STDMETHODIMP ResetTimer() override { return S_OK; }
    STDMETHODIMP PauseTimer() override { return S_OK; }
    STDMETHODIMP ResumeTimer() override { return S_OK; }
};
bool papeleraDeWindows(const wstring& p, wstring& error) {
    IFileOperation* op = nullptr;
    IShellItem* que = nullptr;
    SoloPapelera mira;
    DWORD cookie = 0;
    HRESULT h = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_IFileOperation, (void**)&op);
    if (SUCCEEDED(h)) h = op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | 0x00080000 /* FOFX_RECYCLEONDELETE */ | 0x00000400);
    if (SUCCEEDED(h)) h = SHCreateItemFromParsingName(p.c_str(), nullptr, IID_IShellItem, (void**)&que);
    if (SUCCEEDED(h)) h = op->Advise(&mira, &cookie);
    if (SUCCEEDED(h)) h = op->DeleteItem(que, nullptr);
    if (SUCCEEDED(h)) h = op->PerformOperations();
    if (op && cookie) op->Unadvise(cookie);
    if (que) que->Release();
    if (op) op->Release();
    if (!mira.cabe) { error = L"No cabe en la Papelera, así que no se ha tocado"; return false; }
    if (exists(p)) { error = FAILED(mira.como) && mira.como != E_FAIL ? errMsg((DWORD)mira.como) : L"Está en uso o hace falta ser administrador"; return false; }
    return true;
}

bool delFile(const wstring& p, uint64_t sz, DelResult& r, Modo m) {
    if (intocable(p, m)) { r.kept++; r.keptBytes += sz; return false; }
    const wstring L = lp(p);
    const DWORD antes = GetFileAttributesW(L.c_str());
    if (antes != INVALID_FILE_ATTRIBUTES && (antes & FILE_ATTRIBUTE_READONLY)) SetFileAttributesW(L.c_str(), antes & ~FILE_ATTRIBUTE_READONLY);
    if (DeleteFileW(L.c_str())) { r.freed += sz; return true; }
    const DWORD e = GetLastError();
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return true;
    if (antes != INVALID_FILE_ATTRIBUTES) SetFileAttributesW(L.c_str(), antes);
    // Para el siguiente arranque, solo lo que es cache: nadie guardara ahi nada importante mientras tanto
    if (m == Modo::CACHE && MoveFileExW(p.size() < MAX_PATH ? p.c_str() : L.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) { r.pending++; return true; }
    r.err(p, errMsg(e));
    return false;
}
bool delDir(const wstring& p, DelResult& r, Modo m) {
    const wstring L = lp(p);
    const DWORD a = GetFileAttributesW(L.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return true;
    if (a & FILE_ATTRIBUTE_REPARSE_POINT) {  // se quita el enlace, nunca el destino
        if (RemoveDirectoryW(L.c_str())) return true;
        r.err(p, errMsg(GetLastError()));
        return false;
    }
    if (a & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_HIDDEN)) SetFileAttributesW(L.c_str(), FILE_ATTRIBUTE_DIRECTORY);
    struct Hijo { wstring ruta; bool dir; uint64_t tam; };
    std::vector<Hijo> v;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(lp(join(p, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (isDots(fd.cFileName)) continue;
            const bool d = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            v.push_back({join(p, fd.cFileName), d, d ? 0 : fdSize(fd)});
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    const uint64_t kept0 = r.kept;
    const std::size_t errs0 = r.errs.size();
    for (auto& k : v) {
        if (g_work.stop) return false;
        if (k.dir) delDir(k.ruta, r, m); else delFile(k.ruta, k.tam, r, m);
    }
    if (r.kept > kept0) return false;  // se queda con lo que no se borra nunca
    if (RemoveDirectoryW(L.c_str())) return true;
    const DWORD e = GetLastError();
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return true;
    if (e != ERROR_DIR_NOT_EMPTY && r.errs.size() == errs0) r.err(p, errMsg(e));
    return false;
}
// A la Papelera entera, o por partes si dentro hay algo que se queda
void reciclar(const wstring& p, DelResult& r, Modo m) {
    const DWORD a = attrsOf(p);
    if (a == INVALID_FILE_ATTRIBUTES || g_work.stop) return;
    SizeInfo si;
    measure(p, si, m);
    const bool dir = (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
    if (!dir && si.keptFiles) { r.kept++; r.keptBytes += si.keptBytes; return; }
    if (si.keptFiles) {
        WVec v;
        listDir(p, v);
        for (const wstring& k : v) reciclar(k, r, m);
        return;
    }
    wstring error;
    if (aLaPapelera(p, error)) r.papelera += si.bytes, r.enPapelera++;
    else r.err(p, error);
}

void iconoPapelera() {  // que se vea vacia o llena
    typedef void(WINAPI * F)();
    if (HMODULE h = GetModuleHandleW(L"shell32.dll")) if (F q = (F)(void*)GetProcAddress(h, "SHUpdateRecycleBinIcon")) q();
}
wstring userSid() {
    HANDLE tok;
    wstring r;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return r;
    DWORD n = 0;
    GetTokenInformation(tok, TokenUser, nullptr, 0, &n);
    std::vector<BYTE> b(n ? n : 1);
    if (n && GetTokenInformation(tok, TokenUser, b.data(), n, &n)) {
        LPWSTR s = nullptr;
        if (ConvertSidToStringSidW(((TOKEN_USER*)b.data())->User.Sid, &s)) { r = s; LocalFree(s); }
    }
    CloseHandle(tok);
    return r;
}
void vaciar(const Item& it, DelResult& r) {
    for (const Tirado& t : papelera()) {
        if (g_work.stop) return;
        const bool vieja = daysSince(t.cuando) >= it.dias;
        if (it.strong ? !vieja : vieja && it.dias > 0) continue;  // strong: lo viejo; si no, lo reciente
        const DWORD a = attrsOf(t.contenido);
        if (a != INVALID_FILE_ATTRIBUTES) {
            if (a & FILE_ATTRIBUTE_DIRECTORY) delDir(t.contenido, r, Modo::CACHE); else delFile(t.contenido, t.bytes, r, Modo::CACHE);
        }
        if (!exists(t.contenido)) DeleteFileW(lp(t.ficha).c_str());  // su ficha solo se va si el contenido se ha ido del todo
    }
    iconoPapelera();
}

bool deleteRegKey(Item& it, DelResult& r) {
    if (!regKeyExists(it.hive, it.subkey, it.view)) return true;
    const wstring no = revisarRegistro(it.hive, it.subkey, L"", false);
    if (!no.empty()) { r.err(it.path, L"No se toca: " + no); return false; }
    wstring file;
    if (!regBackup(it.hive, it.subkey, it.view, file)) { r.err(it.path, L"No se pudo hacer una copia, así que no se toca"); return false; }
    const size_t k = it.subkey.find_last_of(L'\\');
    const wstring parent = it.subkey.substr(0, k), child = it.subkey.substr(k + 1);
    HKEY h;
    LONG e = RegOpenKeyExW(it.hive, parent.c_str(), 0, KEY_ALL_ACCESS | it.view, &h);
    if (e != ERROR_SUCCESS) { r.err(it.path, errMsg((DWORD)e)); return false; }
    e = RegDeleteTreeW(h, child.c_str());
    if (e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND) { RegDeleteKeyExW(h, child.c_str(), it.view, 0); e = ERROR_SUCCESS; }
    RegCloseKey(h);
    if (e != ERROR_SUCCESS) { r.err(it.path, errMsg((DWORD)e)); return false; }
    logLine(L"REGISTRO   " + it.path + L"  (copia: " + file + L")");
    return true;
}
bool deleteRegValue(Item& it, DelResult& r) {
    const wstring no = revisarRegistro(it.hive, it.subkey, it.valueName, true);
    if (!no.empty()) { r.err(it.path, L"No se toca: " + no); return false; }
    wstring file;
    if (!regBackup(it.hive, it.subkey, it.view, file)) { r.err(it.path, L"No se pudo hacer una copia, así que no se toca"); return false; }
    HKEY h;
    LONG e = RegOpenKeyExW(it.hive, it.subkey.c_str(), 0, KEY_SET_VALUE | it.view, &h);
    if (e != ERROR_SUCCESS) { r.err(it.path, errMsg((DWORD)e)); return false; }
    e = RegDeleteValueW(h, it.valueName.c_str());
    RegCloseKey(h);
    if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) { r.err(it.path, errMsg((DWORD)e)); return false; }
    logLine(L"REGISTRO   " + it.path + L"  (copia: " + file + L")");
    return true;
}
// Tras quitar los restos de un programa quedan carpetas vacias del fabricante: se quitan, solo si estan vacias
void removeEmptyParents(const wstring& p) {
    wstring d = parentOf(p);
    for (int i = 0; i < 3 && d.size() > 3; ++i) {
        if (!appZone(norm(d)) || !G.revisar(d, Modo::RESTOS).empty() || !RemoveDirectoryW(lp(d).c_str())) return;
        d = parentOf(d);
    }
}
}  // namespace

bool enPapeleraDeWindows(const wstring& p, wstring& error) { return papeleraDeWindows(p, error); }
std::function<bool(const wstring&, wstring&)> aLaPapelera = papeleraDeWindows;

std::vector<Tirado> papelera() {
    std::vector<Tirado> r;
    const wstring sid = userSid();
    if (sid.empty()) return r;
    for (auto& u : fixedDrives()) {
        const wstring bin = join(u, L"$Recycle.Bin\\" + sid);
        std::unordered_map<wstring, bool> hay;  // lo que hay de verdad, y si es una carpeta
        WVec fichas;
        WIN32_FIND_DATAW fd;
        HANDLE f = FindFirstFileExW(lp(join(bin, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (f == INVALID_HANDLE_VALUE) continue;
        do {
            const wstring n = upper(fd.cFileName);
            if (startsWith(n, L"$I")) fichas.push_back(fd.cFileName);
            else if (startsWith(n, L"$R")) hay[n.substr(2)] = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        } while (FindNextFileW(f, &fd));
        FindClose(f);
        std::vector<Tirado> v(fichas.size());
        enParalelo(fichas.size(), [&](std::size_t k) {
            const auto q = hay.find(upper(fichas[k]).substr(2));
            if (q == hay.end()) return;
            Tirado t;
            t.ficha = join(bin, fichas[k]);
            t.contenido = join(bin, L"$R" + fichas[k].substr(2));
            t.carpeta = q->second;
            HANDLE h = CreateFileW(lp(t.ficha).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) return;
            std::vector<BYTE> b(28 + 65536);
            DWORD leido = 0;
            ReadFile(h, b.data(), (DWORD)b.size(), &leido, nullptr);
            CloseHandle(h);
            if (leido < 28) return;
            const uint64_t version = *(uint64_t*)&b[0];
            t.bytes = *(uint64_t*)&b[8];
            t.cuando = *(uint64_t*)&b[16];
            const std::size_t de = version == 2 ? 28 : 24, hasta = (leido - de) / 2;
            const wchar_t* w = (const wchar_t*)&b[de];
            for (std::size_t i = 0; i < hasta && w[i]; ++i) t.original += w[i];
            v[k] = t;
        });
        for (Tirado& t : v) if (!t.ficha.empty()) r.push_back(t);
    }
    std::sort(r.begin(), r.end(), [](const Tirado& a, const Tirado& b) { return a.cuando > b.cuando; });
    return r;
}
bool recuperar(const wstring& original, wstring& error) {
    const wstring n = norm(original);
    for (const Tirado& t : papelera()) {
        if (norm(t.original) != n) continue;
        if (exists(original)) { error = L"Ya hay algo con ese nombre en su sitio"; return false; }
        SHCreateDirectoryExW(nullptr, parentOf(original).c_str(), nullptr);
        if (!MoveFileExW(lp(t.contenido).c_str(), lp(original).c_str(), MOVEFILE_COPY_ALLOWED)) { error = errMsg(GetLastError()); return false; }
        DeleteFileW(lp(t.ficha).c_str());
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, parentOf(original).c_str(), nullptr);
        iconoPapelera();
        logLine(L"RECUPERADO " + original);
        return true;
    }
    error = L"Ya no está en la Papelera";
    return false;
}
bool recuperarCopia(const wstring& archivo, wstring& error) {
    if (!inside(norm(archivo), norm(backupDir())) || !exists(archivo)) { error = L"La copia ya no está"; return false; }
    DWORD code = 1;
    if (extOf(archivo) == L".reg") {
        if (!runHidden(L"reg.exe import \"" + archivo + L"\"", 30000, code) || code) { error = L"Windows no ha dejado. Prueba como administrador"; return false; }
    } else {
        HANDLE h = CreateFileW(archivo.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        std::string x(1 << 20, '\0');
        DWORD n = 0;
        if (h != INVALID_HANDLE_VALUE) ReadFile(h, &x[0], (DWORD)x.size(), &n, nullptr), CloseHandle(h);
        x.resize(n);
        const std::size_t a = x.find("<URI>"), b = x.find("</URI>");
        if (a == std::string::npos || b == std::string::npos) { error = L"La copia no dice qué tarea era"; return false; }
        if (!runHidden(L"schtasks.exe /create /tn \"" + fromUtf8(x.substr(a + 5, b - a - 5)) + L"\" /xml \"" + archivo + L"\"", 30000, code) || code) { error = L"Windows no ha dejado. Prueba como administrador"; return false; }
    }
    logLine(L"RECUPERADO " + archivo);
    return true;
}

bool mismoContenido(const wstring& a, const wstring& b) {
    HANDLE h[2];
    for (int i = 0; i < 2; ++i)
        h[i] = CreateFileW(lp(i ? b : a).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    bool igual = h[0] != INVALID_HANDLE_VALUE && h[1] != INVALID_HANDLE_VALUE;
    BY_HANDLE_FILE_INFORMATION f[2];
    if (igual) igual = GetFileInformationByHandle(h[0], &f[0]) && GetFileInformationByHandle(h[1], &f[1]) && f[0].nFileSizeHigh == f[1].nFileSizeHigh && f[0].nFileSizeLow == f[1].nFileSizeLow;
    // El mismo archivo con dos nombres: borrar uno no libera nada
    if (igual && f[0].dwVolumeSerialNumber == f[1].dwVolumeSerialNumber && f[0].nFileIndexHigh == f[1].nFileIndexHigh && f[0].nFileIndexLow == f[1].nFileIndexLow) igual = false;
    std::vector<char> x(1 << 20), y(1 << 20);
    while (igual) {
        DWORD n = 0, m = 0;
        if (g_work.stop || !ReadFile(h[0], x.data(), (DWORD)x.size(), &n, nullptr) || !ReadFile(h[1], y.data(), (DWORD)y.size(), &m, nullptr) || n != m || memcmp(x.data(), y.data(), n)) igual = false;
        else if (!n) break;
    }
    for (HANDLE q : h) if (q != INVALID_HANDLE_VALUE) CloseHandle(q);
    return igual;
}

DelResult runDelete(std::vector<Item*>& sel) {
    DelResult r;
    g_work.stop = false;
    g_work.delTotal = sel.size();
    g_work.delIndex = 0;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    G.ponerAlDia();  // lo que se haya abierto desde el analisis cuenta
    // Lo que justifica borrar algo no se puede borrar en la misma tanda: la carpeta de un comprimido, el original de una copia
    std::set<Item*> sinApoyo;
    for (Item* it : sel) {
        const wstring apoyo = !it->keepDir.empty() ? it->keepDir : it->original;
        if (it->kind != Kind::Path || apoyo.empty()) continue;
        const wstring a = norm(apoyo);
        for (Item* o : sel)
            if (o != it && o->kind == Kind::Path && (inside(norm(o->path), a) || inside(a, norm(o->path)))) { sinApoyo.insert(it); break; }
    }
    for (Item* it : sel) {
        if (g_work.stop) break;
        g_work.delIndex.fetch_add(1);
        { std::lock_guard<std::mutex> l(g_work.m); g_work.current = it->path; }
        const uint64_t freed0 = r.freed, pend0 = r.pending, kept0 = r.kept, keptB0 = r.keptBytes, pap0 = r.papelera, enPap0 = r.enPapelera;
        const std::size_t errs0 = r.errs.size();
        auto no = [&](const wstring& por) { r.err(it->path, por); r.fail++; };
        switch (it->kind) {
        case Kind::Path: {
            const wstring why = G.revisar(it->path, it->modo);
            if (!why.empty()) { no(L"No se toca: " + why); logLine(L"PROTEGIDO  " + it->path + L"  (" + why + L")"); break; }
            if (sinApoyo.count(it)) { no(L"Se conserva: también habías marcado " + (it->keepDir.empty() ? L"el original, " + it->original : L"la carpeta donde está extraído, " + it->keepDir)); break; }
            wstring base;
            if (!it->keepDir.empty() && exists(it->path) && !archiveStillExtracted(it->path, base)) { no(L"Se conserva: a la carpeta extraída ya le falta algo (" + it->keepDir + L")"); break; }
            if (!it->original.empty() && exists(it->path) && !mismoContenido(it->path, it->original)) { no(L"Se conserva: ya no es igual que " + it->original); break; }
            const DWORD a = attrsOf(it->path);
            if (a == INVALID_FILE_ATTRIBUTES) { it->done = true; r.ok++; break; }
            if (it->modo == Modo::CACHE && (insideStrict(norm(it->path), norm(P.temp)) || insideStrict(norm(it->path), norm(join(P.windir, L"Temp"))))) {
                SizeInfo si;  // un temporal reciente puede ser de algo a medias
                measure(it->path, si, it->modo);
                if (si.newest && daysSince(si.newest) < DIAS_TEMPORAL) { no(L"Se conserva: se ha usado en los últimos " + std::to_wstring(DIAS_TEMPORAL) + L" días"); break; }
            }
            const bool rec = it->modo == Modo::PERSONAL || it->modo == Modo::RESTOS;
            if (rec) reciclar(it->path, r, it->modo);
            else if (a & FILE_ATTRIBUTE_DIRECTORY) delDir(it->path, r, it->modo);
            else { uint64_t sz = 0, mt; DWORD at; fileInfo(it->path, sz, mt, at); delFile(it->path, sz, r, it->modo); }
            const uint64_t got = r.freed - freed0, pap = r.papelera - pap0;
            const wstring quedan = r.kept > kept0 ? L"  (se quedan " + cuantos(r.kept - kept0, L"archivo tuyo", L"archivos tuyos") + L", " + fmtSize(r.keptBytes - keptB0) + L")" : L"";
            const bool fuera = !exists(it->path), limpio = r.errs.size() == errs0;
            if (rec && r.enPapelera > enPap0) logLine(L"PAPELERA   " + fmtSize(pap) + L"  " + it->path + quedan);
            if (fuera || (limpio && r.kept > kept0)) {
                it->done = true; r.ok++;
                if (!rec) logLine(L"ELIMINADO  " + fmtSize(got) + L"  " + it->path + quedan);
                if (fuera && it->modo == Modo::RESTOS) removeEmptyParents(it->path);
            } else if (r.pending > pend0 && limpio) {
                it->done = true; r.ok++;
                logLine(L"REINICIO   " + fmtSize(got) + L"  " + it->path);
            } else {
                r.fail++;
                if (got) logLine(L"PARCIAL    " + fmtSize(got) + L"  " + it->path);
                if (limpio) r.err(it->path, L"No se ha podido del todo: hay archivos en uso o hace falta ser administrador");
            }
            break;
        }
        case Kind::RecycleBin:
            vaciar(*it, r);
            it->done = true;
            r.ok++;
            if (r.errs.size() > errs0) r.fail++;
            logLine(L"ELIMINADO  " + fmtSize(r.freed - freed0) + L"  " + it->path);
            break;
        case Kind::RegKey: if (deleteRegKey(*it, r)) it->done = true, r.ok++; else r.fail++; break;
        case Kind::RegValue: if (deleteRegValue(*it, r)) it->done = true, r.ok++; else r.fail++; break;
        case Kind::Task: if (deleteTask(*it, r)) it->done = true, r.ok++; else r.fail++; break;
        }
    }
    logLine(L"RESUMEN    " + num(r.ok) + L" eliminados, " + num(r.fail) + L" sin tocar, " + fmtSize(r.freed) + L" liberados" + (r.papelera ? L", " + fmtSize(r.papelera) + L" en la Papelera" : L"") +
            (r.kept ? L", " + num(r.kept) + L" archivos tuyos conservados" : L"") + L" [bytes=" + num(r.freed) + L"]");
    if (SUCCEEDED(com)) CoUninitialize();
    return r;
}

void pruneCat(Category& c) {
    c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [](const Item& i) { return i.done || (i.kind == Kind::Path && !exists(i.path)); }), c.items.end());
}
void sortCat(Category& c) {
    std::stable_sort(c.items.begin(), c.items.end(), [](const Item& a, const Item& b) {
        const bool ab = !a.blocked.empty(), bb = !b.blocked.empty();
        return ab != bb ? bb : a.size > b.size;
    });
}
}  // namespace opt
