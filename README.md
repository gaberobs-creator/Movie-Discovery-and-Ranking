# Movie Discovery and Ranking

CIS-350 Final Project, Fall 2026, UM-Dearborn (project option 7)

Group: Gabriel Roberts, Khushdeep Bhatti, Junaid Raza

## What this project does

We compare two ways to answer one question: given a movie id, what is its average rating? The program does lookup, add a rating, and delete a movie both ways, and a benchmark times them against each other.

| Approach | How it works |
|---|---|
| Hash index | Build an unordered_map once that maps movieId to (count, sum), then jump straight to the movie. |
| Linear scan | Keep only the raw ratings and loop through all of them on every lookup. |

## The data

We used MovieLens Small from GroupLens (https://grouplens.org/datasets/movielens/latest/), which has 9,742 movies and 100,836 ratings from 610 users. It is already in this repo in data/ml-latest-small with its original README.txt, and its license allows research use with citation and no commercial use.

We read movies.csv and ratings.csv, skip the header rows, strip Windows line endings, and use a small custom parser because some titles are quoted and contain commas.

Citation: F. Maxwell Harper and Joseph A. Konstan. 2015. The MovieLens Datasets: History and Context. ACM Transactions on Interactive Intelligent Systems 5, 4, Article 19.

## How to run it

Everything is in one file, MovieLensData.cpp (C++17). By default it reads data/ml-latest-small, or you can pass a different folder as the first argument.

| Compiler | Command |
|---|---|
| g++ | `g++ -std=c++17 MovieLensData.cpp -o MovieLensData` then `./MovieLensData` |
| MSVC | `cl /EHsc /std:c++17 MovieLensData.cpp` then `MovieLensData.exe` |

## The menu

| Option | What it does |
|---|---|
| 1 | Look up a movie's average rating with both methods (-1 if it has no ratings). |
| 2 | Add a rating from 0.5 to 5.0 to both structures. |
| 3 | Delete a movie's ratings from both structures. |
| 4 | Print the top 10 movies by average rating, counting only movies with at least 50 ratings. |
| 5 | Run the benchmark. |
| 6 | Show a movie's title from its id. |
| 0 | Quit. |

## Example output

| What we did | What it printed |
|---|---|
| Started the program | Loaded 9742 movies, Loaded 100836 ratings |
| Option 1, movie id 318 | Hash: 4.42902, Scan: 4.42902 |
| Option 6, movie id 318 | Shawshank Redemption, The (1994) |
| Option 4 | Movie 318 at 4.42902, movie 858 at 4.28906, movie 2959 at 4.27294, and so on for 10 movies |

## How the hash map works

We used std::unordered_map, which hashes each movie id to a bucket and chains together any ids that land in the same bucket. It grows and rehashes as it fills up, which keeps the chains short and makes lookup O(1) on average. In the table below, n is the number of ratings and m is the number of unique movies.

| Operation | Hash index | Linear scan |
|---|---|---|
| Build | O(n) | none |
| Lookup | O(1) average | O(n) every time |
| Add rating | O(1) average | O(1) amortized |
| Delete movie | O(1) average | O(n) |
| Extra memory | O(m) | none |

## Benchmark

Menu option 5 picks 1,000 movie ids spread through all 100,836 ratings, times both methods on the same ids with std::chrono, and checks that the answers match. 

| Run | Hash build | Hash, 1,000 lookups | Scan, 1,000 lookups | Hash faster by |
|---|---|---|---|---|
| 1 | 24.8 ms | 0.20 ms | 239.0 ms | about 1,180x |
| 2 | 23.0 ms | 0.17 ms | 198.3 ms | about 1,180x |
| 3 | 32.9 ms | 0.78 ms | 228.4 ms | about 290x |
