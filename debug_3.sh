g++ -std=c++14 -g -O1 -pthread -DUSE_INT \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  page_rank_parallel.cpp -o page_rank_parallel_debug

./page_rank_parallel_debug --nWorkers 4 --nIterations 10 \
  --inputFile /scratch/input_graphs/lj
