#include "core/graph.h"
#include "core/utils.h"
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>
#include <thread>

long countTriangles(uintV *u_inNeighs, uintE u_inDegree, uintV *v_outNeighs, uintE v_outDegree,
                     uintV u, uintV v) {

  uintE i = 0, j = 0; // indexes for u_inNeighs and v_outNeighs
  long count = 0;

  if (u == v)
    return count;

  while ((i < u_inDegree) && (j < v_outDegree)) {
    if (u_inNeighs[i] == v_outNeighs[j]) {
      if ((u_inNeighs[i] != u) && (u_inNeighs[i] != v)) {
        count++;
      }
      i++;
      j++;
    } else if (u_inNeighs[i] < v_outNeighs[j]) {
      i++;
    } else {
      j++;
    }
  }
  return count;
}

void triangleCountSerial(Graph &g) {
  std::thread threads[4];
  uintV n = g.n_;
  long triangle_count = 0;
  double time_taken = 0.0;
  timer t1;

  // The outNghs and inNghs for a given vertex are already sorted

  // Create threads and distribute the work across T threads
  // -------------------------------------------------------------------
  t1.start();
  // Process each edge <u,v>
  //std::cout<<n<<std::endl;
  for (uintV u = 0; u < n; u++) {
    //std::cout<<"current u:"<<u<<"\n";
    // For each outNeighbor v, find the intersection of inNeighbor(u) and
    // outNeighbor(v)
    uintE out_degree = g.vertices_[u].getOutDegree();
    for (uintE i = 0; i < out_degree; i++) {
      //std::cout<<g.vertices_[u].getOutNeighbor(i)<<" is outNeigh of "<<u<<"\n";
      uintV v = g.vertices_[u].getOutNeighbor(i);
      triangle_count += countTriangles(g.vertices_[u].getInNeighbors(),
                                       g.vertices_[u].getInDegree(),
                                       g.vertices_[v].getOutNeighbors(),
                                       g.vertices_[v].getOutDegree(), u, v);
    }
  }
  time_taken = t1.stop();
  // -------------------------------------------------------------------
  // Here, you can just print the number of non-unique triangles counted by each
  // thread std::cout << "thread_id, triangle_count, time_taken\n"; Print the
  // above statistics for each thread Example output for 2 threads: thread_id,
  // triangle_count, time_taken 1, 102, 0.12 0, 100, 0.12

  // Print the overall statistics
  std::cout << "Number of triangles : " << triangle_count << "\n";
  std::cout << "Number of unique triangles : " << triangle_count / 3 << "\n";
  std::cout << "Time taken (in seconds) : " << std::setprecision(TIME_PRECISION)
            << time_taken << "\n";
}

int main(int argc, char *argv[]) {
  cxxopts::Options options(
      "triangle_counting_serial",
      "Count the number of triangles using serial and parallel execution");
  options.add_options(
      "custom",
      {
          {"nWorkers", "Number of workers",
           cxxopts::value<uint>()->default_value(DEFAULT_NUMBER_OF_WORKERS)},
          {"inputFile", "Input graph file path",
           cxxopts::value<std::string>()->default_value(
               "/scratch/input_graphs/roadNet-CA")},
      });

  auto cl_options = options.parse(argc, argv);
  uint n_workers = cl_options["nWorkers"].as<uint>();
  std::string input_file_path = cl_options["inputFile"].as<std::string>();
  std::cout << std::fixed;
  std::cout << "Number of workers : " << n_workers << "\n";

  Graph g;
  std::cout << "Reading graph\n";
  g.readGraphFromBinary<int>(input_file_path);
  std::cout << "Created graph\n";

  triangleCountSerial(g);

  return 0;
}
