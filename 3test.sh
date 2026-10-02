

g++ -std=c++14 -O3 -pthread -DUSE_INT -o page_rank_parallel_lock.o page_rank_parallel_lock.cpp

./page_rank_parallel_lock.o --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted

