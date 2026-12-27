#ifdef __APPLE__

#include "collector.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

static char *copy_text(const char *text)
{
    size_t length = strlen(text) + 1;
    char *copy = malloc(length);
    if (copy != NULL) {
        memcpy(copy, text, length);
    }
    return copy;
}

static int parse_cpu_time_ms(const char *text, unsigned long long *milliseconds)
{
    unsigned long long hours, minutes, seconds;
    unsigned int fraction = 0;
    int used = 0;
    if (text == NULL || milliseconds == NULL) return 0;
    if (sscanf(text, "%llu:%llu:%llu.%3u%n", &hours, &minutes, &seconds, &fraction, &used) < 3) {
        used = 0; fraction = 0;
        if (sscanf(text, "%llu:%llu.%3u%n", &minutes, &seconds, &fraction, &used) < 2) return 0;
        hours = 0;
    }
    if (text[used] != 0 || minutes >= 60 || seconds >= 60) return 0;
    if (hours > (ULLONG_MAX / 1000ULL - minutes * 60ULL - seconds) / 3600ULL) return 0;
    *milliseconds = (hours * 3600ULL + minutes * 60ULL + seconds) * 1000ULL + fraction;
    return 1;
}

int collector_init(Collector *collector)
{
    if (collector == NULL) {
        return 0;
    }
    collector->sample_index = 0;
    return 1;
}

void collector_destroy(Collector *collector)
{
    if (collector != NULL) {
        collector->sample_index = 0;
    }
}

int collector_sample(Collector *collector, unsigned long sample_index,
                     unsigned long long timestamp_ms,
                     ProcessRecord **records, size_t *count)
{
    FILE *pipe;
    char line[512];
    ProcessRecord *items = NULL;
    size_t length = 0;
    size_t capacity = 0;
    if (collector == NULL || records == NULL || count == NULL) {
        return 0;
    }
    *records = NULL;
    *count = 0;
    pipe = popen("ps -axo pid=,ppid=,time=,pri=,rss=,comm=", "r");
    if (pipe == NULL) {
        return 0;
    }
    while (fgets(line, sizeof(line), pipe) != NULL) {
        ProcessRecord record;
        unsigned long pid;
        unsigned long ppid;
        unsigned long long cpu_ms;
        long priority;
        unsigned long long memory;
        char cpu_time[32];
        char name[256];
        if (sscanf(line, "%lu %lu %31s %ld %llu %255[^\n]", &pid, &ppid,
                   cpu_time, &priority, &memory, name) != 6 ||
            !parse_cpu_time_ms(cpu_time, &cpu_ms)) {
            continue;
        }
        process_record_init(&record);
        record.pid = pid;
        record.ppid = ppid;
        record.name = copy_text(name);
        record.start_time = copy_text("unavailable");
        record.os = copy_text("macos");
        record.cpu_time_ms = cpu_ms;
        record.priority_raw = priority;
        record.memory_kb = memory;
        record.sample_index = sample_index;
        record.timestamp_ms = timestamp_ms;
        if (record.name == NULL || record.start_time == NULL || record.os == NULL) {
            process_record_destroy(&record);
            collector_free_records(items, length);
            pclose(pipe);
            return 0;
        }
        if (length == capacity) {
            size_t next_capacity = capacity == 0 ? 32 : capacity * 2;
            ProcessRecord *grown = realloc(items, next_capacity * sizeof(*items));
            if (grown == NULL) {
                process_record_destroy(&record);
                collector_free_records(items, length);
                pclose(pipe);
                return 0;
            }
            items = grown;
            capacity = next_capacity;
        }
        items[length++] = record;
    }
    pclose(pipe);
    collector->sample_index = sample_index;
    *records = items;
    *count = length;
    return 1;
}

void collector_free_records(ProcessRecord *records, size_t count)
{
    size_t index;
    if (records == NULL) {
        return;
    }
    for (index = 0; index < count; index++) {
        process_record_destroy(&records[index]);
    }
    free(records);
}

int collector_wait_ms(unsigned long milliseconds)
{
    usleep(milliseconds * 1000U);
    return 1;
}

const char *collector_platform_name(void) { return "macos"; }

#else
typedef int proclens_mac_collector_translation_unit;
#endif

