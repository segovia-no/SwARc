// ShaderCacheFile: records come back in order, and a cut-off, damaged or
// foreign file loses only what follows the damage and can be appended to.

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "runtime/gfx/shader_cache.h"

using recomp::gfx::ShaderCacheFile;
using Records = std::vector<std::string>;

static int g_failed = 0;

static void Expect(const char* what, const Records& got, const Records& want) {
  if (got == want) return;
  std::fprintf(stderr, "FAILED %s: %zu records, expected %zu\n", what, got.size(), want.size());
  g_failed = 1;
}

static Records Read(const std::string& path, const Records& append = {}) {
  Records r;
  ShaderCacheFile f;
  if (!f.Open(path, [&](uint32_t kind, std::string_view d) {
        r.push_back(std::to_string(kind) + std::string(d));
      })) {
    std::fprintf(stderr, "FAILED: cannot open %s\n", path.c_str());
    std::exit(1);
  }
  for (const std::string& a : append) f.Append(uint32_t(a[0] - '0'), a.substr(1));
  return r;
}

static void Poke(const std::string& path, long at, char ch) {
  std::FILE* f = std::fopen(path.c_str(), "r+b");
  std::fseek(f, at, SEEK_SET);
  std::fputc(ch, f);
  std::fclose(f);
}

int main() {
  char tmp[] = "/tmp/shader_cache_test.XXXXXX";
  close(mkstemp(tmp));
  const std::string path = tmp;
  const std::string binary = std::string("1a\0b\n", 5);

  Expect("empty file", Read(path, {binary, "2second", "3"}), {});
  Expect("round trip", Read(path, {"1fourth"}), {binary, "2second", "3"});
  Expect("append after reading", Read(path), {binary, "2second", "3", "1fourth"});

  // 8 bytes of file header; each record: 16 of header, then its data.
  const long end = 8 + (16 + 4) + (16 + 6) + 16 + (16 + 6);
  for (long cut = 1; cut < 16 + 6; cut++) {
    if (truncate(path.c_str(), end - cut) != 0) return 1;
    Expect("cut off", Read(path, {"1fourth"}), {binary, "2second", "3"});
  }
  Expect("repaired", Read(path), {binary, "2second", "3", "1fourth"});

  Poke(path, 8 + 20 + 16 + 2, '!');  // in "second"
  Expect("damaged", Read(path, {"1new"}), {binary});
  Expect("after damage", Read(path), {binary, "1new"});

  Poke(path, 4, 99);  // another version
  Expect("other version", Read(path, {"1x"}), {});
  Expect("started over", Read(path), {"1x"});

  std::remove(tmp);
  if (!g_failed) std::puts("ok");
  return g_failed;
}
