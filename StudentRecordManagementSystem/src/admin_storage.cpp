#include "admin_storage.h"

#include <fstream>
#include <sstream>

namespace admin_storage {

std::string simpleHash(const std::string& s) {
    // Minimal deterministic hash for demo purposes.
    // Not cryptographically secure; for viva demo only.
    unsigned long long h = 1469598103934665603ULL; // FNV offset basis
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL; // FNV prime
    }
    std::ostringstream oss;
    oss << h;
    return oss.str();
}

bool load(const std::string& path, std::vector<AdminUser>& out) {
    std::ifstream in(path);
    if (!in) return false;
    out.clear();

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::size_t sep = line.find('|');
        if (sep == std::string::npos) continue;

        AdminUser u;
        u.username = line.substr(0, sep);
        u.passwordHash = line.substr(sep + 1);
        out.push_back(u);
    }
    return true;
}

bool save(const std::string& path, const std::vector<AdminUser>& users) {
    std::ofstream out(path);
    if (!out) return false;

    for (const auto& u : users) {
        out << u.username << '|' << u.passwordHash << '\n';
    }
    return true;
}

} // namespace admin_storage

