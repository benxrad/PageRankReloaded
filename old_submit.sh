#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --time=02:00
#SBATCH --mem=1G
#SBATCH --partition=slow

srun echo $SLURMD_NODENAME    # Used for debugging
srun /home/$USER/assignments/assignment1/pi_calculation --nPoints 12345678 --nWorkers 4
