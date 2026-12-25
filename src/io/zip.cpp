// Minimal ZIP reader/writer (stored, no compression). Enough for project files.
#include "app.h"

static uint32_t crc32(const std::string& s) {
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : s) {
        c ^= b;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
static void put(std::string& o, uint32_t v, int n) { for (int i = 0; i < n; i++) o += (char)(v >> (8 * i)); }
static uint32_t get(const std::string& s, size_t at, int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; i++) v |= (uint32_t)(unsigned char)s[at + i] << (8 * i);
    return v;
}

bool writeZip(const std::string& path, const std::vector<ZipEntry>& files) {
    std::string out, dir;
    for (auto& f : files) {
        uint32_t offset = (uint32_t)out.size(), crc = crc32(f.data), size = (uint32_t)f.data.size();
        auto common = [&](std::string& o) {          // fields shared by both headers
            put(o, 20, 2); put(o, 0, 2); put(o, 0, 2); put(o, 0, 2); put(o, 0x21, 2);
            put(o, crc, 4); put(o, size, 4); put(o, size, 4); put(o, (uint32_t)f.name.size(), 2); put(o, 0, 2);
        };
        put(out, 0x04034b50, 4); common(out); out += f.name; out += f.data;
        put(dir, 0x02014b50, 4); put(dir, 20, 2); common(dir);
        put(dir, 0, 2); put(dir, 0, 2); put(dir, 0, 2); put(dir, 0, 4); put(dir, offset, 4); dir += f.name;
    }
    uint32_t start = (uint32_t)out.size();
    out += dir;
    put(out, 0x06054b50, 4); put(out, 0, 4); put(out, (uint32_t)files.size(), 2); put(out, (uint32_t)files.size(), 2);
    put(out, (uint32_t)dir.size(), 4); put(out, start, 4); put(out, 0, 2);
    // write to a temp file first, so a failed save never destroys the old project
    std::string tmp = path + ".tmp";
    std::ofstream o(tmp, std::ios::binary);
    o << out; o.close();
    if (!o) return false;
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool readZip(const std::string& path, std::map<std::string, std::string>& files) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string s((std::istreambuf_iterator<char>(in)), {});
    for (size_t at = 0; at + 30 <= s.size() && get(s, at, 4) == 0x04034b50;) {
        size_t size = get(s, at + 18, 4), nameLen = get(s, at + 26, 2), extra = get(s, at + 28, 2);
        size_t data = at + 30 + nameLen + extra;
        if (get(s, at + 8, 2) != 0 || data + size > s.size()) return false;   // compressed or cut off
        std::string body = s.substr(data, size);
        if (crc32(body) != get(s, at + 14, 4)) return false;
        files[s.substr(at + 30, nameLen)] = std::move(body);
        at = data + size;
    }
    return !files.empty();
}
