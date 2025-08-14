#pragma once
#include <map>
#include <string>
#include <functional>
#include <cstdint>
#include <cstring>

class ConsistentHash {
public:
    explicit ConsistentHash(uint32_t vnodeCnt = 150) : vnodeCnt_(vnodeCnt) {}

    void addNode(const std::string& node) {
        for (uint32_t i = 0; i < vnodeCnt_; ++i) {
            uint32_t key = hash(node + "#" + std::to_string(i));
            ring_[key] = node;
        }
    }

    void removeNode(const std::string& node) {
        for (uint32_t i = 0; i < vnodeCnt_; ++i) {
            uint32_t key = hash(node + "#" + std::to_string(i));
            ring_.erase(key);
        }
    }

    // 返回负责 key 的真实节点
    [[nodiscard]] std::string getNode(const std::string& key) const {
        if (ring_.empty()) return {};
        uint32_t h = hash(key);
        auto it = ring_.lower_bound(h);
        if (it == ring_.end()) it = ring_.begin();  // 绕回 0
        return it->second;
    }

private:
    static uint32_t hash(const std::string& data) {
        // 使用标准库的hash函数替代OpenSSL MD5
        std::hash<std::string> hasher;
        return static_cast<uint32_t>(hasher(data));
    }

    uint32_t vnodeCnt_;
    std::map<uint32_t, std::string> ring_;
};