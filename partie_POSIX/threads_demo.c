#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

/* =========================================================================
 * 1. TASK PARAMETERS (Locked in Milestone 1)
 * ========================================================================= */
#define T1_EXEC_MS      20
#define T1_PERIOD_MS    1000
#define T1_DEADLINE_MS  1000

#define T2_EXEC_MS      15
#define T2_PERIOD_MS    500
#define T2_DEADLINE_MS  300

#define T3_EXEC_MS      30
#define T3_DEADLINE_MS  200   // Sporadic task (tightest deadline)

#define T4_EXEC_MS      25
#define T4_PERIOD_MS    2000
#define T4_DEADLINE_MS  2000

#define MAX_LANES       6
#define WAIT_THRESHOLD  15.0
#define SIM_DURATION_S  6     // Run demo for 6 seconds

/* =========================================================================
 * 2. SHARED MOCK STATE & SYNCHRONIZATION PRIMITIVES
 * (Will later connect to Raslen's Mutex/TCP & Aziza's Python AI)
 * ========================================================================= */
typedef struct {
    int queue_count;
    int open_lanes;
    double arrival_rate_per_min;
    double wait_time_estimate_min;
    char priority_level[16];
    char action[40];
} MockCheckpointState;

MockCheckpointState state = {
    .queue_count = 45,
    .open_lanes = 2,
    .arrival_rate_per_min = 8.0,
    .wait_time_estimate_min = 9.5,
    .priority_level = "NORMAL",
    .action = "NO_ACTION"
};

pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;

// Sporadic trigger for T3 (decision_maker)
pthread_mutex_t trigger_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  trigger_cond  = PTHREAD_COND_INITIALIZER;
bool decision_pending = false;
double t3_release_time_ms = 0.0;

volatile bool keep_running = true;
struct timespec program_start;

/* =========================================================================
 * 3. HIGH-RESOLUTION TIMING HELPERS (Windows MinGW & Linux Compatible)
 * ========================================================================= */
double get_elapsed_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - program_start.tv_sec) * 1000.0 +
           (now.tv_nsec - program_start.tv_nsec) / 1e6;
}

// Simulates real CPU execution time (C) without yielding the CPU like sleep()
void burn_cpu_ms(int duration_ms) {
    double start = get_elapsed_ms();
    volatile double dummy = 0.0;
    while ((get_elapsed_ms() - start) < (double)duration_ms) {
        dummy += 1.0001; // Prevent compiler optimization
    }
}

void sleep_ms(long ms) {
    if (ms <= 0) return;
    struct timespec req;
    req.tv_sec = ms / 1000;
    req.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&req, NULL);
}

/* =========================================================================
 * 4. THREAD FUNCTIONS (T1, T2, T3, T4)
 * ========================================================================= */

// T1: queue_monitor (Periodic: T = 1000 ms, C = 20 ms, D = 1000 ms)
void* task_queue_monitor(void* arg) {
    (void)arg;
    int cycle = 0;
    double next_release = 0.0;

    while (keep_running) {
        double release_t = get_elapsed_ms();
        double start_t   = release_t;
        cycle++;

        // Simulate realistic queue evolution & mock AI prediction
        pthread_mutex_lock(&state_mutex);
        if (cycle == 2 || cycle == 4) {
            // Simulate passenger surge!
            state.queue_count = 85;
            state.wait_time_estimate_min = 18.5; // > 15.0 threshold
            strcpy(state.priority_level, "HIGH");
            strcpy(state.action, "ALERT_AND_RECOMMEND_EXTRA_LANE");
        } else {
            state.queue_count = 40;
            state.wait_time_estimate_min = 8.0;
            strcpy(state.priority_level, "NORMAL");
            strcpy(state.action, "NO_ACTION");
        }
        int q = state.queue_count;
        int lanes = state.open_lanes;
        double wait_est = state.wait_time_estimate_min;
        pthread_mutex_unlock(&state_mutex);

        // Simulate CPU work (20 ms)
        burn_cpu_ms(T1_EXEC_MS);

        double end_t = get_elapsed_ms();
        double exec_dur = end_t - start_t;
        double response_t = end_t - release_t;

        printf("[%7.1f ms] T1 (queue_monitor)   | C_meas: %5.2f ms | Resp: %5.2f/%d ms [%s] | Queue=%d, Lanes=%d, EstWait=%.1f min\n",
               start_t, exec_dur, response_t, T1_DEADLINE_MS,
               (response_t <= T1_DEADLINE_MS) ? "OK" : "MISSED",
               q, lanes, wait_est);

        // If wait exceeds threshold, trigger sporadic task T3!
        if (wait_est > WAIT_THRESHOLD) {
            pthread_mutex_lock(&trigger_mutex);
            decision_pending = true;
            t3_release_time_ms = get_elapsed_ms();
            pthread_cond_signal(&trigger_cond);
            pthread_mutex_unlock(&trigger_mutex);
        }

        next_release += T1_PERIOD_MS;
        sleep_ms((long)(next_release - get_elapsed_ms()));
    }
    return NULL;
}

// T2: arrival_updater (Periodic: T = 500 ms, C = 15 ms, D = 300 ms)
void* task_arrival_updater(void* arg) {
    (void)arg;
    double next_release = 0.0;

    while (keep_running) {
        double release_t = get_elapsed_ms();
        double start_t   = release_t;

        pthread_mutex_lock(&state_mutex);
        state.arrival_rate_per_min = 9.0 + (rand() % 6); // 9 to 14 pax/min
        double rate = state.arrival_rate_per_min;
        pthread_mutex_unlock(&state_mutex);

        // Simulate CPU work (15 ms)
        burn_cpu_ms(T2_EXEC_MS);

        double end_t = get_elapsed_ms();
        double exec_dur = end_t - start_t;
        double response_t = end_t - release_t;

        printf("[%7.1f ms] T2 (arrival_updater) | C_meas: %5.2f ms | Resp: %5.2f/%d ms [%s] | ArrivalRate=%.1f pax/min\n",
               start_t, exec_dur, response_t, T2_DEADLINE_MS,
               (response_t <= T2_DEADLINE_MS) ? "OK" : "MISSED",
               rate);

        next_release += T2_PERIOD_MS;
        sleep_ms((long)(next_release - get_elapsed_ms()));
    }
    return NULL;
}

// T3: decision_maker (Sporadic: C = 30 ms, D = 200 ms)
void* task_decision_maker(void* arg) {
    (void)arg;

    while (keep_running) {
        pthread_mutex_lock(&trigger_mutex);
        while (!decision_pending && keep_running) {
            pthread_cond_wait(&trigger_cond, &trigger_mutex);
        }
        if (!keep_running) {
            pthread_mutex_unlock(&trigger_mutex);
            break;
        }
        double release_t = t3_release_time_ms;
        decision_pending = false;
        pthread_mutex_unlock(&trigger_mutex);

        double start_t = get_elapsed_ms();

        // Simulate CPU work (30 ms)
        burn_cpu_ms(T3_EXEC_MS);

        // Execute decision safely under mutex
        pthread_mutex_lock(&state_mutex);
        char current_action[40];
        char prio[16];
        strcpy(current_action, state.action);
        strcpy(prio, state.priority_level);
        if (strcmp(current_action, "ALERT_AND_RECOMMEND_EXTRA_LANE") == 0 && state.open_lanes < MAX_LANES) {
            state.open_lanes++;
        }
        int updated_lanes = state.open_lanes;
        pthread_mutex_unlock(&state_mutex);

        double end_t = get_elapsed_ms();
        double exec_dur = end_t - start_t;
        double response_t = end_t - release_t;

        printf("[%7.1f ms] >>> T3 (decision_maker) [SPORADIC - AI Prio: %s] | C_meas: %5.2f ms | Resp: %5.2f/%d ms [%s] | Action=%s (OpenLanes=%d)\n",
               start_t, prio, exec_dur, response_t, T3_DEADLINE_MS,
               (response_t <= T3_DEADLINE_MS) ? "OK" : "MISSED",
               current_action, updated_lanes);
    }
    return NULL;
}

// T4: system_logger (Periodic: T = 2000 ms, C = 25 ms, D = 2000 ms)
void* task_system_logger(void* arg) {
    (void)arg;
    double next_release = 0.0;

    while (keep_running) {
        double release_t = get_elapsed_ms();
        double start_t   = release_t;

        pthread_mutex_lock(&state_mutex);
        int q = state.queue_count;
        int l = state.open_lanes;
        double r = state.arrival_rate_per_min;
        double w = state.wait_time_estimate_min;
        pthread_mutex_unlock(&state_mutex);

        // Simulate CPU work (25 ms)
        burn_cpu_ms(T4_EXEC_MS);

        double end_t = get_elapsed_ms();
        double exec_dur = end_t - start_t;
        double response_t = end_t - release_t;

        printf("[%7.1f ms] T4 (system_logger)   | C_meas: %5.2f ms | Resp: %5.2f/%d ms [%s] | SNAPSHOT: Q=%d, Lanes=%d, Rate=%.1f, Wait=%.1f\n",
               start_t, exec_dur, response_t, T4_DEADLINE_MS,
               (response_t <= T4_DEADLINE_MS) ? "OK" : "MISSED",
               q, l, r, w);

        next_release += T4_PERIOD_MS;
        sleep_ms((long)(next_release - get_elapsed_ms()));
    }
    return NULL;
}

/* =========================================================================
 * 5. MAIN ENTRY POINT
 * ========================================================================= */
int main(void) {
    srand((unsigned int)time(NULL));
    clock_gettime(CLOCK_MONOTONIC, &program_start);

    printf("=== AI SMART AIRPORT: MILESTONE 3 (POSIX THREADS PROTOTYPE) ===\n");
    printf("Running T1 (1000ms), T2 (500ms), T3 (Sporadic, D=200ms), T4 (2000ms)...\n\n");

    pthread_t th_t1, th_t2, th_t3, th_t4;

    pthread_create(&th_t3, NULL, task_decision_maker, NULL);
    pthread_create(&th_t1, NULL, task_queue_monitor, NULL);
    pthread_create(&th_t2, NULL, task_arrival_updater, NULL);
    pthread_create(&th_t4, NULL, task_system_logger, NULL);

    // Let simulation run for SIM_DURATION_S seconds
    sleep_ms(SIM_DURATION_S * 1000);
    keep_running = false;

    // Wake up T3 so it can exit cleanly
    pthread_mutex_lock(&trigger_mutex);
    pthread_cond_broadcast(&trigger_cond);
    pthread_mutex_unlock(&trigger_mutex);

    pthread_join(th_t1, NULL);
    pthread_join(th_t2, NULL);
    pthread_join(th_t3, NULL);
    pthread_join(th_t4, NULL);

    printf("\n=== SIMULATION COMPLETED ===\n");
    return 0;
}