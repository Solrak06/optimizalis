// Comprimidos.cpp - Leer lo que hay dentro sin descomprimir y buscarlo fuera.
#include "Comprimidos.hpp"

#include "Analisis.hpp"

#include <algorithm>
#include <cwctype>
#include <map>

namespace opt {
struct ArcEntry { wstring rel; uint64_t size = 0; uint32_t crc = 0; bool conCrc = false; };
struct ArcProof { wstring base; size_t strip = 0; std::vector<ArcEntry> es; };
static std::mutex g_arcMx;
static std::map<wstring, ArcProof> g_arcProof;  // comprimido (norm) -> dónde está extraído, para recomprobar al borrar

int archiveType(const wstring& name, wstring& stem) {
    wstring l = lower(name);
    static const wchar_t* ext[] = {L".tar.gz", L".tar.bz2", L".tar.xz", L".tar.zst", L".tgz", L".tbz2", L".txz", L".tar", L".7z", L".rar"};
    for (auto e : ext) {
        size_t n = wcslen(e);
        if (l.size() > n && endsWith(l, e)) {
            stem = name.substr(0, name.size() - n);
            if (!wcscmp(e, L".rar")) {  // multivolumen nuevo (.part1.rar, .part2.rar...): no se trata
                size_t k = lower(stem).rfind(L".part");
                if (k != wstring::npos && k + 5 < stem.size() &&
                    std::all_of(stem.begin() + k + 5, stem.end(), [](wchar_t c) { return iswdigit(c) != 0; })) return ARC_NONE;
            }
            return ARC_EXT;
        }
    }
    if (l.size() > 4 && endsWith(l, L".zip")) { stem = name.substr(0, name.size() - 4); return ARC_ZIP; }
    return ARC_NONE;
}
// Ruta relativa segura dentro del comprimido ("" = entrada de metadatos que se ignora). false = ruta peligrosa/rara
static bool cleanRel(wstring name, wstring& rel) {
    for (auto& ch : name) if (ch == L'/') ch = L'\\';
    if (!name.empty() && name[0] == L'\\') return false;
    if (name.find(L':') != wstring::npos) return false;
    WVec parts; wstring cur;
    for (size_t i = 0; i <= name.size(); ++i) {
        if (i == name.size() || name[i] == L'\\') {
            if (cur == L"..") return false;
            if (!cur.empty() && cur != L".") parts.push_back(cur);
            cur.clear();
        } else cur += name[i];
    }
    rel.clear();
    if (parts.empty()) return true;
    wstring first = lower(parts.front()), last = lower(parts.back());
    if (first == L"__macosx" || last == L".ds_store" || last == L"thumbs.db" || last == L"desktop.ini") return true;
    for (size_t i = 0; i < parts.size(); ++i) { if (i) rel += L'\\'; rel += parts[i]; }
    return true;
}
static uint16_t rd16(const unsigned char* p) { return uint16_t(p[0] | (p[1] << 8)); }
static uint32_t rd32(const unsigned char* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
static uint64_t rd64(const unsigned char* p) { return uint64_t(rd32(p)) | (uint64_t(rd32(p + 4)) << 32); }
static bool readAt(HANDLE h, uint64_t off, void* buf, DWORD n) {
    LARGE_INTEGER li; li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(h, li, nullptr, FILE_BEGIN)) return false;
    DWORD rd = 0;
    return ReadFile(h, buf, n, &rd, nullptr) && rd == n;
}
static wstring fromCP(const std::string& s, UINT cp) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring w(n, L'\0');
    MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
// Índice central del ZIP (con ZIP64 y nombres UTF-8); no descomprime nada
static bool zipList(const wstring& path, uint64_t fsize, std::vector<ArcEntry>& out) {
    if (fsize < 22) return false;
    HANDLE h = CreateFileW(lp(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    struct Closer { HANDLE h; ~Closer() { CloseHandle(h); } } closer{h};
    DWORD tailN = (DWORD)std::min<uint64_t>(fsize, 65557);
    std::vector<unsigned char> t(tailN);
    uint64_t tailOff = fsize - tailN;
    if (!readAt(h, tailOff, t.data(), tailN)) return false;
    long e = -1;
    for (long i = (long)tailN - 22; i >= 0; --i) if (rd32(&t[i]) == 0x06054b50) { e = i; break; }
    if (e < 0) return false;
    const unsigned char* E = &t[e];
    uint64_t disk = rd16(E + 4), cdDisk = rd16(E + 6), n = rd16(E + 10), cdSize = rd32(E + 12), cdOff = rd32(E + 16);
    if (n == 0xFFFF || cdSize == 0xFFFFFFFF || cdOff == 0xFFFFFFFF) {  // ZIP64
        uint64_t eocd = tailOff + e;
        unsigned char L[20], Z[56];
        if (eocd < 20 || !readAt(h, eocd - 20, L, 20) || rd32(L) != 0x07064b50) return false;
        if (!readAt(h, rd64(L + 8), Z, 56) || rd32(Z) != 0x06064b50) return false;
        disk = rd32(Z + 16); cdDisk = rd32(Z + 20); n = rd64(Z + 32); cdSize = rd64(Z + 40); cdOff = rd64(Z + 48);
    }
    if (disk != 0 || cdDisk != 0) return false;  // ZIP en varios trozos
    if (n == 0 || n > 500000 || cdSize < 46 || cdSize > (256ULL << 20) || cdOff + cdSize > fsize) return false;
    std::vector<unsigned char> cd((size_t)cdSize);
    if (!readAt(h, cdOff, cd.data(), (DWORD)cdSize)) return false;
    size_t pos = 0;
    for (uint64_t i = 0; i < n; ++i) {
        if (pos + 46 > cd.size() || rd32(&cd[pos]) != 0x02014b50) return false;
        const unsigned char* c = &cd[pos];
        uint16_t flags = rd16(c + 8), nl = rd16(c + 28), xl = rd16(c + 30), cl = rd16(c + 32);
        uint64_t usz = rd32(c + 24);
        uint32_t extAttr = rd32(c + 38);
        if (pos + 46 + nl + xl + cl > cd.size()) return false;
        std::string raw((const char*)c + 46, nl);
        wstring name;
        const unsigned char* x = c + 46 + nl;
        for (size_t xp = 0; xp + 4 <= xl;) {
            uint16_t id = rd16(x + xp), sz = rd16(x + xp + 2);
            if (xp + 4 + sz > xl) break;
            const unsigned char* d = x + xp + 4;
            if (id == 0x0001 && usz == 0xFFFFFFFF && sz >= 8) usz = rd64(d);
            else if (id == 0x7075 && sz > 5 && d[0] == 1) name = fromUtf8(std::string((const char*)d + 5, sz - 5));
            xp += 4 + sz;
        }
        if (name.empty()) name = (flags & 0x800) ? fromUtf8(raw) : fromCP(raw, CP_OEMCP);
        pos += 46 + nl + xl + cl;
        bool isDir = !name.empty() && (name.back() == L'/' || name.back() == L'\\');
        if (!isDir && (extAttr & FILE_ATTRIBUTE_DIRECTORY) && usz == 0) isDir = true;
        if (isDir) continue;
        ArcEntry en;
        if (!cleanRel(name, en.rel)) return false;
        if (en.rel.empty()) continue;
        en.size = usz;
        en.crc = rd32(c + 16), en.conCrc = true;
        out.push_back(en);
    }
    return true;
}
// Ejecuta un programa sin ventana, con la salida a un archivo temporal y tiempo máximo
static bool runToFile(const wstring& cmd, std::string& out, DWORD timeoutMs, DWORD& code) {
    wchar_t tdir[MAX_PATH + 1], tfile[MAX_PATH + 1];
    if (!GetTempPathW(MAX_PATH, tdir) || !GetTempFileNameW(tdir, L"opz", 0, tfile)) return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE fo = CreateFileW(tfile, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    bool ok = false;
    if (fo != INVALID_HANDLE_VALUE && nul != INVALID_HANDLE_VALUE) {
        STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = nul; si.hStdOutput = fo; si.hStdError = nul;
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> b(cmd.begin(), cmd.end()); b.push_back(0);
        if (CreateProcessW(nullptr, b.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            DWORD w = WAIT_TIMEOUT;
            for (DWORD waited = 0; waited < timeoutMs && !g_work.stop; waited += 200)
                if ((w = WaitForSingleObject(pi.hProcess, 200)) == WAIT_OBJECT_0) break;
            if (w != WAIT_OBJECT_0) { TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 3000); }
            else { GetExitCodeProcess(pi.hProcess, &code); ok = true; }
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        }
    }
    if (fo != INVALID_HANDLE_VALUE) CloseHandle(fo);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (ok) {
        HANDLE fi = CreateFileW(tfile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (fi != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(fi, &sz) && sz.QuadPart > 0 && sz.QuadPart < (64LL << 20)) {
                out.resize((size_t)sz.QuadPart);
                DWORD rd = 0;
                if (!ReadFile(fi, &out[0], (DWORD)sz.QuadPart, &rd, nullptr) || rd != (DWORD)sz.QuadPart) ok = false;
            } else ok = false;
            CloseHandle(fi);
        } else ok = false;
    }
    DeleteFileW(tfile);
    return ok;
}
// RAR, 7z y TAR: se listan con el tar.exe de Windows (libarchive). Cualquier duda = no se propone.
static bool tarList(const wstring& path, std::vector<ArcEntry>& out) {
    wstring tar = join(P.windir, L"System32\\tar.exe");
    if (!exists(tar)) return false;
    std::string raw; DWORD code = 1;
    if (!runToFile(L"\"" + tar + L"\" -tvf \"" + path + L"\"", raw, 60000, code) || code != 0) return false;
    wstring txt = fromCP(raw, CP_ACP);
    size_t a = 0;
    while (a < txt.size()) {
        size_t b = txt.find(L'\n', a);
        if (b == wstring::npos) b = txt.size();
        wstring line = txt.substr(a, b - a);
        a = b + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty()) continue;
        // modo enlaces usuario grupo tamaño mes día hora/año nombre
        WVec tok; size_t p = 0;
        for (int k = 0; k < 8; ++k) {
            while (p < line.size() && line[p] == L' ') ++p;
            size_t q = line.find(L' ', p);
            if (q == wstring::npos) return false;
            tok.push_back(line.substr(p, q - p));
            p = q;
        }
        if (p + 1 >= line.size()) return false;
        wstring name = line.substr(p + 1);
        wchar_t m = tok[0].empty() ? 0 : tok[0][0];
        if (m == L'd') continue;
        if (m != L'-' || contains(name, L" link to ") || contains(name, L" -> ")) return false;  // enlaces: no se trata
        if (tok[4].empty() || !std::all_of(tok[4].begin(), tok[4].end(), [](wchar_t c) { return iswdigit(c) != 0; })) return false;
        ArcEntry en;
        if (!cleanRel(name, en.rel)) return false;
        if (en.rel.empty()) continue;
        en.size = _wcstoui64(tok[4].c_str(), nullptr, 10);
        out.push_back(en);
    }
    return !out.empty();
}
static uint32_t crcDe(const wstring& p) {
    static uint32_t T[256];
    static bool hecha = false;
    if (!hecha) {
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; T[i] = c; }
        hecha = true;
    }
    HANDLE h = CreateFileW(lp(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 0xFFFFFFFFu;
    std::vector<unsigned char> b(1 << 20);
    uint32_t c = 0xFFFFFFFFu;
    DWORD n = 0;
    while (!g_work.stop && ReadFile(h, b.data(), (DWORD)b.size(), &n, nullptr) && n) for (DWORD i = 0; i < n; ++i) c = T[(c ^ b[i]) & 255] ^ (c >> 8);
    CloseHandle(h);
    return ~c;
}
// ¿Están todos los archivos en base\ (quitando 'strip' caracteres de la ruta relativa) con el mismo tamaño?
static bool verifyIn(const wstring& base, const std::vector<ArcEntry>& es, size_t strip, const wstring& arcNorm, uint64_t& bytes) {
    bytes = 0;
    if (es.empty() || !isDirPath(base)) return false;
    for (auto& e : es) {
        if (e.rel.size() <= strip) return false;
        wstring f = join(base, e.rel.substr(strip));
        uint64_t sz, mt; DWORD at;
        if (!fileInfo(f, sz, mt, at) || (at & FILE_ATTRIBUTE_DIRECTORY) || sz != e.size) return false;
        if (norm(f) == arcNorm) return false;
        bytes += sz;
    }
    return true;
}
static wstring stripCopyNum(wstring s) {  // "carpeta (2)" -> "carpeta"
    s = trim(s);
    if (s.size() > 3 && s.back() == L')') {
        size_t k = s.rfind(L'(');
        if (k != wstring::npos && k + 1 < s.size() - 1 &&
            std::all_of(s.begin() + k + 1, s.end() - 1, [](wchar_t c) { return iswdigit(c) != 0; })) s = trim(s.substr(0, k));
    }
    return s;
}
static bool findExtraction(const ArcCand& a, const std::vector<ArcEntry>& es, std::map<wstring, WVec>& subCache,
                           wstring& base, size_t& strip, uint64_t& bytes) {
    wstring par = parentOf(a.path), an = norm(a.path);
    // Carpeta raíz común dentro del comprimido (para "extraer aquí" con la carpeta ya quitada)
    size_t top = 0;
    {
        size_t k = es[0].rel.find(L'\\');
        if (k != wstring::npos) {
            wstring t = lower(es[0].rel.substr(0, k + 1));
            bool all = true;
            for (auto& e : es) if (e.rel.size() <= t.size() || lower(e.rel.substr(0, t.size())) != t) { all = false; break; }
            if (all) top = t.size();
        }
    }
    WVec names = {a.stem};
    wstring s2 = stripCopyNum(a.stem);
    if (!s2.empty() && lower(s2) != lower(a.stem)) names.push_back(s2);
    WVec cands;
    for (auto& n : names) cands.push_back(join(par, n));
    if (!subCache.count(par)) listDir(par, subCache[par], true);
    for (auto& d : subCache[par]) cands.push_back(d);
    cands.push_back(par);  // "extraer aquí"
    for (auto& kf : {P.desktop, P.documents, P.downloads, P.profile})
        for (auto& n : names) { wstring d = join(kf, n); if (isDirPath(d)) cands.push_back(d); }
    std::set<wstring> seen;
    const ArcEntry& probe = es[0];
    for (auto& c : cands) {
        if (g_work.stop) return false;
        if (!seen.insert(norm(c)).second) continue;
        bool isPar = norm(c) == norm(par);
        for (size_t st : {size_t(0), top}) {
            if (st && isPar) continue;
            if (probe.rel.size() <= st) continue;
            uint64_t sz, mt; DWORD at;  // comprobación rápida con el primer archivo
            if (!fileInfo(join(c, probe.rel.substr(st)), sz, mt, at) || sz != probe.size) continue;
            if (verifyIn(c, es, st, an, bytes)) { base = c; strip = st; return true; }
            if (!top) break;
        }
    }
    return false;
}
void scanArchives(Category& c, std::vector<ArcCand>& v, std::set<wstring>& found) {
    { std::lock_guard<std::mutex> l(g_arcMx); g_arcProof.clear(); }
    std::sort(v.begin(), v.end(), [](const ArcCand& x, const ArcCand& y) { return x.size > y.size; });
    std::map<wstring, WVec> subCache;
    ULONGLONG t0 = GetTickCount64();
    int external = 0;
    for (auto& a : v) {
        if (g_work.stop) return;
        tick(a.path);
        wstring par = parentOf(a.path), le = extOf(a.path);
        if (le == L".rar" && exists(join(par, a.stem + L".r00"))) continue;  // RAR multivolumen antiguo
        if (le == L".zip" && exists(join(par, a.stem + L".z01"))) continue;  // ZIP en varios trozos
        std::vector<ArcEntry> es;
        bool ok;
        if (a.type == ARC_ZIP) ok = zipList(a.path, a.size, es);
        else {
            if (external >= 400 || GetTickCount64() - t0 > 240000) continue;
            ++external;
            ok = tarList(a.path, es);
        }
        if (!ok || es.empty()) continue;
        wstring base; size_t strip = 0; uint64_t bytes = 0;
        if (!findExtraction(a, es, subCache, base, strip, bytes)) continue;
        Item* it = addPathItem(c, a.path, L"Sus " + cuantos(es.size(), L"archivo ya está en ", L"archivos ya están en ") + base, Modo::PERSONAL);
        if (!it) continue;
        it->keepDir = base;
        std::lock_guard<std::mutex> l(g_arcMx);
        g_arcProof[norm(a.path)] = ArcProof{base, strip, std::move(es)};
        found.insert(norm(a.path));
    }
}
bool archiveStillExtracted(const wstring& arc, wstring& base) {
    std::lock_guard<std::mutex> l(g_arcMx);
    auto f = g_arcProof.find(norm(arc));
    if (f == g_arcProof.end()) return false;
    base = f->second.base;
    uint64_t b = 0;
    if (!verifyIn(f->second.base, f->second.es, f->second.strip, norm(arc), b)) return false;
    // El mismo nombre y tamaño no bastan: alguien puede haber editado la copia extraida
    for (auto& e : f->second.es) if (e.conCrc && (g_work.stop || crcDe(join(f->second.base, e.rel.substr(f->second.strip))) != e.crc)) return false;
    return true;
}

}  // namespace opt
