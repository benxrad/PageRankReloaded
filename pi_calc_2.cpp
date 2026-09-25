#include "core/utils.h"
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>
#include <functional>
#include <memory>

#define sqr(x) ((x) * (x))
#define DEFAULT_NUMBER_OF_POINTS "12345678"

uint c_const = (uint)RAND_MAX + (uint)1;
inline double get_random_coordinate(uint *random_seed) {
  return ((double)rand_r(random_seed)) / c_const;
}

uint thread_time_stamps[4];

//coordinate is between 0 and 1
//parallel implementation of get_points_in_circle_parrallel
// Each thread counts locally and writes to its own array element.
// The main thread sums the counts after joining all workers.
//
void get_points_in_circle_parallel(uint n, uint random_seed, uint* circle_count,
                                   double* time_taken) {
  timer t1;
  uint local_seed = random_seed;
  uint local_circle_count = 0;
  double x_coord, y_coord;
  uint c_const = (uint)RAND_MAX + (uint)1;

  t1.start();

  for (uint i = 0; i < n; i++) {
    // we will find the sqaure of these values, so +/- don't matter here
    x_coord = ((double)rand_r(&local_seed)) / c_const;
    y_coord = ((double)rand_r(&local_seed)) / c_const;

    if ((sqr(x_coord) + sqr(y_coord)) <= 1.0)
      local_circle_count++;
  }
  //*time_taken = t1.stop();
  thread_time_stamps[random_seed]=t1.stop();

  *circle_count = local_circle_count;

}

void two_phase_get_points_in_circles(uint n, uint random_seed,
                                     uint& circle_count, double& time_taken,
                                     CustomBarrier& phase_barrier) {
  struct Point {
    double x, y;
  };
  timer t;
  t.start();
  std::unique_ptr<Point[]> points(new Point[n]);
  uint local_seed = random_seed;

  for (uint i = 0; i < n; ++i) {
    points[i].x = get_random_coordinate(&local_seed);
    points[i].y = get_random_coordinate(&local_seed);
  }

  phase_barrier.wait();

  uint local_circle_count = 0;
  for (uint i = 0; i < n; ++i) {
    local_circle_count +=
        (sqr(points[i].x) + sqr(points[i].y)) <= 1.0;
  }

  circle_count = local_circle_count;
  time_taken = t.stop();
}





void piCalculation(uint n) {

  timer parallel_timer;
  double parallel_time_taken = 0.0;

  //Thread realted variables

  const uint thread_count = 4;
  CustomBarrier phase_barrier(thread_count);
  std::thread threads[thread_count];
  uint thread_circle_points[thread_count]= {};
  double thread_times[thread_count] = {};

  uint points_per_thread = n/thread_count;
  int total_sum = 0;





//start timer

parallel_timer.start();

  //testing thread functionality
  for(uint i=0; i<thread_count;++i){
    //i is both thread_id and threa_seed
	threads[i]=std::thread(two_phase_get_points_in_circles,points_per_thread,i,std::ref(thread_circle_points[i]),std::ref(thread_times[i]),std::ref(phase_barrier));

  } 
 
  // Wait for all threads before stopping the overall timer.
  for (int i = 0; i < thread_count; ++i) {
    threads[i].join();
  }
//  parallel_time_taken = parallel_timer.stop();
parallel_time_taken = parallel_timer.stop(); 



  // print the header
  std::cout << "thread_id, points_generated, circle_points, time_taken"<<"\n";


  // Sum the circle counts and print each thread's results.

  for(int i=0;i<thread_count;++i){

    // std::cout << i << ", " << points_per_thread << ", "
    // << thread_circle_points[i] << ", "
    // << std::setprecision(TIME_PRECISION) << thread_times[i] << "\n";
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
