//
// Created by work on 25-8-18.
//
#include <cstddef>      // size_t
#include <utility>      // move / forward
#include <new>          // placement new
#include <stdexcept>    // 可以留空，但写上边界检查更清晰
#include <iostream>     // for std::cout

template <typename T>
class MiniVector {
    T*  begin_ = nullptr;   // 首元素
    T*  end_   = nullptr;   // 尾后元素
    T*  cap_   = nullptr;   // 容量尾后

public:
    MiniVector() = default;

    // 拷贝构造 / 拷贝赋值 / 移动构造 / 移动赋值 先省略，
    // 面试时一句话带过：“与原始指针同理，记得 Rule of Five”。
    ~MiniVector() {
        clear();
        ::operator delete(begin_);
    }

    size_t size()     const noexcept { return end_ - begin_; }
    size_t capacity() const noexcept { return cap_ - begin_; }

    T& operator[](size_t i) {
        if (i >= size()) throw std::out_of_range("MiniVector");
        return begin_[i];
    }
    const T& operator[](size_t i) const {
        return const_cast<MiniVector*>(this)->operator[](i);
    }

    T* begin() noexcept { return begin_; }
    T* end()   noexcept { return end_;   }
    const T* begin() const noexcept { return begin_; }
    const T* end()   const noexcept { return end_;   }

    void reserve(size_t new_capacity) {
        if (new_capacity <= capacity()) return;  // 如果新容量不大于当前容量，不做任何操作

        size_t old_size = size();  // 先保存旧的大小
        T* new_buf = static_cast<T*>(::operator new(new_capacity * sizeof(T)));

        // 移动旧对象到新内存
        T* dst = new_buf;
        for (T* src = begin_; src != end_; ++src, ++dst) {
            new (dst) T(std::move(*src));
        }

        clear();
        ::operator delete(begin_);

        begin_ = new_buf;
        end_   = new_buf + old_size;
        cap_   = new_buf + new_capacity;
    }

    void push_back(const T& value) { emplace_back(value); }
    void push_back(T&& value)      { emplace_back(std::move(value)); }

    template <typename... Args>
    void emplace_back(Args&&... args) {
        if (end_ == cap_) grow();
        new (end_) T(std::forward<Args>(args)...);
        ++end_;
    }

private:
    void clear() {
        while (end_ != begin_) (--end_)->~T();
    }

    void grow() {
        size_t old_size = size();  // 先保存旧的大小
        size_t new_cap = (capacity() == 0) ? 1 : 2 * capacity();
        T* new_buf = static_cast<T*>(::operator new(new_cap * sizeof(T)));

        // 移动旧对象到新内存
        T* dst = new_buf;
        for (T* src = begin_; src != end_; ++src, ++dst) {
            new (dst) T(std::move(*src));
        }

        clear();
        ::operator delete(begin_);

        begin_ = new_buf;
        end_   = new_buf + old_size;   // 使用保存的旧大小
        cap_   = new_buf + new_cap;
    }
};

int main() {
    MiniVector<std::string> v;
    v.emplace_back("hello");
    v.push_back("world");
    v.push_back("!");

    v.reserve(10);                       // 手动预留一次
    v.emplace_back("c++");

    for (const auto& s : v) std::cout << s << ' ';   // hello world ! c++
    std::cout << "\nsize=" << v.size()
              << " cap=" << v.capacity() << '\n';

    try {                    // 越界触发异常
        [[maybe_unused]] auto x = v[10];
    } catch (const std::exception& e) {
        std::cout << "catch: " << e.what() << '\n';
    }
}