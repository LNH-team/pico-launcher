// Run from the repository root with a native C++23 compiler:
// c++ -std=c++23 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
//     -Itests/runtime_stubs -Iarm9/source tests/weak_ptr.cpp
//     arm9/source/core/SharedPtr.cpp arm9/source/core/WeakPtr.cpp -o /tmp/weak_ptr
#include "common.h"
#include <libtwl/rtos/rtosIrq.h>
#include <cstdio>
#include <cstdlib>

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "CHECK FAILED: %s (line %d)\n", #condition, __LINE__); \
    std::abort(); } } while (false)

extern "C" void shared_ptr_increase_ref_count(vu32& count)
{
    auto irq = rtos_disableIrqs();
    count = count + 1;
    rtos_restoreIrqs(irq);
}

struct TrackedView : EnableSharedFromThis<TrackedView>
{
    static inline int destroyed = 0;
    ~TrackedView() { ++destroyed; }
};

void TestWeakReset()
{
    for (int i = 0; i < 1000; ++i)
    {
        auto view = SharedPtr<TrackedView>::MakeShared();
        auto weak = view->WeakFromThis();
        auto second = weak;
        CHECK(weak.Lock().GetPointer() == view.GetPointer());
        weak.Reset();
        CHECK(!weak.Lock());
        weak.Reset();
        second = second;
        second = std::move(second);
        CHECK(second.Lock().GetPointer() == view.GetPointer());
        view.Reset();
        CHECK(!second.Lock());
        second.Reset();
        CHECK(TrackedView::destroyed == i + 1);

        auto value = SharedPtr<std::intptr_t>::MakeShared(42);
        WeakPtr<std::intptr_t> external(value);
        external.Reset(); // Last weak reference must not delete a live control block.
        CHECK(*value == 42);
        WeakPtr<std::intptr_t> empty;
        auto moved = std::move(empty);
        CHECK(!moved.Lock());
    }
}

int main()
{
    TestWeakReset();
    CHECK(irqDepth == 0);
    std::puts("WeakPtr reset tests passed (1000 iterations)");
}
