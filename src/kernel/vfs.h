#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace lanoire::kernel {

// Virtual File System interface for multi-disc Xbox 360 mounts (e.g. game:\,
// disc1:\..disc3:\, cache:\, save:\). Concrete disc/STFS/XContent readers
// will attach here once disc dumps are present in game_data/.
class VirtualFileSystem {
public:
    VirtualFileSystem() = default;

    bool mount(const std::string& guest_root, const std::filesystem::path& host_dir);
    bool unmount(const std::string& guest_root);
    bool is_mounted(const std::string& guest_root) const;

    // Resolves a guest path such as "game:\data\case01.str" or
    // "disc2:/movies/intro.bik" against registered mount roots.
    bool resolve_path(const std::string& guest_path, std::filesystem::path& out_host_path) const;

    std::size_t mount_count() const noexcept { return mounts_.size(); }

private:
    static std::string normalize_root(const std::string& raw);
    static std::string normalize_rel_path(const std::string& raw);

    std::unordered_map<std::string, std::filesystem::path> mounts_;
};

} // namespace lanoire::kernel
