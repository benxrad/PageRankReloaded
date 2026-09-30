#include <atomic>
#include <iostream>
#include <thread>

int main() {
    constexpr int thread_count = 4;
    constexpr int increments_per_thread = 100000;
    std::atomic<int> counter{0};
    std::thread workers[thread_count];

    for (auto& worker : workers) {
        worker = std::thread([&counter]() {
            for (int i = 0; i < increments_per_thread; ++i) {
                // Only the counter needs synchronization, so relaxed ordering suffices.
                counter.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    const int result = counter.load(std::memory_order_relaxed);
    std::cout << "Counter: " << result << '\n';
    return result == thread_count * increments_per_thread ? 0 : 1;
}
