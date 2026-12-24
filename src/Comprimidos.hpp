// Comprimidos.hpp - ZIP, RAR, 7z y TAR cuyo contenido entero ya esta en una carpeta.
#pragma once

#include "Base.hpp"

#include <set>

namespace opt {
enum ArcType { ARC_NONE = 0, ARC_ZIP, ARC_EXT };
struct ArcCand { wstring path, stem; std::uint64_t size = 0; int type = ARC_NONE; };
int archiveType(const wstring& name, wstring& stem);
void scanArchives(Category& c, std::vector<ArcCand>& v, std::set<wstring>& found);
bool archiveStillExtracted(const wstring& arc, wstring& base);  // justo antes de borrar; en los ZIP, tambien su contenido (CRC)
}  // namespace opt
