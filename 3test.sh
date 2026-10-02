

g++ -std=c++14 -O3 -pthread -DUSE_INT -o page_rank_p.o page_rank_p.cpp

./page_rank_p.o --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted

