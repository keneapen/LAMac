#include "kernel/vfs.h"

#include <algorithm>
#include <cctype>

namespace lanoire::kernel {

std::string VirtualFileSystem::normalize_root(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (ch == '\\' || ch == '/') {
            continue;
        }
        out.push_back(static_cast<char>(std::tolower(ch)));
    }
    while (!out.empty() && out.back() == ':') {
        out.pop_back();
    }
    return out;
}

std::string VirtualFileSystem::normalize_rel_path(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_slash = false;
    for (unsigned char ch : raw) {
        char c = static_cast<char>(ch);
        if (c == '\\') {
            c = '/';
        }
        if (c == '/') {
            if (!prev_slash) {
                out.push_back('/');
                prev_slash = true;
            }
        } else {
            out.push_back(c);
            prev_slash = false;
        }
    }
    while (!out.empty() && out.front() == '/') {
        out.erase(out.begin());
    }
    return out;
}

bool VirtualFileSystem::mount(const std::string& guest_root, const std::filesystem::path& host_dir) {
    const std::string key = normalize_root(guest_root);
    if (key.empty() || host_dir.empty()) {
        return false;
    }
    mounts_[key] = host_dir;
    return true;
}

bool VirtualFileSystem::unmount(const std::string& guest_root) {
    const std::string key = normalize_root(guest_root);
    return mounts_.erase(key) > 0u;
}

bool VirtualFileSystem::is_mounted(const std::string& guest_root) const {
    const std::string key = normalize_root(guest_root);
    return mounts_.find(key) != mounts_.end();
}

bool VirtualFileSystem::resolve_path(const std::string& guest_path,
                                     std::filesystem::path& out_host_path) const {
    const auto sep = guest_path.find(':');
    if (sep == std::string::npos) {
        return false;
    }

    const std::string key = normalize_root(guest_path.substr(0, sep));
    const auto it = mounts_.find(key);
    if (it == mounts_.end()) {
        return false;
    }

    std::string remainder = guest_path.substr(sep + 1u);
    if (!remainder.empty() && remainder.front() == ':') {
        remainder.erase(remainder.begin());
    }

    const std::string rel = normalize_rel_path(remainder);
    std::filesystem::path candidate = it->second;
    for (const auto& part : std::filesystem::path(rel)) {
        if (part == "..") {
            return false;
        }
    }
    if (!rel.empty()) {
        candidate /= rel;
    }
    out_host_path = candidate;
    return true;
}

} // namespace lanoire::kernel
