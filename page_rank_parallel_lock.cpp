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
PageRankType *pr_next; // stores the ptr_next
// PageRankType **local_next;

// each thread uses a struct with two arrays
// 1st array contains the indexes of outgoing neighbrs of U's
//  , these indexes are contained within the range of the current thread.

// 2nd these indices are outgoing neighbors of u that fall outside
//  of the range of the current thread

// we will only need to use mutex for the 2nd array
// operations on the 1st array are chill.

// I found that using a struct to keep local ranks prevents false sharing
// Instead of pr_next, I use a 2D array with size [thread_count] * [n]
// Each
struct local_ranks_struct
{
    int thread_id;
    PageRankType *ranks;
};
local_ranks_struct *thread_local_ranks;

float time_stamps[thread_count];
bool DAMPING_FLAG = false; // use this to add damping only once per iteration.

void pageRankParallel(int id, Graph &g, uintV points_per_thread, uintV start, int max_iters, uintV n, const std::vector<unsigned char> &flags)
{
    // three phases:
    // phase1: use a local variable to set the PR for outgoing neighbors
    // phase2: update the pr_curr with values from across 4 threads


    
    timer parallel_time;

    parallel_time.start();
    for (int iter = 0; iter < max_iters; ++iter)
    {
        uintV total_out_edges = 0;
        for (uintV u = start; u < (points_per_thread + start); ++u)
        {
            // if u has 0 flag, it's outgoing neighbors fall within the same range
            // so we'll se the local variable to add the contributions.

            // if u has 1 flag, we need to use a mutex lock and directly

            // for (uintE i = 0; i < g.vertices_[u].getOutDegree(); ++i)
            // {
            //     total_out_edges++;
            // }//un-sespc

            uintE out_degree = g.vertices_[u].getOutDegree();
            if (out_degree == 0)
            {
                continue;
            }
            // we want to announce u's PR to all outgoing neighbors
            // PageRankType contribution = pr_curr[u] / out_degree;
            // uintV v = g.vertices_[u].getOutNeighbor(i);
            // //thread_local_ranks[id].ranks[v] += contribution;

            PageRankType contribution = pr_curr[u] / out_degree;

            if (!flags[u])
            {
                // if flag=0 then its a local bound
                for (uintE i = 0; i < out_degree; i++)
                {

                    uintV v = g.vertices_[u].getOutNeighbor(i);
                    thread_local_ranks[id].ranks[v] += contribution;
                    // thread_local_ranks[id].ranks[v] += contribution;

                    // std::lock_guard<std::mutex> guard(common_lock);
                    // pr_next[v] += contribution;
                }
            }else{
                //its an out bound and we need a lock

                for (uintE i = 0; i < out_degree; i++)
                {

                    uintV v = g.vertices_[u].getOutNeighbor(i);

                    std::lock_guard<std::mutex> guard(common_lock);
                    pr_next[v] += contribution;
                }
            }

        } // end phase 1
        phase1_barrier.wait();

        // start phase 2: compute the page ranks.
        // Don't need a lock here bcuz we writing to independent mem addresses
        // ..
        for (uintV u = start; u < (points_per_thread + start); ++u)
        {
            // accumulate all values for u: accross all threads:
            //----------------------------------------
            PageRankType total = 0;
            for (int i = 0; i < thread_count; ++i)
            {
                total += thread_local_ranks[i].ranks[u];
                thread_local_ranks[i].ranks[u] = 0;
            }
            total += pr_next[u];
            pr_next[u] = total;
            pr_next[u] = PAGE_RANK(pr_next[u]);

            pr_curr[u] = pr_next[u];
            pr_next[u] = 0.0;
            //----------------------------------------
            // pr_next[u] = PAGE_RANK(pr_next[u]);
            // pr_curr[u] = pr_next[u];
            // pr_next[u] = 0.0;
            //----------------------------------------

        } // end phase2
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

    //     struct thread_info{
    //     uintV in_bound_count;
    //     uintV out_bound_count;
    //     PageRankType* in_bound;
    //     PageRankType* out_bound;
    // }

    uintV points_per_thread_count[thread_count];
    const uintV equal_division_count = n / thread_count;
    const uintV leftover_points = n - (equal_division_count * thread_count);

    for (int i = 0; i < thread_count; ++i)
    {
        if (i == (thread_count - 1) && leftover_points != 0)
        {
            points_per_thread_count[i] = equal_division_count + leftover_points;
        }
        else
        {
            points_per_thread_count[i] = equal_division_count;
        }
    }
    // 14 points, 3 threads
    // ppt: 4, leftover: 2
    // thread{0}'s range = [0,(i+1) * points_per_thread-1] 0,1,2,3
    // thread{1}'s range = [points_per_thread,(2*points_per_thread)-1] 4,..,7
    // thread{2}'s range = [i* points_per_thread,( (i+1) *points_per_thread)-1 + 1] 8,..,11 + {12,13}

    // last one : [i*points_per_thread, () ]
    // a vector of ranges for threads
    std::vector<std::vector<uintE>> range_per_thread(thread_count, std::vector<uintV>(2, 0));

    //[i* points_per_thread,( (i+1) *points_per_thread)-1 + 1] 8,..,11 + {12}

    for (int i = 0; i < thread_count; ++i)
    {
        if (i == (thread_count - 1) && leftover_points != 0)
        {

            // start
            range_per_thread[i][0] = (i * equal_division_count);
            // end
            range_per_thread[i][1] = (n - 1);
        }
        else
        {
            // start
            range_per_thread[i][0] = (i * equal_division_count);
            // end
            range_per_thread[i][1] = ((i + 1) * equal_division_count) - 1;
        }
    }


    
    // for (int i = 0; i < thread_count; ++i)
    // {
    //     auto start = range_per_thread[i][0];
    //     auto end = range_per_thread[i][1];

    //     std::cerr << "Thread " << i
    //               << ": [" << start << ", " << end << "]"
    //               << ", vertices = " << (end >= start ? end - start + 1 : 0)
    //               << '\n';
    // }



    // now the ranges are in order

    // for each thread's point, find if it needs an in_bound mem access
    //  or out_bound mem access...

    // if u in thread 0 has an out_bound mem access then flag is 1
    // if flag is 0 then its inbound.
    // out_bound mem access means we need to use mutex lock

    // just a 2D vector of flags for each thread

    std::vector<std::vector<unsigned char>> out_bound_flag(
        thread_count, std::vector<unsigned char>(n, 0));

    // calculate out_bound flags for points in each thread's range
    for (int i = 0; i < thread_count; ++i)
    {
        const uintV start = range_per_thread[i][0];
        const uintV end = range_per_thread[i][1];

        for (uintV u = start; u <= end; ++u)
        {
            const uintE out_degree = g.vertices_[u].getOutDegree();
            for (uintE j = 0; j < out_degree; ++j)
            {
                const uintV v = g.vertices_[u].getOutNeighbor(j);
                if (v < start || v > end)
                {
                    out_bound_flag[i][u] = 1;
                    break; // One outgoing neighbor outside the range is enough.
                }
            }
        }
    }

    // for all in-bound indices we will update the local variable
    // for all out-bound indices we will directly update pr_next with a lock

    // Allocate per-thread ranks; freed at the end of runParallel.
    thread_local_ranks = (local_ranks_struct *)malloc(sizeof(local_ranks_struct) * thread_count);
    if (thread_local_ranks == nullptr)
    {
        std::cerr << "Memory allocation failed for thread_local_ranks (requested "
                  << sizeof(local_ranks_struct) * thread_count << " bytes)\n";
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < thread_count; ++i)
    {
        thread_local_ranks[i].thread_id = i;
        thread_local_ranks[i].ranks = (PageRankType *)malloc(sizeof(PageRankType) * n);
        if (thread_local_ranks[i].ranks == nullptr && n != 0)
        {
            std::cerr << "Memory allocation failed for ranks of thread " << i
                      << " (requested " << sizeof(PageRankType) * n << " bytes)\n";
            for (int j = 0; j < i; ++j)
            {
                free(thread_local_ranks[j].ranks);
            }
            free(thread_local_ranks);
            exit(EXIT_FAILURE);
        }
        for (int j = 0; j < n; ++j)
        {
            thread_local_ranks[i].ranks[j] = 0;
        }
    }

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
        threads[i] = std::thread(pageRankParallel, i, std::ref(g), points, (i * points_per_thread), max_iters, n, std::cref(out_bound_flag[i]));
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
    std::cout << "Time taken (in seconds) : " << time_taken;
    delete[] pr_curr;
    delete[] pr_next;
    for (int i = 0; i < thread_count; ++i)
    {
        free(thread_local_ranks[i].ranks);
    }
    free(thread_local_ranks);
    thread_local_ranks = nullptr;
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
