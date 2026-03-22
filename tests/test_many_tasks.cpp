#include "thread_pool.h"
#include "test_common.h"

#include <chrono>
#include <thread>
#include <vector>

int main() {
    threading::ThreadPool pool(4);
    std::vector<threading::Future<int>> futures;
    futures.reserve(100);

    for (int i = 0; i < 100; ++i) {
        futures.push_back(pool.Submit([i] {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            return i * i;
        }));
    }

    int sum = 0;
    for (auto& future : futures) {
        sum += future.Get();
    }

    Expect(sum == 328350, "all submitted tasks must complete with correct results");
    return 0;
}
