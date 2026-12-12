#include "core/status.h"
#include "storage/workbook_codec.h"
#include "core/encoding.h"
#include "model/workbook.h"
#include "model/state.h"
#include "core/constants.h"

namespace attendance {
uint32_t Rotl(uint32_t value, int bits){
    return (value << bits) | (value >> (32 - bits));
}

std::string XorCrypt(std::string data){
    uint32_t state = 0xA77D2026u;
    const std::string key = "AttendanceProject.attd.CustomKey";
    std::string& out = data;
    for (size_t i = 0; i < out.size(); ++i) {
        state ^= (uint8_t)key[i % key.size()] + (uint32_t)i * 2654435761u;
        state = Rotl(state, 7) * 1664525u + 1013904223u;
        out[i] = (char)((uint8_t)out[i] ^ (uint8_t)(state >> 16));
    }
    return data;
}

std::string Base64Encode(const std::string& input){
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string output;
    if (input.size() > (SIZE_MAX - 2) / 3) return {};
    output.reserve(((input.size() + 2) / 3) * 4);
    for (size_t i = 0; i < input.size(); i += 3) {
        uint32_t block = static_cast<uint8_t>(input[i]) << 16;
        const size_t remaining = input.size() - i;
        if (remaining > 1) block |= static_cast<uint8_t>(input[i + 1]) << 8;
        if (remaining > 2) block |= static_cast<uint8_t>(input[i + 2]);
        output.push_back(table[(block >> 18) & 0x3F]);
        output.push_back(table[(block >> 12) & 0x3F]);
        output.push_back(remaining > 1 ? table[(block >> 6) & 0x3F] : '=');
        output.push_back(remaining > 2 ? table[block & 0x3F] : '=');
    }
    return output;
}

static bool DecodePayload(std::string_view input, std::string& output){
    static const auto map = [] {
        std::array<int, 256> result{};
        result.fill(-1);
        const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) result[static_cast<uint8_t>(table[i])] = i;
        return result;
    }();

    output.clear();
    if (input.empty()) return true;
    if (input.size() > MAX_ATTD_FILE_BYTES) return false;
    output.reserve(std::min(MAX_ATTD_DECODED_BYTES, input.size() * 3 / 4));
    uint32_t val = 0;
    int valb = -8;
    size_t symbolCount = 0;
    size_t dataSymbolCount = 0;
    size_t paddingCount = 0;
    bool paddingStarted = false;
    for (uint8_t ch : input) {
        if (ch == '\r' || ch == '\n' || ch == ' ' || ch == '\t') continue;
        ++symbolCount;
        if (ch == '=') {
            paddingStarted = true;
            if (++paddingCount > 2) return false;
            continue;
        }
        if (paddingStarted) return false;
        if (map[ch] == -1) {
            return false;
        }
        ++dataSymbolCount;
        val = (val << 6) | static_cast<uint32_t>(map[ch]);
        valb += 6;
        if (valb >= 0) {
            if (output.size() >= MAX_ATTD_DECODED_BYTES) return false;
            output.push_back((char)((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    if (symbolCount == 0 || symbolCount % 4 != 0 || dataSymbolCount % 4 == 1) return false;
    if ((paddingCount == 0 && dataSymbolCount % 4 != 0)
        || (paddingCount == 1 && dataSymbolCount % 4 != 3)
        || (paddingCount == 2 && dataSymbolCount % 4 != 2)) {
        output.clear();
        return false;
    }
    return true;
}

bool Base64Decode(std::string_view input,std::string& output){
    std::string decoded;
    bool ok=DecodePayload(input,decoded);
    if(ok) output=std::move(decoded);
    else output.clear();
    return ok;
}

std::string EncodeAttd(std::string plainText){
    return "ATTD1:" + Base64Encode(XorCrypt(std::move(plainText)));
}

bool DecodeAttd(const std::string& fileText, std::string& plainText){
    const std::string prefix = "ATTD1:";
    if (fileText.rfind(prefix, 0) != 0) return false;
    std::string encrypted;
    if (!Base64Decode(std::string_view(fileText).substr(prefix.size()), encrypted)) return false;
    if (encrypted.size() > MAX_ATTD_DECODED_BYTES) return false;
    plainText = XorCrypt(std::move(encrypted));
    return true;
}


} // namespace attendance
