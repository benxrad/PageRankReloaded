make USE_INT=1 page_rank

sleep(1)

./page_rank --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted
