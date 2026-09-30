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

//global variables
const uint thread_count=4;
//a barrier between phase 1 and 2
CustomBarrier my_barrier(4);
// a lock
std::mutex common_lock;
// store PRs
PageRankType ranks[thread_count];
// times
double thread_time_stamps[thread_count];

void pageRankParallel_worker(Graph& g, uintV n, PageRankType* pr_curr,
   PageRankType* pr_next, uint leftovers, int id){

  const uintV tid = static_cast<uintV>(id);
  const uintV start = tid * n + (tid < leftovers ? tid : leftovers);
  const uintV end = start + n + (tid < leftovers ? 1 : 0);

  // Push based pagerank
  timer t1;
  double time_taken = 0.0;
  PageRankType local_sum=0;
  // Create threads and distribute the work across T threads
  // -------------------------------------------------------------------
  t1.start();
  //-----------------------------------
    //Phase 1
    for (uintV u = start; u < end; u++) {
                uintE out_degree = g.vertices_[u].getOutDegree();
                for (uintE i = 0; i < out_degree; i++) {
                  uintV v = g.vertices_[u].getOutNeighbor(i); // find all outgoing neighs of u
                  // if x is outNeighbor for both a, b , the nwe have a conflict,..
                  {
                  std::lock_guard<std::mutex> lock(common_lock);
                  pr_next[v] += (pr_curr[u] / out_degree); //add u to V's PR
                  }
                }
    } 
    // wait for all vertices to update their outNeighbors!
    my_barrier.wait();
            // phase 2
            // accumulate and set pr_curr
            for (uintV v = start; v < end; v++) {
              pr_next[v] = PAGE_RANK(pr_next[v]);
              // reset pr_curr for the next iteration
              pr_curr[v] = pr_next[v];
              local_sum+=pr_curr[v];
              pr_next[v] = 0.0;
            }
  //-----------------------------------
  
  //ranks[id] = local_sum;
  
  thread_time_stamps[id] = t1.stop();

}

void pageRankParallel(Graph &g, int max_iters) {
  uintV n = g.n_;
  // {
  //   std::lock_guard<std::mutex> lock(common_lock);
  // }

  //Distribute the vertices evenly between Threads for Phase 1 and Phase 2
  uint vertices_per_thread = n/thread_count;
  uint leftover = n - (vertices_per_thread * thread_count);


  std::thread threads[thread_count];
  PageRankType *pr_curr = new PageRankType[n];
  PageRankType *pr_next = new PageRankType[n];

  //set inits
  for (uintV i = 0; i < n; i++) {
    pr_curr[i] = INIT_PAGE_RANK;
    pr_next[i] = 0.0;
  }
  
  
  // -------------------------------------------------------------------
  // std::cout << "thread_id, time_taken\n";
  // Print the above statistics for each thread
  // Example output for 2 threads:
  // thread_id, time_taken
  // 0, 0.12
  // 1, 0.12

  timer parallel_timer;
  parallel_timer.start();
  for (int iter = 0; iter < max_iters; iter++) { // do it for several iterations !
    // for each vertex 'u', process all its outNeighbors 'v'
    // u wants to tell its current PR to all its outgoing Neighs

    // run threads for iters
    // run all threads:
    for(int i=0;i<thread_count;++i){
      threads[i] = std::thread(pageRankParallel_worker, std::ref(g), vertices_per_thread, 
      std::ref(pr_curr), std::ref(pr_next), leftover,i);

    }
    
    //join threads
    for (std::thread &thread : threads) {
      thread.join();
    }

  }

  double time_taken = parallel_timer.stop();
  PageRankType sum_of_page_ranks = 0;
  for (uintV u = 0; u < n; u++) {
    sum_of_page_ranks += pr_curr[u];
  }
  std::cout << std::fixed << std::setprecision(8);
  
  std::cout << "thread_id, time_taken\n";
  for (uint id = 0; id < thread_count; ++id) {
    std::cout << id << ", " << thread_time_stamps[id] << "\n";
  }
  std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
  std::cout << "Time taken (in seconds) : " << time_taken << "\n";
  delete[] pr_curr;
  delete[] pr_next;
}


void pageRankSerial(Graph &g, int max_iters) {
  uintV n = g.n_;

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
  for (int iter = 0; iter < max_iters; iter++) { // do it for several iterations !
    // for each vertex 'u', process all its outNeighbors 'v'
    // u wants to tell its current PR to all its outgoing Neighs
    for (uintV u = 0; u < n; u++) {
                uintE out_degree = g.vertices_[u].getOutDegree();
                for (uintE i = 0; i < out_degree; i++) {
                  uintV v = g.vertices_[u].getOutNeighbor(i); // find all outgoing neighs of u
                  pr_next[v] += (pr_curr[u] / out_degree); //add u to V's PR
                }
    } 
            for (uintV v = 0; v < n; v++) { //for each vertices calculate the PR !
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

  PageRankType sum_of_page_ranks = 0; // after we are done, add all page ranks
  for (uintV u = 0; u < n; u++) {
    sum_of_page_ranks += pr_curr[u];
  }
  std::cout << "Sum of page rank : " << sum_of_page_ranks << "\n";
  std::cout << "Time taken (in seconds) : " << time_taken << "\n";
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
  pageRankParallel(g, max_iterations);

  return 0;
}
