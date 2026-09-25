#include "core/utils.h"
#include <algorithm>
#include <condition_variable>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

constexpr uint BATCH_SIZE = 1024;

struct Point {
  double x;
  double y;
};

// Each global buffer belongs to one producer-consumer pair.
// The mutex protects the batch and its ready/finished flags.
struct PointBuffer {
  std::vector<Point> points = std::vector<Point>(BATCH_SIZE);
  uint count = 0;
  bool ready = false;
  bool finished = false;
  std::mutex mutex;
  std::condition_variable changed;
};

PointBuffer point_buffer_1;
PointBuffer point_buffer_2;

void generate_points(uint n, uint seed, PointBuffer* buffer,
                     double* time_taken) {
  timer t;
  t.start();
  std::vector<Point> batch(BATCH_SIZE);
  const double scale = static_cast<double>(RAND_MAX) + 1.0;

  for (uint generated = 0; generated < n;) {
    const uint count = std::min(BATCH_SIZE, n - generated);
    for (uint i = 0; i < count; ++i) {
      batch[i].x = static_cast<double>(rand_r(&seed)) / scale;
      batch[i].y = static_cast<double>(rand_r(&seed)) / scale;
    }

    {
      std::unique_lock<std::mutex> lock(buffer->mutex);
      buffer->changed.wait(lock, [buffer] { return !buffer->ready; });
      buffer->points.swap(batch);
      buffer->count = count;
      buffer->ready = true;
    }
    buffer->changed.notify_one();
    generated += count;
  }

  {
    std::lock_guard<std::mutex> lock(buffer->mutex);
    buffer->finished = true;
  }
  buffer->changed.notify_one();
  *time_taken = t.stop();
}

void consume_points(PointBuffer* buffer, uint* circle_count,
                    uint* processed_count, double* time_taken) {
  timer t;
  t.start();
  std::vector<Point> batch(BATCH_SIZE);
  uint local_circle_count = 0;
  uint local_processed_count = 0;

  while (true) {
    uint count;
    {
      std::unique_lock<std::mutex> lock(buffer->mutex);
      buffer->changed.wait(lock, [buffer] {
        return buffer->ready || buffer->finished;
      });
      // Consume the final batch even if the producer has finished.
      if (!buffer->ready)
        break;
      buffer->points.swap(batch);
      count = buffer->count;
      buffer->ready = false;
    }
    buffer->changed.notify_one();

    // Process a private batch without holding the lock.
    for (uint i = 0; i < count; ++i) {
      const Point& point = batch[i];
      if (point.x * point.x + point.y * point.y <= 1.0)
        ++local_circle_count;
    }
    local_processed_count += count;
  }

  *circle_count = local_circle_count;
  *processed_count = local_processed_count;
  *time_taken = t.stop();
}

int main(int argc, char* argv[]) {
  cxxopts::Options options("montecarlo",
                          "Monte Carlo pi with two producers and two consumers");
  options.add_options()("nPoints", "Number of points",
                       cxxopts::value<uint>()->default_value("12345678"))
      ("nWorkers", "Accepted for tester compatibility; always uses four workers",
       cxxopts::value<uint>()->default_value("4"));
  uint n;
  try {
    auto arguments = options.parse(argc, argv);
    n = arguments["nPoints"].as<uint>();
    if (n == 0) {
      std::cerr << "nPoints must be greater than zero.\n";
      return 1;
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }

  const uint points_per_producer[2] = {n / 2, n - n / 2};
  uint circle_counts[2] = {};
  uint processed_counts[2] = {};
  double thread_times[4] = {};
  timer parallel_timer;
  parallel_timer.start();

  std::thread threads[4];
  threads[0] = std::thread(generate_points, points_per_producer[0], 1u,
                           &point_buffer_1, &thread_times[0]);
  threads[1] = std::thread(generate_points, points_per_producer[1], 2u,
                           &point_buffer_2, &thread_times[1]);
  threads[2] = std::thread(consume_points, &point_buffer_1, &circle_counts[0],
                           &processed_counts[0], &thread_times[2]);
  threads[3] = std::thread(consume_points, &point_buffer_2, &circle_counts[1],
                           &processed_counts[1], &thread_times[3]);
  for (auto& thread : threads)
    thread.join();
  const double parallel_time_taken = parallel_timer.stop();

  const uint circle_count = circle_counts[0] + circle_counts[1];
  std::cout << std::fixed << std::setprecision(TIME_PRECISION);
  std::cout << "Number of points : " << n << "\nNumber of workers : 4\n";
  std::cout << "thread_id, role, points_processed, circle_points, time_taken\n";
  for (uint i = 0; i < 2; ++i)
    std::cout << i << ", producer, " << points_per_producer[i]
              << ", -, " << thread_times[i] << '\n';
  for (uint i = 0; i < 2; ++i)
    std::cout << i + 2 << ", consumer, " << processed_counts[i] << ", "
              << circle_counts[i] << ", " << thread_times[i + 2] << '\n';
  std::cout << "Total points generated : " << n << '\n';
  std::cout << "Total points consumed : "
            << processed_counts[0] + processed_counts[1] << '\n';
  std::cout << "Total points in circle : " << circle_count << '\n';
  std::cout << "Result : " << std::setprecision(VAL_PRECISION)
            << 4.0 * circle_count / n << '\n';
  std::cout << "Time taken (in seconds) : " << std::setprecision(TIME_PRECISION)
            << parallel_time_taken << '\n';
  return 0;
}
