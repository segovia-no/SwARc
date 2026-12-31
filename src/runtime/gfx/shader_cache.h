#pragma once
// The file behind SetShaderCachePath: an append-only list of records, each
// checked on reading. What follows a damaged or cut-off record is dropped.
// Keys are hashes of the generated shader source, so a change to the HLSL
// translator or the prelude misses instead of finding stale code; bump
// kVersion when the source stays the same but its translation changes.

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <string_view>

namespace recomp::gfx {

inline uint64_t Fnv1a(std::string_view s, uint64_t h = 0xCBF29CE484222325ull) {
  for (unsigned char ch : s) h = (h ^ ch) * 0x100000001B3ull;
  return h;
}

class ShaderCacheFile {
 public:
  enum Kind : uint32_t { kShader = 1, kPipeline = 2, kLibrary = 3 };

  ~ShaderCacheFile();
  // Calls `record` for every good record, then stays open for Append.
  // Without a usable file, starts an empty one; false if it cannot write.
  bool Open(const std::string& path,
            const std::function<void(uint32_t kind, std::string_view data)>& record);
  void Append(uint32_t kind, std::string_view data);

 private:
  static constexpr uint32_t kMagic = 0x43535253;  // "SRSC"
  static constexpr uint32_t kVersion = 1;
  std::FILE* f_ = nullptr;
};

}  // namespace recomp::gfx
