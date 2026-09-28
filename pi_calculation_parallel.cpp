#include "core/utils.h"
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>
#include <atomic>

#define sqr(x) ((x) * (x))
#define DEFAULT_NUMBER_OF_POINTS "12345678"

uint c_const = (uint)RAND_MAX + (uint)1;
inline double get_random_coordinate(uint *random_seed) {
  return ((double)rand_r(random_seed)) / c_const;
}

//global variables
double thread_time_stamps[4];
uint circle_counts[4];


void get_points_in_circle_parallel_2(uint n, uint* id) {


  timer t1;
  uint local_circle_count = 0;
  double x_coord, y_coord;
  uint c_const = (uint)RAND_MAX + (uint)1;
  uint seed=*id;

  t1.start();

  for (uint i = 0; i < n; i++) {
    // we will find the sqaure of these values, so +/- don't matter here
    x_coord = (2.0 * get_random_coordinate(&seed)) - 1.0;
    y_coord = (2.0 * get_random_coordinate(&seed)) - 1.0;

    if ((sqr(x_coord) + sqr(y_coord)) <= 1.0)
      local_circle_count++;
  }

  //update global variables
  thread_time_stamps[*id]=t1.stop();
  circle_counts[*id]= local_circle_count;

}

/*
TODO: implementing a new strategy:

function name: two_phase_get_points_in_circles()

in phase 1 , all 4 threads work equally to generate n/4 random coordinates each
After all threads have finished working in Phase 1, then Phase 2 starts.
In phase 2, all 4 threads work concurrently to check how many of the random coordinates
fall inside the circle, and to a local local_circle_count variable.

at the end each thread writes its result to a refrence variable and done.



*/





void piCalculation(uint n) {



  timer parallel_timer;
  double parallel_time_taken = 0.0;

  //Thread realted variables

  const uint thread_count = 4;

  //let's use a generic ID array thar we can use for both ID and SEED
  uint id[thread_count]; // stores the ID of each thread
  for(int i=0;i<thread_count;++i){
    id[i]=i;
  }
  /*

  std::lock_guard<std::mutex> lock(mtx);

    counter++;
  */

  std::thread threads[thread_count];
  uint thread_circle_points[thread_count]= {};
  double thread_times[thread_count] = {};

  uint points_per_thread = n/thread_count;
  int total_sum = 0;

  //calcualte points for each thread + consider when n not divisible by 4
  uint real_thread_n[thread_count];
  for(int i=0;i<4;++i){
    if(i<3) real_thread_n[i]=points_per_thread;
    else real_thread_n[i]=n-(3*points_per_thread);
  }



//start timer

parallel_timer.start();

  for(uint i=0; i<thread_count;++i){

	threads[i]=std::thread(get_points_in_circle_parallel_2,real_thread_n[i],&id[i]);

  }

  // Wait for all threads before stopping the overall timer.
  for (int i = 0; i < thread_count; ++i) {
    threads[i].join();
  }

parallel_time_taken = parallel_timer.stop();



  // print the header
  std::cout << "thread_id, points_generated, circle_points, time_taken"<<"\n";


  // Sum the circle counts and print each thread's results.

  for(int i=0;i<thread_count;++i){

    std::cout << i << ", " << real_thread_n[i] << ", "
    << circle_counts[i] << ", "
    << std::setprecision(TIME_PRECISION) << thread_time_stamps[i] << "\n";

    total_sum += circle_counts[i];
  }


  //print footer
  double parallel_pi_value = 4.0 * (double)total_sum/(double)n;
  std::cout << "Total points generated : "<<n<<"\n";
  std::cout << "Total points in circle : "<<total_sum<<"\n";
  std::cout << "Result : "<<std::setprecision(VAL_PRECISION)<<parallel_pi_value<<"\n";
  std::cout << "Time taken (in seconds) : " << std::setprecision(TIME_PRECISION)
          << parallel_time_taken << "\n\n";



}

int main(int argc, char *argv[]) {
  // Initialize command line arguments
  cxxopts::Options options("pi_calculation",
                           "Calculate pi using serial and parallel execution");
  options.add_options(
      "custom",
      {
          {"nPoints", "Number of points",
           cxxopts::value<uint>()->default_value(DEFAULT_NUMBER_OF_POINTS)},
          {"nWorkers", "Number of workers",
           cxxopts::value<uint>()->default_value(DEFAULT_NUMBER_OF_WORKERS)},
      });

  auto cl_options = options.parse(argc, argv);
  uint n_points = cl_options["nPoints"].as<uint>();
  uint n_workers = cl_options["nWorkers"].as<uint>();
  std::cout << std::defaultfloat;
  std::cout << "Number of points : " << n_points << "\n";
  std::cout << "Number of workers : " << n_workers << "\n";

  piCalculation(n_points);

  return 0;
}
