#include "thread_pool.h"
#include "test_common.h"

#include <chrono>
#include <stdexcept>
#include <thread>

int main() {
    threading::ThreadPool pool(2);
    auto future = pool.Submit([](int a, int b) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return a + b;
    }, 10, 32);

    Expect(future.Valid(), "future must be valid after Submit");
    Expect(future.IsReady() == false, "future should not be ready immediately for delayed task");
    Expect(future.Get() == 42, "future must return computed value");

    bool second_get_failed = false;
    try {
        future.Get();
    } catch (const std::logic_error&) {
        second_get_failed = true;
    }

    Expect(second_get_failed, "Get on consumed future must fail");
    return 0;
}
