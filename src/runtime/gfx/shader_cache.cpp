#include "runtime/gfx/shader_cache.h"

#include <unistd.h>

#include <vector>

namespace recomp::gfx {

namespace {
struct Header {
  uint32_t kind, size;
  uint64_t sum;
};
constexpr uint32_t kMaxRecord = 16u << 20;
}  // namespace

ShaderCacheFile::~ShaderCacheFile() {
  if (f_) std::fclose(f_);
}

bool ShaderCacheFile::Open(const std::string& path,
                           const std::function<void(uint32_t, std::string_view)>& record) {
  const uint32_t want[2] = {kMagic, kVersion};
  long good = 0;
  if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
    uint32_t got[2] = {};
    if (std::fread(got, sizeof got, 1, f) == 1 && got[0] == want[0] && got[1] == want[1]) {
      good = std::ftell(f);
      Header h;
      std::vector<char> data;
      while (std::fread(&h, sizeof h, 1, f) == 1 && h.size <= kMaxRecord) {
        data.resize(h.size);
        if (h.size && std::fread(data.data(), h.size, 1, f) != 1) break;
        const std::string_view v(data.data(), data.size());
        if (Fnv1a(v) != h.sum) break;
        record(h.kind, v);
        good = std::ftell(f);
      }
    }
    std::fclose(f);
  }
  if (good && truncate(path.c_str(), good) != 0) return false;
  f_ = std::fopen(path.c_str(), good ? "ab" : "wb");
  if (!f_) return false;
  if (!good) std::fwrite(want, sizeof want, 1, f_);
  std::fflush(f_);
  return true;
}

void ShaderCacheFile::Append(uint32_t kind, std::string_view data) {
  if (!f_ || data.size() > kMaxRecord) return;
  // One write per record: the process often ends without closing the file.
  const Header h{kind, uint32_t(data.size()), Fnv1a(data)};
  std::string out(reinterpret_cast<const char*>(&h), sizeof h);
  out.append(data);
  std::fwrite(out.data(), out.size(), 1, f_);
  std::fflush(f_);
}

}  // namespace recomp::gfx
