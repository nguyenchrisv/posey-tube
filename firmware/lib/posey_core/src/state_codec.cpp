#include "state_codec.h"

namespace posey {
namespace {

void appendU32(std::vector<uint8_t> &data, uint32_t value) {
    for (size_t i = 0; i < 4; ++i) {
        data.push_back(static_cast<uint8_t>(value >> (i * 8)));
    }
}

bool readU32(const std::vector<uint8_t> &data, size_t &offset,
             uint32_t &value) {
    if (offset + 4 > data.size()) {
        return false;
    }
    value = 0;
    for (size_t i = 0; i < 4; ++i) {
        value |= static_cast<uint32_t>(data[offset++]) << (i * 8);
    }
    return true;
}

uint32_t crc32(const uint8_t *data, size_t length) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (size_t bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
        }
    }
    return ~crc;
}

}  // namespace

bool encodeState(const Snapshot &state, std::vector<uint8_t> &encoded) {
    encoded.clear();
    encoded.insert(encoded.end(), {'P', 'T', 'S', '1'});
    uint8_t values = 0;
    uint8_t sources = 0;
    uint8_t enabled = 0;
    for (size_t i = 0; i < kToggleCount; ++i) {
        if (state.toggles[i].since.size() > 31) {
            return false;
        }
        values |= static_cast<uint8_t>(state.toggles[i].value ? 1U << i : 0);
        sources |= static_cast<uint8_t>(state.toggles[i].source == Source::Key
                                            ? 1U << i : 0);
    }
    for (size_t i = 0; i < kPinCount; ++i) {
        enabled |= static_cast<uint8_t>(state.pin_enabled[i] ? 1U << i : 0);
    }
    encoded.push_back(values);
    encoded.push_back(sources);
    encoded.push_back(enabled);
    appendU32(encoded, state.version);
    for (const auto &toggle : state.toggles) {
        appendU32(encoded, toggle.flips);
        encoded.push_back(static_cast<uint8_t>(toggle.since.size()));
        encoded.insert(encoded.end(), toggle.since.begin(), toggle.since.end());
    }
    appendU32(encoded, crc32(encoded.data(), encoded.size()));
    return true;
}

bool decodeState(const std::vector<uint8_t> &encoded, Snapshot &state,
                 std::string &error) {
    if (encoded.size() < 20 || encoded[0] != 'P' || encoded[1] != 'T' ||
        encoded[2] != 'S' || encoded[3] != '1') {
        error = "unrecognized state format";
        return false;
    }
    size_t checksum_offset = 0;
    uint32_t expected = 0;
    if (encoded.size() < 4) {
        error = "truncated state";
        return false;
    }
    checksum_offset = encoded.size() - 4;
    if (!readU32(encoded, checksum_offset, expected)) {
        error = "truncated state checksum";
        return false;
    }
    if (crc32(encoded.data(), encoded.size() - 4) != expected) {
        error = "state checksum mismatch";
        return false;
    }

    const uint8_t values = encoded[4];
    const uint8_t sources = encoded[5];
    const uint8_t enabled = encoded[6];
    size_t offset = 7;
    if (!readU32(encoded, offset, state.version)) {
        error = "truncated state";
        return false;
    }
    for (size_t i = 0; i < kToggleCount; ++i) {
        state.toggles[i].value = (values & (1U << i)) != 0;
        state.toggles[i].source =
            (sources & (1U << i)) != 0 ? Source::Key : Source::Api;
        if (!readU32(encoded, offset, state.toggles[i].flips) ||
            offset >= encoded.size() - 4) {
            error = "truncated state";
            return false;
        }
        const size_t length = encoded[offset++];
        if (length > 31 || offset + length > encoded.size() - 4) {
            error = "invalid state timestamp";
            return false;
        }
        state.toggles[i].since.assign(
            reinterpret_cast<const char *>(encoded.data() + offset), length);
        offset += length;
    }
    for (size_t i = 0; i < kPinCount; ++i) {
        state.pin_enabled[i] = (enabled & (1U << i)) != 0;
    }
    if (offset != encoded.size() - 4) {
        error = "trailing state data";
        return false;
    }
    return true;
}

}  // namespace posey
