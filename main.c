
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define MUTEX 0
#define RW_MUTEX 1
#define READ_TRY 2
#define WRITE_MUTEX 3

#define MAX_PROCESSES 20

typedef struct {
    int read_count;
    int write_count;

    int total_reads;
    int total_writes;

    int database_value;
    char record[128];

    double reader_wait_total;
    double writer_wait_total;

    double reader_wait_max;
    double writer_wait_max;

    int reader_wait_samples;
    int writer_wait_samples;
} SharedData;

int shmid = -1;
int semid = -1;
SharedData *shared = NULL;

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

/* Function declarations */
void cleanup_system(void);
void display_database(void);
void display_statistics(void);
void display_waiting_statistics(void);
void export_csv(const char *algorithm);

int semaphore_operation(int number, int operation, int undo);

double calculate_wait_time(struct timespec start,
                           struct timespec end);

/* Write execution logs */
void log_event(const char *format, ...)
{
    int fd = open("logs/execution.log",
                  O_WRONLY | O_CREAT | O_APPEND, 0644);

    if (fd == -1)
        return;

    char message[512];
    char final_message[700];

    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    time_t now = time(NULL);
    struct tm tm_info;

    localtime_r(&now, &tm_info);

    char timestamp[40];

    strftime(timestamp, sizeof(timestamp),
             "%Y-%m-%d %H:%M:%S", &tm_info);

    int length = snprintf(final_message,
                          sizeof(final_message),
                          "[%s] %s\n",
                          timestamp, message);

    if (length > 0 && length < (int)sizeof(final_message)) {
        size_t written = 0;

        while (written < (size_t)length) {
            ssize_t result = write(
                fd,
                final_message + written,
                (size_t)length - written
            );

            if (result == -1 && errno == EINTR)
                continue;

            if (result <= 0)
                break;

            written += (size_t)result;
        }
    }

    close(fd);
}

/* System V semaphore operation */
int semaphore_operation(int number, int operation, int undo)
{
    struct sembuf sb;

    sb.sem_num = (unsigned short)number;
    sb.sem_op = (short)operation;

    sb.sem_flg = undo ? SEM_UNDO : 0;

    while (semop(semid, &sb, 1) == -1) {
        if (errno == EINTR)
            continue;

        perror("semop failed");
        return -1;
    }

    return 0;
}

/* Calculate elapsed time */
double calculate_wait_time(struct timespec start,
                           struct timespec end)
{
    return (end.tv_sec - start.tv_sec) +
           (end.tv_nsec - start.tv_nsec) / 1000000000.0;
}

/* Initialize System V shared memory and semaphores */
int initialize_system(void)
{
    shmid = shmget(IPC_PRIVATE, sizeof(SharedData),
                   IPC_CREAT | 0600);

    if (shmid == -1) {
        perror("shmget failed");
        return -1;
    }

    shared = (SharedData *)shmat(shmid, NULL, 0);

    if (shared == (void *)-1) {
        perror("shmat failed");
        shared = NULL;
        cleanup_system();
        return -1;
    }

    memset(shared, 0, sizeof(SharedData));

    shared->database_value = 100;

    strcpy(shared->record, "Initial Database Record");

    semid = semget(IPC_PRIVATE, 4, IPC_CREAT | 0600);

    if (semid == -1) {
        perror("semget failed");
        cleanup_system();
        return -1;
    }

    union semun argument;

    unsigned short values[4] = {1, 1, 1, 1};

    argument.array = values;

    if (semctl(semid, 0, SETALL, argument) == -1) {
        perror("semctl SETALL failed");
        cleanup_system();
        return -1;
    }

    printf("\nSystem initialized successfully!\n");
    printf("System V shared memory created.\n");
    printf("Four System V semaphores initialized.\n");

    log_event("System initialized successfully");

    return 0;
}

/* Reset measurements before each simulation */
void reset_statistics(void)
{
    shared->read_count = 0;
    shared->write_count = 0;

    shared->total_reads = 0;
    shared->total_writes = 0;

    shared->reader_wait_total = 0.0;
    shared->writer_wait_total = 0.0;

    shared->reader_wait_max = 0.0;
    shared->writer_wait_max = 0.0;

    shared->reader_wait_samples = 0;
    shared->writer_wait_samples = 0;

    shared->database_value = 100;

    strcpy(shared->record, "Initial Database Record");
}

/* Record reader waiting time */
void record_reader_wait(double waiting_time)
{
    shared->reader_wait_total += waiting_time;

    if (waiting_time > shared->reader_wait_max)
        shared->reader_wait_max = waiting_time;

    shared->reader_wait_samples++;
}

/* Record writer waiting time */
void record_writer_wait(double waiting_time)
{
    shared->writer_wait_total += waiting_time;

    if (waiting_time > shared->writer_wait_max)
        shared->writer_wait_max = waiting_time;

    shared->writer_wait_samples++;
}

/* Reader-preference reader */
void reader_process(int reader_id)
{
    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    printf("\n[Reader %d] PID: %d started.\n",
           reader_id, getpid());

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->read_count++;

    if (shared->read_count == 1) {
        if (semaphore_operation(RW_MUTEX, -1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    clock_gettime(CLOCK_MONOTONIC, &end);

    double waiting_time = calculate_wait_time(start, end);

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    record_reader_wait(waiting_time);

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    printf("[Reader %d] Reading database. Value: %d\n",
           reader_id, shared->database_value);

    sleep(1);

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->total_reads++;
    shared->read_count--;

    if (shared->read_count == 0) {
        if (semaphore_operation(RW_MUTEX, 1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    log_event("Reader %d completed", reader_id);

    printf("[Reader %d] Finished reading.\n", reader_id);

    _exit(EXIT_SUCCESS);
}

/* Reader-preference writer */
void writer_process(int writer_id)
{
    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    printf("\n[Writer %d] PID: %d started.\n",
           writer_id, getpid());

    if (semaphore_operation(RW_MUTEX, -1, 0) == -1)
        _exit(EXIT_FAILURE);

    clock_gettime(CLOCK_MONOTONIC, &end);

    double waiting_time = calculate_wait_time(start, end);

    record_writer_wait(waiting_time);

    printf("[Writer %d] Writing database...\n", writer_id);

    sleep(1);

    shared->database_value += 10;

    snprintf(shared->record, sizeof(shared->record),
             "Updated by Writer %d", writer_id);

    shared->total_writes++;

    printf("[Writer %d] New database value: %d\n",
           writer_id, shared->database_value);

    log_event("Reader-preference Writer %d completed",
              writer_id);

    if (semaphore_operation(RW_MUTEX, 1, 0) == -1)
        _exit(EXIT_FAILURE);

    printf("[Writer %d] Finished writing.\n", writer_id);

    _exit(EXIT_SUCCESS);
}

/* Writer-preference reader */
void writer_priority_reader(int reader_id)
{
    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    printf("\n[WP Reader %d] PID: %d started.\n",
           reader_id, getpid());

    /* Block readers when writers are waiting */
    if (semaphore_operation(READ_TRY, -1, 0) == -1)
        _exit(EXIT_FAILURE);

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->read_count++;

    /* First reader locks database */
    if (shared->read_count == 1) {
        if (semaphore_operation(RW_MUTEX, -1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    /* Allow other readers */
    if (semaphore_operation(READ_TRY, 1, 0) == -1)
        _exit(EXIT_FAILURE);

    clock_gettime(CLOCK_MONOTONIC, &end);

    double waiting_time = calculate_wait_time(start, end);

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    record_reader_wait(waiting_time);

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    printf("[WP Reader %d] Reading database: %d\n",
           reader_id, shared->database_value);

    sleep(1);

    if (semaphore_operation(MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->total_reads++;
    shared->read_count--;

    if (shared->read_count == 0) {
        if (semaphore_operation(RW_MUTEX, 1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    log_event("Writer-preference Reader %d completed",
              reader_id);

    printf("[WP Reader %d] Finished reading.\n", reader_id);

    _exit(EXIT_SUCCESS);
}

/* Writer-preference writer */
void writer_priority_writer(int writer_id)
{
    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    printf("\n[WP Writer %d] PID: %d started.\n",
           writer_id, getpid());

    /* Protect waiting writer count */
    if (semaphore_operation(WRITE_MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->write_count++;

    /* First waiting writer blocks new readers */
    if (shared->write_count == 1) {
        if (semaphore_operation(READ_TRY, -1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(WRITE_MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    /* Wait for exclusive database access */
    if (semaphore_operation(RW_MUTEX, -1, 0) == -1)
        _exit(EXIT_FAILURE);

    clock_gettime(CLOCK_MONOTONIC, &end);

    double waiting_time = calculate_wait_time(start, end);

    record_writer_wait(waiting_time);

    printf("[WP Writer %d] Writing database...\n",
           writer_id);

    sleep(1);

    shared->database_value += 10;

    snprintf(shared->record, sizeof(shared->record),
             "Updated by Writer %d", writer_id);

    shared->total_writes++;

    printf("[WP Writer %d] New database value: %d\n",
           writer_id, shared->database_value);

    log_event("Writer-preference Writer %d completed",
              writer_id);

    /* Release database */
    if (semaphore_operation(RW_MUTEX, 1, 0) == -1)
        _exit(EXIT_FAILURE);

    /* Update waiting writer count */
    if (semaphore_operation(WRITE_MUTEX, -1, 1) == -1)
        _exit(EXIT_FAILURE);

    shared->write_count--;

    /* Last writer allows readers again */
    if (shared->write_count == 0) {
        if (semaphore_operation(READ_TRY, 1, 0) == -1)
            _exit(EXIT_FAILURE);
    }

    if (semaphore_operation(WRITE_MUTEX, 1, 1) == -1)
        _exit(EXIT_FAILURE);

    printf("[WP Writer %d] Finished writing.\n", writer_id);

    _exit(EXIT_SUCCESS);
}

/* Parent waits for child processes */
void wait_for_process(pid_t pid, const char *type, int id)
{
    int status;

    while (waitpid(pid, &status, 0) == -1) {
        if (errno == EINTR)
            continue;

        perror("waitpid failed");
        return;
    }

    if (WIFEXITED(status)) {
        printf("\n[MONITOR] %s %d | PID: %d | Exit status: %d\n",
               type, id, pid, WEXITSTATUS(status));
    }
    else if (WIFSIGNALED(status)) {
        printf("\n[MONITOR] %s %d | PID: %d | Signal: %d\n",
               type, id, pid, WTERMSIG(status));
    }
}

/* Run selected algorithm */
void run_simulation(int readers, int writers, int algorithm)
{
    if (readers < 1 || readers > MAX_PROCESSES ||
        writers < 1 || writers > MAX_PROCESSES) {
        printf("Process count must be between 1 and 20.\n");
        return;
    }

    reset_statistics();

    pid_t reader_pids[MAX_PROCESSES];
    pid_t writer_pids[MAX_PROCESSES];

    int rc = 0;
    int wc = 0;

    printf("\n====================================\n");

    if (algorithm == 1)
        printf("READER-PREFERENCE SIMULATION\n");
    else
        printf("WRITER-PREFERENCE SIMULATION\n");

    printf("====================================\n");

    /* Create reader processes */
    for (int i = 0; i < readers; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("Reader fork failed");
            break;
        }

        if (pid == 0) {
            if (algorithm == 1)
                reader_process(i + 1);
            else
                writer_priority_reader(i + 1);
        }

        reader_pids[rc++] = pid;
    }

    /* Create writer processes */
    for (int i = 0; i < writers; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("Writer fork failed");
            break;
        }

        if (pid == 0) {
            if (algorithm == 1)
                writer_process(i + 1);
            else
                writer_priority_writer(i + 1);
        }

        writer_pids[wc++] = pid;
    }

    printf("\n[PARENT] Waiting for child processes...\n");

    for (int i = 0; i < rc; i++)
        wait_for_process(reader_pids[i], "Reader", i + 1);

    for (int i = 0; i < wc; i++)
        wait_for_process(writer_pids[i], "Writer", i + 1);

    printf("\nAll child processes have finished.\n");

    display_database();
    display_statistics();
    display_waiting_statistics();

    if (algorithm == 1)
        export_csv("Reader Preference");
    else
        export_csv("Writer Preference");

    log_event("Simulation completed");
}

/* Display database */
void display_database(void)
{
    printf("\n========== DATABASE ==========\n");

    printf("Database Value: %d\n", shared->database_value);

    printf("Database Record: %s\n", shared->record);

    printf("Active Readers: %d\n", shared->read_count);

    printf("==============================\n");
}

/* Display read/write statistics */
void display_statistics(void)
{
    printf("\n========== PROCESS STATISTICS ==========\n");

    printf("Successful Reads: %d\n", shared->total_reads);

    printf("Successful Writes: %d\n", shared->total_writes);

    printf("Database Value: %d\n", shared->database_value);

    printf("========================================\n");
}

/* Display waiting-time statistics */
void display_waiting_statistics(void)
{
    double avg_reader = 0.0;
    double avg_writer = 0.0;

    if (shared->reader_wait_samples > 0)
        avg_reader = shared->reader_wait_total /
                     shared->reader_wait_samples;

    if (shared->writer_wait_samples > 0)
        avg_writer = shared->writer_wait_total /
                     shared->writer_wait_samples;

    printf("\n======= WAITING TIME STATISTICS =======\n");

    printf("Average Reader Wait: %.6f seconds\n",
           avg_reader);

    printf("Average Writer Wait: %.6f seconds\n",
           avg_writer);

    printf("Maximum Reader Wait: %.6f seconds\n",
           shared->reader_wait_max);

    printf("Maximum Writer Wait: %.6f seconds\n",
           shared->writer_wait_max);

    printf("=======================================\n");
}

/* Export results to CSV */
void export_csv(const char *algorithm)
{
    if (mkdir("reports", 0755) == -1 && errno != EEXIST) {
        perror("Cannot create reports directory");
        return;
    }

    FILE *file = fopen("reports/performance_report.csv", "a+");

    if (file == NULL) {
        perror("CSV file creation failed");
        return;
    }

    fseek(file, 0, SEEK_END);

    if (ftell(file) == 0) {
        fprintf(file,
            "Algorithm,Reader Samples,Writer Samples,"
            "Average Reader Wait,Average Writer Wait,"
            "Maximum Reader Wait,Maximum Writer Wait,"
            "Total Reads,Total Writes,Database Value\n");
    }

    double avg_reader = 0.0;
    double avg_writer = 0.0;

    if (shared->reader_wait_samples > 0)
        avg_reader = shared->reader_wait_total /
                     shared->reader_wait_samples;

    if (shared->writer_wait_samples > 0)
        avg_writer = shared->writer_wait_total /
                     shared->writer_wait_samples;

    fprintf(file,
        "\"%s\",%d,%d,%.6f,%.6f,%.6f,%.6f,%d,%d,%d\n",
        algorithm,
        shared->reader_wait_samples,
        shared->writer_wait_samples,
        avg_reader,
        avg_writer,
        shared->reader_wait_max,
        shared->writer_wait_max,
        shared->total_reads,
        shared->total_writes,
        shared->database_value);

    fclose(file);

    printf("\nCSV report saved successfully!\n");
    printf("reports/performance_report.csv\n");
}

/* Automatic stress testing */
void run_stress_test(void)
{
    printf("\n========== AUTOMATIC STRESS TEST ==========\n");

    printf("\nTEST 1: 5 Readers and 5 Writers\n");
    run_simulation(5, 5, 2);

    printf("\nTEST 2: 10 Readers and 10 Writers\n");
    run_simulation(10, 10, 2);

    printf("\nTEST 3: 15 Readers and 10 Writers\n");
    run_simulation(15, 10, 2);

    printf("\n========== STRESS TEST FINISHED ==========\n");
}

/* View execution logs */
void view_logs(void)
{
    FILE *file = fopen("logs/execution.log", "r");

    if (file == NULL) {
        printf("\nNo execution log found.\n");
        return;
    }

    char line[512];

    printf("\n========== EXECUTION LOG ==========\n");

    while (fgets(line, sizeof(line), file))
        printf("%s", line);

    printf("===================================\n");

    fclose(file);
}

/* Clear logs */
void clear_logs(void)
{
    FILE *file = fopen("logs/execution.log", "w");

    if (file == NULL) {
        perror("Unable to clear logs");
        return;
    }

    fclose(file);

    printf("\nExecution logs cleared.\n");
}

/* Clean up System V IPC resources */
void cleanup_system(void)
{
    if (shared != NULL) {
        shmdt(shared);
        shared = NULL;
    }

    if (semid != -1) {
        semctl(semid, 0, IPC_RMID);
        semid = -1;
    }

    if (shmid != -1) {
        shmctl(shmid, IPC_RMID, NULL);
        shmid = -1;
    }

    printf("\nSystem V IPC resources cleaned up.\n");
}

/* Main function */
int main(void)
{
    setbuf(stdout, NULL);

    if (mkdir("logs", 0755) == -1 && errno != EEXIST) {
        perror("Cannot create logs directory");
        return EXIT_FAILURE;
    }

    if (initialize_system() == -1)
        return EXIT_FAILURE;

    int choice;
    int readers;
    int writers;

    while (1) {
        printf("\n\n");
        printf("============================================\n");
        printf("          READER-WRITER SIMULATOR\n");
        printf("          SYSTEM V IMPLEMENTATION\n");
        printf("============================================\n");

        printf("1. Reader Preference Algorithm\n");
        printf("2. Writer Preference Algorithm\n");
        printf("3. Display Database\n");
        printf("4. Display Process Statistics\n");
        printf("5. Display Waiting-Time Statistics\n");
        printf("6. Automatic Stress Testing\n");
        printf("7. Export CSV Report\n");
        printf("8. View Execution Logs\n");
        printf("9. Clear Execution Logs\n");
        printf("10. Exit and Cleanup\n");

        printf("\nEnter your choice: ");

        if (scanf("%d", &choice) != 1) {
            printf("Invalid input. Enter a number.\n");

            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF)
                ;

            continue;
        }

        switch (choice) {

            case 1:
            case 2:

                printf("Enter number of readers (1-20): ");

                if (scanf("%d", &readers) != 1) {
                    printf("Invalid input.\n");
                    break;
                }

                printf("Enter number of writers (1-20): ");

                if (scanf("%d", &writers) != 1) {
                    printf("Invalid input.\n");
                    break;
                }

                run_simulation(readers, writers, choice);

                break;

            case 3:
                display_database();
                break;

            case 4:
                display_statistics();
                break;

            case 5:
                display_waiting_statistics();
                break;

            case 6:
                run_stress_test();
                break;

            case 7:
                export_csv("Manual Export");
                break;

            case 8:
                view_logs();
                break;

            case 9:
                clear_logs();
                break;

            case 10:
                cleanup_system();

                printf("\nProgram terminated successfully.\n");

                return EXIT_SUCCESS;

            default:
                printf("\nInvalid choice. Try again.\n");
        }
    }

    return EXIT_SUCCESS;
}
