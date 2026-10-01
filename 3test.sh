

g++ -std=c++14 -O3 -pthread -DUSE_INT -o page_rank_parallel.o page_rank_parallel.cpp

./page_rank_parallel.o --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted

