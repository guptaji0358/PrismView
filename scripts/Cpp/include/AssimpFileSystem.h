#pragma once

#include <assimp/IOStream.hpp>
#include <assimp/IOSystem.hpp>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace pv {

// Read-only file access for Assimp, limited to the model's folder (and below).
// Model files name other files (materials, meshes, textures), so those names are untrusted.
class FolderStream : public Assimp::IOStream {
public:
    explicit FolderStream(const std::filesystem::path& path) : file_(path, std::ios::binary | std::ios::ate) {
        if (file_) {
            size_ = static_cast<size_t>(file_.tellg());
            file_.seekg(0);
        }
    }
    bool ok() const { return file_.good() || size_ == 0; }
    size_t Read(void* buffer, size_t size, size_t count) override {
        if (size == 0 || count == 0) return 0;
        const size_t left = size_ > pos_ ? size_ - pos_ : 0;
        const size_t items = count < left / size ? count : left / size;
        file_.read(static_cast<char*>(buffer), static_cast<std::streamsize>(items * size));
        pos_ += items * size;
        return items;
    }
    size_t Write(const void*, size_t, size_t) override { return 0; }
    aiReturn Seek(size_t offset, aiOrigin origin) override {
        // Assimp passes negative offsets through size_t, which wraps back correctly here.
        const size_t base = origin == aiOrigin_SET ? 0 : (origin == aiOrigin_CUR ? pos_ : size_);
        const size_t target = base + offset;
        if (target > size_) return aiReturn_FAILURE;
        file_.clear();
        file_.seekg(static_cast<std::streamoff>(target));
        pos_ = target;
        return aiReturn_SUCCESS;
    }
    size_t Tell() const override { return pos_; }
    size_t FileSize() const override { return size_; }
    void Flush() override {}

private:
    std::ifstream file_;
    size_t size_ = 0;
    size_t pos_ = 0;
};

class FolderIOSystem : public Assimp::IOSystem {
public:
    explicit FolderIOSystem(const std::string& modelPathUtf8) {
        std::error_code ec;
        root_ = std::filesystem::weakly_canonical(std::filesystem::u8path(modelPathUtf8).parent_path(), ec);
    }
    bool Exists(const char* file) const override {
        std::error_code ec;
        const std::filesystem::path p = resolve(file);
        return !p.empty() && std::filesystem::is_regular_file(p, ec);
    }
    char getOsSeparator() const override { return '\\'; }
    Assimp::IOStream* Open(const char* file, const char* mode) override {
        if (!mode || std::strchr(mode, 'w') || std::strchr(mode, 'a') || !Exists(file)) return nullptr;
        auto* stream = new FolderStream(resolve(file));
        if (stream->ok()) return stream;
        delete stream;
        return nullptr;
    }
    void Close(Assimp::IOStream* stream) override { delete stream; }

private:
    // Returns an empty path for anything outside the model folder.
    std::filesystem::path resolve(const char* file) const {
        namespace fs = std::filesystem;
        if (!file || !*file) return {};
        std::error_code ec;
        fs::path p = fs::u8path(file);
        if (p.is_relative()) p = root_ / p;
        const fs::path full = fs::weakly_canonical(p, ec);
        if (ec) return {};
        const fs::path relative = full.lexically_relative(root_);
        if (relative.empty() || *relative.begin() == "..") return {};
        return full;
    }

    std::filesystem::path root_;
};

} // namespace pv
