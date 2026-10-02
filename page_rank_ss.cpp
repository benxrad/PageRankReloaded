#include "core/graph.h"
#include "core/utils.h"
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>
#include <cmath>
#include <array>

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



// get_thread_id_from_range(ranges[], in_neighbor){return thread_id}

int get_thread_id_from_range(const std::vector<std::vector<uintV>>& ranges, uintV node){

    for(int i=0;i<thread_count;++i){
      if( (node)>=ranges[i][0] && (node)<=ranges[i][1]){
        return i;
      }
    }
    return -1; //error
}


//lock_flags[v]

void pageRankParallel(int id, Graph &g, uintV points_per_thread, uintV start, int max_iters, uintV n,
                      const std::vector<unsigned char> &lock_flags, std::array<std::mutex, 16> &locks)
{
    // three phases:
    // phase1: use a local variable to set the PR for outgoing neighbors
    // phase2: update the pr_curr with values from across 4 threads

    timer parallel_time;

    parallel_time.start();
    for (int iter = 0; iter < max_iters; ++iter)
    {
        uintV total_out_edges=0;
        for (uintV u = start; u < (points_per_thread + start); ++u)
        {
            for(uintE i=0;i<g.vertices_[u].getOutDegree();++i){
                total_out_edges++;
            }
            uintE out_degree = g.vertices_[u].getOutDegree();
            if (out_degree == 0)
            {
                continue;
            }
            // we want to announce u's PR to all outgoing neighbors
            // PageRankType contribution = pr_curr[u] / out_degree;
            // uintV v = g.vertices_[u].getOutNeighbor(i);
            // //thread_local_ranks[id].ranks[v] += contribution;
            
            for (uintE i = 0; i < out_degree; i++)
            {
                PageRankType contribution = pr_curr[u] / out_degree;

                uintV v = g.vertices_[u].getOutNeighbor(i);
                //thread_local_ranks[id].ranks[v] += contribution;

                const unsigned char flag = lock_flags[v];
                if ((flag & (flag - 1)) != 0)
                {
                    std::lock_guard<std::mutex> guard(locks[flag]);
                    pr_next[v] += contribution;
                }
                else
                {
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
            // PageRankType total = 0;
            // for (int i = 0; i < thread_count; ++i)
            // {
            //     total += thread_local_ranks[i].ranks[u];
            //     thread_local_ranks[i].ranks[u] = 0;
            // }

            // pr_next[u] = total;
            //---------------------------------------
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

    // Push based pagerank
    timer t1;
    double time_taken = 0.0;
    uintV points_per_thread = n / thread_count;
    uintV leftovers = n - (thread_count * points_per_thread);
    uintV points;

    //shared lock index
    // 16 situations, for example: 1010: threads 3 and 1 acquire locks
    std::array<std::mutex, 16> locks;

    std::vector<std::vector<uintV>> ranges(thread_count,std::vector<uintV>(2,0));
    for (uintV i = 0; i < thread_count; ++i)
    {
        ranges[i][0] = i * points_per_thread;
        ranges[i][1] = (i == thread_count - 1) ? (n-1) : ((i + 1) * points_per_thread-1);
    }
    //locks
    
    std::vector<unsigned char> lock_flags(n,0);
    for(uintV v=0;v<n;++v){
      uintV in_count = g.vertices_[v].getInDegree();
      unsigned char temp_flag =0;
      std::vector<bool> temp_thread_flags (thread_count, 0);


      if(in_count==0) continue;

      for(uintV i=0;i<in_count;++i){
        //t3
        uintV in_neighbor = g.vertices_[v].getInNeighbor(i);
        
        // int get_thread_id_from_range(const std::vector<std::vector<uintV>>& ranges, uintV node)
        if(get_thread_id_from_range(ranges,in_neighbor)!=-1)
        {
          temp_thread_flags[get_thread_id_from_range(ranges,in_neighbor)] = 1;
        }

      }
      // now make the flag value, for example 15 means all 4 threads need to acquire lock
      //was here
    for(int i=0;i<thread_count;++i){
      if(temp_thread_flags[i]){
        temp_flag += std::pow(2,i);
      }
    }
    lock_flags[v] = temp_flag;

    }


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
        threads[i] = std::thread(pageRankParallel, i, std::ref(g), points, (i * points_per_thread), max_iters, n, std::cref(lock_flags), std::ref(locks));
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
