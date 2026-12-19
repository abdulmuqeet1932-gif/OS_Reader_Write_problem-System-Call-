
# CS311 Operating Systems Project
## Fall 2026

# Reader-Writer Problem Using System V System Calls

**Course:** CS311 - Operating Systems

**Project Title:** Reader-Writer Problem (System Call)

**Student Name:** [Abdul Muqeet]

**Registration Number:** [2024016]

**Team Members:** Individual Project

**Instructor:** [Safia Baloch]

**Submission Date:** December 2026

---

# 1. Introduction

The Reader-Writer Problem is a classical synchronization problem in Operating Systems.

It involves multiple processes accessing a shared resource called a database.

Reader processes can access the database simultaneously because they only read information. However, writer processes require exclusive access because they modify the shared data.

The main objective is to ensure data consistency and prevent race conditions while allowing concurrent access whenever possible.

This project implements the Reader-Writer Problem using Linux System V Inter-Process Communication (IPC) mechanisms.

# 2. Objectives

- Understand process synchronization.
- Implement mutual exclusion using System V semaphores.
- Share data between processes using System V shared memory.
- Create multiple processes using fork().
- Monitor child processes using waitpid().
- Compare reader-preference and writer-preference algorithms.
- Measure waiting times and generate CSV reports.

# 3. System Design and Implementation

The project is implemented in C on Ubuntu Linux.

The main components are:

### 3.1 Shared Memory

System V shared memory allows multiple processes to access the same database and shared statistics.

System calls used:

- shmget()
- shmat()
- shmdt()
- shmctl()

### 3.2 Semaphores

Semaphores coordinate access to shared resources and protect critical sections.

System calls used:

- semget()
- semop()
- semctl()

### 3.3 Process Creation

The fork() system call creates child processes representing readers and writers.

The parent process uses waitpid() to monitor child-process termination.

### 3.4 Reader Preference

In reader-preference mode, multiple readers can access the database simultaneously.

Writers must wait until active readers finish.

### 3.5 Writer Preference

In writer-preference mode, waiting writers prevent newly arriving readers from entering the reading group.

This reduces the possibility of writer starvation.

# 4. Unique Functions and Features

The project includes the following additional features:

1. **Two synchronization algorithms:** Users can select either reader preference or writer preference.
2. **Waiting-time measurement:** The program records average and maximum reader and writer waiting times.
3. **Process monitoring:** The parent process waits for child processes and reports their termination status.
4. **Automatic stress testing:** Multiple reader/writer combinations can be tested.
5. **CSV reporting:** Performance statistics can be exported to a CSV file.
6. **Execution logging:** Important program events are stored in a log file.

The combination of selectable synchronization algorithms and performance reporting makes the implementation more informative than a basic Reader-Writer simulation.

# 5. System Call and Function Flow Diagram

```mermaid
flowchart TD
    A[Start Program] --> B[Initialize Shared Memory]
    B --> C[Initialize System V Semaphores]
    C --> D[Display Main Menu]
    D --> E[Select Synchronization Algorithm]
    E --> F[Create Reader and Writer Processes using fork]
    F --> G{Process Type}
    G -->|Reader| H[Acquire Reader Synchronization]
    H --> I[Read Shared Database]
    I --> J[Release Reader Synchronization]
    G -->|Writer| K[Acquire Exclusive Access]
    K --> L[Modify Shared Database]
    L --> M[Release Exclusive Access]
    J --> N[Parent waits using waitpid]
    M --> N
    N --> O[Display Statistics and Waiting Times]
    O --> P[Export CSV and Logs]
    P --> Q[Cleanup IPC Resources]
    Q --> R[End]
```

# 6. Commands to Execute the Program

### Step 1: Navigate to the project directory

```bash
cd ~/ReaderWriterProject
```

### Step 2: Compile the program

```bash
make clean
make
```

### Step 3: Execute the program

```bash
./reader_writer
```

### Step 4: Check the CSV report

```bash
cat reports/performance_report.csv
```

### Step 5: View execution logs

```bash
cat logs/execution.log
```

### Step 6: Check IPC resources

```bash
ipcs -m
ipcs -s
```

The program's exit and cleanup option removes the shared memory and semaphore resources created by the application.

# 7. Conclusion

This project demonstrates the implementation of the classical Reader-Writer synchronization problem using Linux System V system calls.

It provides practical understanding of shared memory, semaphores, process creation, mutual exclusion, and process synchronization.

The implementation also compares reader-preference and writer-preference approaches and provides waiting-time statistics, stress testing, and CSV reporting.

The project demonstrates how operating systems coordinate concurrent processes while maintaining data consistency.
