#include "core/graph.h"
#include "core/utils.h"
#include <iomanip>
#include <iostream>
#include <stdlib.h>
#include <thread>
#include <thread>

//in the parallel implementation, each thread works on a bunch of edges
// first, generate 

const uint thread_count =4;

struct thread_data_edge{
  //this struct containts one edge;
  // u->v
  uintV u;
  uintV v;
  uintE u_inDegree;
  uintE v_outDegree;
  
  uintV* u_inNeighbors =(uintV*) malloc((sizeof(uintV))*u_inDegree);
  uintV* v_outNeighbors =(uintV*) malloc((sizeof(uintV))*v_outDegree);

};
//this array of struct, contains all edges
thread_data_edge* edges;

uintV triangle_counts[thread_count];
double thread_time_stamps[thread_count];


void countTriangles_parallel(short id, uintV number_edges, uintV leftover) {
  // if leftover is 0, it means total_edges%thread_count was equal to 0, so no problemo!
  // if leftover != 0 , then we have a problem, the last thread should take care
  // of these leftover edges after its regular job is done.

  long count = 0;
  uintE edge_index = static_cast<uintE>(id);
    
  timer t1;
  // Process number_edges entries, starting at id and stepping by thread_count.
  // each threat reads edges indexes by increments of 4 for exampple:
  //thread 0 reads edges: 0,4,8,9,....
  //thread 1 reads edges: 1,5,9,10,...
  //thread 2 reads edges: 2,6,10,14,..
  //thread 3 reads edges: 3,7,11,15,..
  t1.start();
  for (uintV processed = 0; processed < number_edges;
       ++processed, edge_index += thread_count) {
    const thread_data_edge& edge = edges[edge_index];
    if (edge.u == edge.v)
      continue;

    uintE i = 0, j = 0;
    while (i < edge.u_inDegree && j < edge.v_outDegree) {
      if (edge.u_inNeighbors[i] == edge.v_outNeighbors[j]) {
        if (edge.u_inNeighbors[i] != edge.u &&
            edge.u_inNeighbors[i] != edge.v) {
          ++count;
        }
        ++i;
        ++j;
      } else if (edge.u_inNeighbors[i] < edge.v_outNeighbors[j]) {
        ++i;
      } else {
        ++j;
      }
    }

  }

      //there is leftover and last thread will compute them
      // with +1 increments in the edges[] array index
      if(leftover!=0 && id==(thread_count-1)){
          //leftover=1
          // id==3
          while(leftover!=0){
                // add one to index
                // subtract one from leftover
                edge_index++;
                leftover--;

                const thread_data_edge& edge = edges[edge_index];
                if (edge.u == edge.v){
                  continue;
                }
                //run the search for this leftover edge:
                uintE i = 0, j = 0;
                while (i < edge.u_inDegree && j < edge.v_outDegree) {
                  if (edge.u_inNeighbors[i] == edge.v_outNeighbors[j]) {
                    if (edge.u_inNeighbors[i] != edge.u &&
                        edge.u_inNeighbors[i] != edge.v) {
                      ++count;
                    }
                    ++i;
                    ++j;
                  } else if (edge.u_inNeighbors[i] < edge.v_outNeighbors[j]) {
                    ++i;
                  } else {
                    ++j;
                  }
                }
          }
      
    }

      thread_time_stamps[id]=t1.stop();
      triangle_counts[id] += count;
}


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
  //thread related data

  std::thread threads[thread_count];
  
  //graph info
  uintV n = g.n_;
  uintV total_edges = g.m_; //total # of edges
  edges = (thread_data_edge*) malloc(sizeof(thread_data_edge)* total_edges);



  long triangle_count = 0;
  double time_taken = 0.0;
  timer t1;


  uint edge_counter =0;

  // In this part, pre-compute an array of edges. 
  // Then the array will be partitioned and distributed between threads
  // Each thread has a starting and leap value.
  // 
  // Process each edge <u,v>
  //std::cout<<n<<std::endl;
  for (uintV u = 0; u < n; u++) {
    //std::cout<<"current u:"<<u<<"\n";
    // For each outNeighbor v, find the intersection of inNeighbor(u) and
    // outNeighbor(v)
    uintE out_degree = g.vertices_[u].getOutDegree();
    for (uintE i = 0; i < out_degree; i++) {
      
      uintV v = g.vertices_[u].getOutNeighbor(i);
      // for each u->v
      edges[edge_counter].u = u;
      edges[edge_counter].v = v;
      edges[edge_counter].u_inDegree= g.vertices_[u].getInDegree();
      edges[edge_counter].v_outDegree=g.vertices_[v].getOutDegree();
      edges[edge_counter].u_inNeighbors = g.vertices_[u].getInNeighbors();
      edges[edge_counter].v_outNeighbors = g.vertices_[v].getOutNeighbors();
      
      ++edge_counter;
    }
  }


  // calculate number of edges per thread:

  uintV edges_per_thread = total_edges/thread_count;
  uintV real_thread_n[thread_count];


  uintV leftover = total_edges - (edges_per_thread * (thread_count));


  // ok now we have precomputed edges[]
  //lets run threads
  timer parallel_timer;
  parallel_timer.start();

  for(short i=0;i<thread_count;++i){

      // if there is leftover, let the last thread handle them
      // for exmaple for 5 edges and 4 threads the sequence will look like:
      // [t0] [t1] [t2] [t3] | [t3]
      threads[i] = std::thread(countTriangles_parallel,i,edges_per_thread,leftover);
    
    
  }
  //wait for all threads
  for (int i = 0; i < thread_count; ++i) {
    threads[i].join();
  }

  double parallel_time_taken = parallel_timer.stop();

  // The outNghs and inNghs for a given vertex are already sorted
  // Create threads and distribute the work across T threads
  // -------------------------------------------------------------------
          // t1.start();
          // // Process each edge <u,v>
          // //std::cout<<n<<std::endl;
          // for (uintV u = 0; u < n; u++) {
          //   //std::cout<<"current u:"<<u<<"\n";
          //   // For each outNeighbor v, find the intersection of inNeighbor(u) and
          //   // outNeighbor(v)
          //   uintE out_degree = g.vertices_[u].getOutDegree();
          //   for (uintE i = 0; i < out_degree; i++) {
          //     //std::cout<<g.vertices_[u].getOutNeighbor(i)<<" is outNeigh of "<<u<<"\n";
          //     uintV v = g.vertices_[u].getOutNeighbor(i);
          //     triangle_count += countTriangles(g.vertices_[u].getInNeighbors(),
          //                                      g.vertices_[u].getInDegree(),
          //                                      g.vertices_[v].getOutNeighbors(),
          //                                      g.vertices_[v].getOutDegree(), u, v);
          //   }
          // }
          // time_taken = t1.stop();
  // -------------------------------------------------------------------
  // Here, you can just print the number of non-unique triangles counted by each
  // thread std::cout << "thread_id, triangle_count, time_taken\n"; Print the
  // above statistics for each thread Example output for 2 threads: thread_id,
  // triangle_count, time_taken 1, 102, 0.12 0, 100, 0.12

  // Print the overall statistics
  // std::cout << "Number of triangles : " << triangle_count << "\n";
  // std::cout << "Number of unique triangles : " << triangle_count / 3 << "\n";
  // std::cout << "Time taken (in seconds) : " << std::setprecision(TIME_PRECISION)
  //           << time_taken << "\n";


  // print the parallel statistics:
  unsigned long long parallel_triangle_count = 0;
  std::cout << std::fixed << std::setprecision(6);
  std::cout << "thread_id, triangle_count, time_taken\n";
  for (uint id = 0; id < thread_count; ++id) {
    std::cout << id << ", " << triangle_counts[id] << ", "
              << thread_time_stamps[id] << "\n";
    parallel_triangle_count += triangle_counts[id];
  }
  std::cout << "Number of triangles : " << parallel_triangle_count << "\n";
  std::cout << "Number of unique triangles : "
            << parallel_triangle_count / 3 << "\n";
  std::cout << "Time taken (in seconds) : " << parallel_time_taken << "\n\n";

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
