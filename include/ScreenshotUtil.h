#ifndef SCREENSHOT_UTIL_H
#define SCREENSHOT_UTIL_H

#include <glad/glad.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace ScreenshotUtil {

inline uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (-(int32_t)(crc & 1u)));
        }
    }
    return ~crc;
}

inline uint32_t adler32(const uint8_t* data, size_t len) {
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < len; ++i) {
        s1 = (s1 + data[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    return (s2 << 16) | s1;
}

inline void writeBE32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back((v >> 24) & 0xFF);
    out.push_back((v >> 16) & 0xFF);
    out.push_back((v >> 8) & 0xFF);
    out.push_back(v & 0xFF);
}

inline void appendChunk(std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& payload) {
    writeBE32(out, static_cast<uint32_t>(payload.size()));
    size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), payload.begin(), payload.end());
    uint32_t c = crc32(out.data() + start, 4 + payload.size());
    writeBE32(out, c);
}

// Pure-C++ zero-dependency valid PNG writer (using uncompressed DEFLATE stored blocks)
inline bool saveFramebufferPNG(const std::string& filepath, int width, int height) {
    if (width <= 0 || height <= 0) return false;

    std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // Build raw scanlines (top-to-bottom, filter byte 0 per row)
    size_t rowBytes = static_cast<size_t>(width) * 3;
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(height) * (rowBytes + 1));
    for (int y = height - 1; y >= 0; --y) {
        raw.push_back(0); // filter type None
        const uint8_t* rowPtr = pixels.data() + static_cast<size_t>(y) * rowBytes;
        raw.insert(raw.end(), rowPtr, rowPtr + rowBytes);
    }

    // Wrap raw scanlines in valid zlib stream with stored DEFLATE blocks (max 65535 bytes/block)
    std::vector<uint8_t> zlibData;
    zlibData.reserve(raw.size() + 64);
    zlibData.push_back(0x78); // CMF: deflate, 32K window
    zlibData.push_back(0x01); // FLG: no dict, check bits

    size_t pos = 0;
    while (pos < raw.size()) {
        size_t chunkLen = raw.size() - pos;
        if (chunkLen > 65535) chunkLen = 65535;
        bool isFinal = (pos + chunkLen >= raw.size());
        zlibData.push_back(isFinal ? 0x01 : 0x00);
        uint16_t len16 = static_cast<uint16_t>(chunkLen);
        uint16_t nlen16 = static_cast<uint16_t>(~len16);
        zlibData.push_back(len16 & 0xFF);
        zlibData.push_back((len16 >> 8) & 0xFF);
        zlibData.push_back(nlen16 & 0xFF);
        zlibData.push_back((nlen16 >> 8) & 0xFF);
        zlibData.insert(zlibData.end(), raw.begin() + pos, raw.begin() + pos + chunkLen);
        pos += chunkLen;
    }
    writeBE32(zlibData, adler32(raw.data(), raw.size()));

    std::vector<uint8_t> png;
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    png.insert(png.end(), sig, sig + 8);

    std::vector<uint8_t> ihdr;
    writeBE32(ihdr, static_cast<uint32_t>(width));
    writeBE32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(2); // color type RGB
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    appendChunk(png, "IHDR", ihdr);
    appendChunk(png, "IDAT", zlibData);
    appendChunk(png, "IEND", {});

    std::ofstream ofs(filepath, std::ios::binary);
    if (!ofs) {
        std::cerr << "Failed to save screenshot: " << filepath << std::endl;
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    std::cout << "[Screenshot] Saved " << filepath << " (" << width << "x" << height << ")" << std::endl;
    return true;
}

} // namespace ScreenshotUtil

#endif
