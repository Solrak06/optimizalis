// Base.hpp - Lo comun del motor: textos, archivos, recorridos y los tipos que ve la interfaz.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#ifndef FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
#define FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS 0x00400000
#endif
#ifndef FILE_ATTRIBUTE_RECALL_ON_OPEN
#define FILE_ATTRIBUTE_RECALL_ON_OPEN 0x00040000
#endif

namespace opt {
using std::wstring;
typedef std::vector<wstring> WVec;

// Que se va a borrar decide con que regla se mira (Guarda) y adonde va (Borrado):
//   CACHE     solo dentro de las caches conocidas            -> se borra
//   PROYECTO  carpetas que se rehacen solas, comprobadas     -> se borran
//   PERSONAL  archivos de la persona, uno a uno              -> a la Papelera
//   RESTOS    lo que dejo un programa que ya no esta         -> a la Papelera
enum class Modo { CACHE, PROYECTO, PERSONAL, RESTOS };
enum class Kind { Path, RegKey, RegValue, RecycleBin, Task };

struct Item {
    Kind kind = Kind::Path;
    Modo modo = Modo::CACHE;
    wstring path, note, blocked;
    bool isDir = false, selected = false, done = false;
    bool strong = false;  // en la busqueda de restos: pertenece al programa con seguridad
    std::uint64_t size = 0, fecha = 0;
    std::uint64_t keptFiles = 0, keptBytes = 0;  // lo que contiene y no se borra nunca
    wstring keepDir;   // comprimido ya extraido: la carpeta con su contenido
    wstring original;  // duplicado: el que se queda (se vuelve a comparar byte a byte antes de borrar)
    int dias = 0;      // papelera: solo lo que lleva mas de estos dias
    HKEY hive = nullptr;
    REGSAM view = 0;
    wstring subkey, valueName;
};
enum Level { LV_SAFE = 0, LV_REVIEW = 1, LV_PERSONAL = 2 };
struct Category {
    std::string id, icono;
    wstring name, desc;
    int level = LV_SAFE;
    std::vector<Item> items;
    std::uint64_t total() const { std::uint64_t t = 0; for (auto& i : items) if (i.blocked.empty()) t += i.size; return t; }
    std::size_t count() const { std::size_t c = 0; for (auto& i : items) if (i.blocked.empty()) ++c; return c; }
    std::uint64_t elegido() const { std::uint64_t t = 0; for (auto& i : items) if (i.selected && i.blocked.empty()) t += i.size; return t; }
    std::size_t elegidos() const { std::size_t c = 0; for (auto& i : items) if (i.selected && i.blocked.empty()) ++c; return c; }
};
struct Settings {
    std::uint64_t largeMB = 500, dupMinMB = 1;
    int downloadDays = 60, leftoverDays = 60, binDays = 30;
};
struct StepInfo { wstring name; int status = 0; std::uint64_t count = 0, size = 0; };  // 0 pendiente, 1 en curso, 2 hecho
struct WorkState {
    std::atomic<bool> stop{false};
    std::atomic<std::uint64_t> count{0};
    std::atomic<std::size_t> delIndex{0}, delTotal{0};
    std::mutex m;
    wstring current;
    std::vector<StepInfo> steps;
};
struct DelResult {
    std::uint64_t freed = 0, ok = 0, fail = 0, pending = 0, kept = 0, keptBytes = 0;
    std::uint64_t papelera = 0, enPapelera = 0;  // lo que se puede recuperar: bytes y elementos
    std::vector<std::pair<wstring, wstring>> errs;
    void err(const wstring& p, const wstring& m) { if (errs.size() < 500) errs.push_back({p, m}); }
};
struct Uninst {
    wstring name, publisher, location, uninstall, sub, key, icon, version, fecha;
    std::uint64_t bytes = 0;
    HKEY hive = nullptr;
    REGSAM view = 0;
    bool sysComp = false;
};
struct DriveInfo { wstring root, nombre; std::uint64_t total = 0, freeB = 0; };
struct Paths {
    wstring windir, sysdrive, profile, appdata, local, roaming, localLow, programData, pf, pf86, temp, desktop, documents, downloads,
        pictures, music, videos, onedrive, users, publicDir, exePath, exeDir, smUser, smAll;
    wstring datos;  // ajustes, historial y copias
    WVec unidades;  // vacio: las del ordenador
};

extern Paths P;
extern Settings g_set;
extern WorkState g_work;
extern bool g_admin;

void rutasDelEquipo();  // rellena P; una prueba pone las suyas

// ---------------------------------------------------------------- textos
std::string toUtf8(const wstring& w);
wstring fromUtf8(const std::string& s);
wstring lower(wstring s);
wstring upper(wstring s);
wstring trim(const wstring& s);
bool startsWith(const wstring& s, const wstring& p);
bool endsWith(const wstring& s, const wstring& p);
bool contains(const wstring& s, const wstring& p);
wstring alnum(const wstring& s);
WVec words(const wstring& s);
wstring fmtSize(std::uint64_t b);
wstring fmtNum(std::uint64_t n);
wstring num(std::uint64_t n);
wstring shorten(const wstring& s, std::size_t n);
wstring cuantos(std::uint64_t n, const wchar_t* uno, const wchar_t* varios);  // «1 archivo», «2.300 archivos»

// -------------------------------------------------------------- archivos
wstring lp(const wstring& p);  // con \\?\ delante: rutas largas
wstring join(const wstring& a, const wstring& b);
wstring parentOf(const wstring& p);
wstring nameOf(const wstring& p);
wstring extOf(const wstring& p);  // «.zip»; en minusculas
DWORD attrsOf(const wstring& p);
bool exists(const wstring& p);
bool isDirPath(const wstring& p);
wstring norm(wstring p);
bool inside(const wstring& n, const wstring& root);  // los dos ya con norm()
bool insideStrict(const wstring& n, const wstring& root);
std::uint64_t ftToU(const FILETIME& f);
std::uint64_t nowFT();
int daysSince(std::uint64_t ft);
wstring fmtDate(std::uint64_t ft);
std::uint64_t fdSize(const WIN32_FIND_DATAW& fd);
bool cloudOnly(DWORD a);
bool isDots(const wchar_t* n);
bool fileInfo(const wstring& p, std::uint64_t& size, std::uint64_t& mtime, DWORD& attrs);
wstring expandEnv(const wstring& s);
wstring errMsg(DWORD e);
void listDir(const wstring& dir, WVec& out, bool dirsOnly = false);
bool hasGlob(const wstring& dir, const wchar_t* pattern);
WVec fixedDrives();
wstring stripSlash(wstring p);
wstring longName(const wstring& p);
wstring rutaReal(const wstring& p);  // adonde lleva de verdad, sin nombres cortos ni enlaces por el camino
// Mientras exista, rutaReal() recuerda adonde lleva cada carpeta. Solo para analizar: al borrar se mira siempre de nuevo
bool enTemporales(const wstring& p);  // el Temp de la persona o el de Windows
constexpr int DIAS_TEMPORAL = 3;       // lo mas nuevo puede ser de algo a medias
struct RecordarRutas {
    RecordarRutas();
    ~RecordarRutas();
};
// Abrir un archivo puede costar milisegundos (el antivirus lo mira): lo que son miles va repartido
void enParalelo(std::size_t n, const std::function<void(std::size_t)>& haz);

void tick(const wstring& where);
typedef std::function<bool(const wstring&, const WIN32_FIND_DATAW&, int)> WalkFn;
void walk(const wstring& dir, const WalkFn& fn, int depth = 0);  // nunca sigue enlaces
struct SizeInfo { std::uint64_t bytes = 0, files = 0, newest = 0, keptFiles = 0, keptBytes = 0; bool hasExe = false; };
void measure(const wstring& p, SizeInfo& si, Modo m);
void medirArchivo(const wstring& p, std::uint64_t bytes, std::uint64_t fecha, DWORD atributos, SizeInfo& si, Modo m);  // sin abrirlo

// Lo que no se borra nunca, este donde este: videos, audios, fotos, contraseñas, correo y discos virtuales
bool intocable(const wstring& path, Modo m);
bool isMediaFile(const wstring& path);
bool esImagen(const wstring& path);
}  // namespace opt
