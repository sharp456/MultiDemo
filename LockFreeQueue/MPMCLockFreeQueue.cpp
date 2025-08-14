//
// Created by work on 25-8-14.
//

#include <atomic>
#include <cstddef>
#include <iostream>
#include <thread>
#include <vector>
#include <cassert>

// ---------- 白板 MPMC 无锁队列 ----------
template <typename T>
class MPMCQueue {
    static constexpr size_t N = 1024;              // 2 的幂
    static_assert((N & (N - 1)) == 0, "must be power of two");

    struct Slot {
        std::atomic<size_t> seq{0};                // 序列号
        typename std::aligned_storage<sizeof(T), alignof(T)>::type data;
    };

    alignas(64) std::atomic<size_t> head_{0};      // 生产者位置
    alignas(64) std::atomic<size_t> tail_{0};      // 消费者位置
    Slot slots_[N];

    static size_t idx(size_t i) { return i & (N - 1); }

public:
    bool push(const T& v) {
        size_t pos = head_.fetch_add(1, std::memory_order_relaxed);
        Slot& slot = slots_[idx(pos)];
        size_t seq = pos;

        while (slot.seq.load(std::memory_order_acquire) != seq)
            ;

        new (&slot.data) T(v);
        slot.seq.store(seq + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        size_t pos = tail_.fetch_add(1, std::memory_order_relaxed);
        Slot& slot = slots_[idx(pos)];
        size_t seq = pos + 1;

        while (slot.seq.load(std::memory_order_acquire) != seq)
            ;

        T* ptr = reinterpret_cast<T*>(&slot.data);
        out = std::move(*ptr);
        ptr->~T();
        slot.seq.store(pos + N, std::memory_order_release);
        return true;
    }
};

// ---------- demo ----------
int main() {
    constexpr size_t TOTAL = 100'000;
    MPMCQueue<int> q;

    int sum = 0;
    std::mutex cout_mtx;

    // 4 生产者
    std::vector<std::thread> prod;
    for (int i = 0; i < 4; ++i) {
        prod.emplace_back([&q, i]() {
            for (int v = i * 25'000; v < (i + 1) * 25'000; ++v)
                while (!q.push(v)) ;   // busy wait
        });
    }

    // 4 消费者
    std::vector<std::thread> cons;
    for (int i = 0; i < 4; ++i) {
        cons.emplace_back([&q, &sum, &cout_mtx]() {
            int v;
            size_t cnt = 0;
            while (cnt != 25'000) {
                if (q.pop(v)) {
                    std::lock_guard<std::mutex> lk(cout_mtx);
                    sum += v;
                    ++cnt;
                }
            }
        });
    }

    for (auto& t : prod) t.join();
    for (auto& t : cons) t.join();

    std::cout << "sum = " << sum << '\n';
    assert(sum == (TOTAL - 1) * TOTAL / 2);
    std::cout << "PASS\n";
    return 0;
}