// Movil.cpp - El QR, el servidor de la red de casa y la ventana que los ensena. Ver Movil.hpp.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include "Movil.hpp"

#include <bcrypt.h>
#include <windowsx.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#include "MovilPagina.hpp"

namespace lis {

js::Valor errorMovil(const std::string& t) {
    js::Valor v = js::Valor::objeto();
    v["error"] = t;
    return v;
}

namespace movil {

// ===================================================================== QR
namespace {
struct Talla {
    int total, control, bloques;  // palabras, de control en cada bloque, bloques (nivel M)
};
const Talla TALLAS[] = {{26, 10, 1}, {44, 16, 1}, {70, 26, 1}, {100, 18, 2}, {134, 24, 2}, {172, 16, 4}};

struct Campo256 {  // GF(256) con 0x11D
    unsigned char e[512], l[256];
    Campo256() {
        int x = 1;
        l[0] = 0;
        for (int i = 0; i < 255; ++i) {
            e[i] = (unsigned char)x;
            l[x] = (unsigned char)i;
            x <<= 1;
            if (x & 256) x ^= 0x11D;
        }
        for (int i = 255; i < 512; ++i) e[i] = e[i - 255];
    }
    unsigned char por(unsigned char a, unsigned char b) const { return a && b ? e[l[a] + l[b]] : 0; }
};

std::vector<unsigned char> control(const std::vector<unsigned char>& d, int n) {
    static const Campo256 f;
    std::vector<unsigned char> g(1, 1);  // el polinomio generador, del grado mayor al menor
    for (int i = 0; i < n; ++i) {
        std::vector<unsigned char> h(g.size() + 1, 0);
        for (std::size_t k = 0; k < g.size(); ++k) h[k] ^= g[k], h[k + 1] ^= f.por(g[k], f.e[i]);
        g = h;
    }
    std::vector<unsigned char> r(d);
    r.resize(d.size() + (std::size_t)n, 0);
    for (std::size_t i = 0; i < d.size(); ++i) {
        const unsigned char c = r[i];
        if (c)
            for (std::size_t k = 0; k < g.size(); ++k) r[i + k] ^= f.por(g[k], c);
    }
    return std::vector<unsigned char>(r.end() - n, r.end());
}

bool mascara(int m, int y, int x) {
    switch (m) {
        case 0: return (y + x) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (y + x) % 3 == 0;
        case 4: return (y / 2 + x / 3) % 2 == 0;
        case 5: return y * x % 2 + y * x % 3 == 0;
        case 6: return (y * x % 2 + y * x % 3) % 2 == 0;
        default: return ((y + x) % 2 + y * x % 3) % 2 == 0;
    }
}

int castigo(const std::vector<std::vector<bool> >& q) {
    const int n = (int)q.size();
    int p = 0, negros = 0;
    for (int giro = 0; giro < 2; ++giro)
        for (int a = 0; a < n; ++a) {
            int igual = 0;
            unsigned ultimos = 0;
            for (int b = 0; b < n; ++b) {
                const bool v = giro ? q[(std::size_t)b][(std::size_t)a] : q[(std::size_t)a][(std::size_t)b];
                const bool antes = b && (giro ? q[(std::size_t)b - 1][(std::size_t)a] : q[(std::size_t)a][(std::size_t)b - 1]);
                igual = b && v == antes ? igual + 1 : 1;
                if (igual == 5) p += 3;
                if (igual > 5) ++p;
                ultimos = (ultimos << 1 | (v ? 1u : 0u)) & 0x7FF;
                if (b >= 10 && (ultimos == 0x5D0 || ultimos == 0x05D)) p += 40;
                if (!giro) negros += v;
            }
        }
    for (std::size_t y = 0; y + 1 < q.size(); ++y)
        for (std::size_t x = 0; x + 1 < q.size(); ++x)
            if (q[y][x] == q[y][x + 1] && q[y][x] == q[y + 1][x] && q[y][x] == q[y + 1][x + 1]) p += 3;
    return p + std::abs(negros * 20 - n * n * 10) / (n * n) * 10;
}
}  // namespace

std::vector<std::vector<bool> > qr(const std::string& t) {
    int v = 0;
    while (v < 6 && (int)t.size() + 2 > TALLAS[v].total - TALLAS[v].control * TALLAS[v].bloques) ++v;
    if (v == 6) return {};
    const Talla& k = TALLAS[v];
    const int nDatos = k.total - k.control * k.bloques;
    // Modo «bytes» (0100), cuantos son en 8 bits, el texto y el relleno
    std::vector<unsigned char> d;
    d.push_back((unsigned char)(0x40 | t.size() >> 4));
    for (std::size_t i = 0; i < t.size(); ++i) d.push_back((unsigned char)((i ? (unsigned char)t[i - 1] : (unsigned char)t.size()) << 4 | (unsigned char)t[i] >> 4));
    d.push_back((unsigned char)((t.empty() ? 0 : (unsigned char)t.back()) << 4));
    for (int i = 0; (int)d.size() < nDatos; ++i) d.push_back(i % 2 ? 0x11 : 0xEC);
    // Los bloques, trenzados: primero los datos y despues el control
    const int por = nDatos / k.bloques;
    std::vector<std::vector<unsigned char> > c;
    for (int b = 0; b < k.bloques; ++b) c.push_back(control(std::vector<unsigned char>(d.begin() + b * por, d.begin() + (b + 1) * por), k.control));
    std::vector<unsigned char> s;
    for (int i = 0; i < por; ++i)
        for (int b = 0; b < k.bloques; ++b) s.push_back(d[(std::size_t)(b * por + i)]);
    for (int i = 0; i < k.control; ++i)
        for (int b = 0; b < k.bloques; ++b) s.push_back(c[(std::size_t)b][(std::size_t)i]);

    const int n = 21 + 4 * v;
    std::vector<std::vector<bool> > q((std::size_t)n, std::vector<bool>((std::size_t)n, false)), fijo = q;
    const auto pon = [&](int y, int x, bool negro) {
        if (y < 0 || x < 0 || y >= n || x >= n) return;
        q[(std::size_t)y][(std::size_t)x] = negro;
        fijo[(std::size_t)y][(std::size_t)x] = true;
    };
    for (int i = 0; i < n; ++i) pon(6, i, i % 2 == 0), pon(i, 6, i % 2 == 0);
    const int esquinas[3][2] = {{3, 3}, {3, n - 4}, {n - 4, 3}};
    for (const auto& e : esquinas)
        for (int y = -4; y <= 4; ++y)
            for (int x = -4; x <= 4; ++x) {
                const int r = std::max(std::abs(y), std::abs(x));
                pon(e[0] + y, e[1] + x, r != 2 && r != 4);
            }
    if (v)
        for (int y = -2; y <= 2; ++y)
            for (int x = -2; x <= 2; ++x) pon(n - 7 + y, n - 7 + x, std::max(std::abs(y), std::abs(x)) != 1);
    const auto formato = [&](int m) {  // nivel M = 00
        int r = m;
        for (int i = 0; i < 10; ++i) r = r << 1 ^ (r >> 9) * 0x537;
        const int bits = (m << 10 | r) ^ 0x5412;
        const auto b = [&](int i) { return (bits >> i & 1) != 0; };
        for (int i = 0; i <= 5; ++i) pon(i, 8, b(i));
        pon(7, 8, b(6)), pon(8, 8, b(7)), pon(8, 7, b(8));
        for (int i = 9; i < 15; ++i) pon(8, 14 - i, b(i));
        for (int i = 0; i < 8; ++i) pon(8, n - 1 - i, b(i));
        for (int i = 8; i < 15; ++i) pon(n - 15 + i, 8, b(i));
        pon(n - 8, 8, true);
    };
    formato(0);
    std::size_t i = 0;
    for (int der = n - 1; der >= 1; der -= 2) {
        if (der == 6) der = 5;
        for (int a = 0; a < n; ++a)
            for (int j = 0; j < 2; ++j) {
                const int x = der - j, y = ((der + 1) & 2) == 0 ? n - 1 - a : a;
                if (fijo[(std::size_t)y][(std::size_t)x]) continue;
                if (i < s.size() * 8) q[(std::size_t)y][(std::size_t)x] = (s[i / 8] >> (7 - i % 8) & 1) != 0;
                ++i;
            }
    }
    const auto conMascara = [&](int m) {
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                if (!fijo[(std::size_t)y][(std::size_t)x] && mascara(m, y, x)) q[(std::size_t)y][(std::size_t)x] = !q[(std::size_t)y][(std::size_t)x];
    };
    int mejor = 0, menos = 1 << 30;
    for (int m = 0; m < 8; ++m) {
        conMascara(m), formato(m);
        const int p = castigo(q);
        if (p < menos) menos = p, mejor = m;
        conMascara(m);  // dos veces es ninguna
    }
    conMascara(mejor), formato(mejor);
    return q;
}

// ==================================================================== fotos
bool esJpeg(const std::string& b, int& ancho, int& alto) {
    const auto u = [&](std::size_t i) { return (int)(unsigned char)b[i]; };
    if (b.size() < 128 || u(0) != 0xFF || u(1) != 0xD8) return false;
    for (std::size_t i = 2; i + 9 < b.size();) {
        if (u(i) != 0xFF) return false;
        const int m = u(i + 1);
        if (m == 0xFF) {
            ++i;
            continue;
        }
        if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
            alto = u(i + 5) << 8 | u(i + 6), ancho = u(i + 7) << 8 | u(i + 8);
            return ancho > 0 && alto > 0;
        }
        if (m == 0xDA) return false;
        i += 2 + (std::size_t)(u(i + 2) << 8 | u(i + 3));
    }
    return false;
}

bool escribirArchivo(const std::wstring& ruta, const std::string& b) {
    const HANDLE f = CreateFileW(ruta.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    const bool bien = WriteFile(f, b.data(), (DWORD)b.size(), &n, NULL) && n == b.size();
    CloseHandle(f);
    if (!bien) DeleteFileW(ruta.c_str());  // la acabamos de crear nosotros
    return bien;
}

bool pdfDeFotos(const std::vector<std::string>& fotos, const std::wstring& destino) {
    if (fotos.empty()) return false;
    std::string p = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<std::size_t> donde;
    const auto objeto = [&](const std::string& c) {
        donde.push_back(p.size());
        p += std::to_string(donde.size()) + " 0 obj\n" + c + "\nendobj\n";
    };
    std::string hijos;
    for (std::size_t i = 0; i < fotos.size(); ++i) hijos += std::to_string(3 + i * 3) + " 0 R ";
    objeto("<< /Type /Catalog /Pages 2 0 R >>");
    objeto("<< /Type /Pages /Count " + std::to_string(fotos.size()) + " /Kids [" + hijos + "] >>");
    for (std::size_t i = 0; i < fotos.size(); ++i) {
        int w = 0, h = 0;
        if (!esJpeg(fotos[i], w, h)) return false;
        const int lado = 842, pw = w >= h ? lado : std::max(1, lado * w / h), ph = w >= h ? std::max(1, lado * h / w) : lado;  // el largo, como un A4
        const std::string n = std::to_string(4 + i * 3), c = std::to_string(5 + i * 3), caja = std::to_string(pw) + " 0 0 " + std::to_string(ph);
        objeto("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + std::to_string(pw) + " " + std::to_string(ph) + "] /Resources << /XObject << /F " + n + " 0 R >> >> /Contents " + c + " 0 R >>");
        objeto("<< /Type /XObject /Subtype /Image /Width " + std::to_string(w) + " /Height " + std::to_string(h) + " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length " +
               std::to_string(fotos[i].size()) + " >>\nstream\n" + fotos[i] + "\nendstream");
        const std::string dibujo = "q " + caja + " 0 0 cm /F Do Q";
        objeto("<< /Length " + std::to_string(dibujo.size()) + " >>\nstream\n" + dibujo + "\nendstream");
    }
    const std::size_t tabla = p.size();
    p += "xref\n0 " + std::to_string(donde.size() + 1) + "\n0000000000 65535 f \n";
    for (const std::size_t d : donde) {
        char l[24];
        std::snprintf(l, sizeof(l), "%010u 00000 n \n", (unsigned)d);
        p += l;
    }
    p += "trailer\n<< /Size " + std::to_string(donde.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(tabla) + "\n%%EOF\n";
    return escribirArchivo(destino, p);
}

// ================================================================= servidor
namespace {
const std::size_t TOPE = 24u << 20;          // una foto grande cabe; mas, no
const ULONGLONG SIN_USO = 60ull * 60 * 1000;
const UINT WM_PEDIDO = WM_APP + 1;

struct Encargo {
    Pedido p;
    js::Valor r;
    HANDLE listo = CreateEventW(NULL, TRUE, FALSE, NULL);
    ~Encargo() { CloseHandle(listo); }
};

struct Servidor {
    Estado* s = NULL;
    EnMovil e;
    std::string clave, base, pagina, letra;
    SOCKET oye = INVALID_SOCKET;
    std::atomic<int> vivos{0};
    std::atomic<ULONGLONG> uso{0}, visto{0};
    std::atomic<bool> fin{false};
    HWND buzon = NULL;                       // recibe los pedidos en el hilo de la ventana
};
std::shared_ptr<Servidor> g_v;
HWND g_ventana = NULL;

std::string base64url(const unsigned char* b, int n) {
    static const char L[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string r;
    for (int i = 0; i < n; i += 3) {
        const unsigned x = (unsigned)b[i] << 16 | (i + 1 < n ? b[i + 1] : 0u) << 8 | (i + 2 < n ? b[i + 2] : 0u);
        for (int k = 0; k < 4 && i + k <= n; ++k) r += L[x >> (18 - 6 * k) & 63];
    }
    return r;
}

std::string claveNueva() {
    unsigned char b[18];
    if (BCryptGenRandom(NULL, b, sizeof(b), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return "";
    return base64url(b, sizeof(b));
}

bool igualSinPrisa(const std::string& a, const std::string& b) {  // tarda lo mismo acierte o no
    unsigned d = a.size() != b.size();
    for (std::size_t i = 0; i < b.size(); ++i) d |= (unsigned)(a.size() > i ? a[i] ^ b[i] : 1);
    return d == 0;
}

// La direccion de este ordenador en la red de casa: la del aparato que sale a internet, y solo si es de una red privada
std::string miDireccion() {
    if (GetEnvironmentVariableW(L"LIS_MOVIL_PRUEBA", NULL, 0)) return "127.0.0.1";  // las pruebas no se asoman a la red
    ULONG n = 32768;
    std::vector<unsigned char> b(n);
    ULONG r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, NULL, (IP_ADAPTER_ADDRESSES*)b.data(), &n);
    if (r == ERROR_BUFFER_OVERFLOW) {
        b.resize(n);
        r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, NULL, (IP_ADAPTER_ADDRESSES*)b.data(), &n);
    }
    if (r != NO_ERROR) return "";
    std::string mejor;
    ULONG metrica = 0xFFFFFFFF;
    for (const IP_ADAPTER_ADDRESSES* a = (IP_ADAPTER_ADDRESSES*)b.data(); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || (a->IfType != IF_TYPE_ETHERNET_CSMACD && a->IfType != IF_TYPE_IEEE80211) || !a->FirstGatewayAddress) continue;
        for (const IP_ADAPTER_UNICAST_ADDRESS* u = a->FirstUnicastAddress; u; u = u->Next) {
            const unsigned ip = ntohl(((const sockaddr_in*)u->Address.lpSockaddr)->sin_addr.s_addr);
            const bool privada = ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8;
            if (!privada || a->Ipv4Metric >= metrica) continue;
            metrica = a->Ipv4Metric;
            mejor = std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 255) + "." + std::to_string(ip >> 8 & 255) + "." + std::to_string(ip & 255);
        }
    }
    return mejor;
}

std::string deUrl(const std::string& t) {
    std::string r;
    for (std::size_t i = 0; i < t.size(); ++i)
        if (t[i] == '%' && i + 2 < t.size()) r += (char)std::strtol(t.substr(i + 1, 2).c_str(), NULL, 16), i += 2;
        else r += t[i] == '+' ? ' ' : t[i];
    return r;
}

void mandar(SOCKET c, const char* estado, const std::string& tipo, const std::string& cuerpo, const std::string& mas = "") {
    std::string r = std::string("HTTP/1.1 ") + estado + "\r\nContent-Type: " + tipo + "\r\nContent-Length: " + std::to_string(cuerpo.size()) +
                    "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\n" + mas + "\r\n" + cuerpo;
    for (std::size_t i = 0; i < r.size();) {
        const int n = send(c, r.data() + i, (int)std::min<std::size_t>(r.size() - i, 1 << 16), 0);
        if (n <= 0) return;
        i += (std::size_t)n;
    }
}

std::string cambiar(std::string t, const std::string& a, const std::string& b) {
    for (std::size_t i = 0; (i = t.find(a, i)) != std::string::npos; i += b.size()) t.replace(i, a.size(), b);
    return t;
}

std::string leerTodo(const std::wstring& ruta) {
    std::string r;
    const HANDLE f = CreateFileW(ruta.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return r;
    LARGE_INTEGER n;
    if (GetFileSizeEx(f, &n) && n.QuadPart > 0 && n.QuadPart < (LONGLONG)TOPE) {
        r.resize((std::size_t)n.QuadPart);
        DWORD k = 0;
        if (!ReadFile(f, &r[0], (DWORD)r.size(), &k, NULL) || k != r.size()) r.clear();
    }
    CloseHandle(f);
    return r;
}

void atenderA(const std::shared_ptr<Servidor>& v, SOCKET c) {
    const DWORD espera = 15000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char*)&espera, sizeof(espera));
    setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, (const char*)&espera, sizeof(espera));
    std::string t;
    std::size_t fin = std::string::npos;
    std::vector<char> b(1 << 16);
    while (fin == std::string::npos && t.size() < 16384) {
        const int n = recv(c, b.data(), (int)b.size(), 0);
        if (n <= 0) return;
        t.append(b.data(), (std::size_t)n);
        fin = t.find("\r\n\r\n");
    }
    if (fin == std::string::npos) return mandar(c, "431 Demasiado", "text/plain", "");
    const std::string cabeza = t.substr(0, fin);
    const std::size_t e1 = cabeza.find(' '), e2 = cabeza.find(' ', e1 + 1);
    if (e1 == std::string::npos || e2 == std::string::npos) return mandar(c, "400 Mal", "text/plain", "");
    const std::string metodo = cabeza.substr(0, e1), entera = cabeza.substr(e1 + 1, e2 - e1 - 1);
    std::map<std::string, std::string> con;
    for (std::size_t i = cabeza.find("\r\n"); i != std::string::npos;) {
        const std::size_t f = cabeza.find("\r\n", i + 2);
        const std::string l = cabeza.substr(i + 2, f == std::string::npos ? f : f - i - 2);
        const std::size_t p = l.find(':');
        if (p != std::string::npos) {
            std::string k = l.substr(0, p);
            for (char& x : k) x = (char)std::tolower((unsigned char)x);
            con[k] = l.substr(l.find_first_not_of(' ', p + 1) == std::string::npos ? l.size() : l.find_first_not_of(' ', p + 1));
        }
        i = f;
    }
    if (con["host"] != v->base) return mandar(c, "403 No", "text/plain", "");  // otra web que se hace pasar por esta
    const std::size_t inter = entera.find('?');
    const std::string ruta = entera.substr(0, inter);
    if (metodo == "GET" && ruta == "/") {
        const std::string una = claveNueva();
        return mandar(c, "200 OK", "text/html; charset=utf-8", cambiar(v->pagina, "{{UNA}}", una),
                      "Content-Security-Policy: default-src 'none'; script-src 'nonce-" + una + "'; style-src 'nonce-" + una + "'; img-src blob: data:; font-src 'self'; connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n");
    }
    if (metodo == "GET" && ruta == "/letra" && !v->letra.empty()) return mandar(c, "200 OK", "font/ttf", v->letra);
    if (ruta.compare(0, 5, "/api/") != 0) return mandar(c, "404 No", "text/plain", "");
    if (!igualSinPrisa(con["x-clave"], v->clave)) return mandar(c, "401 Clave", "application/json; charset=utf-8", "{}");
    if (metodo != "POST") return mandar(c, "405 No", "text/plain", "");
    const std::size_t largo = (std::size_t)std::strtoull(con["content-length"].c_str(), NULL, 10);
    if (largo > TOPE) return mandar(c, "413 Grande", "application/json; charset=utf-8", "{\"error\":\"Es demasiado grande.\"}");
    v->uso = v->visto = GetTickCount64();
    const std::shared_ptr<Encargo> q(new Encargo);
    q->p.cuerpo = t.substr(fin + 4);
    while (q->p.cuerpo.size() < largo) {
        const int n = recv(c, b.data(), (int)std::min(b.size(), largo - q->p.cuerpo.size()), 0);
        if (n <= 0) return;
        q->p.cuerpo.append(b.data(), (std::size_t)n);
    }
    q->p.que = ruta.substr(5);
    if (inter != std::string::npos) {
        std::string resto = entera.substr(inter + 1) + "&";
        for (std::size_t i = 0, f; (f = resto.find('&', i)) != std::string::npos; i = f + 1) {
            const std::string uno = resto.substr(i, f - i);
            const std::size_t g = uno.find('=');
            if (g != std::string::npos) q->p.con[deUrl(uno.substr(0, g))] = deUrl(uno.substr(g + 1));
        }
    }
    if (con["content-type"].find("json") != std::string::npos) {
        std::string error;
        if (!js::Valor::parsear(q->p.cuerpo, q->p.datos, error)) return mandar(c, "400 Mal", "application/json; charset=utf-8", "{\"error\":\"No se entiende.\"}");
        q->p.cuerpo.clear();
    }
    const auto enVentana = [&]() {
        if (!PostMessageW(v->buzon, WM_PEDIDO, 0, (LPARAM) new std::shared_ptr<Encargo>(q))) return false;
        return WaitForSingleObject(q->listo, 20000) == WAIT_OBJECT_0;
    };
    if (q->p.que == "imagen" && v->e.imagen) {
        q->p.que = "\nimagen";
        if (!enVentana()) return mandar(c, "503 Ocupado", "text/plain", "");
        const std::string im = leerTodo(gui::aW(q->r.comoCadena()));
        if (im.empty()) return mandar(c, "404 No", "text/plain", "");
        return mandar(c, "200 OK", im[0] == '\x89' ? "image/png" : "image/jpeg", im);
    }
    if (!(v->e.aparte && v->e.aparte(q->p, q->r)) && !enVentana()) q->r = errorMovil("El programa está ocupado en el ordenador. Prueba otra vez.");
    mandar(c, "200 OK", "application/json; charset=utf-8", q->r.volcar(0));
}

LRESULT CALLBACK procBuzon(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_PEDIDO) {
        std::unique_ptr<std::shared_ptr<Encargo> > q((std::shared_ptr<Encargo>*)lp);
        const std::shared_ptr<Servidor> v = g_v;
        Encargo& x = **q;
        if (!v || v->fin) x.r = errorMovil("Se ha apagado en el ordenador.");
        else if (v->s->prog->bloqueado()) x.r = errorMovil("Ahora mismo no se puede: en el ordenador está cerrado con clave o con algo a pantalla completa.");
        else if (x.p.que == "\nimagen") x.r = js::Valor(gui::aUtf8(v->e.imagen(x.p)));
        else x.r = v->e.atender(x.p);
        SetEvent(x.listo);
        return 0;
    }
    if (m == WM_TIMER) {
        if (g_v && GetTickCount64() - g_v->uso > SIN_USO) {
            Estado* s = g_v->s;
            apagar();
            avisar(s, L"El acceso desde el móvil se ha apagado: llevaba una hora sin usarse");
        }
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

std::string recurso(int id) {
    const HRSRC r = id ? FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA) : NULL;
    const HGLOBAL m = r ? LoadResource(NULL, r) : NULL;
    const void* p = m ? LockResource(m) : NULL;
    return p ? std::string((const char*)p, SizeofResource(NULL, r)) : "";
}

bool encender(Estado* s, std::wstring& error) {
    static const bool sockets = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    const std::shared_ptr<Servidor> v(new Servidor);
    v->s = s;
    if (!sockets || !s->prog->enMovil(v->e)) return false;
    const std::string ip = miDireccion();
    if (ip.empty()) {
        error = L"Este ordenador no está en ninguna red de casa\n\nConéctalo a la misma wifi que el móvil, por cable o sin él, y prueba otra vez.";
        return false;
    }
    v->clave = claveNueva();
    v->oye = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in d;
    ZeroMemory(&d, sizeof(d));
    d.sin_family = AF_INET;
    d.sin_addr.s_addr = inet_addr(ip.c_str());  // solo en esa red: ni en las demas ni en internet
    int n = sizeof(d);
    if (v->clave.empty() || v->oye == INVALID_SOCKET || bind(v->oye, (sockaddr*)&d, sizeof(d)) != 0 || listen(v->oye, 16) != 0 || getsockname(v->oye, (sockaddr*)&d, &n) != 0) {
        if (v->oye != INVALID_SOCKET) closesocket(v->oye);
        error = L"No se ha podido abrir la conexión para el móvil\n\nPuede que un antivirus lo impida.";
        return false;
    }
    v->base = ip + ":" + std::to_string(ntohs(d.sin_port));
    v->letra = recurso(v->e.letra);
    js::Valor iconos = js::Valor::objeto();
    for (const char* i : {"check", "x", "plus", "chevron-right", "arrow-left", "wifi-off"}) iconos[i] = trazosDe(i) ? trazosDe(i) : "";
    for (const std::string& i : v->e.iconos) iconos[i] = trazosDe(i.c_str()) ? trazosDe(i.c_str()) : "";
    v->pagina = cambiar(cambiar(cambiar(cambiar(cambiar(PAGINA_MOVIL, "{{JS}}", v->e.js), "{{ICONOS}}", iconos.volcar(0)), "{{NOMBRE}}", gui::aUtf8(s->prog->nombre())), "{{COLOR}}", v->e.color),
                        "{{LETRA}}", v->letra.empty() ? "inherit" : "Propia, inherit");
    static const bool clase = [] {
        WNDCLASSW c;
        ZeroMemory(&c, sizeof(c));
        c.lpfnWndProc = procBuzon;
        c.hInstance = GetModuleHandleW(NULL);
        c.lpszClassName = L"LisMovilBuzon";
        return RegisterClassW(&c) != 0;
    }();
    v->buzon = clase ? CreateWindowExW(0, L"LisMovilBuzon", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL) : NULL;
    if (!v->buzon) return closesocket(v->oye), false;
    v->uso = GetTickCount64();
    SetTimer(v->buzon, 1, 60000, NULL);
    g_v = v;
    const SOCKET oye = v->oye;
    std::thread([v, oye] {
        while (!v->fin) {
            const SOCKET c = accept(oye, NULL, NULL);
            if (c == INVALID_SOCKET) {
                if (v->fin || WSAGetLastError() != WSAECONNRESET) break;
                continue;
            }
            if (v->vivos >= 12) {
                closesocket(c);
                continue;
            }
            ++v->vivos;
            std::thread([v, c] {
                atenderA(v, c);
                shutdown(c, SD_SEND);
                closesocket(c);
                --v->vivos;
            }).detach();
        }
    }).detach();
    return true;
}

// ================================================================== ventana
enum { B_COPIAR = 10, B_APAGAR = 11 };
struct Letras {
    HFONT grande = NULL, texto = NULL, negrita = NULL;
};
Letras g_l;
double g_k = 1;
int P(double x) { return (int)(x * g_k + 0.5); }

std::wstring conectado() {
    if (!g_v) return L"Apagado";
    if (!g_v->visto) return L"Esperando a que lo escanees";
    const ULONGLONG s = (GetTickCount64() - g_v->visto) / 1000;
    return s < 60 ? L"Un móvil conectado" : L"Un móvil lo usó hace " + plural((int)(s / 60), L"minuto", L"minutos");
}

void pintarVentana(HWND w, HDC dc) {
    const gui::Tema& tm = gui::tema();
    RECT c;
    GetClientRect(w, &c);
    rellenar(dc, c, tm.panel);
    const int lado = P(248), m = P(28);
    const RECT caja = rect(m, m, lado, lado);
    redondeado(dc, caja, P(14), RGB(255, 255, 255));
    const auto q = g_v ? qr(direccion()) : std::vector<std::vector<bool> >();
    if (!q.empty()) {
        const int n = (int)q.size(), t = lado / (n + 8), o = (lado - t * n) / 2;  // enteros: nitido, y con su margen
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                if (q[(std::size_t)y][(std::size_t)x]) rellenar(dc, rect(m + o + x * t, m + o + y * t, t, t), RGB(0, 0, 0));
    }
    const int x = m + lado + P(28), an = c.right - x - m;
    int y = m;
    const std::wstring nombre = g_v ? g_v->s->prog->nombre() : L"";
    const auto pone = [&](HFONT f, COLORREF col, const std::wstring& t, int hueco) {
        const int h = altoTexto(dc, f, t, an);
        texto(dc, f, col, t, rect(x, y, an, h + P(2)));
        y += h + P(hueco);
    };
    pone(g_l.grande, tm.texto, nombre + L" en el móvil", 6);
    if (g_v) pone(g_l.texto, tm.textoSuave, g_v->e.para, 18);
    pone(g_l.texto, tm.texto, L"1. Conecta el móvil a la misma wifi que este ordenador.", 6);
    pone(g_l.texto, tm.texto, L"2. Apunta al código con la cámara y toca el enlace.", 18);
    pone(g_l.negrita, g_v && g_v->visto ? tm.acento : tm.textoSuave, conectado(), 4);
    y = m + lado + P(20);
    const std::wstring pie = L"Si no se abre: cuando Windows pregunte, permite las redes privadas; en la wifi de la universidad no suele funcionar. "
                             L"El código es como una llave: no lo enseñes en una wifi que no sea tuya. Se apaga al cerrar el programa.";
    texto(dc, g_l.texto, tm.textoSuave, pie, rect(m, y, c.right - 2 * m, P(80)));
}

LRESULT CALLBACK procVentana(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            RECT c;
            GetClientRect(w, &c);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP b = lienzo(dc, c.right, c.bottom);
            HGDIOBJ antes = SelectObject(mem, b);
            pintarVentana(w, mem);
            BitBlt(dc, 0, 0, c.right, c.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, antes);
            DeleteObject(b);
            DeleteDC(mem);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
            const gui::Tema& tm = gui::tema();
            wchar_t t[64];
            GetWindowTextW(d->hwndItem, t, 64);
            const bool foco = (d->itemState & ODS_FOCUS) != 0, abajo = (d->itemState & ODS_SELECTED) != 0;
            rellenar(d->hDC, d->rcItem, tm.panel);
            RECT r = d->rcItem;
            redondeado(d->hDC, r, P(8), mezcla(tm.panelAlt, tm.texto, abajo ? 0.16 : 0.06), foco ? tm.acento : tm.borde, foco ? 2 : 1);
            texto(d->hDC, g_l.negrita, tm.texto, t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == B_COPIAR && g_v) {
                const std::wstring t = gui::aW(direccion());
                if (OpenClipboard(w)) {
                    EmptyClipboard();
                    const HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t));
                    if (g) {
                        std::memcpy(GlobalLock(g), t.c_str(), (t.size() + 1) * sizeof(wchar_t));
                        GlobalUnlock(g);
                        if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
                    }
                    CloseClipboard();
                    SetWindowTextW((HWND)lp, L"Copiado");
                }
            } else if (LOWORD(wp) == B_APAGAR) {
                Estado* s = g_v ? g_v->s : NULL;
                apagar();
                if (s) avisar(s, L"Apagado: el móvil ya no puede entrar");
            } else if (LOWORD(wp) == IDCANCEL) {
                DestroyWindow(w);
            }
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) DestroyWindow(w);
            return 0;
        case WM_TIMER: InvalidateRect(w, NULL, FALSE); return 0;
        case WM_CLOSE: DestroyWindow(w); return 0;
        case WM_DESTROY:
            for (HFONT f : {g_l.grande, g_l.texto, g_l.negrita}) DeleteObject(f);
            g_l = Letras();
            g_ventana = NULL;
            return 0;
        default: return DefWindowProcW(w, m, wp, lp);
    }
}
WNDPROC g_botonDeSerie = NULL;
LRESULT CALLBACK procBoton(HWND w, UINT m, WPARAM wp, LPARAM lp) {  // Escape cierra y Tab pasa al otro, sin bucle propio
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) return PostMessageW(GetParent(w), WM_CLOSE, 0, 0), 0;
    if (m == WM_KEYDOWN && wp == VK_TAB) return SetFocus(GetNextDlgTabItem(GetParent(w), w, FALSE)), 0;
    if (m == WM_KEYDOWN && wp == VK_RETURN) return SendMessageW(w, BM_CLICK, 0, 0), 0;
    return CallWindowProcW(g_botonDeSerie, w, m, wp, lp);
}
}  // namespace

bool encendido() { return g_v != NULL; }
std::string direccion() { return g_v ? "http://" + g_v->base + "/#" + g_v->clave : ""; }

void apagar() {
    if (g_ventana) DestroyWindow(g_ventana);
    if (!g_v) return;
    const std::shared_ptr<Servidor> v = g_v;
    g_v.reset();
    v->fin = true;
    closesocket(v->oye);
    DestroyWindow(v->buzon);
    if (v->s->ventana) InvalidateRect(v->s->ventana, NULL, FALSE);
}

void abrir(Estado* s) {
    std::wstring error;
    if (!g_v && !encender(s, error)) {
        if (!error.empty()) pregunta(s, error, L"Entendido", L"");
        return;
    }
    wchar_t donde[MAX_PATH];
    const DWORD largo = GetEnvironmentVariableW(L"LIS_MOVIL_PRUEBA", donde, MAX_PATH);
    if (largo && largo < MAX_PATH) escribirArchivo(donde, direccion());  // las pruebas leen aqui la direccion
    InvalidateRect(s->ventana, NULL, FALSE);
    if (g_ventana) return (void)SetForegroundWindow(g_ventana);
    static const bool clase = [] {
        WNDCLASSW c;
        ZeroMemory(&c, sizeof(c));
        c.lpfnWndProc = procVentana;
        c.hInstance = GetModuleHandleW(NULL);
        c.hCursor = LoadCursorW(NULL, IDC_ARROW);
        c.lpszClassName = L"LisMovil";
        return RegisterClassW(&c) != 0;
    }();
    if (!clase) return;
    g_k = s->factor;
    const wchar_t* cara = L"Segoe UI";
    const auto letra = [&](int alto, int peso) { return CreateFontW(-P(alto), 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, cara); };
    g_l = {letra(22, FW_SEMIBOLD), letra(14, FW_NORMAL), letra(14, FW_SEMIBOLD)};
    RECT r = {0, 0, P(640), P(28 + 248 + 20 + 74 + 40 + 24)}, p;
    AdjustWindowRectEx(&r, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    GetWindowRect(s->ventana, &p);
    const int w = r.right - r.left, h = r.bottom - r.top;
    g_ventana = CreateWindowExW(WS_EX_DLGMODALFRAME, L"LisMovil", (std::wstring(s->prog->nombre()) + L" en el móvil").c_str(), WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                                (p.left + p.right - w) / 2, (p.top + p.bottom - h) / 2, w, h, s->ventana, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_ventana) return;
    gui::barraDeTituloOscura(g_ventana);
    RECT c;
    GetClientRect(g_ventana, &c);
    const auto botonDe = [&](const wchar_t* t, int id, int x) {
        const HWND b = CreateWindowExW(0, L"BUTTON", t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, x, c.bottom - P(40 + 20), P(150), P(38), g_ventana, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
        g_botonDeSerie = (WNDPROC)SetWindowLongPtrW(b, GWLP_WNDPROC, (LONG_PTR)procBoton);
        return b;
    };
    const HWND uno = botonDe(L"Copiar el enlace", B_COPIAR, P(28));
    botonDe(L"Apagar", B_APAGAR, P(28 + 150 + 10));
    SetTimer(g_ventana, 1, 1000, NULL);
    if (IsWindowVisible(s->ventana)) ShowWindow(g_ventana, SW_SHOW), SetFocus(uno);  // en las capturas de prueba no sale
}

}  // namespace movil
}  // namespace lis
