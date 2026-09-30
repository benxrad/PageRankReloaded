#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --time=02:00
#SBATCH --mem=3G
#SBATCH --partition=slow

srun echo $SLURMD_NODENAME    # Used for debugging
srun ./page_rank_parallel.o --nWorkers 4 --nIterations 3 --inputFile ./testGraphConverted
