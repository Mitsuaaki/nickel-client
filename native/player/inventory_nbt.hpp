// Read bounded, typed Bedrock NBT from existing item stacks. No game calls, pointer values or raw buffers leave this code.
#pragma once
#include "../json_value.hpp"
#include <algorithm>
#include <array>
#include <type_traits>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace nickel::tweaks::nbt {
using J = json::Value;

inline J text(std::string value) {
    return J::MakeString(std::move(value));
}

inline J number(int64_t value) {
    return J::MakeInt(value);
}

inline J boolean(bool value) {
    return J::MakeBool(value);
}

inline J object() {
    return J::MakeObject();
}

inline J array() {
    return J::MakeArray();
}

inline bool validText(std::string_view value) {
    for (size_t i = 0; i < value.size();) {
        const auto n = json::detail::Utf8SequenceLength(value, i);
        if (!n) {
            return false;
        }
        i += n;
    }
    return true;
}

inline bool secretKey(std::string_view key) {
    std::string name;
    for (char c : key) {
        if (c >= 'A' && c <= 'Z') {
            c = char(c + 32);
        }
        if (c >= 'a' && c <= 'z') {
            name += c;
        }
    }
    for (auto marker : {"password",
                        "passphrase",
                        "accesstoken",
                        "refreshtoken",
                        "authtoken",
                        "sessiontoken",
                        "authorization",
                        "privatekey",
                        "apikey",
                        "clientsecret",
                        "authjwt",
                        "cookie"}) {
        if (name.find(marker) != std::string::npos) {
            return true;
        }
    }
    return name == "token" || name == "secret" || name == "jwt";
}

// Check MSVC string length and storage before copying. The size is rechecked in case the object changed.
template <class Memory>
bool readString(const Memory& mem, uint64_t at, size_t limit, std::string& value) {
    uint64_t len{}, capacity{}, end{}, data = at;
    if (!at || !mem.read(at + 16, &len) || !mem.read(at + 24, &capacity) || len > capacity || len > limit
        || capacity < 15 || capacity > (uint64_t{1} << 31)) {
        return false;
    }
    if (capacity >= 16 && (!mem.read(at, &data) || !data)) {
        return false;
    }
    value.resize(size_t(len));
    if (len && !mem.bytes(data, value.data(), size_t(len))) {
        return false;
    }
    return mem.read(at + 16, &end) && end == len && validText(value);
}

struct Budget {
    int nodes = 16000;
    size_t bytes = 384 * 1024;
};

struct TagReport {
    bool partial = false, redacted = false;
};

// Compound entries carry a variant discriminator. List elements are homogeneous pointers with a type on their parent.
template <class Memory>
class NbtReader {
    const Memory& mem;
    Budget& budget;
    TagReport& report;
    int nodes = 1536;
    size_t bytes = 65536;
    std::unordered_set<uint64_t> seen;

    bool spend(size_t n) {
        if (n > budget.bytes || n > bytes) {
            report.partial = true;
            return false;
        }
        bytes -= n;
        budget.bytes -= n;
        return true;
    }

    J missing() {
        report.partial = true;
        return {};
    }

    template <class T>
    J scalar(uint64_t at) {
        T value{};
        if (!mem.read(at, &value)) {
            return missing();
        }
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(value)) {
                return missing();
            }
            return J::MakeNumber(value);
        } else if constexpr (sizeof(T) == 8) {
            // Preserve all 64 bits for clients using IEEE double JSON numbers.
            return text(std::to_string(value));
        } else {
            return number(value);
        }
    }

    template <class T>
    J vectorTag(uint64_t data) {
        uint64_t begin{}, end{};
        if (!mem.read(data, &begin) || !mem.read(data + 8, &end) || end < begin || (end - begin) % sizeof(T)
            || (!begin && end)) {
            return missing();
        }
        const auto count = (end - begin) / sizeof(T);
        const auto take = std::min<uint64_t>({count, 2048, bytes / 4, budget.bytes / 4});
        if (take < count) {
            report.partial = true;
        }
        if (!spend(size_t(take) * 4)) {
            return missing();
        }
        J values = array();
        for (uint64_t i = 0; i < take; ++i) {
            auto v = scalar<T>(begin + i * sizeof(T));
            if (v.IsNull()) {
                break;
            }
            values.Push(std::move(v));
        }
        return values;
    }

    J compound(uint64_t at, int depth) {
        uint64_t head{}, root{}, count{};
        if (!mem.read(at + 8, &head) || !head || !mem.read(head + 8, &root) || !mem.read(at + 16, &count)
            || count > 65536) {
            return missing();
        }
        J entries = object();
        std::vector<uint64_t> stack;
        if (root && root != head) {
            stack.push_back(root);
        }
        size_t visited = 0;
        while (!stack.empty()) {
            if (visited++ >= count || visited > 512 || nodes <= 0 || budget.nodes <= 0) {
                report.partial = true;
                break;
            }
            auto node = stack.back();
            stack.pop_back();
            if (!seen.insert(node).second) {
                report.partial = true;
                break;
            }
            uint8_t nil{}, kind{};
            uint64_t left{}, right{};
            if (!mem.read(node + 0x19, &nil) || nil || !mem.read(node, &left) || !mem.read(node + 16, &right)) {
                report.partial = true;
                break;
            }
            if (right && right != head) {
                stack.push_back(right);
            }
            if (left && left != head) {
                stack.push_back(left);
            }
            std::string key;
            if (!readString(mem, node + 0x20, 512, key) || !spend(key.size()) || !mem.read(node + 0x68, &kind)) {
                report.partial = true;
                continue;
            }
            if (secretKey(key)) {
                report.redacted = true;
                continue;
            }
            if (entries.Find(key)) {
                report.partial = true;
                continue;
            }
            J field = tag(node + 0x40, kind, depth + 1);
            if (!field.IsNull()) {
                entries.Set(std::move(key), std::move(field));
            }
        }
        if (visited != count) {
            report.partial = true;
        }
        return entries;
    }

    J list(uint64_t at, int depth) {
        uint64_t begin{}, end{};
        uint8_t kind{};
        if (!mem.read(at + 8, &begin) || !mem.read(at + 16, &end) || end < begin || (end - begin) % 8 || (!begin && end)
            || !mem.read(at + 0x20, &kind) || kind > 12 || (!kind && end > begin)) {
            return missing();
        }
        J values = array();
        for (uint64_t p = begin; p < end; p += 8) {
            if (values.size() >= 256 || nodes <= 0 || budget.nodes <= 0) {
                report.partial = true;
                break;
            }
            uint64_t entry{};
            if (!mem.read(p, &entry) || !entry || !seen.insert(entry).second) {
                report.partial = true;
                break;
            }
            J v = tag(entry, kind, depth + 1);
            if (v.IsNull()) {
                report.partial = true;
                break;
            }
            values.Push(std::move(v));
        }
        return values;
    }

    J tag(uint64_t at, int kind, int depth) {
        if (!at || depth > 12 || kind < 1 || kind > 12 || nodes <= 0 || budget.nodes <= 0) {
            return missing();
        }
        --nodes;
        --budget.nodes;
        J value;
        switch (kind) {
            case 1:
                value = scalar<int8_t>(at + 8);
                break;
            case 2:
                value = scalar<int16_t>(at + 8);
                break;
            case 3:
                value = scalar<int32_t>(at + 8);
                break;
            case 4:
                value = scalar<int64_t>(at + 8);
                break;
            case 5:
                value = scalar<float>(at + 8);
                break;
            case 6:
                value = scalar<double>(at + 8);
                break;
            case 7:
                value = vectorTag<int8_t>(at + 8);
                break;
            case 8: {
                std::string s;
                if (!readString(mem, at + 8, std::min<size_t>({16384, bytes, budget.bytes}), s) || !spend(s.size())) {
                    return missing();
                }
                value = text(std::move(s));
                break;
            }
            case 9:
                value = list(at, depth);
                break;
            case 10:
                value = compound(at, depth);
                break;
            case 11:
                value = vectorTag<int32_t>(at + 8);
                break;
            case 12:
                value = vectorTag<int64_t>(at + 8);
                break;
        }
        if (value.IsNull()) {
            return value;
        }
        J out = object();
        out.Set("t", number(kind));
        out.Set("v", std::move(value));
        return out;
    }

public:
    NbtReader(const Memory& memory, Budget& shared, TagReport& result) : mem(memory), budget(shared), report(result) {}

    J read(uint64_t root) { return root ? tag(root, 10, 0) : J{}; }
};
} // namespace nickel::tweaks::nbt
