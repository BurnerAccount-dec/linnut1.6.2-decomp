#include "engine/png_decoder.h"
#include "engine/apk_extract.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX      // windows.h would otherwise turn std::min / std::max into macros (MSVC error C2589)
#endif
#include <windows.h>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#else
#include <dlfcn.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ab {
namespace {

// ---- inflate (RFC 1951), the slow simple way: bit by bit canonical Huffman decoding
struct BitReader {
    const uint8_t* p;
    size_t size, pos = 0;
    uint32_t bits = 0;
    int count = 0;
    bool error = false;
    int Bit() {
        if (count == 0) {
            if (pos >= size) { error = true; return 0; }
            bits = p[pos++];
            count = 8;
        }
        int b = bits & 1;
        bits >>= 1;
        count--;
        return b;
    }
    uint32_t Bits(int n) {            // least significant bit first
        uint32_t v = 0;
        for (int i = 0; i < n; i++) v |= (uint32_t)Bit() << i;
        return v;
    }
};

struct Huffman {
    uint16_t counts[16];
    uint16_t symbols[320];
    void Build(const uint8_t* lengths, int n) {
        std::memset(counts, 0, sizeof counts);
        for (int i = 0; i < n; i++) counts[lengths[i]]++;
        counts[0] = 0;
        uint16_t offsets[16];
        offsets[1] = 0;
        for (int i = 1; i < 15; i++) offsets[i + 1] = offsets[i] + counts[i];
        for (int i = 0; i < n; i++)
            if (lengths[i]) symbols[offsets[lengths[i]]++] = (uint16_t)i;
    }
    int Decode(BitReader& br) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; len++) {
            code |= br.Bit();
            int count = counts[len];
            if (code - count < first) return symbols[index + (code - first)];
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
            if (br.error) return -1;
        }
        return -1;
    }
};

const uint16_t kLenBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
const uint16_t kLenExtra[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
const uint16_t kDistBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
const uint16_t kDistExtra[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

bool InflateBlock(BitReader& br, std::vector<uint8_t>& out, const Huffman& lit, const Huffman& dist) {
    for (;;) {
        int sym = lit.Decode(br);
        if (sym < 0 || br.error) return false;
        if (sym < 256) {
            out.push_back((uint8_t)sym);
        } else if (sym == 256) {
            return true;
        } else {
            sym -= 257;
            if (sym >= 29) return false;
            int len = kLenBase[sym] + (int)br.Bits(kLenExtra[sym]);
            int ds = dist.Decode(br);
            if (ds < 0 || ds >= 30) return false;
            size_t d = kDistBase[ds] + br.Bits(kDistExtra[ds]);
            if (d > out.size()) return false;
            size_t from = out.size() - d;
            for (int i = 0; i < len; i++) out.push_back(out[from + i]);
        }
    }
}

bool InflateRaw(const uint8_t* data, size_t size, std::vector<uint8_t>& out) {
    BitReader br{data, size};
    int last;
    do {
        last = br.Bit();
        int type = (int)br.Bits(2);
        if (br.error) return false;
        if (type == 0) {
            br.count = 0;                                   // stored block: skip to a byte boundary
            if (br.pos + 4 > size) return false;
            unsigned len = data[br.pos] | (data[br.pos + 1] << 8);
            br.pos += 4;
            if (br.pos + len > size) return false;
            out.insert(out.end(), data + br.pos, data + br.pos + len);
            br.pos += len;
        } else if (type == 1) {
            uint8_t l[288];
            for (int i = 0; i < 144; i++) l[i] = 8;
            for (int i = 144; i < 256; i++) l[i] = 9;
            for (int i = 256; i < 280; i++) l[i] = 7;
            for (int i = 280; i < 288; i++) l[i] = 8;
            Huffman lit, dist;
            lit.Build(l, 288);
            uint8_t d[30];
            for (int i = 0; i < 30; i++) d[i] = 5;
            dist.Build(d, 30);
            if (!InflateBlock(br, out, lit, dist)) return false;
        } else if (type == 2) {
            int nlen = (int)br.Bits(5) + 257, ndist = (int)br.Bits(5) + 1, ncode = (int)br.Bits(4) + 4;
            static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            uint8_t lengths[320] = {0};
            for (int i = 0; i < ncode; i++) lengths[order[i]] = (uint8_t)br.Bits(3);
            Huffman codeLen;
            codeLen.Build(lengths, 19);
            uint8_t all[320] = {0};
            int idx = 0;
            while (idx < nlen + ndist) {
                int sym = codeLen.Decode(br);
                if (sym < 0) return false;
                if (sym < 16) {
                    all[idx++] = (uint8_t)sym;
                } else {
                    int rep, val = 0;
                    if (sym == 16) { if (idx == 0) return false; val = all[idx - 1]; rep = 3 + (int)br.Bits(2); }
                    else if (sym == 17) rep = 3 + (int)br.Bits(3);
                    else rep = 11 + (int)br.Bits(7);
                    if (idx + rep > nlen + ndist) return false;
                    while (rep--) all[idx++] = (uint8_t)val;
                }
            }
            Huffman lit, dist;
            lit.Build(all, nlen);
            dist.Build(all + nlen, ndist);
            if (!InflateBlock(br, out, lit, dist)) return false;
        } else {
            return false;
        }
    } while (!last);
    return true;
}

uint32_t Be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

int Paeth(int a, int b, int c) {
    int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}

}  // namespace

bool Inflate(const uint8_t* data, size_t size, std::vector<uint8_t>& out) { return InflateRaw(data, size, out); }

bool DecodePng(const std::vector<uint8_t>& f, Image& out, std::string* error) {
    auto fail = [&](const char* m) { if (error) *error = m; return false; };
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (f.size() < 33 || std::memcmp(f.data(), sig, 8) != 0) return fail("not a PNG file");
    int width = 0, height = 0, depth = 0, colorType = 0, interlace = 0;
    std::vector<uint8_t> idat, palette, trns;
    size_t pos = 8;
    while (pos + 12 <= f.size()) {
        uint32_t len = Be32(&f[pos]);
        const uint8_t* type = &f[pos + 4];
        const uint8_t* data = &f[pos + 8];
        if (pos + 12 + len > f.size()) return fail("chunk runs past the end");
        if (!std::memcmp(type, "IHDR", 4)) {
            width = (int)Be32(data); height = (int)Be32(data + 4);
            depth = data[8]; colorType = data[9]; interlace = data[12];
        } else if (!std::memcmp(type, "PLTE", 4)) {
            palette.assign(data, data + len);
        } else if (!std::memcmp(type, "tRNS", 4)) {
            trns.assign(data, data + len);
        } else if (!std::memcmp(type, "IDAT", 4)) {
            idat.insert(idat.end(), data, data + len);
        } else if (!std::memcmp(type, "IEND", 4)) {
            break;
        }
        pos += 12 + len;
    }
    if (width <= 0 || height <= 0) return fail("no IHDR");
    if (depth != 8) return fail("only 8-bit PNG files are supported");
    if (interlace != 0) return fail("interlaced PNG files are not supported");
    int channels;
    switch (colorType) {
        case 0: channels = 1; break;
        case 2: channels = 3; break;
        case 3: channels = 1; break;
        case 4: channels = 2; break;
        case 6: channels = 4; break;
        default: return fail("unknown colour type");
    }
    if (idat.size() < 6) return fail("no image data");
    std::vector<uint8_t> raw;
    raw.reserve((size_t)(width * channels + 1) * height);
    if (!InflateRaw(idat.data() + 2, idat.size() - 2, raw)) return fail("bad compressed data");   // 2 bytes of zlib header
    size_t stride = (size_t)width * channels;
    if (raw.size() < (stride + 1) * height) return fail("image data too short");

    // undo the row filters in place
    std::vector<uint8_t> pix(stride * height);
    for (int y = 0; y < height; y++) {
        int filter = raw[y * (stride + 1)];
        const uint8_t* src = &raw[y * (stride + 1) + 1];
        uint8_t* dst = &pix[y * stride];
        const uint8_t* up = y ? &pix[(y - 1) * stride] : nullptr;
        for (size_t i = 0; i < stride; i++) {
            int a = i >= (size_t)channels ? dst[i - channels] : 0;
            int b = up ? up[i] : 0;
            int c = (up && i >= (size_t)channels) ? up[i - channels] : 0;
            int v = src[i];
            switch (filter) {
                case 0: break;
                case 1: v += a; break;
                case 2: v += b; break;
                case 3: v += (a + b) / 2; break;
                case 4: v += Paeth(a, b, c); break;
                default: return fail("bad row filter");
            }
            dst[i] = (uint8_t)v;
        }
    }

    out.width = width;
    out.height = height;
    out.rgba.assign((size_t)width * height * 4, 255);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const uint8_t* s = &pix[y * stride + (size_t)x * channels];
            uint8_t* d = &out.rgba[((size_t)y * width + x) * 4];
            switch (colorType) {
                case 0: d[0] = d[1] = d[2] = s[0]; break;
                case 2: d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; break;
                case 3: {
                    size_t i = s[0];
                    if (i * 3 + 2 >= palette.size()) return fail("palette index out of range");
                    d[0] = palette[i * 3]; d[1] = palette[i * 3 + 1]; d[2] = palette[i * 3 + 2];
                    d[3] = i < trns.size() ? trns[i] : 255;
                    break;
                }
                case 4: d[0] = d[1] = d[2] = s[0]; d[3] = s[1]; break;
                case 6: d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; break;
            }
        }
    }
    return true;
}

// PVRTC 4 bits per pixel (iPhone builds, format 0x19; 0x18 is the 2 bit variant, not read). The blocks of 4x4 pixels sit in Morton order;
// every block holds two colours (A and B) and 2 bit weights per pixel; the colours of the neighbouring blocks are blended across the block.
bool DecodePvrtc4(const std::vector<uint8_t>& file, uint32_t width, uint32_t height, Image& out, std::string* error, size_t dataAt = 52) {
    const uint32_t bw = std::max<uint32_t>(2, width / 4), bh = std::max<uint32_t>(2, height / 4);
    if ((bw & (bw - 1)) || (bh & (bh - 1)) || file.size() < dataAt + (size_t)bw * bh * 8) { if (error) *error = ".pvr: PVRTC texture is not a power of two or truncated"; return false; }
    auto word = [&](uint32_t bx, uint32_t by) -> const uint8_t* {
        uint32_t minD = (std::min)(bw, bh), idx = 0, dst = 1;
        for (uint32_t src = 1; src < minD; src <<= 1) { if (by & src) idx |= dst; dst <<= 1; if (bx & src) idx |= dst; dst <<= 1; }
        idx += ((std::max)(bx, by) / minD) * minD * minD;
        return &file[dataAt + (size_t)idx * 8];
    };
    struct Col { int r, g, b, a; };
    auto colors = [&](const uint8_t* w, Col& A, Col& B) {
        uint32_t c = (uint32_t)w[4] | (uint32_t)w[5] << 8 | (uint32_t)w[6] << 16 | (uint32_t)w[7] << 24;
        auto e5 = [](int v) { return (v << 3) | (v >> 2); };
        auto e4 = [](int v) { return v * 17; };
        auto e3 = [](int v) { return (v << 5) | (v << 2) | (v >> 1); };
        uint32_t lo = c & 0xFFFF, hi = c >> 16;
        if (lo & 0x8000) { A = {e5((lo >> 10) & 31), e5((lo >> 5) & 31), e5(((lo >> 1) & 15) << 1 | ((lo >> 4) & 1)), 255}; }
        else A = {e4((lo >> 8) & 15), e4((lo >> 4) & 15), e3((lo >> 1) & 7), e3((lo >> 12) & 7)};
        if (hi & 0x8000) { B = {e5((hi >> 10) & 31), e5((hi >> 5) & 31), e5(hi & 31), 255}; }
        else B = {e4((hi >> 8) & 15), e4((hi >> 4) & 15), e4(hi & 15), e3((hi >> 12) & 7)};
    };
    out.width = (int)width; out.height = (int)height;
    out.rgba.assign((size_t)width * height * 4, 255);
    for (uint32_t by = 0; by < bh; by++) for (uint32_t bx = 0; bx < bw; bx++) {
        const uint8_t* w = word(bx, by);
        const uint32_t mod = (uint32_t)w[0] | (uint32_t)w[1] << 8 | (uint32_t)w[2] << 16 | (uint32_t)w[3] << 24;
        const bool mode1 = (mod & 1) != 0;
        for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
            // the four blocks around this pixel (the colours sit two pixels in from the block's corner)
            const int ox = x < 2 ? -1 : 0, oy = y < 2 ? -1 : 0;
            const int fx = (x + 2) & 3, fy = (y + 2) & 3;
            Col A[4], B[4];
            for (int k = 0; k < 4; k++) colors(word((bx + ox + (k & 1) + bw) % bw, (by + oy + (k >> 1) + bh) % bh), A[k], B[k]);
            auto blend = [&](Col* c) {
                Col r;
                int wt[4] = {(4 - fx) * (4 - fy), fx * (4 - fy), (4 - fx) * fy, fx * fy};
                r.r = r.g = r.b = r.a = 0;
                for (int k = 0; k < 4; k++) { r.r += c[k].r * wt[k]; r.g += c[k].g * wt[k]; r.b += c[k].b * wt[k]; r.a += c[k].a * wt[k]; }
                r.r /= 16; r.g /= 16; r.b /= 16; r.a /= 16;
                return r;
            };
            Col a = blend(A), b = blend(B);
            const int m = (mod >> ((y * 4 + x) * 2)) & 3;
            static const int w0[4] = {0, 3, 5, 8}, w1[4] = {0, 4, 4, 8};
            const int wt = mode1 ? w1[m] : w0[m];
            uint8_t* d = &out.rgba[((size_t)(by * 4 + y) * width + bx * 4 + x) * 4];
            d[0] = (uint8_t)((a.r * (8 - wt) + b.r * wt) / 8); d[1] = (uint8_t)((a.g * (8 - wt) + b.g * wt) / 8);
            d[2] = (uint8_t)((a.b * (8 - wt) + b.b * wt) / 8); d[3] = (uint8_t)((a.a * (8 - wt) + b.a * wt) / 8);
        }
    }
    return true;
}

// ETC1 pixels (4x4 blocks of 8 bytes) starting at file[dataAt]: Android builds (v2 .pvr format 0x36 and v3 format 6)
static bool DecodeEtc1At(const std::vector<uint8_t>& file, size_t dataAt, uint32_t width, uint32_t height, Image& out, std::string* error) {      // ETC1 (Android builds): 4x4 blocks of 8 bytes, 4 bits per pixel, opaque; only the first (largest) level is read
        const size_t bw = (width + 3) / 4, bh = (height + 3) / 4;
        if (file.size() < dataAt + bw * bh * 8) { if (error) *error = "truncated .pvr"; return false; }
        static const int mod[8][4] = {{2, 8, -2, -8}, {5, 17, -5, -17}, {9, 29, -9, -29}, {13, 42, -13, -42}, {18, 60, -18, -60}, {24, 80, -24, -80}, {33, 106, -33, -106}, {47, 183, -47, -183}};
        auto clamp = [](int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); };
        out.width = (int)width; out.height = (int)height;
        out.rgba.assign((size_t)width * height * 4, 255);
        for (size_t by = 0; by < bh; by++) for (size_t bx = 0; bx < bw; bx++) {
            const uint8_t* b = &file[dataAt + (by * bw + bx) * 8];
            const bool diff = (b[3] & 2) != 0, flip = (b[3] & 1) != 0;
            int c[2][3];
            if (diff) {
                for (int k = 0; k < 3; k++) {
                    int base = b[k] >> 3, d = b[k] & 7; if (d > 3) d -= 8;
                    int c2 = base + d;
                    c[0][k] = (base << 3) | (base >> 2); c[1][k] = ((c2 & 31) << 3) | ((c2 & 31) >> 2);
                }
            } else {
                for (int k = 0; k < 3; k++) { c[0][k] = (b[k] >> 4) * 17; c[1][k] = (b[k] & 15) * 17; }
            }
            const int table[2] = {(b[3] >> 5) & 7, (b[3] >> 2) & 7};
            const uint32_t bits = (uint32_t)b[4] << 24 | (uint32_t)b[5] << 16 | (uint32_t)b[6] << 8 | b[7];
            for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
                size_t px = bx * 4 + x, py = by * 4 + y;
                if (px >= width || py >= height) continue;
                const int sub = flip ? (y >= 2) : (x >= 2);
                const int k = x * 4 + y;
                const int idx = (((bits >> (k + 16)) & 1) << 1) | ((bits >> k) & 1);
                const int m = mod[table[sub]][idx];
                uint8_t* d = &out.rgba[(py * width + px) * 4];
                d[0] = clamp(c[sub][0] + m); d[1] = clamp(c[sub][1] + m); d[2] = clamp(c[sub][2] + m); d[3] = 255;
            }
        }
        return true;
    }

// PowerVR v3 files ("PVR\3", 3.3.0 Android): the pixel format is 8 bytes (a channel name letter and its bit count for each of four channels, or a compressed
// format number); only the first mip level is read. ETC1 (6) and the plain 565, 4444 and 8888 layouts are decoded.
static bool DecodePvr3(const std::vector<uint8_t>& file, Image& out, std::string* error) {
    auto u32 = [&](size_t at) { return (uint32_t)file[at] | (uint32_t)file[at + 1] << 8 | (uint32_t)file[at + 2] << 16 | (uint32_t)file[at + 3] << 24; };
    if (file.size() < 52) { if (error) *error = "truncated .pvr"; return false; }
    const uint32_t height = u32(24), width = u32(28), meta = u32(48);
    const size_t at = 52 + meta;
    if (width == 0 || height == 0 || width > 8192 || height > 8192) { if (error) *error = "bad .pvr size"; return false; }
    if (file[12] == 0 && file[13] == 0 && file[14] == 0 && file[15] == 0) {          // compressed: the format number is in the first four bytes
        if (u32(8) == 6) return DecodeEtc1At(file, at, width, height, out, error);
        if (u32(8) == 2 || u32(8) == 3) return DecodePvrtc4(file, width, height, out, error, at);   // v3.1: PVRTC 4 bits per pixel, RGB (2) and RGBA (3): Rio HD 2.0.0
        if (error) *error = ".pvr: compressed format " + std::to_string(u32(8)) + " is not supported";
        return false;
    }
    const uint8_t r = file[12], g = file[13], b = file[14], a = file[15];
    const size_t bytes = (r + g + b + a) / 8;
    const bool alphaOnly = file[8] == 'a' && file[9] == 0 && r == 8;      // v3.1: one 8 bit alpha channel (Rio HD 2.0.0's shadows and glows): white with that alpha
    if (file.size() < at + (size_t)width * height * bytes) { if (error) *error = "truncated .pvr"; return false; }
    out.width = (int)width; out.height = (int)height;
    out.rgba.assign((size_t)width * height * 4, 255);
    const uint8_t* src = &file[at];
    for (size_t i = 0; i < (size_t)width * height; i++) {
        uint8_t* d = &out.rgba[i * 4];
        if (alphaOnly) { d[3] = src[i]; continue; }
        if (r == 8 && g == 8 && b == 8 && a == 8) { d[0] = src[i * 4]; d[1] = src[i * 4 + 1]; d[2] = src[i * 4 + 2]; d[3] = src[i * 4 + 3]; }
        else if (r == 8 && g == 8 && b == 8 && a == 0) { d[0] = src[i * 3]; d[1] = src[i * 3 + 1]; d[2] = src[i * 3 + 2]; }
        else if (r == 4 && g == 4 && b == 4 && a == 4) {
            uint16_t v = (uint16_t)(src[i * 2] | src[i * 2 + 1] << 8);
            d[0] = (uint8_t)(((v >> 12) & 15) * 17); d[1] = (uint8_t)(((v >> 8) & 15) * 17); d[2] = (uint8_t)(((v >> 4) & 15) * 17); d[3] = (uint8_t)((v & 15) * 17);
        } else if (r == 5 && g == 6 && b == 5) {
            uint16_t v = (uint16_t)(src[i * 2] | src[i * 2 + 1] << 8);
            d[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31); d[1] = (uint8_t)(((v >> 5) & 63) * 255 / 63); d[2] = (uint8_t)((v & 31) * 255 / 31);
        } else if (r == 5 && g == 5 && b == 5 && a == 1) {
            uint16_t v = (uint16_t)(src[i * 2] | src[i * 2 + 1] << 8);
            d[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31); d[1] = (uint8_t)(((v >> 6) & 31) * 255 / 31); d[2] = (uint8_t)(((v >> 1) & 31) * 255 / 31); d[3] = (uint8_t)((v & 1) * 255);
        } else { if (error) *error = ".pvr: this channel layout is not supported"; return false; }
    }
    return true;
}

// 2.0.0 keeps some textures (all its fonts) as PowerVR v2 files: a 52 byte header, then the pixels. Only
// the plain 16 and 32 bit formats are read (4444, 5551, 565, 8888), top row first, not twiddled.
bool DecodePvr(const std::vector<uint8_t>& file, Image& out, std::string* error) {
    if (file.size() > 4 && file[0] == 'P' && file[1] == 'V' && file[2] == 'R' && file[3] == 3) return DecodePvr3(file, out, error);
    auto u32 = [&](size_t at) { return (uint32_t)file[at] | (uint32_t)file[at + 1] << 8 | (uint32_t)file[at + 2] << 16 | (uint32_t)file[at + 3] << 24; };
    uint32_t height = u32(4), width = u32(8), flags = u32(16), format = flags & 0xFF;
    if (width == 0 || height == 0 || width > 8192 || height > 8192) { if (error) *error = "bad .pvr size"; return false; }
    if (format == 0x19) return DecodePvrtc4(file, width, height, out, error);
    if (flags & 0x200) { if (error) *error = ".pvr: twiddled textures are not supported"; return false; }
    if (format == 0x36) return DecodeEtc1At(file, 52, width, height, out, error);   // ETC1 (Android builds)
    size_t bytesPerPixel = format == 0x12 ? 4 : 2;
    if (format != 0x10 && format != 0x11 && format != 0x12 && format != 0x13) {
        if (error) *error = ".pvr: pixel format " + std::to_string(format) + " is not supported (only 4444, 5551, 8888 and 565)";
        return false;
    }
    if (file.size() < 52 + (size_t)width * height * bytesPerPixel) { if (error) *error = "truncated .pvr"; return false; }
    out.width = (int)width;
    out.height = (int)height;
    out.rgba.assign((size_t)width * height * 4, 255);
    const uint8_t* src = &file[52];
    for (size_t i = 0; i < (size_t)width * height; i++) {
        uint8_t* d = &out.rgba[i * 4];
        if (format == 0x12) { d[0] = src[i * 4]; d[1] = src[i * 4 + 1]; d[2] = src[i * 4 + 2]; d[3] = src[i * 4 + 3]; continue; }
        unsigned v = src[i * 2] | (src[i * 2 + 1] << 8);
        if (format == 0x10) {                         // RGBA 4444
            d[0] = (uint8_t)(((v >> 12) & 15) * 17); d[1] = (uint8_t)(((v >> 8) & 15) * 17);
            d[2] = (uint8_t)(((v >> 4) & 15) * 17);  d[3] = (uint8_t)((v & 15) * 17);
        } else if (format == 0x11) {                  // RGBA 5551
            d[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31); d[1] = (uint8_t)(((v >> 6) & 31) * 255 / 31);
            d[2] = (uint8_t)(((v >> 1) & 31) * 255 / 31);  d[3] = (v & 1) ? 255 : 0;
        } else {                                      // RGB 565
            d[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31); d[1] = (uint8_t)(((v >> 5) & 63) * 255 / 63);
            d[2] = (uint8_t)((v & 31) * 255 / 31);
        }
    }
    return true;
}

// v3.1: WebP pictures (Rio HD 2.0.0 keeps a third of its sheets as .webp). Windows decodes them with its own WebP codec (WIC, part of
// Windows 10 and 11 through "WebP Image Extensions"); elsewhere the system's libwebp is used when it is there.
bool DecodeWebp(const std::vector<uint8_t>& file, Image& out, std::string* error) {
#ifdef _WIN32
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICBitmapSource* rgba = nullptr;
    bool ok = false;
    UINT w = 0, h = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(file.data()), (DWORD)file.size())) &&
        SUCCEEDED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) &&
        SUCCEEDED(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, frame, &rgba)) &&
        SUCCEEDED(rgba->GetSize(&w, &h))) {
        out.width = (int)w; out.height = (int)h;
        out.rgba.resize((size_t)w * h * 4);
        ok = SUCCEEDED(rgba->CopyPixels(nullptr, w * 4, (UINT)out.rgba.size(), out.rgba.data()));
    }
    if (rgba) rgba->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    if (!ok && error) *error = "cannot decode a WebP picture: install \"WebP Image Extensions\" from the Microsoft Store";
    return ok;
#else
    typedef uint8_t* (*DecodeFn)(const uint8_t*, size_t, int*, int*);
    static void* lib = dlopen("libwebp.so.7", RTLD_NOW);
    if (!lib) lib = dlopen("libwebp.so", RTLD_NOW);
    DecodeFn decode = lib ? (DecodeFn)dlsym(lib, "WebPDecodeRGBA") : nullptr;
    int w = 0, h = 0;
    uint8_t* px = decode ? decode(file.data(), file.size(), &w, &h) : nullptr;
    if (!px) { if (error) *error = "cannot decode a WebP picture (no libwebp)"; return false; }
    out.width = w; out.height = h;
    out.rgba.assign(px, px + (size_t)w * h * 4);
    typedef void (*FreeFn)(void*);
    FreeFn freeFn = (FreeFn)dlsym(lib, "WebPFree");
    if (freeFn) freeFn(px); else std::free(px);
    return true;
#endif
}

// v3.1: JPEG pictures (Seasons 4.1.0's splash sheets): stb_image (public domain, third_party/stb), its JPEG decoder only
}  // namespace ab
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"
namespace ab {
bool DecodeJpeg(const std::vector<uint8_t>& file, Image& out, std::string* error) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &n, 4);
    if (!px) { if (error) *error = std::string("cannot decode a JPEG picture: ") + stbi_failure_reason(); return false; }
    out.width = w; out.height = h;
    out.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

bool LoadPngFile(const std::string& path, Image& out, std::string* error) {
    FILE* f = fopen(path.c_str(), "rb");
    std::vector<uint8_t> bytes;
    if (!f) {   // (4.9.2) the Android builds keep some textures zipped (NAME.pvr.zip): the file inside is read, nothing is unpacked to disk
        if (!ReadFirstZipEntry(path + ".zip", bytes)) { if (error) *error = "cannot open " + path; return false; }
    } else {
        uint8_t buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
    }
    if (bytes.size() > 52 && std::memcmp(&bytes[44], "PVR!", 4) == 0) return DecodePvr(bytes, out, error);
    if (bytes.size() > 52 && bytes[0] == 'P' && bytes[1] == 'V' && bytes[2] == 'R' && bytes[3] == 3) return DecodePvr(bytes, out, error);      // PowerVR v3 (3.3.0 Android)
    if (bytes.size() > 12 && std::memcmp(&bytes[0], "RIFF", 4) == 0 && std::memcmp(&bytes[8], "WEBP", 4) == 0) return DecodeWebp(bytes, out, error);
    if (bytes.size() > 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) return DecodeJpeg(bytes, out, error);
    return DecodePng(bytes, out, error);
}


// An uncompressed PNG (stored deflate blocks): big files, but no compressor is needed. For looking at frames.
bool WritePngFile(const char* path, int width_, int height_, const uint8_t* pixels) {
    // an uncompressed PNG: stored deflate blocks, so no compressor is needed
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    auto be32 = [](uint8_t* p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (uint8_t)v; };
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
        made = true;
    }
    auto crc = [&](const uint8_t* d, size_t n, uint32_t c) {
        c ^= 0xffffffffu;
        for (size_t i = 0; i < n; i++) c = table[(c ^ d[i]) & 0xff] ^ (c >> 8);
        return c ^ 0xffffffffu;
    };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        uint8_t len[4];
        be32(len, (uint32_t)data.size());
        fwrite(len, 1, 4, f);
        std::vector<uint8_t> body(type, type + 4);
        body.insert(body.end(), data.begin(), data.end());
        fwrite(body.data(), 1, body.size(), f);
        uint8_t c[4];
        be32(c, crc(body.data(), body.size(), 0));
        fwrite(c, 1, 4, f);
    };
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr(13);
    be32(&ihdr[0], width_); be32(&ihdr[4], height_);
    ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    chunk("IHDR", ihdr);
    std::vector<uint8_t> raw;
    for (int y = 0; y < height_; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), pixels + (size_t)y * width_ * 4, pixels + (size_t)(y + 1) * width_ * 4);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    size_t pos = 0;
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    while (pos < raw.size()) {
        size_t n = std::min<size_t>(65535, raw.size() - pos);
        z.push_back(pos + n == raw.size() ? 1 : 0);
        z.push_back(n & 0xff); z.push_back(n >> 8); z.push_back(~n & 0xff); z.push_back((~n >> 8) & 0xff);
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    uint8_t ad[4];
    be32(ad, (b << 16) | a);
    z.insert(z.end(), ad, ad + 4);
    chunk("IDAT", z);
    chunk("IEND", {});
    fclose(f);
    return true;
}

}  // namespace ab
