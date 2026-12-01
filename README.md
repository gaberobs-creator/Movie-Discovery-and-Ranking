# Movie Discovery and Ranking

CIS 350 prototype comparing a linear scan of per-movie rating summaries with a
hash index over the same summaries. A viewer can look up a movie's average or
discover highly rated movies with at least 25 ratings. The demo also inserts a
rating and shows how the average changes.

## Build and run

Unzip [MovieLens Latest Small](https://files.grouplens.org/datasets/movielens/ml-latest-small.zip)
and pass the extracted directory containing `movies.csv` and `ratings.csv`.
Compile with a C++17 compiler. From the repository root on Linux or macOS:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src/main.cpp -o movie_discovery
./movie_discovery /path/to/ml-latest-small demo
./movie_discovery /path/to/ml-latest-small bench > results/benchmark.csv
```

On Windows with MinGW, use `movie_discovery.exe` as the output file and run
`.\movie_discovery.exe` in PowerShell. Put paths containing spaces in quotes.
See [sample output](results/demo.txt) and [all benchmark trials](results/benchmark.csv).

## Dataset and preprocessing

The September 2018 MovieLens Latest Small release includes 100,836 real ratings
from 610 users and 9,742 movie records. The demo uses the full release.
`movies.csv` provides movie ID, title and genres. `ratings.csv` provides user ID,
movie ID, rating and timestamp. The program uses movie IDs, titles and ratings.
It reads quoted titles, checks each rating's movie ID against the catalog, and
converts each 0.5–5 star score into an integer number of half-stars. It sums
these integers and records counts. Movies without ratings are excluded from
ranking. Tags and external links are unused. The only synthetic rating is the
demo's 4.5-star insert, which is in memory and never enters the benchmark.

[GroupLens dataset page](https://grouplens.org/datasets/movielens/latest/) ·
[Original usage terms](https://files.grouplens.org/datasets/movielens/ml-latest-small-README.html)

Credit GroupLens when using the data. Redistribution must preserve the same
license conditions. Commercial or revenue-bearing use requires permission.
Dataset citation: F. Maxwell Harper and Joseph A. Konstan (2015),
*The MovieLens Datasets: History and Context*, ACM TiiS.
[DOI](https://doi.org/10.1145/2827872)

## Design and complexity

Both implementations store one contiguous vector of summaries per catalog. The
linear baseline searches that vector sequentially. The indexed catalog maps each
movie ID to its vector position using `std::unordered_map`. Positions stay
valid when the vector grows. The two approaches therefore do the same aggregation
work once they locate a movie.

Let `R` be the number of rating records, `M` the number of distinct rated movies,
`Q` the number of eligible movies, and `K` the number returned. The hash estimates
assume a well-distributed hash and a bounded load factor.

| Operation | Linear scan | Hash index |
| --- | --- | --- |
| Search by movie ID | Best Θ(1), typical Θ(M) for uniform hits, worst Θ(M) | Expected Θ(1), worst O(M) |
| Insert a rating | Same search cost, plus amortized Θ(1) vector append for a new ID. A vector reallocation can cost Θ(M). | Expected amortized Θ(1). Collisions or growth can make an individual insert slower. Standard hash rehash has a quadratic worst-case bound. |
| Build from R ratings | O(RM), with actual work depending on ID order and frequency | Expected Θ(R) amortized |
| Top K by average | O(M + Q log(K + 1)) | Same ranking algorithm and cost |

Both catalogs use Θ(M) summary storage. The hash index adds Θ(M) entries and
buckets under ordinary growth. The parser separately stores Θ(R) rating records
and the shared title dictionary. Search uses constant auxiliary space. Ranking
collects Θ(Q) eligible summaries and partially sorts them. It compares exact
ratios for the MovieLens Small size and breaks ties by count, then movie ID.
The 25-rating minimum is a display rule to reduce the influence of tiny samples.

The index favors repeated searches and inserts. A scan avoids hash allocation
overhead, and its contiguous memory can make it competitive for small catalogs.
The index offers no direct benefit to ranking because both approaches must
consider every summary.

## Benchmark

The program uses nested prefixes of a deterministically shuffled real dataset.
For each size it runs seven paired trials. Each pair builds both catalogs from
the same records and then executes 20,000 matching queries with 80% uniformly
sampled hits and 20% misses using an absent ID. Trial order alternates. Build
times exclude file parsing, and lookup times exclude query generation. The
benchmark checks matching checksums and distinct movie counts. The full-data demo
compares both catalogs movie by movie and checks ranking and insertion agreement.
The shuffle and query stream are repeatable on the same standard library.

The table reports medians from one Linux run with GCC 14.2.0 and `-O2`.

| Ratings | Rated movies | Scan build (ms) | Hash build (ms) | Scan search (ns/query) | Hash search (ns/query) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 798 | 0.091 | 0.043 | 107.8 | 6.3 |
| 5,000 | 2,479 | 1.086 | 0.161 | 324.2 | 5.6 |
| 10,000 | 3,601 | 2.755 | 0.255 | 469.5 | 6.9 |
| 50,000 | 7,406 | 19.782 | 0.840 | 967.4 | 7.2 |
| 100,000 | 9,694 | 44.147 | 1.527 | 1231.5 | 8.9 |

Scan lookup grows with the number of unique movie IDs, while hash lookup stays
in the same order of magnitude. Hash timings still vary because bucket counts,
collisions and cache behavior change with catalog size. Build times also reflect
real variation in movie popularity, so they need not grow at the theoretical
worst-case rate. This benchmark uses one dataset, one hit/miss mix and a shared
execution environment. It measures neither memory directly nor ranking time.
