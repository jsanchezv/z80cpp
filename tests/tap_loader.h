#pragma once

#include "benchmark_shared.h"
#include <array>
#include <cstdint>
#include <fstream>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace z80_tap {

inline bool readBlock(std::istream& input, std::vector<uint8_t>& block) {
    std::array<uint8_t, 2> lengthBytes{};
    input.read(reinterpret_cast<char*>(lengthBytes.data()), static_cast<std::streamsize>(lengthBytes.size()));
    const auto lengthBytesRead = input.gcount();
    if (lengthBytesRead == 0 && input.eof()) {
        return false;
    }
    if (lengthBytesRead != static_cast<std::streamsize>(lengthBytes.size())) {
        throw std::runtime_error("Truncated TAP block length");
    }

    const size_t length = static_cast<size_t>(lengthBytes[0]) | (static_cast<size_t>(lengthBytes[1]) << 8);
    block.resize(length);
    if (length != 0) {
        input.read(reinterpret_cast<char*>(block.data()), static_cast<std::streamsize>(length));
        if (input.gcount() != static_cast<std::streamsize>(length)) {
            throw std::runtime_error("Truncated TAP block data");
        }
    }
    return true;
}

inline uint16_t readLittleEndianWord(const std::vector<uint8_t>& bytes, size_t offset) {
    return static_cast<uint16_t>(bytes.at(offset) | (static_cast<uint16_t>(bytes.at(offset + 1)) << 8));
}

inline bool loadGameFromTap(const std::string& tapPath, BenchmarkConfig& config) {
    std::ifstream tapFile(tapPath, std::ios::binary);
    if (!tapFile.is_open()) {
        throw std::runtime_error("Unable to open TAP file: " + tapPath);
    }

    const std::string::size_type pathSeparator = tapPath.find_last_of("/\\");
    const std::string::size_type filenameStart = pathSeparator == std::string::npos ? 0 : pathSeparator + 1;
    const std::string::size_type extensionStart = tapPath.find_last_of('.');
    const std::string::size_type filenameEnd =
        extensionStart == std::string::npos || extensionStart < filenameStart ? tapPath.size() : extensionStart;
    config.name = tapPath.substr(filenameStart, filenameEnd - filenameStart);
    config.code.clear();
    config.load_address = 0;
    config.is_cpm_program = false;

    size_t maxCodeSize = 0;
    bool foundCode = false;
    std::vector<uint8_t> block;

    while (readBlock(tapFile, block)) {
        if (block.size() < 2 || block[0] != 0x00 || block.size() < 19 || block[1] != 0x03) {
            continue;
        }

        std::vector<uint8_t> dataBlock;
        if (!readBlock(tapFile, dataBlock)) {
            throw std::runtime_error("TAP code header is missing its following data block: " + tapPath);
        }

        if (dataBlock.size() <= 2 || dataBlock[0] != 0xFF) {
            continue;
        }

        const size_t actualSize = dataBlock.size() - 2;
        if (actualSize > maxCodeSize) {
            maxCodeSize = actualSize;
            config.code.assign(dataBlock.begin() + 1, dataBlock.end() - 1);
            config.load_address = readLittleEndianWord(block, 14);
            foundCode = true;
        }
    }

    return foundCode;
}

} // namespace z80_tap