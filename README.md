# Reader-Writer Problem Using System V System Calls

## Course
CS311 - Operating Systems

## Semester
Fall 2026

## Project Description
This project implements the classic Reader-Writer synchronization problem
using Linux System V shared memory and semaphores.

The project demonstrates process synchronization, mutual exclusion,
concurrent readers, exclusive writers, and process management.

## Features
- Reader Preference Algorithm
- Writer Preference Algorithm
- System V Shared Memory
- System V Semaphores
- Multiple processes using fork()
- Parent process monitoring using waitpid()
- Reader and writer waiting-time statistics
- Automatic stress testing
- CSV performance reporting
- Execution logging

## Technologies
- C
- Linux / Ubuntu
- GCC
- System V IPC

## Execution

Compile:

```bash
make clean
make
