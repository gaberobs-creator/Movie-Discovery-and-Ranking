# Movie Discovery and Ranking

This C++17 project uses MovieLens ratings to find a movie's average score.
The demo looks up a movie, prints the top 10, and adds a test rating in memory.
To make the top 10, a movie needs at least 25 ratings.

## Run the program

Download and unzip [MovieLens Latest Small](https://files.grouplens.org/datasets/movielens/ml-latest-small.zip).
Use the folder containing `movies.csv` and `ratings.csv` in the commands below.

```sh
g++ -std=c++17 -O2 src/main.cpp -o movie_discovery
./movie_discovery "/path/to/ml-latest-small" demo
./movie_discovery "/path/to/ml-latest-small" bench
```

On Windows with MinGW, compile to `movie_discovery.exe` and run
`.\movie_discovery.exe` in PowerShell. See the [sample demo](results/demo.txt).

## How it works

Both versions keep a list with one summary per rated movie. Each summary stores
the movie ID, the total score, and the number of ratings.

- **Linear scan** checks summaries one at a time until the ID matches.
- **Hash index** uses an `unordered_map` to find the movie's spot in the list.

For `M` rated movies, a scan takes constant time if the first entry matches and
Θ(M) in the worst case. Hash lookup takes expected Θ(1) with well-distributed
keys and a bounded load factor. It can take O(M) with heavy collisions and uses
Θ(M) extra storage. Ranking checks all the summaries and partially sorts the
eligible movies. If averages tie, more ratings rank first, then the lower ID.

## Data

MovieLens Latest Small has 100,836 real ratings from 610 users and 9,742 movie
records. `movies.csv` supplies the IDs and titles. `ratings.csv` supplies the
movie ID and score for each rating. The program stores scores in half-stars, so
4.5 stars becomes 9. The demo's added 4.5-star rating is synthetic.

Credit GroupLens when using the data. Redistribution must keep the same terms.
Commercial use requires permission. [Dataset and terms](https://files.grouplens.org/datasets/movielens/ml-latest-small-README.html).
Dataset citation: [Harper and Konstan (2015), The MovieLens Datasets](https://doi.org/10.1145/2827872).

## Benchmark results

These are the original Linux benchmark medians. Each size had seven trials and
20,000 lookups per trial. Both versions answered the same queries, with 80% hits
and 20% misses. See the [raw timings](results/benchmark.csv).

| Ratings | Rated movies | Scan build (ms) | Hash build (ms) | Scan search (ns/query) | Hash search (ns/query) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 798 | 0.091 | 0.043 | 107.8 | 6.3 |
| 5,000 | 2,479 | 1.086 | 0.161 | 324.2 | 5.6 |
| 10,000 | 3,601 | 2.755 | 0.255 | 469.5 | 6.9 |
| 50,000 | 7,406 | 19.782 | 0.840 | 967.4 | 7.2 |
| 100,000 | 9,694 | 44.147 | 1.527 | 1231.5 | 8.9 |

The scan got slower as the list of movies grew. Hash lookups stayed in roughly
the same range. The benchmark measured build and lookup time on one dataset.
