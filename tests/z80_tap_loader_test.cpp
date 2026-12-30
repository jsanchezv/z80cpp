#include "tap_loader.h"
#include "z80_test_support.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {

using z80_test_support::expect;
using z80_test_support::TestResults;

class TapFixtures {
  public:
    TapFixtures() {
        const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        validTap = std::filesystem::current_path() / ("z80_tap_loader_" + suffix + ".tap");
        truncatedLengthTap = std::filesystem::current_path() / ("z80_tap_loader_truncated_length_" + suffix + ".tap");
        truncatedBlockTap = std::filesystem::current_path() / ("z80_tap_loader_truncated_block_" + suffix + ".tap");
    }

    TapFixtures(const TapFixtures&) = delete;
    TapFixtures& operator=(const TapFixtures&) = delete;
    TapFixtures(TapFixtures&&) = delete;
    TapFixtures& operator=(TapFixtures&&) = delete;

    ~TapFixtures() {
        std::error_code error;
        std::filesystem::remove(validTap, error);
        std::filesystem::remove(truncatedLengthTap, error);
        std::filesystem::remove(truncatedBlockTap, error);
    }

    std::filesystem::path validTap;
    std::filesystem::path truncatedLengthTap;
    std::filesystem::path truncatedBlockTap;
};

void writeBlock(std::ofstream& output, const std::vector<uint8_t>& block) {
    const auto length = static_cast<uint16_t>(block.size());
    const std::array<uint8_t, 2> lengthBytes = {
        static_cast<uint8_t>(length & 0xFF),
        static_cast<uint8_t>(length >> 8),
    };
    output.write(reinterpret_cast<const char*>(lengthBytes.data()), static_cast<std::streamsize>(lengthBytes.size()));
    output.write(reinterpret_cast<const char*>(block.data()), static_cast<std::streamsize>(block.size()));
}

void writeValidTap(const std::filesystem::path& path) {
    std::vector<uint8_t> header(19, 0);
    header[1] = 0x03;
    header[12] = 0x04;
    header[14] = 0x34;
    header[15] = 0x12;
    const std::vector<uint8_t> data = {0xFF, 0x00, 0x76, 0x89};

    std::ofstream output(path, std::ios::binary);
    if (!output.is_open()) {
        throw std::runtime_error("Unable to create the TAP test fixture");
    }
    writeBlock(output, header);
    writeBlock(output, data);
    if (!output) {
        throw std::runtime_error("Unable to write the TAP test fixture");
    }
}

void writeBytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary);
    if (!output.is_open()) {
        throw std::runtime_error("Unable to create a malformed TAP test fixture");
    }
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!output) {
        throw std::runtime_error("Unable to write a malformed TAP test fixture");
    }
}

bool loaderRejects(const std::filesystem::path& path) {
    BenchmarkConfig config;
    try {
        static_cast<void>(z80_tap::loadGameFromTap(path, config));
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    try {
        TapFixtures fixtures;
        writeValidTap(fixtures.validTap);
        writeBytes(fixtures.truncatedLengthTap, {0x13});

        std::vector<uint8_t> truncatedBlock;
        const std::vector<uint8_t> header(19, 0);
        const auto headerLength = static_cast<uint16_t>(header.size());
        truncatedBlock = {static_cast<uint8_t>(headerLength & 0xFF), static_cast<uint8_t>(headerLength >> 8)};
        truncatedBlock.insert(truncatedBlock.end(), header.begin(), header.end());
        truncatedBlock[3] = 0x03;
        truncatedBlock.insert(truncatedBlock.end(), {0x05, 0x00, 0xFF});
        writeBytes(fixtures.truncatedBlockTap, truncatedBlock);

        BenchmarkConfig config;
        const bool loaded = z80_tap::loadGameFromTap(fixtures.validTap, config);
        TestResults results;
        expect(results, loaded, "A valid TAP program block is recognized");
        expect(results, config.load_address == 0x1234, "The code load address is decoded as little-endian");
        expect(results, config.code == std::vector<uint8_t>({0x00, 0x76}),
               "The code payload excludes flag and checksum");
        expect(results, config.name == fixtures.validTap.stem().string(),
               "The benchmark name comes from the TAP filename");
        expect(results, loaderRejects(fixtures.truncatedLengthTap), "A partial TAP block length is rejected");
        expect(results, loaderRejects(fixtures.truncatedBlockTap), "A partial TAP block payload is rejected");
        return z80_test_support::reportResults("TAP loader tests", results);
    } catch (const std::exception& exception) {
        std::cerr << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}