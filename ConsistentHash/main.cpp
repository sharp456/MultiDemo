//
// Created by work on 25-8-14.
//

#include "consistent_hash.h"
#include <iostream>
#include <unordered_map>
#include <vector>

int main() {
    ConsistentHash ch(100);        // 100 个虚拟节点/物理节点
    const std::vector<std::string> nodes = {"A", "B", "C"};
    for (const auto& n : nodes) ch.addNode(n);

    // 10 万个 key 做分布测试
    std::unordered_map<std::string, int> dist;
    for (int i = 0; i < 100000; ++i) {
        std::string key = "k" + std::to_string(i);
        ++dist[ch.getNode(key)];
    }

    std::cout << "Node distribution (initial):\n";
    for (const auto& [n, cnt] : dist) std::cout << n << ": " << cnt << '\n';

    // 新增节点 D，统计迁移比例
    int moved = 0;
    ch.addNode("D");
    for (int i = 0; i < 100000; ++i) {
        std::string key = "k" + std::to_string(i);
        if (ch.getNode(key) != "A" && ch.getNode(key) != "B" && ch.getNode(key) != "C") ++moved;
    }
    std::cout << "After adding D, migrated keys: " << moved << " ("
              << 100.0 * moved / 100000 << "%)\n";
}