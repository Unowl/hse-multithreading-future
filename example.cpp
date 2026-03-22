#include "thread_pool.h"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

int main() {
    threading::ThreadPool pool(4);

    auto sum_future = pool.Submit([](int a, int b) {
        return a + b;
    }, 20, 22);

    auto print_future = pool.Submit([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::cout << "Task without return value is finished\n";
    });

    auto text_future = pool.Submit([](std::string prefix) {
        return prefix + "future";
    }, std::string("custom "));

    print_future.Get();
    std::cout << "sum = " << sum_future.Get() << '\n';
    std::cout << text_future.Get() << '\n';
}
