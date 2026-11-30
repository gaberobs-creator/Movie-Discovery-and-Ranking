# Movie Discovery and Ranking: Hash Index vs Linear Scan

CIS-350 Final Project (Fall 2026), University of Michigan-Dearborn
Project option 7: Movie Discovery and Ranking

**Group members:** Gabriel Roberts, Khushdeep Bhatti, Junaid Raza

## Overview

This project uses real MovieLens data to answer one core question:

> Given a movie id, what is that movie's average rating?

The question is answered two ways, and the two approaches are compared on correctness and speed:

| Approach | Idea |
|---|---|
| **Hash index** | Build an `unordered_map` once that maps `movieId -> (count, sum)`. Every lookup jumps straight to the movie's entry. |
| **Linear scan** | Keep only the raw list of ratings. Every lookup loops through all ratings and totals the ones that match. |

The goal is to justify and evaluate the data structure choice, not to build a polished interface. The program is a small menu-driven tool plus a built-in benchmark.

## Operations demonstrated

Each operation is implemented for both approaches.

| Operation | Hash index | Linear scan |
|---|---|---|
| Lookup a movie's average rating | `hashLookup` | `scanLookup` |
| Add a rating (insert/update) | `hashAddRating` | `scanAddRating` |
| Delete a movie and its ratings | `hashDeleteMovie` | `scanDeleteMovie` |

Extra features:
- **Top 10 movies** by average rating (only movies with at least 50 ratings, so a movie with a handful of 5.0 ratings can't win).
- **Movie id to title** lookup.
- **Benchmark** that times both approaches and checks that they agree.

## Complexity

Let `n` = number of ratings and `m` = number of unique movies.

| Operation | Hash index | Linear scan |
|---|---|---|
| Build | O(n) | none (uses the raw ratings) |
| Lookup | O(1) average, O(m) worst case with many collisions | O(n) in every case, because it can't stop early |
| Add rating | O(1) average | O(1) amortized (`push_back`) |
| Delete movie | O(1) average | O(n) (erase-remove over all ratings) |
| Extra space | O(m) for the map | O(1) beyond the ratings |

Assumptions: the hash function spreads movie ids reasonably evenly, so collisions are rare and the O(1) average holds. A movie's ratings are scattered through `ratings.csv`, so the scan has to read every row on each lookup.

## Dataset

- **Name:** MovieLens Small (`ml-latest-small`)
- **Source:** GroupLens Research, https://grouplens.org/datasets/movielens/latest/
- **License/terms:** the dataset's own license (in its `README.txt`) allows use for research purposes under these conditions: no implied endorsement by the University of Minnesota or GroupLens, the dataset must be acknowledged/cited in publications, and no commercial use without permission. It may be redistributed, including transformations, under these same conditions. A copy of the data is included in this repo under `data/ml-latest-small/`, along with its original `README.txt`.
- **Files and fields used:**
  - `movies.csv`: `movieId, title, genres`
  - `ratings.csv`: `userId, movieId, rating, timestamp`
- **Sample size:** 9,742 movies and 100,836 ratings from 610 users (all of it is used)
- **Rating scale:** 0.5 to 5.0 stars in steps of 0.5.
- **Synthetic data:** none. All benchmarks run on the real ratings.

**Preprocessing:**
- Skip the header row of each CSV.
- Strip trailing `\r` for Windows line endings.
- Parse CSV rows with a small custom parser, because some titles are quoted and contain commas (for example `"American President, The (1995)"`).
- Convert fields to `int` / `double` / `long long`.

Citation: F. Maxwell Harper and Joseph A. Konstan. 2015. The MovieLens Datasets: History and Context. *ACM Transactions on Interactive Intelligent Systems* 5, 4, Article 19.

## Getting the data

The data is already in the repo at:

```
data/ml-latest-small/movies.csv
data/ml-latest-small/ratings.csv
```

To download a fresh copy, get `ml-latest-small.zip` from https://grouplens.org/datasets/movielens/latest/ and unzip it into `data/`. You can also keep the data somewhere else and pass the folder path when you run the program.

## Build and run

The code is a single file, `MovieLensData.cpp`, written in C++17.

**With g++ (any OS):**

```
g++ -std=c++17 -O2 MovieLensData.cpp -o MovieLensData
./MovieLensData
```

**With MSVC (Developer Command Prompt on Windows):**

```
cl /EHsc /O2 /std:c++17 MovieLensData.cpp
MovieLensData.exe
```

To use a different data folder, pass it as the first argument:

```
./MovieLensData path/to/ml-latest-small
```

By default the program looks for `data/ml-latest-small`.

**Note:** optimized builds (`-O2` or `/O2`) run faster than unoptimized ones, so absolute timings change with compiler settings. See the benchmark results below for how ours was built.

## Using the program

```
===== Movie Menu =====
1. Look up a movie's average rating
2. Add a rating
3. Delete a movie
4. Print top 10 movies
5. Run benchmark
6. Parse Movie Name from ID
0. Quit
```

- **1:** enter a movie id and the program prints the hash result and the scan result. They should always match. A movie with no ratings returns -1.
- **2:** enter a movie id and a score (0.5 to 5.0). The rating is added to both structures. Added ratings use `userId = 0` and `timestamp = 0`.
- **3:** enter a movie id. Its ratings are removed from both structures.
- **4:** prints the 10 highest-average movies that have at least 50 ratings.
- **5:** runs the benchmark described below.
- **6:** enter a movie id to see its title.

### Sample output

Startup:

```
Loaded 9742 movies
Loaded 100836 ratings
```

Lookup (option 1), where hash and scan agree:

```
Choice: 1
Movie ID: 318
Hash: 4.42902
Scan: 4.42902

Choice: 1
Movie ID: 384
Hash: 3.25
Scan: 3.25
```

Movie title (option 6):

```
Choice: 6
Movie ID: 318
Movie Name: Shawshank Redemption, The (1994)
```

Top 10 (option 4):

```
Choice: 4
Movie ID: 318, Average Rating: 4.42902
Movie ID: 858, Average Rating: 4.28906
Movie ID: 2959, Average Rating: 4.27294
Movie ID: 1276, Average Rating: 4.27193
Movie ID: 750, Average Rating: 4.26804
Movie ID: 904, Average Rating: 4.2619
Movie ID: 1221, Average Rating: 4.25969
Movie ID: 48516, Average Rating: 4.25234
Movie ID: 1213, Average Rating: 4.25
Movie ID: 912, Average Rating: 4.24
```

Before the 50-rating minimum was added, the top 10 was ten movies that all had a perfect 5.0 average. The filter fixes this, because a movie with only a few ratings can easily average 5.0.

## Benchmark

Menu option 5 runs `runBenchmark`, which uses the whole ratings set (n = 100,836).

**Method:**
1. Pick 1,000 movie ids spread evenly through the ratings. The same list is used for both approaches so the comparison is fair.
2. Time building the hash index.
3. Time all 1,000 hash lookups as one batch.
4. Time all 1,000 scan lookups as one batch.
5. Repeat 5 trials and average. Timing uses `std::chrono::steady_clock`.
6. Outside the timers, check that hash and scan return the same answer for every query.

Each timer wraps a whole batch rather than a single call, because one lookup is too fast to measure reliably.

### Sample output

```
--- Benchmark: 100836 ratings, 1000 lookups, average of 5 trials ---
Hash build:   24.7855 ms
Hash lookups: 0.20198 ms total, 0.20198 us each
Scan lookups: 239.009 ms total, 239.009 us each
Results match: yes
(checksum 35150.7)
```

### Results

Machine: Windows, [CPU/RAM]. Compiler: MSVC (`cl.exe`) through VS Code's default build task, which uses `/Zi /EHsc` and no `/O2` optimization flag (an unoptimized build). Average of 5 trials, 1,000 lookups. Two separate runs of the benchmark:

| Run | Ratings (n) | Hash build (ms) | Hash per lookup (us) | Scan per lookup (us) | Scan / hash |
|---|---|---|---|---|---|
| 1 | 100,836 | 24.7855 | 0.20198 | 239.009 | about 1,183x |
| 2 | 100,836 | 22.9841 | 0.16846 | 198.3 | about 1,177x |

Both runs reported "Results match: yes".

### Discussion

- Hash lookups took about 0.2 us each, while scan lookups took about 200 to 240 us each, so hash was roughly **1,180x faster** per lookup.
- Hash has a one-time build cost of about 23 to 25 ms (O(n)) and extra memory for the map. The scan has neither. The break-even point is build time divided by (scan time per lookup minus hash time per lookup), which works out to about 104 lookups in run 1 and 116 in run 2. After roughly 100 lookups the index has paid for itself.
- The scan costs about 2 ns per rating (200 us over 100,836 ratings), which fits an O(n) pass over a contiguous vector.
- The same benchmark gave scan totals of 239 ms and 198 ms in two runs, about a 20% difference. That is machine noise (other programs, CPU frequency, cache state), and it is the reason for averaging several trials.
- [Add a sentence on how this compares with the theory, once you have measurements at smaller sizes.]

## Limitations

- The benchmark only measures one input size (the full set, n = 100,836), so it shows how much faster hash is but not yet how each approach scales as n grows.
- Timings depend on the machine and compiler settings. Ours come from an unoptimized build, so an optimized build would be faster in absolute terms, and the hash-to-scan ratio could be different.
- `movies` is not modified when a movie is deleted, so menu option 6 still shows the title of a movie whose ratings were deleted.
- Added ratings are not written back to the CSV files. Changes last only until the program exits.
- Top 10 uses a fixed minimum of 50 ratings, not a weighted rating formula.
- `ml-latest-small` is a development dataset that GroupLens says may change over time, so results here are for the 2018 snapshot included in the repo.

## Repository contents

```
MovieLensData.cpp   source code (single file)
README.md           this file
report.pdf          final project report
results/            benchmark output and figures
data/               ml-latest-small dataset (with its original README.txt)
```

## AI tools disclosure

Generative AI (Claude) was used in these ways:
- Brainstorming, and explanations of the data structures, complexity, and benchmarking ideas.
- Setting up the starter code: the CSV parser and file loading, the menu structure, and an outline of the program with a stub and a comment describing what each function should do.
- Writing the `runBenchmark` function (the timing loop and output) and drafting this README.
- Help understanding and fixing small mistakes in code we wrote.

The six core functions (`hashLookup`, `hashAddRating`, `hashDeleteMovie`, `scanLookup`, `scanAddRating`, `scanDeleteMovie`) were implemented by us from that outline, similar to the outline-style homework in this course. [If you used GitHub Copilot or another AI tool, say so here.] All group members can explain every design and implementation decision.
