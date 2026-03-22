#include "thread_pool.h"
#include "test_common.h"

#include <stdexcept>
#include <string>

int main() {
    threading::ThreadPool pool(2);
    auto future = pool.Submit([]() -> int {
        throw std::runtime_error("boom");
    });

    bool exception_caught = false;
    try {
        static_cast<void>(future.Get());
    } catch (const std::runtime_error& error) {
        exception_caught = std::string(error.what()) == "boom";
    }

    Expect(exception_caught, "future must rethrow task exception");
    return 0;
}
