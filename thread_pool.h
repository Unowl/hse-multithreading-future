#pragma once

#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace threading {

namespace detail {

template <typename T>
class SharedState {
public:
    void SetValue(T value) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            EnsureNotReady();
            value_ = std::move(value);
            ready_ = true;
        }
        cv_.notify_all();
    }

    void SetException(std::exception_ptr exception) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            EnsureNotReady();
            exception_ = exception;
            ready_ = true;
        }
        cv_.notify_all();
    }

    void Wait() const {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return ready_; });
    }

    bool IsReady() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return ready_;
    }

    T Consume() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return ready_; });
        if (exception_) {
            std::rethrow_exception(exception_);
        }
        if (!value_.has_value()) {
            throw std::runtime_error("future result is missing");
        }
        return std::move(*value_);
    }

private:
    void EnsureNotReady() const {
        if (ready_) {
            throw std::logic_error("shared state is already satisfied");
        }
    }

    mutable std::mutex mutex_;
    mutable std::condition_variable cv_;
    std::optional<T> value_;
    std::exception_ptr exception_;
    bool ready_ = false;
};

template <>
class SharedState<void> {
public:
    void SetValue() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            EnsureNotReady();
            ready_ = true;
        }
        cv_.notify_all();
    }

    void SetException(std::exception_ptr exception) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            EnsureNotReady();
            exception_ = exception;
            ready_ = true;
        }
        cv_.notify_all();
    }

    void Wait() const {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return ready_; });
    }

    bool IsReady() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return ready_;
    }

    void Consume() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return ready_; });
        if (exception_) {
            std::rethrow_exception(exception_);
        }
    }

private:
    void EnsureNotReady() const {
        if (ready_) {
            throw std::logic_error("shared state is already satisfied");
        }
    }

    mutable std::mutex mutex_;
    mutable std::condition_variable cv_;
    std::exception_ptr exception_;
    bool ready_ = false;
};

}  // namespace detail

template <typename T>
class Future {
public:
    Future() = default;

    explicit Future(std::shared_ptr<detail::SharedState<T>> state)
        : state_(std::move(state)) {
    }

    Future(const Future&) = delete;
    Future& operator=(const Future&) = delete;
    Future(Future&&) noexcept = default;
    Future& operator=(Future&&) noexcept = default;

    bool Valid() const noexcept {
        return static_cast<bool>(state_);
    }

    void Wait() const {
        EnsureValid();
        state_->Wait();
    }

    bool IsReady() const {
        EnsureValid();
        return state_->IsReady();
    }

    T Get() {
        EnsureValid();
        auto state = std::move(state_);
        return state->Consume();
    }

private:
    void EnsureValid() const {
        if (!state_) {
            throw std::logic_error("future has no shared state");
        }
    }

    std::shared_ptr<detail::SharedState<T>> state_;
};

template <>
class Future<void> {
public:
    Future() = default;

    explicit Future(std::shared_ptr<detail::SharedState<void>> state)
        : state_(std::move(state)) {
    }

    Future(const Future&) = delete;
    Future& operator=(const Future&) = delete;
    Future(Future&&) noexcept = default;
    Future& operator=(Future&&) noexcept = default;

    bool Valid() const noexcept {
        return static_cast<bool>(state_);
    }

    void Wait() const {
        EnsureValid();
        state_->Wait();
    }

    bool IsReady() const {
        EnsureValid();
        return state_->IsReady();
    }

    void Get() {
        EnsureValid();
        auto state = std::move(state_);
        state->Consume();
    }

private:
    void EnsureValid() const {
        if (!state_) {
            throw std::logic_error("future has no shared state");
        }
    }

    std::shared_ptr<detail::SharedState<void>> state_;
};

class ThreadPool {
public:
    explicit ThreadPool(std::size_t thread_count = std::thread::hardware_concurrency()) {
        if (thread_count == 0) {
            thread_count = 1;
        }
        workers_.reserve(thread_count);
        for (std::size_t i = 0; i < thread_count; ++i) {
            workers_.emplace_back([this] { WorkerLoop(); });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool() {
        Shutdown();
    }

    template <typename F, typename... Args>
    auto Submit(F&& function, Args&&... args)
        -> Future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using Result = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        auto state = std::make_shared<detail::SharedState<Result>>();
        auto task = MakeTask<Result>(
            state,
            std::forward<F>(function),
            std::forward<Args>(args)...);

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) {
                throw std::runtime_error("thread pool is stopping");
            }
            tasks_.push(std::move(task));
        }
        cv_.notify_one();
        return Future<Result>(std::move(state));
    }

    void Shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) {
                return;
            }
            stopping_ = true;
        }
        cv_.notify_all();
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        workers_.clear();
    }

private:
    template <typename Result, typename F, typename... Args>
    static std::function<void()> MakeTask(
        const std::shared_ptr<detail::SharedState<Result>>& state,
        F&& function,
        Args&&... args) {
        auto bound_function = [fn = std::forward<F>(function),
                               arguments = std::make_tuple(std::forward<Args>(args)...),
                               state]() mutable {
            try {
                if constexpr (std::is_void_v<Result>) {
                    std::apply(
                        [&fn](auto&&... unpacked_args) {
                            std::invoke(std::move(fn), std::forward<decltype(unpacked_args)>(unpacked_args)...);
                        },
                        std::move(arguments));
                    state->SetValue();
                } else {
                    auto result = std::apply(
                        [&fn](auto&&... unpacked_args) -> Result {
                            return std::invoke(
                                std::move(fn),
                                std::forward<decltype(unpacked_args)>(unpacked_args)...);
                        },
                        std::move(arguments));
                    state->SetValue(std::move(result));
                }
            } catch (...) {
                state->SetException(std::current_exception());
            }
        };

        return std::function<void()>(std::move(bound_function));
    }

    void WorkerLoop() {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stopping_ || !tasks_.empty(); });
                if (stopping_ && tasks_.empty()) {
                    return;
                }
                task = std::move(tasks_.front());
                tasks_.pop();
            }
            task();
        }
    }

    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stopping_ = false;
};

}  // namespace threading
