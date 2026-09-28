#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=8
#SBATCH --time=10:00
#SBATCH --mem=1G

srun echo "Node: $SLURMD_NODENAME"

srun python3 /scratch/assignment1/test_scripts/pi_calculation_tester.pyc --execPath=/home/nsa163/assignments/cmpt431_A1/pi_calculation_parallel
