#include "RdbReader.h"
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace {
struct Reader {
    std::vector<unsigned char> bytes;
    std::size_t pos = 0, end = 0;
    void need(std::size_t count) const {
        if (pos > end || count > end-pos) throw std::runtime_error("Truncated Libretro database");
    }
    std::uint64_t number(unsigned count) {
        need(count); std::uint64_t value = 0;
        while (count--) value = (value<<8)|bytes[pos++];
        return value;
    }
    unsigned byte() { return static_cast<unsigned>(number(1)); }
    std::size_t length(unsigned type, bool map = false) {
        if ((type&0xf0) == (map ? 0x80 : 0x90)) return type&15;
        if (type == (map ? 0xde : 0xdc)) return static_cast<std::size_t>(number(2));
        if (type == (map ? 0xdf : 0xdd)) return static_cast<std::size_t>(number(4));
        throw std::runtime_error("Unexpected Libretro database collection");
    }
    std::string string(unsigned type) {
        std::size_t size;
        if ((type&0xe0) == 0xa0) size = type&31;
        else if (type >= 0xd9 && type <= 0xdb) size = static_cast<std::size_t>(number(1u<<(type-0xd9)));
        else if (type >= 0xc4 && type <= 0xc6) size = static_cast<std::size_t>(number(1u<<(type-0xc4)));
        else throw std::runtime_error("Unexpected Libretro database string");
        if (size > 1024*1024) throw std::runtime_error("Oversized Libretro database field");
        need(size);
        std::string result(reinterpret_cast<const char*>(bytes.data()+pos),size); pos += size;
        return result;
    }
    bool isString(unsigned t) const { return (t&0xe0)==0xa0 || (t>=0xd9 && t<=0xdb) || (t>=0xc4 && t<=0xc6); }
    std::uint64_t integer(unsigned type) {
        if (type < 0x80) return type;
        if (type >= 0xcc && type <= 0xcf) return number(1u<<(type-0xcc));
        if (type >= 0xd0 && type <= 0xd3) {
            const unsigned count = 1u<<(type-0xd0);
            const auto value = number(count);
            if (value >> (count*8-1)) return 0;
            return value;
        }
        throw std::runtime_error("Unexpected Libretro database integer");
    }
    void skip(unsigned type, unsigned depth = 0) {
        if (depth > 16) throw std::runtime_error("Excessive database nesting");
        if (isString(type)) { (void)string(type); return; }
        if ((type&0xf0)==0x80 || type==0xde || type==0xdf || (type&0xf0)==0x90 || type==0xdc || type==0xdd) {
            const bool map = (type&0xf0)==0x80 || type==0xde || type==0xdf;
            const auto count = length(type,map);
            if (count > 4096) throw std::runtime_error("Oversized database collection");
            for (std::size_t i = 0; i < count*(map ? 2 : 1); ++i) skip(byte(),depth+1);
        } else if ((type>=0xcc && type<=0xd3)) (void)integer(type);
        else if (type==0xca || type==0xcb) { const auto n = type==0xca ? 4u : 8u; need(n); pos += n; }
        else if (type < 0x80 || type >= 0xe0 || type==0xc0 || type==0xc2 || type==0xc3) return;
        else throw std::runtime_error("Unsupported database field type");
    }
    std::string text(unsigned type) {
        if (isString(type)) return string(type);
        if ((type&0xf0)==0x90 || type==0xdc || type==0xdd) {
            const auto count = length(type);
            if (count > 64) throw std::runtime_error("Oversized metadata array");
            std::string result;
            for (std::size_t i = 0; i < count; ++i) {
                const auto t = byte();
                if (isString(t)) { if (!result.empty()) result += " / "; result += string(t); }
                else skip(t);
            }
            return result;
        }
        skip(type); return {};
    }
};

std::string hashText(const std::string& value)
{
    constexpr char digits[] = "0123456789abcdef";
    if (value.size() == 20) {
        std::string text; text.reserve(40);
        for (unsigned char c : value) { text += digits[c>>4]; text += digits[c&15]; }
        return text;
    }
    if (value.size() != 40) return {};
    std::string text = value;
    for (char& c : text) {
        if (c>='A' && c<='F') c += 'a'-'A';
        if (!((c>='0' && c<='9') || (c>='a' && c<='f'))) return {};
    }
    return text;
}
}

std::vector<LibretroRecord> readLibretroDatabase(const std::filesystem::path& path)
{
    const auto size = std::filesystem::file_size(path);
    if (size < 17 || size > 32*1024*1024) throw std::runtime_error("Invalid Libretro database size");
    Reader r;
    std::ifstream stream(path,std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot read Libretro database");
    r.bytes.assign(std::istreambuf_iterator<char>(stream),{}); r.end = r.bytes.size();
    if (r.bytes.size() != size || std::string(reinterpret_cast<const char*>(r.bytes.data()),8) != std::string("RARCHDB\0",8))
        throw std::runtime_error("Invalid Libretro database header");
    r.pos = 8; const auto metadata = r.number(8);
    if (metadata <= 16 || metadata >= r.end) throw std::runtime_error("Invalid database metadata offset");
    r.end = static_cast<std::size_t>(metadata);
    std::vector<LibretroRecord> records;
    bool terminated = false;
    while (r.pos < r.end) {
        const auto marker = r.byte();
        if (marker == 0xc0) { terminated = true; break; }
        const auto fields = r.length(marker,true);
        if (fields > 256) throw std::runtime_error("Oversized database record");
        LibretroRecord record;
        for (std::size_t i = 0; i < fields; ++i) {
            const auto key = r.string(r.byte()); const auto type = r.byte();
            if (key == "name") record.name = r.text(type);
            else if(key == "rom_name") record.romName = r.text(type);
            else if (key == "developer") record.developer = r.text(type);
            else if (key == "genre") record.genre = r.text(type);
            else if (key == "serial") record.serial = r.text(type);
            else if (key == "region") record.region = r.text(type);
            else if (key == "sha1") record.sha1 = hashText(r.text(type));
            else if (key == "size") record.size = r.integer(type);
            else if (key == "releaseyear") { const auto n = r.integer(type); if (n<=9999) record.year = static_cast<unsigned>(n); }
            else r.skip(type);
        }
        if (!record.name.empty() && (!record.sha1.empty() || !record.serial.empty() || !record.romName.empty())) records.push_back(std::move(record));
    }
    if (!terminated || r.pos != r.end) throw std::runtime_error("Invalid database record terminator");
    return records;
}
