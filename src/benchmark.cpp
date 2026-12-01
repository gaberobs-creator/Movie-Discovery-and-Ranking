// times each pair of approaches and writes the results to results/benchmarks.csv

#include "movie_index.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>

// we write results here
static volatile std::size_t sink;

// how many timed runs per measurement
constexpr int TRIALS = 15;

// how every measurement works
// 1. run once without timing as a warm up
// 2. time it 15 times
// 3. save the median, fastest and slowest in microseconds
// ops is how many operations one run does, so we get time per operation
template <class F>
void measure(std::ofstream& out, const std::string& experiment, const std::string& method,
             std::size_t n, std::size_t k, std::size_t ops, F fn) {
    fn();
    std::vector<double> t;
    for (int i = 0; i < TRIALS; ++i) {
        auto start = std::chrono::steady_clock::now();
        fn();
        std::chrono::duration<double, std::micro> d = std::chrono::steady_clock::now() - start;
        t.push_back(d.count() / ops);
    }
    // sort the times so the median is in the middle
    std::sort(t.begin(), t.end());
    out << experiment << ',' << method << ',' << n << ',' << k << ',' << t[TRIALS / 2] << ','
        << t.front() << ',' << t.back() << '\n';
}

int main(int argc, char* argv[]) try {
    const std::filesystem::path dir = argc > 1 ? argv[1] : "data/ml-latest-small";
    std::vector<Movie> real = loadMovies(dir / "movies.csv");
    const auto ratings = loadRatings(dir / "ratings.csv");
    // add the ratings, then keep the movies with their totals filled in
    {
        Catalog c(real);
        for (const Rating& r : ratings) c.addRatingHash(r.movieId, r.value);
        real = c.movies();
    }

    // running this replaces any old results file
    std::filesystem::create_directories("results");
    std::ofstream out("results/benchmarks.csv");
    out << "experiment,method,n,k,median_us,min_us,max_us\n";
    // fixed seed so reruns on the same setup use the same random choices
    std::mt19937 rng(350);
    std::shuffle(real.begin(), real.end(), rng);

    // repeat the experiments at each size
    for (std::size_t n : {1000u, 5000u, 10000u, 50000u, 100000u}) {
        // we only have 9742 real movies
        // anything past that is synthetic, copies of random real movies with new ids
        std::vector<Movie> movies(real.begin(), real.begin() + std::min<std::size_t>(n, real.size()));
        std::uniform_int_distribution<std::size_t> pick(0, real.size() - 1);
        while (movies.size() < n) {
            Movie copy = real[pick(rng)];
            copy.id = 1000000 + static_cast<int>(movies.size());
            movies.push_back(copy);
        }
        Catalog catalog(movies);

        // pick 1000 random ids to look up
        const std::size_t q = 1000;
        std::vector<int> ids;
        std::uniform_int_distribution<std::size_t> row(0, n - 1);
        for (std::size_t i = 0; i < q; ++i) ids.push_back(movies[row(rng)].id);

        // experiment 1, lookup by id, scan vs hash
        // find holds the function to call and its name for the results file
        auto lookup = [&](const char* name, auto find, const std::vector<int>& keys) {
            measure(out, name, find.second, n, 0, q, [&] {
                std::size_t hits = 0;
                for (int id : keys) hits += (catalog.*find.first)(id) != nullptr;
                sink = hits;
            });
        };
        // an id of -1 never exists, this tests searches that fail
        const std::vector<int> missing(q, -1);
        lookup("lookup_hit", std::pair{&Catalog::findScan, "scan"}, ids);
        lookup("lookup_hit", std::pair{&Catalog::findHash, "hash"}, ids);
        lookup("lookup_miss", std::pair{&Catalog::findScan, "scan"}, missing);
        lookup("lookup_miss", std::pair{&Catalog::findHash, "hash"}, missing);

        // experiment 2, adding a rating, scan vs hash
        measure(out, "insert_rating", "scan", n, 0, q,
                [&] { for (int id : ids) sink = catalog.addRatingScan(id, 4.0); });
        measure(out, "insert_rating", "hash", n, 0, q,
                [&] { for (int id : ids) sink = catalog.addRatingHash(id, 4.0); });

        // experiment 3, finding all comedies, scan vs hash
        measure(out, "genre_search", "scan", n, 0, 1,
                [&] { sink = catalog.genreScan("Comedy").size(); });
        measure(out, "genre_search", "hash", n, 0, 1,
                [&] { sink = catalog.genreHash("Comedy").size(); });

        // experiment 4, what the indexes cost to build
        // this time also includes copying and freeing the movie data
        measure(out, "index_build", "hash", n, 0, 1, [&] {
            Catalog built(movies);
            sink = built.movies().size();
        });

        // experiment 5, top k, heap vs sort
        // score first so only the top k step is timed
        // unrated movies are kept here so there are exactly n items
        const Catalog fresh(movies);
        std::vector<Scored> c;
        for (const Movie& mv : movies)
            c.push_back({(mv.ratingSum + 25 * fresh.globalMean()) / (mv.ratingCount + 25), mv.id});
        std::shuffle(c.begin(), c.end(), rng);

        // try k of 10, 100, 1000 and n
        // k = n means the heap has to hold everything
        std::vector<std::size_t> ks{10, 100, 1000};
        if (n > 1000) ks.push_back(n);
        else ks.back() = n;
        for (std::size_t k : ks) {
            measure(out, "topk", "heap", n, k, 1, [&] { sink = topKHeap(c, k).size(); });
            measure(out, "topk", "sort", n, k, 1, [&] { sink = topKSort(c, k).size(); });
        }

        // experiment 6, the worst order for the heap
        // movies arrive worst first, so each new one replaces the top
        std::sort(c.begin(), c.end(), [](auto& a, auto& b) { return ranksBefore(b, a); });
        measure(out, "topk_ascending", "heap", n, 10, 1, [&] { sink = topKHeap(c, 10).size(); });
        measure(out, "topk_ascending", "sort", n, 10, 1, [&] { sink = topKSort(c, 10).size(); });
        std::cout << "done n=" << n << '\n';
    }

    // experiment 7, adding up many ratings, scan vs hash
    // only real ratings here, n is the number of ratings
    std::vector<Rating> sample = ratings;
    std::shuffle(sample.begin(), sample.end(), rng);
    for (std::size_t n : {1000u, 5000u, 10000u, 50000u, 100000u}) {
        if (n > sample.size()) break;
        for (bool hash : {false, true}) {
            // the ratings get added on top of existing ones, fine for timing only
            Catalog catalog(real);
            measure(out, "aggregate", hash ? "hash" : "scan", n, 0, 1, [&] {
                for (std::size_t i = 0; i < n; ++i)
                    sink = hash ? catalog.addRatingHash(sample[i].movieId, sample[i].value)
                                : catalog.addRatingScan(sample[i].movieId, sample[i].value);
            });
        }
    }
    std::cout << "wrote results/benchmarks.csv\n";
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << '\n';
    return 1;
}
