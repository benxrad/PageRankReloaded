

g++ -std=c++14 -O3 -pthread -DUSE_INT -o page_rank_ss.o page_rank_ss.cpp

./page_rank_ss.o --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted

