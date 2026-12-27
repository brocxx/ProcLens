#ifndef PROCLENS_ADVISOR_H
#define PROCLENS_ADVISOR_H

#include <stddef.h>
#include <stdio.h>

#include "groups.h"
#include "../sim/simulation.h"

typedef struct {
    unsigned long root_pid;
    unsigned long long cpu_time_ms;
    unsigned long long memory_kb;
    size_t process_count;
    int cpu_hog;
    int memory_hog;
} AdvisorGroup;

typedef struct {
    AdvisorGroup *groups;
    size_t count;
} AdvisorReport;

typedef enum {
    ADVISOR_ROLE_INTERACTIVE = 0,
    ADVISOR_ROLE_HEAVY_BATCH = 1,
    ADVISOR_ROLE_BROWSER = 2,
    ADVISOR_ROLE_BACKGROUND = 3
} AdvisorRole;

typedef enum {
    ADVISOR_ACTION_PAUSE = 0,
    ADVISOR_ACTION_REDUCE = 1,
    ADVISOR_ACTION_LOWER_PRIORITY = 2
} AdvisorActionKind;

typedef struct {
    char target_group[64];
    AdvisorActionKind kind;
    AdvisorRole role;
    unsigned long long total_burst;
    size_t job_count;
    char title[128];
} AdvisorAction;

typedef struct {
    char problem[192];
    char focus_group[64];
    AdvisorAction actions[4];
    size_t action_count;
} AdvisorDiagnosis;

typedef struct {
    char target_group[64];
    char focus_group[64];
    AdvisorActionKind action;
    SimulationResult before;
    SimulationResult after;
    double before_focus_response;
    double after_focus_response;
    double workload_reduction_pct;
} AdvisorWhatIfResult;

void advisor_report_init(AdvisorReport *report);
void advisor_report_destroy(AdvisorReport *report);
int advisor_analyze(const ProcessGroupSummary *groups, size_t count,
                    AdvisorReport *report);
int advisor_write(FILE *file, const AdvisorReport *report);
int advisor_model_priority_change(const Job *jobs, size_t count,
                                  unsigned long target_pid,
                                  unsigned int modeled_priority,
                                  unsigned long long quantum,
                                  unsigned long long context_cost,
                                  SimulationResult *before,
                                  SimulationResult *after);

void advisor_whatif_init(AdvisorWhatIfResult *result);
void advisor_whatif_destroy(AdvisorWhatIfResult *result);
const char *advisor_action_name(AdvisorActionKind kind);
int advisor_action_from_name(const char *name, AdvisorActionKind *kind);
int advisor_diagnose_workload(const Job *jobs, size_t count,
                              AdvisorDiagnosis *diagnosis);
int advisor_model_group_action(const Job *jobs, size_t count,
                               const char *target_group,
                               AdvisorActionKind action,
                               const char *focus_group,
                               unsigned long long context_cost,
                               AdvisorWhatIfResult *result);

#endif

