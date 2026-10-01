#include "core/graph.h"
#include "core/utils.h"
#include <atomic>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

#ifdef USE_INT
#define INIT_PAGE_RANK 100000
#define PAGE_RANK(x) (15000 + (5 * (x)) / 6)
typedef int64_t PageRankType;
#else
#define INIT_PAGE_RANK 1.0
#define DAMPING 0.85
#define PAGE_RANK(x) (1 - DAMPING + DAMPING * (x))
typedef float PageRankType;
#endif

// addd acontribution without losing updates from other threads.
void addRankAtomically(std::atomic<PageRankType> &rank, PageRankType contribution)
{
    PageRankType old_rank = rank.load(std::memory_order_relaxed);
    while (true)
    {
        const PageRankType new_rank = old_rank + contribution;
        if (rank.compare_exchange_weak(old_rank, new_rank,
                                      std::memory_order_relaxed,
                                      std::memory_order_relaxed))
        {
            return; // addition succeedd --> return
        }
        // A failed attempt updateold_rank to the current value.
        //recaculate the sum and retry (weak CAS can also fail spuriously).
    }
}

//Each worker owns verticesin start, end, but can contribute to any vertex.
void pageRankParallel(uint id, Graph &g, uintV start, uintV end,
                      uint max_iters, PageRankType *pr_curr,
                      std::atomic<PageRankType> *pr_next,
                      CustomBarrier &barrier, double *time_stamps)
{
    timer worker_time;
    worker_time.start();
    for (uint iter = 0; iter < max_iters; ++iter)
    {
        //phase1: send each vertex contribution to its outgoing neighbors.
        for (uintV u = start; u < end; ++u)
        {
            const uintE out_degree = g.vertices_[u].getOutDegree();
            if (out_degree == 0)
            {
                continue;
            }
            const PageRankType contribution = pr_curr[u] / out_degree;
            for (uintE i = 0; i < out_degree; ++i)
            {
                const uintV v = g.vertices_[u].getOutNeighbor(i);
                addRankAtomically(pr_next[v], contribution);
            }
        }
        // All contributions must be complete before reading the next ranks.
        barrier.wait();
        // Phase 2: only the owning worker updates and resets each vertex.
        for (uintV u = start; u < end; ++u)
        {
            const PageRankType total = pr_next[u].load(std::memory_order_relaxed);
            pr_curr[u] = PAGE_RANK(total);
            pr_next[u].store(0, std::memory_order_relaxed);
        }
        // Publish current ranks and finish resets before the next iteration.
        barrier.wait();
    }
    time_stamps[id] = worker_time.stop();
}

void runParallel(Graph &g, uint max_iters, uint n_workers)
{
    const uintV n = g.n_;
    // These arrays are freed with delete[] at the end of this function.
    // Current ranks are read-only during phase 1; next ranks receive shared adds.
    PageRankType *pr_curr = new PageRankType[n];
    std::atomic<PageRankType> *pr_next = new std::atomic<PageRankType>[n];
    for (uintV u = 0; u < n; ++u)
    {
        pr_curr[u] = INIT_PAGE_RANK;
        pr_next[u].store(0, std::memory_order_relaxed);
    }
    //The barriers synchronize phases, so individual atomic updates can use
    // relaxed ordering. CustomBarrier itself is the provided synchronization tool.
    CustomBarrier barrier(n_workers);
    std::vector<double> time_stamps(n_workers, 0);
    std::vector<std::thread> threads(n_workers);

    timer total_time;
    // Create threads and distribute the work across T threads.
    // -------------------------------------------------------------------
    total_time.start();
    for (uint id = 0; id < n_workers; ++id)
    {
        // Divide vertices into contiguous ranges, including any remainder.
        // Use 64-bit multiplication to avoid overflowing on large graphs.
        const uint64_t vertex_count = n;
        const uintV start = vertex_count * id / n_workers;
        const uintV end = vertex_count * (id + 1) / n_workers;
        threads[id] = std::thread(pageRankParallel, id, std::ref(g), start, end,
                                  max_iters, pr_curr, pr_next,
                                  std::ref(barrier), time_stamps.data());
    }
    for (uint id = 0; id < n_workers; ++id)
    {
        threads[id].join();
    }
    const double time_taken = total_time.stop();
    // -------------------------------------------------------------------

    PageRankType sum_of_page_ranks = 0;
    for (uintV u = 0; u < n; ++u)
    {
        sum_of_page_ranks += pr_curr[u];
    }

    std::cout << std::fixed << std::setprecision(8);
    std::cout << "thread_id, time_taken\n";
    for (uint id = 0; id < n_workers; ++id)
    {
        std::cout << id << ", " << time_stamps[id] << "\n";
    }
    std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
    std::cout << "Time taken (in seconds) : " << time_taken;
    delete[] pr_curr;
    delete[] pr_next;
}

int main(int argc, char *argv[])
{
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
    runParallel(g, max_iterations, n_workers);

    return 0;
}
