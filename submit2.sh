#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --time=02:00
#SBATCH --mem=1G
#SBATCH --partition=slow


srun /home/$USER/assignments/cmpt431_A1/triangle_counting_parallel.o --nWorkers 4 --inputFile "testGraphConverted"
