# PeakFlow: Campus Rush-Hour Scheduler

A C program that reduces gate congestion on a college campus by suggesting small changes to class finish times. Colleges with thousands of students tend to see crowds at the gate at the same few hours (11, 12, 1, 2). PeakFlow predicts how many students reach the gate in every 5-minute window, finds the overloaded windows, and shifts eligible batches by 5 minutes to spread the crowd out.

Built for the Design and Analysis of Algorithms (DAA) course, Oct 2026 – Nov 2026.

## How it works

1. **Predict the crowd.** A batch finishing at time `t` with travel time `d` reaches the gate at `t + d`. All batches are counted into 5-minute slots to give the gate crowd before any change.
2. **Find the peak.** A divide-and-conquer min-max search over the slots finds the busiest slot.
3. **Order the batches.** A merge sort ranks batches by priority (5 first), then by flexibility (least flexible first), then by batch ID.
4. **Shift greedily.** For each batch in that order, if its gate slot is over capacity, the program tries moving it 5 minutes earlier or later (only if its permission allows). It accepts the move that removes the most overload without pushing the new slot above capacity.
5. **Report.** It prints a summary and saves the full proposed timetable to `peakflow_optimized_timetable.txt`.

## DAA topics used

| Topic | Where it is used |
|---|---|
| Divide and conquer (min-max) | Finding the least and most crowded slot (`findMinMax`) |
| Merge sort | Ordering batches by priority and flexibility (`mergeSort`) |
| Greedy / job sequencing (modified) | Assigning batches to capacity-limited slots (`optimize`) |
| Time complexity analysis | Slot counting is linear in the number of batches; sorting is O(n log n) |

## Build and run

```bash
gcc peakflow.c -o peakflow
./peakflow                      # reads peakflow_data.txt
./peakflow my_college.txt       # or give your own file
```

## Input file format

```
<College name>
<opening time> <closing time> <gate capacity per 5 min> <number of batches>
<batch id> <students> <finish time> <priority> <fixed> <travel minutes> <permission>
...
```

| Field | Rule |
|---|---|
| Times | `HH:MM`, on 5-minute boundaries |
| Priority | 1 to 5 (5 is scheduled first) |
| Fixed | `1` = never move, `0` = may move |
| Travel | Minutes from class to gate, 0 to 120, multiple of 5 |
| Permission | `E` earlier only, `L` later only, `B` both, `N` neither |

The program validates the whole file before accepting it, and it reports the line number of any invalid batch.

### Small example

```
Sample University
08:00 18:00 100 6
B1 60 12:00 3 0 5 B
B2 60 12:00 4 0 5 B
B3 50 12:00 2 0 5 E
B4 40 12:05 1 0 5 L
B5 70 13:00 5 1 5 N
B6 30 12:00 3 0 10 L
```

Running it on this sample reports a peak of 170 students at 12:05 before scheduling and 110 after (a 35.3% reduction on this sample), by moving batch B2 five minutes earlier.

<img width="1182" height="545" alt="peakflow_output" src="https://github.com/user-attachments/assets/5756cb85-796f-43cd-be3f-a666debe7c4e" />

## Limits and assumptions

- Supports up to 2,000 batches and a day divided into 288 five-minute slots.
- Gate capacity is an **estimated** flow threshold, not a measured one.
- Only 5-minute shifts are tried per batch, so heavily overloaded slots may stay over capacity. The report says how many slots remain over capacity.
- Proposed changes would need prior approval from the college.

## Author

Yash Kumar Rai, B.Tech Computer Science and Engineering, UPES.
