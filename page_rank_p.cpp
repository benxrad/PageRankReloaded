#include "core/graph.h"
#include "core/utils.h"
#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <stdlib.h>
#include <thread>

#ifdef USE_INT
#define INIT_PAGE_RANK 100000
#define EPSILON 1000
#define PAGE_RANK(x) (15000 + (5 * x) / 6)
#define CHANGE_IN_PAGE_RANK(x, y) std::abs(x - y)
typedef int64_t PageRankType;
#else
#define INIT_PAGE_RANK 1.0
#define EPSILON 0.01
#define DAMPING 0.85
#define PAGE_RANK(x) (1 - DAMPING + DAMPING * x)
#define CHANGE_IN_PAGE_RANK(x, y) std::fabs(x - y)
typedef float PageRankType;
#endif

void pageRankSerial(Graph &g, int max_iters) {
  uintV n = g.n_;
  // Keep this entry point so main() remains unchanged.
  constexpr size_t num_threads = 4;
  const size_t range_size =
      std::max<size_t>(1, n / num_threads + (n % num_threads != 0));
  std::array<std::mutex, num_threads> range_locks;
  std::array<std::thread, num_threads> threads;
  std::array<double, num_threads> thread_times{};
  CustomBarrier barrier(num_threads);

  PageRankType *pr_curr = new PageRankType[n];
  PageRankType *pr_next = new PageRankType[n];

  for (uintV i = 0; i < n; i++) {
    pr_curr[i] = INIT_PAGE_RANK;
    pr_next[i] = 0.0;
  }

  // Push based pagerank
  timer t1;
  double time_taken = 0.0;
  // Create threads and distribute the work across T threads
  // -------------------------------------------------------------------
  t1.start();
  for (size_t id = 0; id < num_threads; id++) {
    threads[id] = std::thread([&, id] {
      timer thread_timer;
      thread_timer.start();
      const uintV begin = std::min<size_t>(id * range_size, n);
      const uintV end = std::min<size_t>((id + 1) * range_size, n);
      for (int iter = 0; iter < max_iters; iter++) {
        // pr_curr and the graph are read-only during this phase.
        for (uintV u = begin; u < end; u++) {
          uintE out_degree = g.vertices_[u].getOutDegree();
          for (uintE i = 0; i < out_degree; i++) {
            uintV v = g.vertices_[u].getOutNeighbor(i);
            // Protect the destination using its owning range's lock.
            std::lock_guard<std::mutex> lock(range_locks[v / range_size]);
            pr_next[v] += (pr_curr[u] / out_degree);
          }
        }
        // Finish all pushes before any thread updates or resets ranks.
        barrier.wait();
        for (uintV v = begin; v < end; v++) {
          // Each thread exclusively owns its range during this phase.
          pr_curr[v] = PAGE_RANK(pr_next[v]);
          pr_next[v] = 0.0;
        }
        // Make the new ranks and cleared accumulators ready for all threads.
        barrier.wait();
      }
      thread_times[id] = thread_timer.stop();
    });
  }
  for (auto &thread : threads) {
    thread.join();
  }
  time_taken = t1.stop();
  // -------------------------------------------------------------------
  const auto previous_precision = std::cout.precision();
  std::cout << std::setprecision(8);
  std::cout << "thread_id, time_taken\n";
  for (size_t id = 0; id < num_threads; id++) {
    std::cout << id << ", " << thread_times[id] << "\n";
  }

  PageRankType sum_of_page_ranks = 0;
  for (uintV u = 0; u < n; u++) {
    sum_of_page_ranks += pr_curr[u];
  }
  std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
  std::cout << "Time taken (in seconds) : " << time_taken << "\n";
  std::cout << std::setprecision(previous_precision);
  delete[] pr_curr;
  delete[] pr_next;
}

int main(int argc, char *argv[]) {
  cxxopts::Options options(
      "page_rank_push",
      "Calculate page_rank using serial and parallel execution");
  options.add_options(
      "",
      {
          {"nWorkers", "Number of workers",
           cxxopts::value<uint>()->default_value(DEFAULT_NUMBER_OF_WORKERS)},
          {"nIterations", "Maximum number of iterations",
           cxxopts::value<uint>()->default_value(DEFAULT_MAX_ITER)},
          {"inputFile", "Input graph file path",
           cxxopts::value<std::string>()->default_value(
               "/scratch/input_graphs/roadNet-CA")},
      });

  auto cl_options = options.parse(argc, argv);
  uint n_workers = cl_options["nWorkers"].as<uint>();
  uint max_iterations = cl_options["nIterations"].as<uint>();
  std::string input_file_path = cl_options["inputFile"].as<std::string>();

#ifdef USE_INT
  std::cout << "Using INT\n";
#else
  std::cout << "Using FLOAT\n";
#endif
  std::cout << std::fixed;
  std::cout << "Number of workers : " << n_workers << "\n";

  Graph g;
  std::cout << "Reading graph\n";
  g.readGraphFromBinary<int>(input_file_path);
  std::cout << "Created graph\n";
  pageRankSerial(g, max_iterations);

  return 0;
}
