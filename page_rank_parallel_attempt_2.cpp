#include "core/graph.h"
#include "core/utils.h"
#include <iomanip>
#include <iostream>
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

// globals
const int thread_count = 4;
CustomBarrier phase1_barrier(4);
CustomBarrier phase2_barrier(4);
CustomBarrier phase3_barrier(4);

std::mutex common_lock;
PageRankType *pr_curr; // stores the pr_curr of all vertices
PageRankType *pr_next; // stores the pr_curr of all vertices

float time_stamps[thread_count];
bool DAMPING_FLAG = false; // use this to add damping only once per iteration.

void pageRankParallel(int id, Graph &g, uintV points_per_thread, uintV start, int max_iters, uintV n, PageRankType **local_next)
{
    // three phases:
    // phase1: use a local variable to set the PR for outgoing neighbors
    // phase2: update the pr_curr with local_values
    // phase3: find new page ranks

    // local variables, pr_next initialized with 0
    timer parallel_time;

    parallel_time.start();
    for (int iter = 0; iter < max_iters; ++iter)
    {
        for (uintV u = start; u < (points_per_thread + start); ++u)
        {
            uintE out_degree = g.vertices_[u].getOutDegree();
            for (uintE i = 0; i < out_degree; i++)
            {
                uintV v = g.vertices_[u].getOutNeighbor(i);
                std::lock_guard<std::mutex> guard(common_lock);
                pr_next[v] += (pr_curr[u] / out_degree);
            }
        } // end phase 1
        phase1_barrier.wait();

        // start phase 2: compute the page ranks.
        for (uintV u = start; u < (points_per_thread + start); ++u)
        {
            // std::lock_guard<std::mutex> guard(common_lock);
            pr_curr[u] = PAGE_RANK(pr_next[u]);
            pr_next[u] = 0.0;
        } // end phase3
        phase2_barrier.wait();
    }
    time_stamps[id] = parallel_time.stop();
}

void runParallel(Graph &g, int max_iters)
{
    uintV n = g.n_;
    std::thread threads[thread_count];
    pr_curr = new PageRankType[n];
    pr_next = new PageRankType[n];

    PageRankType **local_next[thread_count][n];

    for (uintV i = 0; i < n; i++)
    {
        pr_curr[i] = INIT_PAGE_RANK;
        pr_next[i] = 0;
    }

    // Push based pagerank
    timer t1;
    double time_taken = 0.0;
    uintV points_per_thread = n / thread_count;
    uintV leftovers = n - (thread_count * points_per_thread);
    uintV points;
    // Create threads and distribute the work across T threads
    // -------------------------------------------------------------------
    t1.start();
    for (uint i = 0; i < thread_count; ++i)
    {
        points = points_per_thread;
        if (i == (thread_count - 1) && leftovers != 0)
        {
            points = leftovers + points_per_thread;
        }
        threads[i] = std::thread(pageRankParallel, i, std::ref(g), points, (i * points_per_thread), max_iters, n, std::ref(local_next));
    }
    for (std::thread &thread : threads)
    {
        thread.join();
    }
    time_taken = t1.stop();
    // -------------------------------------------------------------------
    // std::cout << "thread_id, time_taken\n";
    // Print the above statistics for each thread
    // Example output for 2 threads:
    // thread_id, time_taken
    // 0, 0.12
    // 1, 0.12

    PageRankType sum_of_page_ranks = 0;
    for (uintV u = 0; u < n; u++)
    {
        sum_of_page_ranks += pr_curr[u];
    }
    std::cout << std::fixed << std::setprecision(8);

    std::cout << "thread_id, time_taken\n";
    for (uint id = 0; id < thread_count; ++id)
    {
        std::cout << id << ", " << time_stamps[id] << "\n";
    }
    std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
    std::cout << "Time taken (in seconds) : " << time_taken << "\n";
    delete[] pr_curr;
    delete[] pr_next;
}

void pageRankSerial(Graph &g, int max_iters)
{
    uintV n = g.n_;

    PageRankType *pr_curr = new PageRankType[n];
    PageRankType *pr_next = new PageRankType[n];

    for (uintV i = 0; i < n; i++)
    {
        pr_curr[i] = INIT_PAGE_RANK;
        pr_next[i] = 0.0;
    }

    // Push based pagerank
    timer t1;
    double time_taken = 0.0;
    // Create threads and distribute the work across T threads
    // -------------------------------------------------------------------
    t1.start();
    for (int iter = 0; iter < max_iters; iter++)
    {
        // for each vertex 'u', process all its outNeighbors 'v'
        for (uintV u = 0; u < n; u++)
        {
            uintE out_degree = g.vertices_[u].getOutDegree();
            for (uintE i = 0; i < out_degree; i++)
            {
                uintV v = g.vertices_[u].getOutNeighbor(i);
                pr_next[v] += (pr_curr[u] / out_degree);
            }
        }
        for (uintV v = 0; v < n; v++)
        {
            pr_next[v] = PAGE_RANK(pr_next[v]);

            // reset pr_curr for the next iteration
            pr_curr[v] = pr_next[v];
            pr_next[v] = 0.0;
        }
    }
    time_taken = t1.stop();
    // -------------------------------------------------------------------
    // std::cout << "thread_id, time_taken\n";
    // Print the above statistics for each thread
    // Example output for 2 threads:
    // thread_id, time_taken
    // 0, 0.12
    // 1, 0.12

    PageRankType sum_of_page_ranks = 0;
    for (uintV u = 0; u < n; u++)
    {
        sum_of_page_ranks += pr_curr[u];
    }
    std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
    std::cout << "Time taken (in seconds) : " << time_taken << "\n";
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
    runParallel(g, max_iterations);

    return 0;
}
