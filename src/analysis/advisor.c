#include "advisor.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char name[64];
    unsigned long long total_burst;
    size_t job_count;
    AdvisorRole role;
} JobGroupStat;

static int str_contains_ci(const char *haystack, const char *needle)
{
    size_t i, j;
    if (haystack == NULL || needle == NULL || needle[0] == '\0') return 0;
    for (i = 0; haystack[i] != '\0'; i++) {
        for (j = 0; needle[j] != '\0' && haystack[i + j] != '\0'; j++) {
            if (tolower((unsigned char)haystack[i + j]) !=
                tolower((unsigned char)needle[j])) {
                break;
            }
        }
        if (needle[j] == '\0') return 1;
    }
    return 0;
}

static void job_group_label(const Job *job, char *buf, size_t size)
{
    if (buf == NULL || size == 0) return;
    if (job != NULL && job->name != NULL && job->name[0] != '\0') {
        snprintf(buf, size, "%s", job->name);
    } else if (job != NULL) {
        snprintf(buf, size, "PID %lu", job->pid);
    } else {
        buf[0] = '\0';
    }
}

static AdvisorRole classify_group(const char *name, double avg_burst, size_t count)
{
    if (str_contains_ci(name, "code") || str_contains_ci(name, "terminal") ||
        str_contains_ci(name, "powershell") || str_contains_ci(name, "cmd") ||
        str_contains_ci(name, "vim") || str_contains_ci(name, "nvim") ||
        str_contains_ci(name, "idea") || str_contains_ci(name, "editor") ||
        str_contains_ci(name, "sublime")) {
        return ADVISOR_ROLE_INTERACTIVE;
    }
    if (str_contains_ci(name, "chrome") || str_contains_ci(name, "edge") ||
        str_contains_ci(name, "firefox") || str_contains_ci(name, "brave") ||
        str_contains_ci(name, "safari") || str_contains_ci(name, "opera") ||
        str_contains_ci(name, "browser")) {
        return ADVISOR_ROLE_BROWSER;
    }
    if (str_contains_ci(name, "ffmpeg") || str_contains_ci(name, "handbrake") ||
        str_contains_ci(name, "blender") || str_contains_ci(name, "obs") ||
        str_contains_ci(name, "encode") || str_contains_ci(name, "render") ||
        str_contains_ci(name, "gcc") || str_contains_ci(name, "clang") ||
        str_contains_ci(name, "msbuild") || str_contains_ci(name, "video")) {
        return ADVISOR_ROLE_HEAVY_BATCH;
    }
    if (avg_burst >= 25.0) return ADVISOR_ROLE_HEAVY_BATCH;
    if (count >= 4) return ADVISOR_ROLE_BROWSER;
    if (avg_burst <= 8.0) return ADVISOR_ROLE_INTERACTIVE;
    return ADVISOR_ROLE_BACKGROUND;
}

static int compare_group_burst_desc(const void *a, const void *b)
{
    const JobGroupStat *ga = (const JobGroupStat *)a;
    const JobGroupStat *gb = (const JobGroupStat *)b;
    if (gb->total_burst > ga->total_burst) return 1;
    if (gb->total_burst < ga->total_burst) return -1;
    return strcmp(ga->name, gb->name);
}

static size_t collect_job_groups(const Job *jobs, size_t count,
                                 JobGroupStat **out_groups,
                                 unsigned long long *out_total_burst)
{
    JobGroupStat *groups;
    size_t group_count = 0;
    size_t i, g;
    unsigned long long total_burst = 0;
    if (jobs == NULL || count == 0 || out_groups == NULL) return 0;
    groups = calloc(count, sizeof(*groups));
    if (groups == NULL) return 0;
    for (i = 0; i < count; i++) {
        char label[64];
        job_group_label(&jobs[i], label, sizeof(label));
        total_burst += jobs[i].burst_tick;
        for (g = 0; g < group_count; g++) {
            if (strcmp(groups[g].name, label) == 0) {
                groups[g].total_burst += jobs[i].burst_tick;
                groups[g].job_count++;
                break;
            }
        }
        if (g == group_count) {
            snprintf(groups[group_count].name, sizeof(groups[group_count].name),
                     "%s", label);
            groups[group_count].total_burst = jobs[i].burst_tick;
            groups[group_count].job_count = 1;
            group_count++;
        }
    }
    for (g = 0; g < group_count; g++) {
        double avg = (double)groups[g].total_burst / (double)groups[g].job_count;
        groups[g].role = classify_group(groups[g].name, avg, groups[g].job_count);
    }
    qsort(groups, group_count, sizeof(*groups), compare_group_burst_desc);
    if (out_total_burst != NULL) *out_total_burst = total_burst;
    *out_groups = groups;
    return group_count;
}

static double group_avg_response(const Job *jobs, size_t count,
                                 const SimulationResult *sim,
                                 const char *group_name)
{
    size_t i, m;
    double sum = 0.0;
    size_t hits = 0;
    if (sim == NULL) return 0.0;
    if (jobs == NULL || count == 0 || group_name == NULL || group_name[0] == '\0') {
        return sim->average_response;
    }
    for (i = 0; i < count; i++) {
        char label[64];
        job_group_label(&jobs[i], label, sizeof(label));
        if (strcmp(label, group_name) != 0) continue;
        for (m = 0; m < sim->metrics.length; m++) {
            const JobMetrics *jm = dynamic_array_const_at(&sim->metrics, m);
            if (jm != NULL && jm->pid == jobs[i].pid) {
                sum += (double)jm->response_tick;
                hits++;
                break;
            }
        }
    }
    return hits > 0 ? sum / (double)hits : sim->average_response;
}

const char *advisor_action_name(AdvisorActionKind kind)
{
    switch (kind) {
    case ADVISOR_ACTION_PAUSE:
        return "pause";
    case ADVISOR_ACTION_REDUCE:
        return "reduce";
    case ADVISOR_ACTION_LOWER_PRIORITY:
        return "lower_priority";
    default:
        return "lower_priority";
    }
}

int advisor_action_from_name(const char *name, AdvisorActionKind *kind)
{
    if (name == NULL || kind == NULL) return 0;
    if (strcmp(name, "pause") == 0) {
        *kind = ADVISOR_ACTION_PAUSE;
        return 1;
    }
    if (strcmp(name, "reduce") == 0) {
        *kind = ADVISOR_ACTION_REDUCE;
        return 1;
    }
    if (strcmp(name, "lower_priority") == 0) {
        *kind = ADVISOR_ACTION_LOWER_PRIORITY;
        return 1;
    }
    return 0;
}

void advisor_whatif_init(AdvisorWhatIfResult *result)
{
    if (result == NULL) return;
    memset(result, 0, sizeof(*result));
    simulation_result_init(&result->before);
    simulation_result_init(&result->after);
}

void advisor_whatif_destroy(AdvisorWhatIfResult *result)
{
    if (result == NULL) return;
    simulation_result_destroy(&result->before);
    simulation_result_destroy(&result->after);
    memset(result, 0, sizeof(*result));
}

int advisor_diagnose_workload(const Job *jobs, size_t count,
                              AdvisorDiagnosis *diagnosis)
{
    JobGroupStat *groups = NULL;
    size_t group_count, g;
    unsigned long long total_burst = 0;
    const JobGroupStat *heavy = NULL;
    const JobGroupStat *browser = NULL;
    const JobGroupStat *focus = NULL;
    const JobGroupStat *top = NULL;

    if (jobs == NULL || count == 0 || diagnosis == NULL) return 0;
    memset(diagnosis, 0, sizeof(*diagnosis));

    group_count = collect_job_groups(jobs, count, &groups, &total_burst);
    if (group_count == 0 || groups == NULL) return 0;
    top = &groups[0];

    for (g = 0; g < group_count; g++) {
        if (heavy == NULL && groups[g].role == ADVISOR_ROLE_HEAVY_BATCH) {
            heavy = &groups[g];
        }
        if (browser == NULL && groups[g].role == ADVISOR_ROLE_BROWSER) {
            browser = &groups[g];
        }
        if (focus == NULL && groups[g].role == ADVISOR_ROLE_INTERACTIVE) {
            focus = &groups[g];
        }
    }
    if (focus == NULL) {
        /* Fall back to the lightest group as the interactive focus app. */
        focus = &groups[group_count - 1];
    }
    snprintf(diagnosis->focus_group, sizeof(diagnosis->focus_group), "%s",
             focus->name);

    if (heavy != NULL && focus != NULL && heavy != focus &&
        total_burst > 0 && heavy->total_burst * 100 >= total_burst * 30) {
        snprintf(diagnosis->problem, sizeof(diagnosis->problem),
                 "High CPU contention between %.48s and interactive applications (%.48s).",
                 heavy->name, focus->name);
    } else if (browser != NULL && total_burst > 0 &&
               browser->total_burst * 100 >= total_burst * 25) {
        snprintf(diagnosis->problem, sizeof(diagnosis->problem),
                 "Browser process load (%.48s) is consuming significant CPU time.",
                 browser->name);
    } else if (group_count > 1 && total_burst > 0 &&
               top->total_burst * 100 >= total_burst * 45) {
        snprintf(diagnosis->problem, sizeof(diagnosis->problem),
                 "%.48s dominates %llu%% of total CPU burst demand.",
                 top->name, (top->total_burst * 100ULL) / total_burst);
    } else {
        snprintf(diagnosis->problem, sizeof(diagnosis->problem),
                 "Moderate multi-application CPU sharing across %zu process groups.",
                 group_count);
    }

    {
        const JobGroupStat *primary = heavy != NULL ? heavy : top;
        if (group_count > 1 && primary != NULL) {
            AdvisorAction *a = &diagnosis->actions[diagnosis->action_count++];
            snprintf(a->target_group, sizeof(a->target_group), "%s", primary->name);
            a->kind = ADVISOR_ACTION_PAUSE;
            a->role = primary->role;
            a->total_burst = primary->total_burst;
            a->job_count = primary->job_count;
            snprintf(a->title, sizeof(a->title),
                     "Pause %.40s while %.40s is active", primary->name, focus->name);
        }
        if (browser != NULL && (primary == NULL || browser != primary || group_count == 1)) {
            AdvisorAction *a = &diagnosis->actions[diagnosis->action_count++];
            snprintf(a->target_group, sizeof(a->target_group), "%s", browser->name);
            a->kind = ADVISOR_ACTION_REDUCE;
            a->role = browser->role;
            a->total_burst = browser->total_burst;
            a->job_count = browser->job_count;
            snprintf(a->title, sizeof(a->title),
                     "Close unnecessary %.40s tabs (50%% load reduction)", browser->name);
        } else if (primary != NULL && diagnosis->action_count < 4) {
            AdvisorAction *a = &diagnosis->actions[diagnosis->action_count++];
            snprintf(a->target_group, sizeof(a->target_group), "%s", primary->name);
            a->kind = ADVISOR_ACTION_REDUCE;
            a->role = primary->role;
            a->total_burst = primary->total_burst;
            a->job_count = primary->job_count;
            snprintf(a->title, sizeof(a->title),
                     "Throttle %.40s workload by 50%%", primary->name);
        }
        if (primary != NULL && diagnosis->action_count < 4) {
            AdvisorAction *a = &diagnosis->actions[diagnosis->action_count++];
            snprintf(a->target_group, sizeof(a->target_group), "%s", primary->name);
            a->kind = ADVISOR_ACTION_LOWER_PRIORITY;
            a->role = primary->role;
            a->total_burst = primary->total_burst;
            a->job_count = primary->job_count;
            snprintf(a->title, sizeof(a->title),
                     "Lower %.40s scheduling priority", primary->name);
        }
    }

    free(groups);
    return diagnosis->action_count > 0;
}

int advisor_model_group_action(const Job *jobs, size_t count,
                               const char *target_group,
                               AdvisorActionKind action,
                               const char *focus_group,
                               unsigned long long context_cost,
                               AdvisorWhatIfResult *result)
{
    Job *modeled;
    size_t i, modeled_count = 0, target_hits = 0, kept_target = 0;
    unsigned long long before_burst = 0, after_burst = 0;
    int ok;

    if (jobs == NULL || count == 0 || target_group == NULL ||
        target_group[0] == '\0' || result == NULL) {
        return 0;
    }

    advisor_whatif_destroy(result);
    advisor_whatif_init(result);
    snprintf(result->target_group, sizeof(result->target_group), "%s", target_group);
    if (focus_group != NULL && focus_group[0] != '\0') {
        snprintf(result->focus_group, sizeof(result->focus_group), "%s", focus_group);
    }
    result->action = action;

    for (i = 0; i < count; i++) {
        char label[64];
        job_group_label(&jobs[i], label, sizeof(label));
        before_burst += jobs[i].burst_tick;
        if (strcmp(label, target_group) == 0) target_hits++;
    }
    if (target_hits == 0) return 0;
    if (action == ADVISOR_ACTION_PAUSE && target_hits == count) return 0;

    modeled = calloc(count, sizeof(*modeled));
    if (modeled == NULL) return 0;

    for (i = 0; i < count; i++) {
        char label[64];
        int is_target;
        job_group_label(&jobs[i], label, sizeof(label));
        is_target = (strcmp(label, target_group) == 0);
        if (!is_target) {
            modeled[modeled_count++] = jobs[i];
            after_burst += jobs[i].burst_tick;
            continue;
        }
        if (action == ADVISOR_ACTION_PAUSE) {
            continue;
        } else if (action == ADVISOR_ACTION_REDUCE) {
            if (target_hits >= 2) {
                size_t keep_limit = (target_hits + 1) / 2;
                if (kept_target < keep_limit) {
                    Job copy = jobs[i];
                    if (target_hits == 2 && copy.burst_tick > 1) {
                        copy.burst_tick = (copy.burst_tick + 1) / 2;
                        copy.remaining_tick = copy.burst_tick;
                    }
                    modeled[modeled_count++] = copy;
                    after_burst += copy.burst_tick;
                    kept_target++;
                }
            } else {
                Job copy = jobs[i];
                copy.burst_tick = copy.burst_tick > 1 ? (copy.burst_tick + 1) / 2 : 1;
                copy.remaining_tick = copy.burst_tick;
                modeled[modeled_count++] = copy;
                after_burst += copy.burst_tick;
            }
        } else {
            Job copy = jobs[i];
            copy.priority = 0;
            modeled[modeled_count++] = copy;
            after_burst += copy.burst_tick;
        }
    }

    ok = modeled_count > 0 &&
         simulate_priority(jobs, count, 1, 0, 0, context_cost, &result->before) &&
         simulate_priority(modeled, modeled_count, 1, 0, 0, context_cost, &result->after);

    if (ok) {
        result->before_focus_response =
            group_avg_response(jobs, count, &result->before, result->focus_group);
        result->after_focus_response =
            group_avg_response(modeled, modeled_count, &result->after, result->focus_group);
        if (before_burst > 0 && before_burst >= after_burst) {
            result->workload_reduction_pct =
                ((double)(before_burst - after_burst) * 100.0) / (double)before_burst;
        }
    } else {
        advisor_whatif_destroy(result);
    }

    free(modeled);
    return ok;
}

void advisor_report_init(AdvisorReport *report)
{
    if (report != NULL) {
        report->groups = NULL;
        report->count = 0;
    }
}

void advisor_report_destroy(AdvisorReport *report)
{
    if (report != NULL) {
        free(report->groups);
        advisor_report_init(report);
    }
}

int advisor_analyze(const ProcessGroupSummary *groups, size_t count,
                    AdvisorReport *report)
{
    size_t index;
    unsigned long long total_cpu = 0;
    unsigned long long total_memory = 0;
    if (groups == NULL || report == NULL || count == 0) return 0;
    advisor_report_destroy(report);
    report->groups = calloc(count, sizeof(*report->groups));
    if (report->groups == NULL) return 0;
    report->count = count;
    for (index = 0; index < count; index++) {
        total_cpu += groups[index].cpu_time_ms;
        total_memory += groups[index].memory_kb;
        report->groups[index].root_pid = groups[index].root_pid;
        report->groups[index].cpu_time_ms = groups[index].cpu_time_ms;
        report->groups[index].memory_kb = groups[index].memory_kb;
        report->groups[index].process_count = groups[index].process_count;
    }
    for (index = 0; index < count; index++) {
        report->groups[index].cpu_hog = total_cpu > 0 &&
            report->groups[index].cpu_time_ms * 100 >= total_cpu * 50;
        report->groups[index].memory_hog = total_memory > 0 &&
            report->groups[index].memory_kb * 100 >= total_memory * 50;
    }
    return 1;
}

int advisor_write(FILE *file, const AdvisorReport *report)
{
    size_t index;
    if (file == NULL || report == NULL) return 0;
    if (fprintf(file, "Modeled process-group advisor (read-only)\n") < 0) return 0;
    for (index = 0; index < report->count; index++) {
        const AdvisorGroup *group = &report->groups[index];
        if (fprintf(file, "Root PID %lu: CPU=%llu ms, memory=%llu KiB, "
                          "processes=%zu, CPU hog=%s, memory hog=%s\n",
                    group->root_pid, group->cpu_time_ms, group->memory_kb,
                    group->process_count, group->cpu_hog ? "yes" : "no",
                    group->memory_hog ? "yes" : "no") < 0) return 0;
    }
    return 1;
}

int advisor_model_priority_change(const Job *jobs, size_t count,
                                  unsigned long target_pid,
                                  unsigned int modeled_priority,
                                  unsigned long long quantum,
                                  unsigned long long context_cost,
                                  SimulationResult *before,
                                  SimulationResult *after)
{
    Job *modeled;
    size_t index;
    int found = 0;
    if (jobs == NULL || before == NULL || after == NULL || quantum == 0) return 0;
    modeled = malloc(count * sizeof(*modeled));
    if (count > 0 && modeled == NULL) return 0;
    for (index = 0; index < count; index++) {
        modeled[index] = jobs[index];
        if (modeled[index].pid == target_pid) {
            modeled[index].priority = modeled_priority > 9 ? 9 : modeled_priority;
            found = 1;
        }
    }
    if (!found || !simulate_priority(jobs, count, 1, 0, 0, context_cost, before) ||
        !simulate_priority(modeled, count, 1, 0, 0, context_cost, after)) {
        free(modeled);
        return 0;
    }
    free(modeled);
    return 1;
}

