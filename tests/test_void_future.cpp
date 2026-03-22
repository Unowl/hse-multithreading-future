#include "thread_pool.h"
#include "test_common.h"

#include <atomic>

int main() {
    threading::ThreadPool pool(2);
    std::atomic<int> counter = 0;

    auto future = pool.Submit([&counter] {
        counter.fetch_add(1, std::memory_order_relaxed);
    });

    future.Wait();
    Expect(future.IsReady(), "void future must become ready after Wait");
    future.Get();
    Expect(counter.load(std::memory_order_relaxed) == 1, "void task must be executed exactly once");
    return 0;
}
