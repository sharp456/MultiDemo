//
// Created by work on 25-8-15.
//

#include <iostream>
#include <atomic>
#include <functional>

template<typename T>
class SimpleSharedPtr {
public:
    // 默认构造
    SimpleSharedPtr() noexcept = default;

    // 从裸指针构造
    explicit SimpleSharedPtr(T* ptr) : ptr_(ptr) {
        if (ptr_) init_control_block();
    }

    // 支持定制 deleter
    template<typename Deleter>
    SimpleSharedPtr(T* ptr, Deleter&& d) : ptr_(ptr) {
        if (ptr_) init_control_block(std::forward<Deleter>(d));
    }

    // 拷贝构造
    SimpleSharedPtr(const SimpleSharedPtr& rhs) noexcept
        : ptr_(rhs.ptr_), ctrl_(rhs.ctrl_) {
        if (ctrl_) ++(ctrl_->refs);
    }

    // 移动构造
    SimpleSharedPtr(SimpleSharedPtr&& rhs) noexcept
        : ptr_(rhs.ptr_), ctrl_(rhs.ctrl_) {
        rhs.ptr_ = nullptr;
        rhs.ctrl_ = nullptr;
    }

    // 拷贝赋值
    SimpleSharedPtr& operator=(const SimpleSharedPtr& rhs) noexcept {
        if (this != &rhs) {
            release();
            ptr_ = rhs.ptr_;
            ctrl_ = rhs.ctrl_;
            if (ctrl_) ++(ctrl_->refs);
        }
        return *this;
    }

    // 移动赋值
    SimpleSharedPtr& operator=(SimpleSharedPtr&& rhs) noexcept {
        if (this != &rhs) {
            release();
            ptr_ = rhs.ptr_;
            ctrl_ = rhs.ctrl_;
            rhs.ptr_ = nullptr;
            rhs.ctrl_ = nullptr;
        }
        return *this;
    }

    // 析构
    ~SimpleSharedPtr() { release(); }

    // 常用接口
    T& operator*() const noexcept { return *ptr_; }
    T* operator->() const noexcept { return ptr_; }
    T* get() const noexcept { return ptr_; }
    long use_count() const noexcept {
        return ctrl_ ? ctrl_->refs.load() : 0;
    }

    void reset(T* p = nullptr) {
        release();
        if (p) {
            ptr_ = p;
            init_control_block();
        }
    }

private:
    struct ControlBlock {
        std::atomic<long> refs{1};          // 引用计数
        std::function<void(T*)> deleter;    // 可存储任意 deleter
    };

    T* ptr_ = nullptr;
    ControlBlock* ctrl_ = nullptr;

    // 默认 deleter = delete
    void init_control_block() {
        init_control_block([](T* p) { delete p; });
    }

    template<typename Deleter>
    void init_control_block(Deleter&& d) {
        ctrl_ = new ControlBlock;
        ctrl_->deleter = std::forward<Deleter>(d);
    }

    void release() {
        if (ctrl_ && --(ctrl_->refs) == 0) {
            ctrl_->deleter(ptr_);
            delete ctrl_;
        }
    }
};

// ======== 测试代码 =========
struct Foo {
    Foo(int n) : num(n) { std::cout << "Foo(" << num << ")\n"; }
    ~Foo() { std::cout << "~Foo(" << num << ")\n"; }
    int num;
};

void test_copy_and_move() {
    SimpleSharedPtr<Foo> p1(new Foo(42));
    std::cout << "use_count = " << p1.use_count() << "\n";
    {
        SimpleSharedPtr<Foo> p2 = p1;         // 拷贝
        std::cout << "use_count = " << p1.use_count() << "\n";
        SimpleSharedPtr<Foo> p3 = std::move(p2); // 移动
        std::cout << "use_count = " << p1.use_count() << "\n";
    }   // p3、p2 离开作用域
    std::cout << "use_count = " << p1.use_count() << "\n";
}

void test_custom_deleter() {
    SimpleSharedPtr<Foo> p(new Foo(100), [](Foo* f) {
        std::cout << "Custom deleter for Foo(" << f->num << ")\n";
        delete f;
    });
}

int main() {
    test_copy_and_move();
    std::cout << "----------\n";
    test_custom_deleter();
    std::cout << "end main\n";
    return 0;
}