// PEAKFLOW 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_BATCHES 2000
#define SLOTS 288
#define LINE 256

typedef struct {
    char id[24];
    int students, finish, priority, fixed, travel, assigned;
    char permission;
} Batch;

typedef struct { int min, max; } Extremes;

Batch batches[MAX_BATCHES], temp[MAX_BATCHES];
int before[SLOTS], after[SLOTS];
char college[80];
int n = 0, opening = 0, closing = 0, capacity = 0;
int loaded = 0, optimized = 0;

// Reject invalid times and require five-minute timetable boundaries.
int parseTime(const char *s) {
    int h, m; char extra;
    if (sscanf(s, "%d:%d%c", &h, &m, &extra) != 2) return -1;
    if (h < 0 || h > 23 || m < 0 || m > 59 || m % 5) return -1;
    return 60 * h + m;
}

void showTime(int t, char *out) {
    sprintf(out, "%02d:%02d", t / 60, t % 60);
}

// Permissions: E = earlier, L = later, B = both, N = neither.
int validBatch(Batch *b) {
    int gate = b->finish + b->travel;
    if (b->students <= 0 || b->priority < 1 || b->priority > 5 ||
        (b->fixed != 0 && b->fixed != 1) || b->travel < 0 ||
        b->travel > 120 || b->travel % 5 || gate >= 1440 || b->finish < opening ||
        b->finish > closing || b->finish % 5) return 0;
    b->permission = (char)toupper((unsigned char)b->permission);
    if (!strchr("ELBN", b->permission)) return 0;
    return 1;
}

int parseBatch(const char *line, Batch *b) {
    char time[24], extra;
    if (sscanf(line, "%23s %d %23s %d %d %d %c %c", b->id,
               &b->students, time, &b->priority, &b->fixed,
               &b->travel, &b->permission, &extra) != 7) return 0;
    b->finish = parseTime(time);
    b->assigned = b->finish;
    return b->finish >= 0 && validBatch(b);
}

int parseHeader(const char *line, int *a, int *b, int *c, int *count) {
    char start[24], end[24], extra;
    if (sscanf(line, "%23s %23s %d %d %c", start, end, c, count,
               &extra) != 4) return 0;
    *a = parseTime(start);
    *b = parseTime(end);
    return *a >= 0 && *b > *a && *c > 0 && *count >= 1 &&
           *count <= MAX_BATCHES;
}

void resetResults(void) {
    int i;
    optimized = 0;
    for (i = 0; i < n; i++) batches[i].assigned = batches[i].finish;
}

int loadFile(const char *path) {
    char line[LINE], name[80];
    Batch items[MAX_BATCHES];
    int count, a, b, cap, i, oldOpen = opening, oldClose = closing;
    FILE *f;
    f = fopen(path, "r");
    if (!f) { puts("Cannot open file. Existing data unchanged."); return 0; }
    if (!fgets(name, sizeof(name), f) || !fgets(line, sizeof(line), f) ||
        !parseHeader(line, &a, &b, &cap, &count)) {
        puts("Invalid file header."); fclose(f); return 0;
    }
    name[strcspn(name, "\r\n")] = '\0';
    if (!name[0]) { puts("College name missing."); fclose(f); return 0; }
    // Validate all batches before accepting the college dataset.
    opening = a; closing = b;
    for (i = 0; i < count; i++) {
        if (!fgets(line, sizeof(line), f) || !parseBatch(line, &items[i])) {
            printf("Invalid batch on data line %d.\n", i + 3);
            opening = oldOpen; closing = oldClose;
            fclose(f); return 0;
        }
    }
    fclose(f);
    strcpy(college, name);
    memcpy(batches, items, count * sizeof(Batch));
    n = count; capacity = cap; loaded = 1;
    resetResults();
    return 1;
}

// Count predicted gate arrivals in five-minute slots.
void countCrowd(int crowd[], int useAssigned) {
    int i, t;
    memset(crowd, 0, SLOTS * sizeof(int));
    for (i = 0; i < n; i++) {
        t = (useAssigned ? batches[i].assigned : batches[i].finish);
        crowd[(t + batches[i].travel) / 5] += batches[i].students;
    }
}

// Divide and conquer: find minimum and maximum crowd indices.
Extremes findMinMax(int crowd[], int left, int right) {
    Extremes x, y, ans;
    int mid;
    if (left == right) { ans.min = left; ans.max = left; return ans; }
    mid = (left + right) / 2;
    x = findMinMax(crowd, left, mid);
    y = findMinMax(crowd, mid + 1, right);
    ans.min = crowd[x.min] <= crowd[y.min] ? x.min : y.min;
    ans.max = crowd[x.max] >= crowd[y.max] ? x.max : y.max;
    return ans;
}

int flexibility(Batch *b) {
    if (b->fixed) return 0;
    if (b->permission == 'B') return 2;
    if (b->permission == 'N') return 0;
    return 1;
}

int comesFirst(Batch *a, Batch *b) {
    if (a->priority != b->priority) return a->priority > b->priority;
    if (flexibility(a) != flexibility(b))
        return flexibility(a) < flexibility(b); // Less flexibility first.
    return strcmp(a->id, b->id) <= 0;
}

void merge(int left, int mid, int right) {
    int i = left, j = mid + 1, k = left;
    while (i <= mid && j <= right)
        temp[k++] = comesFirst(&batches[i], &batches[j]) ? batches[i++] : batches[j++];
    while (i <= mid) temp[k++] = batches[i++];
    while (j <= right) temp[k++] = batches[j++];
    for (i = left; i <= right; i++) batches[i] = temp[i];
}

// Divide the batches recursively, then merge by priority and flexibility.
void mergeSort(int left, int right) {
    int mid;
    if (left >= right) return;
    mid = (left + right) / 2;
    mergeSort(left, mid);
    mergeSort(mid + 1, right);
    merge(left, mid, right);
}

int overflow(int count) { return count > capacity ? count - capacity : 0; }

// Greedily move a batch by at most five minutes when it reduces overload.
void optimize(void) {
    int i, d, source, target, best, bestGain, gain, bestCrowd, newTime;
    resetResults();
    countCrowd(after, 0);
    mergeSort(0, n - 1);
    // Modified job sequencing: multiple batches can share a capacity-limited slot.
    for (i = 0; i < n; i++) {
        Batch *b = &batches[i];
        if (b->fixed || b->permission == 'N') continue;
        source = (b->finish + b->travel) / 5;
        if (after[source] <= capacity) continue;
        best = b->finish; bestGain = 0; bestCrowd = SLOTS * 100000;
        for (d = -5; d <= 5; d += 10) {
            if (d < 0 && b->permission == 'L') continue;
            if (d > 0 && b->permission == 'E') continue;
            newTime = b->finish + d;
            if (newTime < opening || newTime > closing ||
                newTime + b->travel >= 1440) continue;
            target = (newTime + b->travel) / 5;
            if (target == source || after[target] + b->students > capacity) continue;
            gain = overflow(after[source]) + overflow(after[target]) -
                   overflow(after[source] - b->students) -
                   overflow(after[target] + b->students);
            if (gain > bestGain || (gain == bestGain && gain > 0 &&
                after[target] < bestCrowd)) {
                bestGain = gain; bestCrowd = after[target]; best = newTime;
            }
        }
        if (best != b->finish) {
            b->assigned = best;
            after[source] -= b->students;
            after[(best + b->travel) / 5] += b->students;
        }
    }
    optimized = 1;
}

int totalStudents(void) {
    int i, total = 0;
    for (i = 0; i < n; i++) total += batches[i].students;
    return total;
}

// Export every batch, including unchanged ones, for college review.
int saveTimetable(const char *path) {
    FILE *f = fopen(path, "w");
    int i;
    char oldTime[16], newTime[16];
    if (!f) return 0;
    fprintf(f, "PEAKFLOW - PROPOSED TIMETABLE\n");
    fprintf(f, "College: %s\nBatches: %d\n\n", college, n);
    fprintf(f, "%-16s %-10s %-12s %-9s %-8s\n",
            "Batch", "Original", "Proposed", "Students", "Priority");
    for (i = 0; i < n; i++) {
        showTime(batches[i].finish, oldTime);
        showTime(batches[i].assigned, newTime);
        fprintf(f, "%-16s %-10s %-12s %-9d %-8d\n",
                batches[i].id, oldTime, newTime,
                batches[i].students, batches[i].priority);
    }
    if (fclose(f) != 0) return 0;
    return 1;
}

// Give a compact summary on screen; keep the full timetable in a file.
void results(void) {
    int i, changed = 0, listed = 0, oldSlots = 0, newSlots = 0;
    int oldExcess = 0, newExcess = 0;
    Extremes a, b;
    char oldTime[16], newTime[16], beforeTime[16], afterTime[16];
    const char *output = "peakflow_optimized_timetable.txt";

    countCrowd(before, 0);
    countCrowd(after, 1);
    a = findMinMax(before, opening / 5, SLOTS - 1);
    b = findMinMax(after, opening / 5, SLOTS - 1);
    showTime(5 * a.max, beforeTime);
    showTime(5 * b.max, afterTime);

    for (i = 0; i < SLOTS; i++) {
        if (before[i] > capacity) {
            oldSlots++;
            oldExcess += before[i] - capacity;
        }
        if (after[i] > capacity) {
            newSlots++;
            newExcess += after[i] - capacity;
        }
    }
    for (i = 0; i < n; i++)
        if (batches[i].assigned != batches[i].finish) changed++;

    puts("\n==================================================");
    puts("          PEAKFLOW - CAMPUS SCHEDULER");
    puts("==================================================");
    printf("\nCollege          : %s\n", college);
    printf("Total Batches    : %d\n", n);
    printf("Total Students   : %d\n", totalStudents());
    printf("Gate Capacity    : %d students / 5 min\n", capacity);

    puts("\n---------------- CONGESTION ----------------------");
    printf("Peak Before      : %d students at %s\n", before[a.max], beforeTime);
    printf("Peak After       : %d students at %s\n", after[b.max], afterTime);
    printf("Peak Reduction   : %.1f%%\n",
           before[a.max] ? 100.0 * (before[a.max] - after[b.max]) / before[a.max] : 0.0);
    printf("Over-Capacity Slots : %d -> %d\n", oldSlots, newSlots);
    printf("Excess Student Arrivals: %d -> %d\n", oldExcess, newExcess);
    printf("Batches Rescheduled : %d of %d\n", changed, n);

    puts("\n------------ TIMETABLE CHANGES ------------------");
    printf("%-13s %-10s %-10s %s\n", "Batch", "Original", "Proposed", "Change");
    puts("--------------------------------------------------");
    for (i = 0; i < n && listed < 10; i++) {
        int delta = batches[i].assigned - batches[i].finish;
        if (!delta) continue;
        showTime(batches[i].finish, oldTime);
        showTime(batches[i].assigned, newTime);
        printf("%-13s %-10s %-10s %+d min\n", batches[i].id,
               oldTime, newTime, delta);
        listed++;
    }
    if (!listed) puts("No beneficial permitted timetable changes.");
    if (changed > listed)
        printf("... and %d more changed batches in the output file.\n", changed - listed);

    puts("\n---------------- FINAL REPORT -------------------");
    if (saveTimetable(output))
        printf("Full timetable  : %s\n", output);
    else
        printf("Warning: Could not save %s\n", output);
    if (newSlots)
        printf("Note: %d time slots still exceed estimated capacity.\n", newSlots);
    else
        puts("All predicted arrival slots are within capacity.");
    puts("Capacity is an estimated student-flow threshold.");
    puts("Changes require prior college approval.");
    puts("==================================================");
}

/* Run: ./peakflow [college_data.txt]
   Default input: peakflow_data.txt (in the working directory). */
int main(int argc, char *argv[]) {
    const char *path = argc > 1 ? argv[1] : "peakflow_data.txt";
    if (argc > 2) {
        puts("Usage: ./peakflow [college_data.txt]");
        return 1;
    }
    if (!loadFile(path)) {
        printf("Place a valid TXT file at '%s' or specify its path.\n", path);
        return 1;
    }
    countCrowd(before, 0);
    optimize();
    results();
    return 0;
}