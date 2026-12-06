#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/* =========================================================================
 * 1. TASK DEFINITIONS (Identical to Milestone 1 & Milestone 3)
 * ========================================================================= */
#define NUM_TASKS       4
#define HYPERPERIOD_MS  2000

typedef enum {
    POLICY_RM  = 0,  // Rate Monotonic: shortest Period (T) wins
    POLICY_DM  = 1,  // Deadline Monotonic: shortest Relative Deadline (D) wins
    POLICY_EDF = 2   // Earliest Deadline First: closest Absolute Deadline wins
} Policy;

typedef struct {
    int id;
    char name[24];
    bool is_periodic;
    int C;              // Execution time (ms)
    int T;              // Period or min inter-arrival (ms)
    int D;              // Relative deadline (ms)
    int ai_priority;    // Indicative AI priority: 0=NORMAL, 1=HIGH, 2=CRITICAL
} TaskDef;

typedef struct {
    int job_id;
    int task_idx;
    int release_time;
    int abs_deadline;
    int remaining_C;
    int start_time;
    int finish_time;
    int ai_priority;
    bool active;
    bool completed;
    bool missed;
} Job;

#define MAX_JOBS 128

/* =========================================================================
 * 2. SCHEDULING POLICY SELECTORS (RM, DM, EDF)
 * ========================================================================= */
int select_next_job(Job jobs[], int job_count, TaskDef tasks[], Policy policy) {
    int best = -1;

    for (int i = 0; i < job_count; i++) {
        if (!jobs[i].active || jobs[i].completed) continue;

        if (best == -1) {
            best = i;
            continue;
        }

        TaskDef *t_curr = &tasks[jobs[i].task_idx];
        TaskDef *t_best = &tasks[jobs[best].task_idx];

        if (policy == POLICY_RM) {
            // Shortest Period (T) has highest priority
            if (t_curr->T < t_best->T) {
                best = i;
            } else if (t_curr->T == t_best->T && jobs[i].ai_priority > jobs[best].ai_priority) {
                // AI indicative priority acts as tie-breaker without breaking RM rules
                best = i;
            }
        } else if (policy == POLICY_DM) {
            // Shortest Relative Deadline (D) has highest priority
            if (t_curr->D < t_best->D) {
                best = i;
            } else if (t_curr->D == t_best->D && jobs[i].ai_priority > jobs[best].ai_priority) {
                best = i;
            }
        } else if (policy == POLICY_EDF) {
            // Closest Absolute Deadline (release + D) has highest priority
            if (jobs[i].abs_deadline < jobs[best].abs_deadline) {
                best = i;
            } else if (jobs[i].abs_deadline == jobs[best].abs_deadline &&
                       jobs[i].ai_priority > jobs[best].ai_priority) {
                // AI priority breaks exact deadline ties (e.g., T2 vs T3 at t=300ms)
                best = i;
            }
        }
    }
    return best;
}

/* =========================================================================
 * 3. DISCRETE-TIME TICK SIMULATOR (1 tick = 1 ms)
 * ========================================================================= */
void run_simulation(const char *scenario_name, TaskDef base_tasks[], Policy policy, bool overload_mode) {
    const char *policy_names[] = {"RATE MONOTONIC (RM)", "DEADLINE MONOTONIC (DM)", "EARLIEST DEADLINE FIRST (EDF)"};

    TaskDef tasks[NUM_TASKS];
    memcpy(tasks, base_tasks, sizeof(tasks));

    // In overload mode, multiply execution times to push CPU utilization > 100%
    if (overload_mode) {
        tasks[0].C = 320; // T1: 320 / 1000 = 32%
        tasks[1].C = 220; // T2: 220 / 500  = 44%
        tasks[2].C = 250; // T3: 250 / 1000 = 25%
        tasks[3].C = 400; // T4: 400 / 2000 = 20% -> Total U = 121% (Overload!)
    }

    double U = 0.0;
    for (int i = 0; i < NUM_TASKS; i++) {
        U += (double)tasks[i].C / (double)tasks[i].T;
    }

    printf("\n================================================================================\n");
    printf("SCENARIO: %s | POLICY: %s | CPU Utilization U = %.2f%%\n",
           scenario_name, policy_names[policy], U * 100.0);
    printf("================================================================================\n");

    Job jobs[MAX_JOBS];
    int job_count = 0;
    int task_release_seq[NUM_TASKS] = {0};

    // Sporadic trigger instants for T3 (decision_maker)
    int sporadic_arrivals[] = {100, 1100};
    int num_sporadic = 2;

    int prev_running_task = -2; // -1 = IDLE
    int seg_start = 0;

    printf("Gantt Chart (0 to %d ms):\n  ", HYPERPERIOD_MS);

    for (int t = 0; t < HYPERPERIOD_MS; t++) {
        // 1. Release periodic tasks at multiples of T
        for (int i = 0; i < NUM_TASKS; i++) {
            if (tasks[i].is_periodic && (t % tasks[i].T == 0)) {
                task_release_seq[i]++;
                jobs[job_count++] = (Job){
                    .job_id = task_release_seq[i],
                    .task_idx = i,
                    .release_time = t,
                    .abs_deadline = t + tasks[i].D,
                    .remaining_C = tasks[i].C,
                    .start_time = -1,
                    .finish_time = -1,
                    .ai_priority = tasks[i].ai_priority,
                    .active = true,
                    .completed = false,
                    .missed = false
                };
            }
        }

        // 2. Release sporadic task T3 (index 2) at simulated surge instants
        for (int s = 0; s < num_sporadic; s++) {
            if (t == sporadic_arrivals[s]) {
                task_release_seq[2]++;
                jobs[job_count++] = (Job){
                    .job_id = task_release_seq[2],
                    .task_idx = 2,
                    .release_time = t,
                    .abs_deadline = t + tasks[2].D,
                    .remaining_C = tasks[2].C,
                    .start_time = -1,
                    .finish_time = -1,
                    .ai_priority = 2, // AI flagged HIGH/CRITICAL surge!
                    .active = true,
                    .completed = false,
                    .missed = false
                };
            }
        }

        // 3. Pick highest-priority ready job
        int chosen = select_next_job(jobs, job_count, tasks, policy);
        int running_task = (chosen == -1) ? -1 : jobs[chosen].task_idx;

        // Print Gantt segment whenever context switches
        if (running_task != prev_running_task) {
            if (t > 0) {
                if (prev_running_task == -1)
                    printf("[%d-%d: IDLE] ", seg_start, t);
                else
                    printf("[%d-%d: T%d] ", seg_start, t, prev_running_task + 1);
            }
            seg_start = t;
            prev_running_task = running_task;
        }

        // 4. Execute 1 ms of CPU work
        if (chosen != -1) {
            if (jobs[chosen].start_time == -1) {
                jobs[chosen].start_time = t;
            }
            jobs[chosen].remaining_C--;
            if (jobs[chosen].remaining_C == 0) {
                jobs[chosen].finish_time = t + 1;
                jobs[chosen].completed = true;
                jobs[chosen].active = false;
                if (jobs[chosen].finish_time > jobs[chosen].abs_deadline) {
                    jobs[chosen].missed = true;
                }
            }
        }
    }

    // Close final Gantt block
    if (prev_running_task == -1)
        printf("[%d-%d: IDLE]\n\n", seg_start, HYPERPERIOD_MS);
    else
        printf("[%d-%d: T%d]\n\n", seg_start, HYPERPERIOD_MS, prev_running_task + 1);

    // Print Job Verification Table
    int missed_count = 0;
    printf("%-6s %-16s %-8s %-8s %-8s %-10s %-10s\n",
           "Job", "Task", "Release", "Start", "Finish", "Deadline", "Status");
    printf("------------------------------------------------------------------------\n");
    for (int i = 0; i < job_count; i++) {
        TaskDef *tk = &tasks[jobs[i].task_idx];
        char job_label[16];
        snprintf(job_label, sizeof(job_label), "T%d.%d", tk->id, jobs[i].job_id);

        if (!jobs[i].completed) {
            missed_count++;
            printf("%-6s %-16s %-8d %-8d %-8s %-10d MISSED (Unfinished)\n",
                   job_label, tk->name, jobs[i].release_time, jobs[i].start_time,
                   "N/A", jobs[i].abs_deadline);
        } else {
            if (jobs[i].missed) missed_count++;
            printf("%-6s %-16s %-8d %-8d %-8d %-10d %s\n",
                   job_label, tk->name, jobs[i].release_time, jobs[i].start_time,
                   jobs[i].finish_time, jobs[i].abs_deadline,
                   jobs[i].missed ? "MISSED" : "OK");
        }
    }
    printf("------------------------------------------------------------------------\n");
    printf("SUMMARY (%s): %d / %d jobs met deadlines | Total Missed = %d\n",
           policy_names[policy], job_count - missed_count, job_count, missed_count);
}

/* =========================================================================
 * 4. MAIN: COMPARE RM, DM, AND EDF UNDER NORMAL & OVERLOAD CONDITIONS
 * ========================================================================= */
int main(void) {
    TaskDef tasks[NUM_TASKS] = {
        {1, "queue_monitor",   true,  20, 1000, 1000, 1}, // T1
        {2, "arrival_updater", true,  15,  500,  300, 0}, // T2 (D < T!)
        {3, "decision_maker",  false, 30, 1000,  200, 2}, // T3 (Sporadic, D=200ms)
        {4, "system_logger",   true,  25, 2000, 2000, 0}  // T4
    };

    printf("********************************************************************************\n");
    printf("*      AI SMART AIRPORT - MILESTONE 5: RM vs DM vs EDF SCHEDULER SIMULATOR     *\n");
    printf("********************************************************************************\n");

    // Part A: Normal Load (U = 9.25%)
    run_simulation("NORMAL LOAD", tasks, POLICY_RM,  false);
    run_simulation("NORMAL LOAD", tasks, POLICY_DM,  false);
    run_simulation("NORMAL LOAD", tasks, POLICY_EDF, false);

    // Part B: Overload Stress Test (U = 121.0%)
    run_simulation("OVERLOAD STRESS TEST", tasks, POLICY_RM,  true);
    run_simulation("OVERLOAD STRESS TEST", tasks, POLICY_DM,  true);
    run_simulation("OVERLOAD STRESS TEST", tasks, POLICY_EDF, true);

    return 0;
}