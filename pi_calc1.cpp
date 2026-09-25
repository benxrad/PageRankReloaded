#include "core/utils.h"
#include <functional>
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>

#define sqr(x) ((x) * (x))
#define DEFAULT_NUMBER_OF_POINTS "12345678"

uint c_const = (uint)RAND_MAX + (uint)1;
inline double get_random_coordinate(uint *random_seed) {
  return ((double)rand_r(random_seed)) / c_const;
}
//this is the serial implementation
uint get_points_in_circle(uint n, uint random_seed) {
  uint circle_count = 0;
  double x_coord, y_coord;
  for (uint i = 0; i < n; i++) {
    x_coord = (2.0 * get_random_coordinate(&random_seed)) - 1.0;
    y_coord = (2.0 * get_random_coordinate(&random_seed)) - 1.0;
    if ((sqr(x_coord) + sqr(y_coord)) <= 1.0)
      circle_count++;
  }
  return circle_count;
}
//parallel implementation of get_points_in_circle_parrallel
// each thread will store the number of circles in its own dedicated variable> no locks needed
// thread receives n:total points, random seed, address of the var to write to
//
void get_points_in_circle_parallel(uint id, uint n, uint random_seed,uint& circle_count,
                                   double& time_taken) {
  timer t1;
  t1.start();
 circle_count = 0;
  double x_coord, y_coord;
  for (uint i = 0; i < n; i++) {
    x_coord = (2.0 * get_random_coordinate(&random_seed)) - 1.0;
    y_coord = (2.0 * get_random_coordinate(&random_seed)) - 1.0;
    if ((sqr(x_coord) + sqr(y_coord)) <= 1.0)
      circle_count++;
  }
  time_taken = t1.stop();
	// std::cout<<"thread seed:"<<random_seed<<"\n"<<
  // ", total numbers:"<<n<<"\n"<<
  // ", circle points:"<<circle_count<<"\n"
  // ", threadid:"<<id<<"\n"
  // ;
}

void piCalculation(uint n) {
  timer serial_timer;
  timer parallel_timer;
  //double time_taken = 0.0;
  double parallel_time_taken = 0.0;
  //uint random_seed = 1;

  //serial_timer.start();
  // Create threads and distribute the work across T threads
  
  //Thread realted variables
  const int thread_count = 4;
  std::thread threads[thread_count];
  uint thread_circle_points[thread_count]= {};
  double thread_times[thread_count] = {};
  uint thread_random_seeds[thread_count]={};
  int points_per_thread = n/thread_count;
  int total_sum =0;

  //generate random seeds
  for(int i=0;i<thread_count;++i){
	// generates random seeds for each thread
  	thread_random_seeds[i] = i+1;
  }
  
//start timer
parallel_timer.start();

  //testing thread functionality
  for(uint i=0; i<thread_count;++i){
    //i is both thread_id and threa_seed
	threads[i]=std::thread(get_points_in_circle_parallel,i,points_per_thread,thread_random_seeds[i],std::ref(thread_circle_points[i]),std::ref(thread_times[i]));

  } 
  
  // Wait for all threads before stopping the overall timer.
  for (int i = 0; i < thread_count; ++i) {
    threads[i].join();
  }
  parallel_time_taken = parallel_timer.stop();

  // print the header

  std::cout << "Number of points : "<<n<<"\n";
  std::cout << "Number of workers : "<<thread_count<<"\n";
  std::cout << "thread_id, points_generated, circle_points, time_taken"<<thread_count<<"\n";


  // Sum the circle counts and print each thread's results.

  for(int i=0;i<thread_count;++i){
    //print number of circle_points:
    //std::cout<<"count: "<<thread_circle_points[i]<<"\n";

    //print each thread's record

    std::cout << i << ", " << points_per_thread << ", "
    << thread_circle_points[i] << ", "
    << std::setprecision(TIME_PRECISION) << thread_times[i] << "\n";


    total_sum += thread_circle_points[i];
  }
  
  
  //print footer
  double parallel_pi_value = 4.0 * (double)total_sum/(double)n;
  std::cout << "Total points generated : "<<n<<"\n";
  std::cout << "Total points in circle : "<<total_sum<<"\n";
  std::cout << "Result : "<<std::setprecision(VAL_PRECISION)<<parallel_pi_value<<"\n";
  std::cout << "Time taken (in seconds) : " << std::setprecision(TIME_PRECISION)
          << parallel_time_taken << "\n";
  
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
  std::cout << std::fixed;
  std::cout << "Number of points : " << n_points << "\n";
  std::cout << "Number of workers : " << n_workers << "\n";

  piCalculation(n_points);

  return 0;
}
