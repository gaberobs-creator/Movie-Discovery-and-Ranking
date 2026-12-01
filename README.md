# movie discovery and ranking

look up movies, add ratings and get the top k titles, using MovieLens ml-latest-small

## data

- from https://grouplens.org/datasets/movielens/
- CSV files are in data/ml-latest-small/, original zip is data/ml-latest-small.zip
- 9,742 movies, 100,836 ratings, 3,683 tags, 610 users
- usage terms and citation are in data/ml-latest-small/README.txt

We only use two files:

- movies.csv: movieId, title, genres
- ratings.csv: userId, movieId, rating, timestamp

genres get split on |, and ratings get added up per movie (sum and count)


## build and run

will need CMake 3.16+ and a C++17 compiler. from the project folder:

    cmake -S . -B build
    cmake --build build
    ./build/tests
    ./build/movies

to run the demo commands instead of typing: ./build/movies < samples/demo.txt

to time everything: ./build/benchmark (saves to results/benchmarks.csv)

commands: find ID, genre NAME, rate ID VALUE, top K [GENRE], quit.

genre names are case sensitive, and new ratings aren't saved after a quit

there's a smaller example in samples/input.txt, with its output in samples/output.txt

## comparisons

- Find movie by ID: checking every movie vs a hash index
- Search by genre: checking every movie vs a genre index (genre to IDs)
- Add a rating: finding the movie by scan vs by hash index
- Top k: sorting everything vs a heap of size k

The app uses the second option in each. The tests and benchmark run both

## ranking

score = (sum of ratings + 25 x average) / (number of ratings + 25)

we use a bayesian scoring method to make sure a 1 rating 5.0 movie doesnt beat movies with say 50 ratings at 4.2. we average all ratings in the set and use it with an extra 25 dummy ratings in order to generalize each movie. unrated movies are not includes and ties are handled by giving the spot to the lower id


## benchmarks

- each timing is 1 warm up run, then 15 timed runs (we keep median, min and max, in microseconds)
- random seed is 350
- synthetic data: we only have 9,742 real movies, so bigger sizes (10k, 50k, 100k) are padded with copies
  of random real movies under new IDs
- the rating aggregation timing uses real ratings only
- lookups reuse the same 1,000 IDs each run
