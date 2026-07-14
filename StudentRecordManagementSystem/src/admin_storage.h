#pragma once

#include <string>
#include <vector>

struct AdminUser {
    std::string username;
    std::string passwordHash; // simple hash (not cryptographically strong)
};

// Very small persistence for the admin portal.
// Stored as text lines: username|passwordHash
// Uses only basic STL.

namespace admin_storage {

bool load(const std::string& path, std::vector<AdminUser>& out);
bool save(const std::string& path, const std::vector<AdminUser>& users);

// Provided for convenience.
std::string simpleHash(const std::string& s);

} // namespace admin_storage

